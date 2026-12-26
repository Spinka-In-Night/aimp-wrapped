#define NOMINMAX
#include <windows.h>
#include <shellapi.h>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <ctime>
#include <cwchar>
#include <string>
#include <thread>
#include <vector>

#include "apiActions.h"
#include "apiCore.h"
#include "apiFileManager.h"
#include "apiMenu.h"
#include "apiMessages.h"
#include "apiMUI.h"
#include "apiObjects.h"
#include "apiPlayer.h"
#include "apiPlugin.h"

#include "artist_utils.h"
#include "com_helpers.h"
#include "history_store.h"
#include "report_generator.h"

namespace {

HMODULE g_hModule = nullptr;

std::wstring GetModuleDirectory(HMODULE mod) {
    std::vector<wchar_t> buf(MAX_PATH);
    for (;;) {
        DWORD len = GetModuleFileNameW(mod, buf.data(), static_cast<DWORD>(buf.size()));
        if (len == 0) return {};
        if (len < buf.size() - 1) {
            std::wstring path(buf.data(), len);
            size_t pos = path.find_last_of(L"\\/");
            return (pos == std::wstring::npos) ? L"" : path.substr(0, pos);
        }
        if (buf.size() >= 32768) return {};
        buf.resize(buf.size() * 2);
    }
}

std::string ToLowerStr(const std::string& s) {
    std::wstring w = Utf8ToWide(s);
    if (w.empty()) return s;
    CharLowerBuffW(&w[0], static_cast<DWORD>(w.size()));
    return WideToUtf8(w);
}

std::string ExtractTitleFallback(const std::string& path) {
    if (path.empty()) return {};
    size_t slash = path.find_last_of("/\\");
    std::string name = (slash == std::string::npos) ? path : path.substr(slash + 1);
    size_t dot = name.find_last_of('.');
    if (dot != std::string::npos && dot > 0) name = name.substr(0, dot);
    return name;
}

std::string ExtractFormatFallback(const std::string& path) {
    size_t dot = path.find_last_of('.');
    size_t slash = path.find_last_of("/\\");
    if (dot != std::string::npos && (slash == std::string::npos || dot > slash)) {
        std::string ext = path.substr(dot + 1);
        for (char& c : ext) {
            if (c >= 'a' && c <= 'z') c = static_cast<char>(c - 'a' + 'A');
        }
        return ext;
    }
    return {};
}

} // namespace

class AimpWrappedPlugin;

class MenuActionHandler : public IAIMPActionEvent {
public:
    explicit MenuActionHandler(AimpWrappedPlugin* owner) : owner_(owner), refCount_(0) {}

    void Detach() noexcept {
        owner_.store(nullptr, std::memory_order_release);
    }

    HRESULT WINAPI QueryInterface(REFIID riid, void** ppv) override {
        if (!ppv) return E_POINTER;
        *ppv = nullptr;
        if (riid == IID_IUnknown || riid == IID_IAIMPActionEvent) {
            *ppv = static_cast<IAIMPActionEvent*>(this);
            AddRef();
            return S_OK;
        }
        return E_NOINTERFACE;
    }

    ULONG WINAPI AddRef() override {
        return InterlockedIncrement(&refCount_);
    }

    ULONG WINAPI Release() override {
        ULONG c = InterlockedDecrement(&refCount_);
        if (c == 0) delete this;
        return c;
    }

    void WINAPI OnExecute(IUnknown* Data) override;

private:
    std::atomic<AimpWrappedPlugin*> owner_;
    volatile ULONG refCount_;
};

class AimpWrappedPlugin : public IAIMPPlugin, public IAIMPMessageHook {
public:
    AimpWrappedPlugin() : refCount_(0) {
        InitializeCriticalSection(&cs_);
        InitDefaultLocalization(PRIMARYLANGID(GetUserDefaultUILanguage()) == LANG_RUSSIAN ? "ru" : "en");
    }

    ~AimpWrappedPlugin() {
        DeleteCriticalSection(&cs_);
    }

    // IUnknown
    HRESULT WINAPI QueryInterface(REFIID riid, void** ppv) override {
        if (!ppv) return E_POINTER;
        *ppv = nullptr;
        if (riid == IID_IUnknown) {
            *ppv = static_cast<IAIMPPlugin*>(this);
            AddRef();
            return S_OK;
        }
        if (riid == IID_IAIMPMessageHook) {
            *ppv = static_cast<IAIMPMessageHook*>(this);
            AddRef();
            return S_OK;
        }
        return E_NOINTERFACE;
    }

    ULONG WINAPI AddRef() override {
        return InterlockedIncrement(&refCount_);
    }

    ULONG WINAPI Release() override {
        ULONG c = InterlockedDecrement(&refCount_);
        if (c == 0) delete this;
        return c;
    }

    // IAIMPPlugin
    TChar* WINAPI InfoGet(int Index) override {
        switch (Index) {
            case AIMP_PLUGIN_INFO_NAME:
                return const_cast<TChar*>(L"AIMP Music Recap");
            case AIMP_PLUGIN_INFO_AUTHOR:
                return const_cast<TChar*>(L"Spinka-In-Night");
            case AIMP_PLUGIN_INFO_SHORT_DESCRIPTION:
                return shortDescBuf_;
            case AIMP_PLUGIN_INFO_FULL_DESCRIPTION:
                return fullDescBuf_;
            default:
                return nullptr;
        }
    }

    LongWord WINAPI InfoGetCategories() override {
        return AIMP_PLUGIN_CATEGORY_ADDONS;
    }

    HRESULT WINAPI Initialize(IAIMPCore* Core) override {
        if (!Core) return E_POINTER;
        core_ = ComPtr<IAIMPCore>(Core, true);

        std::wstring pluginDir = GetModuleDirectory(g_hModule);
        std::wstring profileDir;
        std::wstring audioLibDir;

        {
            ComPtr<IAIMPString> s;
            if (SUCCEEDED(core_->GetPath(AIMP_CORE_PATH_PROFILE, s.put())) && s) {
                profileDir = AIMPStringToWide(s.get());
            }
        }
        {
            ComPtr<IAIMPString> s;
            if (SUCCEEDED(core_->GetPath(AIMP_CORE_PATH_AUDIOLIBRARY, s.put())) && s) {
                audioLibDir = AIMPStringToWide(s.get());
            }
        }

        store_.Init(pluginDir, profileDir, audioLibDir);

        RefreshLocalizationFromMui();

        // Register action & menu item under Utilities (Утилиты)
        ComPtr<IAIMPServiceMenuManager> menuMgr;
        if (SUCCEEDED(core_->QueryInterface(IID_IAIMPServiceMenuManager, menuMgr.putVoid())) && menuMgr) {
            ComPtr<IAIMPMenuItem> parentMenu;
            if (SUCCEEDED(menuMgr->GetBuiltIn(AIMP_MENUID_COMMON_UTILITIES, parentMenu.put())) && parentMenu) {
                ComPtr<MenuActionHandler> handler(new MenuActionHandler(this), true);
                actionHandler_ = handler;

                // Register action for hotkey support
                ComPtr<IAIMPAction> action;
                if (SUCCEEDED(core_->CreateObject(IID_IAIMPAction, action.putVoid())) && action) {
                    ComPtr<IAIMPString> actId = MakeAIMPString(core_.get(), L"aimp.wrapped.action.open");
                    ComPtr<IAIMPString> actName = MakeAIMPString(core_.get(), menuCaption_.c_str());
                    ComPtr<IAIMPString> actGroup = MakeAIMPString(core_.get(), actionGroup_.c_str());
                    action->SetValueAsObject(AIMP_ACTION_PROPID_ID, actId.get());
                    action->SetValueAsObject(AIMP_ACTION_PROPID_NAME, actName.get());
                    action->SetValueAsObject(AIMP_ACTION_PROPID_GROUPNAME, actGroup.get());
                    action->SetValueAsObject(AIMP_ACTION_PROPID_EVENT, static_cast<IAIMPActionEvent*>(handler.get()));
                    if (SUCCEEDED(core_->RegisterExtension(IID_IAIMPServiceActionManager, action.get()))) {
                        registeredAction_ = action;
                    }
                }

                ComPtr<IAIMPMenuItem> item;
                if (SUCCEEDED(core_->CreateObject(IID_IAIMPMenuItem, item.putVoid())) && item) {
                    ComPtr<IAIMPString> menuId = MakeAIMPString(core_.get(), L"aimp.wrapped.menu.open");
                    ComPtr<IAIMPString> menuCaption = MakeAIMPString(core_.get(), menuCaption_.c_str());
                    item->SetValueAsObject(AIMP_MENUITEM_PROPID_ID, menuId.get());
                    item->SetValueAsObject(AIMP_MENUITEM_PROPID_CAPTION, menuCaption.get());
                    item->SetValueAsObject(AIMP_MENUITEM_PROPID_PARENT, parentMenu.get());
                    if (registeredAction_) {
                        item->SetValueAsObject(AIMP_MENUITEM_PROPID_ACTION, registeredAction_.get());
                    } else {
                        item->SetValueAsObject(AIMP_MENUITEM_PROPID_EVENT, static_cast<IAIMPActionEvent*>(handler.get()));
                    }
                    if (SUCCEEDED(core_->RegisterExtension(IID_IAIMPServiceMenuManager, item.get()))) {
                        registeredMenuItem_ = item;
                    }
                }
            }
        }

        // Hook player events
        ComPtr<IAIMPServiceMessageDispatcher> dispatcher;
        if (SUCCEEDED(core_->QueryInterface(IID_IAIMPServiceMessageDispatcher, dispatcher.putVoid())) && dispatcher) {
            if (SUCCEEDED(dispatcher->Hook(static_cast<IAIMPMessageHook*>(this)))) {
                hooked_ = true;
            }
        }

        // Capture if a track is already playing on plugin load
        RefreshFromCurrentPlayerState();

        return S_OK;
    }

    HRESULT WINAPI Finalize() override {
        // Detach menu/action handler and hooks first so no late callbacks can fire during teardown
        if (actionHandler_) {
            actionHandler_->Detach();
            actionHandler_.reset();
        }

        if (core_) {
            if (hooked_) {
                ComPtr<IAIMPServiceMessageDispatcher> dispatcher;
                if (SUCCEEDED(core_->QueryInterface(IID_IAIMPServiceMessageDispatcher, dispatcher.putVoid())) && dispatcher) {
                    dispatcher->Unhook(static_cast<IAIMPMessageHook*>(this));
                }
                hooked_ = false;
            }
            if (registeredMenuItem_) {
                core_->UnregisterExtension(registeredMenuItem_.get());
                registeredMenuItem_.reset();
            }
            if (registeredAction_) {
                core_->UnregisterExtension(registeredAction_.get());
                registeredAction_.reset();
            }
        }

        FlushActiveTrack("switch", 15.0);

        if (reportThread_.joinable()) {
            reportThread_.join();
        }

        core_.reset();
        return S_OK;
    }

    void WINAPI SystemNotification(int NotifyID, IUnknown* Data) override {
        (void)NotifyID;
        (void)Data;
    }

    // IAIMPMessageHook
    void WINAPI CoreMessage(LongWord AMessage, int AParam1, void* AParam2, HRESULT* AResult) override {
        (void)AResult;
        switch (AMessage) {
            case AIMP_MSG_EVENT_STREAM_START:
            case AIMP_MSG_EVENT_STREAM_START_SUBTRACK:
                OnStreamStart(AMessage == AIMP_MSG_EVENT_STREAM_START_SUBTRACK);
                break;

            case AIMP_MSG_EVENT_PLAYING_FILE_INFO:
                OnPlayingFileInfoUpdated();
                break;

            case AIMP_MSG_EVENT_PLAYER_STATE:
                OnPlayerStateChanged(AParam1);
                break;

            case AIMP_MSG_EVENT_STREAM_END:
                OnStreamEnd();
                break;

            case AIMP_MSG_EVENT_FILEMARK:
                if (AParam2) {
                    const TChar* rawPath = static_cast<const TChar*>(AParam2);
                    if (rawPath[0] != L'\0') {
                        std::string fileUtf8 = ToLowerStr(WideToUtf8(rawPath));
                        int clampedMark = std::clamp(AParam1, 0, 5);
                        EnterCriticalSection(&cs_);
                        if (active_.active && active_.entry.filePathLower == fileUtf8) {
                            active_.entry.userMark = clampedMark;
                        }
                        LeaveCriticalSection(&cs_);
                    }
                }
                break;

            case AIMP_MSG_EVENT_LANGUAGE:
                RefreshLocalizationFromMui();
                break;

            case AIMP_MSG_EVENT_TERMINATING:
                FlushActiveTrack("switch", 15.0);
                break;

            default:
                break;
        }
    }

    void OpenWrappedReportAsync() {
        if (generatingReport_.exchange(true)) {
            return;
        }
        if (reportThread_.joinable()) {
            reportThread_.join();
        }

        RefreshLocalizationFromMui();
        std::string reportLang = langCode_;

        LibraryQueryContext ctx;
        store_.PrepareLibraryQueryOnMainThread(core_.get(), ctx);

        ComPtr<IAIMPCore> coreRef = core_;
        reportThread_ = std::thread([this, coreRef, ctx, reportLang]() mutable {
            struct GeneratingGuard {
                std::atomic<bool>& flag;
                ~GeneratingGuard() { flag.store(false); }
            } guard{generatingReport_};

            HRESULT comHr = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
            try {
                WrappedReportData data = store_.BuildReportData(ctx);
                data.lang = reportLang;
                std::wstring outHtml = store_.GetReportOutputPath();
                if (WriteWrappedHtmlReport(outHtml, data)) {
                    ShellExecuteW(nullptr, L"open", outHtml.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
                }
            } catch (...) {
                // Never allow uncaught exception to call std::terminate inside host player
            }
            ctx = LibraryQueryContext{};
            coreRef.reset();
            if (SUCCEEDED(comHr)) {
                CoUninitialize();
            }
        });
    }

private:
    struct ActiveSession {
        bool active = false;
        bool isPlaying = false;
        bool committed = false;
        uint64_t accumulatedMs = 0;
        uint64_t lastResumeTick = 0;
        PlayLogEntry entry;
    };

    void PopulateEntryFromPlayer(PlayLogEntry& e) {
        if (!core_) return;
        ComPtr<IAIMPServicePlayer> player;
        if (FAILED(core_->QueryInterface(IID_IAIMPServicePlayer, player.putVoid())) || !player) return;

        ComPtr<IAIMPFileInfo> info;
        if (SUCCEEDED(player->GetInfo(info.put())) && info) {
            e.filePath = GetPropStringUtf8(info.get(), AIMP_FILEINFO_PROPID_FILENAME);
            e.filePathLower = ToLowerStr(e.filePath);
            e.title = GetPropStringUtf8(info.get(), AIMP_FILEINFO_PROPID_TITLE);
            e.artist = GetPropStringUtf8(info.get(), AIMP_FILEINFO_PROPID_ARTIST);
            e.albumArtist = GetPropStringUtf8(info.get(), AIMP_FILEINFO_PROPID_ALBUMARTIST);
            if (artist_utils::IsMissingArtist(e.artist)) e.artist = e.albumArtist;
            e.album = GetPropStringUtf8(info.get(), AIMP_FILEINFO_PROPID_ALBUM);
            e.genre = GetPropStringUtf8(info.get(), AIMP_FILEINFO_PROPID_GENRE);
            e.yearTag = GetPropStringUtf8(info.get(), AIMP_FILEINFO_PROPID_DATE);
            e.fileFormat = GetPropStringUtf8(info.get(), AIMP_FILEINFO_PROPID_CODEC);
            if (e.fileFormat.empty()) e.fileFormat = ExtractFormatFallback(e.filePath);
            double rawDur = GetPropFloat(info.get(), AIMP_FILEINFO_PROPID_DURATION, 0.0);
            e.durationSec = (std::isfinite(rawDur) && rawDur > 0.0) ? rawDur : 0.0;

            int mark = GetPropInt32(info.get(), AIMP_FILEINFO_PROPID_ML_MARK, 0);
            if (mark <= 0) mark = GetPropInt32(info.get(), AIMP_FILEINFO_PROPID_RATING, 0);
            e.userMark = std::clamp(mark, 0, 5);
        }

        if (e.durationSec <= 0.0) {
            double dur = 0.0;
            if (SUCCEEDED(player->GetDuration(&dur)) && std::isfinite(dur) && dur > 0.0) {
                e.durationSec = dur;
            }
        }
        if (e.title.empty()) {
            e.title = ExtractTitleFallback(e.filePath);
        }
        e.artist = artist_utils::ResolveArtist(e.artist, e.filePath, e.title);
    }

    void FillCurrentTimeFields(PlayLogEntry& e) {
        __time64_t now = _time64(nullptr);
        e.ts = static_cast<int64_t>(now);
        struct tm tmLoc {};
        if (_localtime64_s(&tmLoc, &now) == 0) {
            e.year = tmLoc.tm_year + 1900;
            e.month = tmLoc.tm_mon + 1;
            e.day = tmLoc.tm_mday;
            e.hour = tmLoc.tm_hour;
        }
    }

    void RefreshFromCurrentPlayerState() {
        if (!core_) return;
        ComPtr<IAIMPServicePlayer> player;
        if (FAILED(core_->QueryInterface(IID_IAIMPServicePlayer, player.putVoid())) || !player) return;
        if (player->GetState() == AIMP_PLAYER_STATE_PLAYING) {
            OnStreamStart(false);
        }
    }

    void FlushActiveTrack(const char* eventName, double minSecondsFallback) {
        PlayLogEntry toSave;
        bool shouldSave = false;

        EnterCriticalSection(&cs_);
        if (active_.active && !active_.committed) {
            uint64_t nowTick = GetTickCount64();
            if (active_.isPlaying && nowTick >= active_.lastResumeTick) {
                active_.accumulatedMs += (nowTick - active_.lastResumeTick);
                active_.lastResumeTick = nowTick;
            }
            double listenedSec = static_cast<double>(active_.accumulatedMs) / 1000.0;
            double dur = active_.entry.durationSec;
            bool passesShort = (dur > 0.0 && dur <= 30.0 && listenedSec >= dur * 0.5 && listenedSec >= 3.0);
            if (listenedSec >= minSecondsFallback || passesShort) {
                active_.entry.listenedSec = listenedSec;
                active_.entry.eventType = eventName;
                if (active_.entry.ts == 0) FillCurrentTimeFields(active_.entry);
                if (!active_.entry.filePath.empty() || !active_.entry.title.empty()) {
                    toSave = active_.entry;
                    shouldSave = true;
                }
            }
            active_.committed = true;
            active_.active = false;
            active_.isPlaying = false;
        }
        LeaveCriticalSection(&cs_);

        if (shouldSave) {
            store_.AppendPlay(toSave);
        }
    }

    void OnStreamStart(bool isSubtrack) {
        // Flush previous track if user skipped after listening >= 15s
        FlushActiveTrack("switch", 15.0);

        PlayLogEntry nextEntry;
        FillCurrentTimeFields(nextEntry);
        PopulateEntryFromPlayer(nextEntry);

        int playerState = AIMP_PLAYER_STATE_PLAYING;
        if (core_) {
            ComPtr<IAIMPServicePlayer> player;
            if (SUCCEEDED(core_->QueryInterface(IID_IAIMPServicePlayer, player.putVoid())) && player) {
                playerState = player->GetState();
            }
        }
        (void)isSubtrack;

        EnterCriticalSection(&cs_);
        active_ = ActiveSession{};
        active_.active = true;
        active_.isPlaying = (playerState == AIMP_PLAYER_STATE_PLAYING);
        active_.lastResumeTick = GetTickCount64();
        active_.entry = std::move(nextEntry);
        LeaveCriticalSection(&cs_);
    }

    void OnPlayingFileInfoUpdated() {
        PlayLogEntry updated;
        PopulateEntryFromPlayer(updated);

        EnterCriticalSection(&cs_);
        if (active_.active) {
            if (!updated.title.empty()) active_.entry.title = updated.title;
            if (!updated.artist.empty()) active_.entry.artist = updated.artist;
            if (!updated.album.empty()) active_.entry.album = updated.album;
            if (!updated.albumArtist.empty()) active_.entry.albumArtist = updated.albumArtist;
            if (!updated.genre.empty()) active_.entry.genre = updated.genre;
            if (!updated.yearTag.empty()) active_.entry.yearTag = updated.yearTag;
            if (!updated.fileFormat.empty()) active_.entry.fileFormat = updated.fileFormat;
            if (!updated.filePath.empty()) {
                active_.entry.filePath = updated.filePath;
                active_.entry.filePathLower = updated.filePathLower;
            }
            if (updated.durationSec > 0.0) active_.entry.durationSec = updated.durationSec;
            if (updated.userMark > 0) active_.entry.userMark = updated.userMark;
        }
        LeaveCriticalSection(&cs_);
    }

    void OnPlayerStateChanged(int newState) {
        if (newState == AIMP_PLAYER_STATE_STOPPED) {
            FlushActiveTrack("switch", 15.0);
            return;
        }

        EnterCriticalSection(&cs_);
        if (active_.active) {
            uint64_t nowTick = GetTickCount64();
            if (newState == AIMP_PLAYER_STATE_PLAYING) {
                if (!active_.isPlaying) {
                    active_.lastResumeTick = nowTick;
                    active_.isPlaying = true;
                }
            } else if (newState == AIMP_PLAYER_STATE_PAUSED) {
                if (active_.isPlaying && nowTick >= active_.lastResumeTick) {
                    active_.accumulatedMs += (nowTick - active_.lastResumeTick);
                    active_.isPlaying = false;
                }
            }
        }
        LeaveCriticalSection(&cs_);
    }

    void OnStreamEnd() {
        FlushActiveTrack("end", 3.0);
    }

    void SyncInfoBuffers() {
        wcsncpy_s(shortDescBuf_, shortDesc_.c_str(), _TRUNCATE);
        wcsncpy_s(fullDescBuf_, fullDesc_.c_str(), _TRUNCATE);
    }

    void InitDefaultLocalization(const std::string& lang) {
        langCode_ = (lang == "ru") ? "ru" : "en";
        if (langCode_ == "ru") {
            menuCaption_ = L"AIMP Music Recap (Итоги)";
            actionGroup_ = L"AIMP Music Recap";
            shortDesc_ = L"Локальная статистика прослушиваний и HTML-итоги (топ треков, артистов, альбомов)";
            fullDesc_ = L"Считает локальную статистику прослушиваний с точными датами и открывает в браузере офлайн HTML-отчёт «AIMP Music Recap» из меню Утилиты.";
        } else {
            menuCaption_ = L"AIMP Music Recap (Summary)";
            actionGroup_ = L"AIMP Music Recap";
            shortDesc_ = L"Local listening statistics and offline HTML recap report";
            fullDesc_ = L"Tracks timestamped playback history locally and generates an offline HTML summary report from the Utilities menu.";
        }
        SyncInfoBuffers();
    }

    std::wstring GetMuiValueOrFallback(IAIMPServiceMUI* mui, const wchar_t* key, const std::wstring& fallback) {
        if (!mui || !core_) return fallback;
        ComPtr<IAIMPString> k = MakeAIMPString(core_.get(), key);
        if (!k) return fallback;
        ComPtr<IAIMPString> v;
        if (SUCCEEDED(mui->GetValue(k.get(), v.put())) && v) {
            std::wstring s = AIMPStringToWide(v.get());
            if (!s.empty()) return s;
        }
        return fallback;
    }

    void RefreshLocalizationFromMui() {
        if (!core_) return;
        ComPtr<IAIMPServiceMUI> mui;
        if (SUCCEEDED(core_->QueryInterface(IID_IAIMPServiceMUI, mui.putVoid())) && mui) {
            ComPtr<IAIMPString> nameStr;
            if (SUCCEEDED(mui->GetName(nameStr.put())) && nameStr) {
                std::wstring langW = AIMPStringToWide(nameStr.get());
                if (!langW.empty()) {
                    CharLowerBuffW(&langW[0], static_cast<DWORD>(langW.size()));
                }
                bool isRu = (langW.rfind(L"russian", 0) == 0 || langW == L"ru");
                InitDefaultLocalization(isRu ? "ru" : "en");
            }
            menuCaption_ = GetMuiValueOrFallback(mui.get(), L"AIMPMusicRecap\\MenuCaption", menuCaption_);
            actionGroup_ = GetMuiValueOrFallback(mui.get(), L"AIMPMusicRecap\\ActionGroup", actionGroup_);
            shortDesc_ = GetMuiValueOrFallback(mui.get(), L"AIMPMusicRecap\\ShortDescription", shortDesc_);
            fullDesc_ = GetMuiValueOrFallback(mui.get(), L"AIMPMusicRecap\\FullDescription", fullDesc_);
            SyncInfoBuffers();
        }

        if (registeredAction_) {
            ComPtr<IAIMPString> actName = MakeAIMPString(core_.get(), menuCaption_.c_str());
            ComPtr<IAIMPString> actGroup = MakeAIMPString(core_.get(), actionGroup_.c_str());
            registeredAction_->SetValueAsObject(AIMP_ACTION_PROPID_NAME, actName.get());
            registeredAction_->SetValueAsObject(AIMP_ACTION_PROPID_GROUPNAME, actGroup.get());
        }
        if (registeredMenuItem_) {
            ComPtr<IAIMPString> cap = MakeAIMPString(core_.get(), menuCaption_.c_str());
            registeredMenuItem_->SetValueAsObject(AIMP_MENUITEM_PROPID_CAPTION, cap.get());
        }
    }

    volatile ULONG refCount_;
    CRITICAL_SECTION cs_{};
    ComPtr<IAIMPCore> core_;
    ComPtr<MenuActionHandler> actionHandler_;
    ComPtr<IAIMPAction> registeredAction_;
    ComPtr<IAIMPMenuItem> registeredMenuItem_;
    bool hooked_ = false;
    std::string langCode_ = "en";
    std::wstring menuCaption_;
    std::wstring actionGroup_;
    std::wstring shortDesc_;
    std::wstring fullDesc_;
    wchar_t shortDescBuf_[256] = {};
    wchar_t fullDescBuf_[512] = {};
    HistoryStore store_;
    ActiveSession active_;
    std::atomic<bool> generatingReport_{false};
    std::thread reportThread_;
};

void WINAPI MenuActionHandler::OnExecute(IUnknown* Data) {
    (void)Data;
    AimpWrappedPlugin* p = owner_.load(std::memory_order_acquire);
    if (p) {
        p->OpenWrappedReportAsync();
    }
}

BOOL APIENTRY DllMain(HMODULE hModule, DWORD ul_reason_for_call, LPVOID lpReserved) {
    (void)lpReserved;
    if (ul_reason_for_call == DLL_PROCESS_ATTACH) {
        g_hModule = hModule;
        DisableThreadLibraryCalls(hModule);
    }
    return TRUE;
}

extern "C" HRESULT __declspec(dllexport) WINAPI AIMPPluginGetHeader(IAIMPPlugin** Header) {
    if (!Header) return E_POINTER;
    AimpWrappedPlugin* plugin = new AimpWrappedPlugin();
    plugin->AddRef();
    *Header = static_cast<IAIMPPlugin*>(plugin);
    return S_OK;
}
