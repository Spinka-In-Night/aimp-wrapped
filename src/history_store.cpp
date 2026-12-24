#include "history_store.h"
#include "artist_utils.h"
#include "com_helpers.h"
#include "apiMusicLibrary.h"
#include "apiObjects.h"
#include "sqlite3.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <ctime>
#include <map>
#include <set>
#include <unordered_map>
#include <unordered_set>

namespace {

std::string TrimUtf8(const std::string& s) {
    size_t start = 0;
    while (start < s.size() && static_cast<unsigned char>(s[start]) <= ' ') {
        ++start;
    }
    size_t end = s.size();
    while (end > start && static_cast<unsigned char>(s[end - 1]) <= ' ') {
        --end;
    }
    return s.substr(start, end - start);
}

std::string ToLowerUtf8(const std::string& s) {
    if (s.empty()) return {};
    std::wstring w = Utf8ToWide(s);
    if (w.empty()) return s;
    CharLowerBuffW(&w[0], static_cast<DWORD>(w.size()));
    return WideToUtf8(w);
}

std::string ToUpperAscii(const std::string& s) {
    std::string out = s;
    for (char& c : out) {
        if (c >= 'a' && c <= 'z') c = static_cast<char>(c - 'a' + 'A');
    }
    return out;
}

std::vector<std::string> SplitMultiValue(const std::string& raw) {
    std::vector<std::string> res;
    size_t start = 0;
    while (start <= raw.size()) {
        size_t pos = raw.find(';', start);
        std::string part = (pos == std::string::npos) ? raw.substr(start) : raw.substr(start, pos - start);
        part = TrimUtf8(part);
        if (!part.empty()) {
            res.push_back(part);
        }
        if (pos == std::string::npos) break;
        start = pos + 1;
    }
    return res;
}

std::string ExtractFilenameTitle(const std::string& path) {
    if (path.empty()) return "Без названия";
    size_t slash = path.find_last_of("/\\");
    std::string name = (slash == std::string::npos) ? path : path.substr(slash + 1);
    size_t dot = name.find_last_of('.');
    if (dot != std::string::npos && dot > 0) {
        name = name.substr(0, dot);
    }
    return name.empty() ? "Без названия" : name;
}

std::string ExtractFileExtUpper(const std::string& path) {
    size_t dot = path.find_last_of('.');
    size_t slash = path.find_last_of("/\\");
    if (dot != std::string::npos && (slash == std::string::npos || dot > slash)) {
        std::string ext = TrimUtf8(path.substr(dot + 1));
        if (!ext.empty() && ext.size() <= 8) {
            return ToUpperAscii(ext);
        }
    }
    return {};
}

int64_t DelphiDateTimeToUnix(double dt, int* outYear = nullptr) {
    if (outYear) *outYear = 0;
    if (dt <= 1.0) return 0;
    int64_t unixSec = static_cast<int64_t>(std::llround((dt - 25569.0) * 86400.0));
    if (unixSec <= 0) return 0;
    if (outYear) {
        __time64_t t = static_cast<__time64_t>(unixSec);
        struct tm tmUtc {};
        if (_gmtime64_s(&tmUtc, &t) == 0) {
            *outYear = tmUtc.tm_year + 1900;
        }
    }
    return unixSec;
}

bool EnsureDirectoryExists(const std::wstring& dir) {
    if (dir.empty()) return false;
    DWORD attrs = GetFileAttributesW(dir.c_str());
    if (attrs != INVALID_FILE_ATTRIBUTES && (attrs & FILE_ATTRIBUTE_DIRECTORY)) {
        return true;
    }
    size_t pos = 0;
    while ((pos = dir.find_first_of(L"\\/", pos + 1)) != std::wstring::npos) {
        std::wstring sub = dir.substr(0, pos);
        if (sub.size() > 2 && sub.back() != L':') {
            CreateDirectoryW(sub.c_str(), nullptr);
        }
    }
    if (CreateDirectoryW(dir.c_str(), nullptr)) return true;
    return GetLastError() == ERROR_ALREADY_EXISTS;
}

bool CanWriteToDirectory(const std::wstring& dir) {
    if (!EnsureDirectoryExists(dir)) return false;
    std::wstring probe = dir;
    if (probe.back() != L'\\' && probe.back() != L'/') probe += L'\\';
    probe += L".aimp_wrapped_write_test.tmp";
    HANDLE h = CreateFileW(probe.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_TEMPORARY | FILE_FLAG_DELETE_ON_CLOSE, nullptr);
    if (h == INVALID_HANDLE_VALUE) {
        return false;
    }
    CloseHandle(h);
    return true;
}

std::string JsonEscape(const std::string& s) {
    std::string out;
    out.reserve(s.size() + 8);
    for (unsigned char c : s) {
        switch (c) {
            case '"':  out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\b': out += "\\b"; break;
            case '\f': out += "\\f"; break;
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            case '\t': out += "\\t"; break;
            default:
                if (c < 0x20) {
                    char buf[8];
                    std::snprintf(buf, sizeof(buf), "\\u%04x", c);
                    out += buf;
                } else {
                    out += static_cast<char>(c);
                }
                break;
        }
    }
    return out;
}

std::string SelectionString(IAIMPMLDataProviderSelection* sel, int idx) {
    int len = 0;
    TChar* p = sel->GetValueAsString(idx, &len);
    if (!p || len <= 0) return {};
    return TrimUtf8(WideToUtf8(p, len));
}

std::string SqliteText(sqlite3_stmt* stmt, int col) {
    if (col < 0) return {};
    const unsigned char* txt = sqlite3_column_text(stmt, col);
    int bytes = sqlite3_column_bytes(stmt, col);
    if (!txt || bytes <= 0) return {};
    return TrimUtf8(std::string(reinterpret_cast<const char*>(txt), static_cast<size_t>(bytes)));
}

int ClampMark(int m) {
    if (m < 0) return 0;
    if (m > 5) return 5;
    return m;
}

} // namespace

void HistoryStore::Init(const std::wstring& pluginDir, const std::wstring& aimpProfileDir, const std::wstring& aimpAudioLibDir) {
    pluginDir_ = pluginDir;
    audioLibDir_ = aimpAudioLibDir;

    profileDataDir_ = aimpProfileDir;
    if (!profileDataDir_.empty()) {
        if (profileDataDir_.back() != L'\\' && profileDataDir_.back() != L'/') profileDataDir_ += L'\\';
        profileDataDir_ += L"aimp_wrapped";
    }

    if (!pluginDir_.empty() && CanWriteToDirectory(pluginDir_)) {
        activeDataDir_ = pluginDir_;
    } else if (!profileDataDir_.empty() && CanWriteToDirectory(profileDataDir_)) {
        activeDataDir_ = profileDataDir_;
    } else {
        wchar_t tmp[MAX_PATH] = {};
        GetTempPathW(MAX_PATH, tmp);
        activeDataDir_ = std::wstring(tmp) + L"aimp_wrapped";
        EnsureDirectoryExists(activeDataDir_);
    }

    if (!activeDataDir_.empty() && activeDataDir_.back() != L'\\' && activeDataDir_.back() != L'/') {
        activeDataDir_ += L'\\';
    }
    historyDbPath_ = activeDataDir_ + L"aimp_wrapped_history.db";
    historyJsonlPath_ = activeDataDir_ + L"aimp_wrapped_history.jsonl";

    EnsureSchema(historyDbPath_);
}

bool HistoryStore::EnsureSchema(const std::wstring& dbPath) {
    sqlite3* db = nullptr;
    std::string utf8Path = WideToUtf8(dbPath);
    if (sqlite3_open_v2(utf8Path.c_str(), &db, SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE, nullptr) != SQLITE_OK) {
        if (db) sqlite3_close(db);
        return false;
    }

    const char* sql =
        "PRAGMA journal_mode=WAL;"
        "PRAGMA synchronous=NORMAL;"
        "CREATE TABLE IF NOT EXISTS plays ("
        "  id INTEGER PRIMARY KEY AUTOINCREMENT,"
        "  ts INTEGER NOT NULL,"
        "  year INTEGER NOT NULL,"
        "  month INTEGER NOT NULL,"
        "  day INTEGER NOT NULL,"
        "  hour INTEGER NOT NULL,"
        "  event TEXT NOT NULL,"
        "  file_path TEXT NOT NULL,"
        "  title TEXT,"
        "  artist TEXT,"
        "  album TEXT,"
        "  album_artist TEXT,"
        "  genre TEXT,"
        "  year_tag TEXT,"
        "  file_format TEXT,"
        "  duration_sec REAL DEFAULT 0,"
        "  listened_sec REAL DEFAULT 0,"
        "  user_mark INTEGER DEFAULT 0"
        ");"
        "CREATE INDEX IF NOT EXISTS idx_plays_ym ON plays(year, month);"
        "CREATE INDEX IF NOT EXISTS idx_plays_ts ON plays(ts);";

    char* errMsg = nullptr;
    int rc = sqlite3_exec(db, sql, nullptr, nullptr, &errMsg);
    if (errMsg) sqlite3_free(errMsg);
    sqlite3_close(db);
    return rc == SQLITE_OK;
}

bool HistoryStore::AppendJsonl(const PlayLogEntry& entry) {
    HANDLE h = CreateFileW(historyJsonlPath_.c_str(), FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE,
                           nullptr, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;

    char tsBuf[64];
    std::snprintf(tsBuf, sizeof(tsBuf), "%04d-%02d-%02dT%02d:00:00", entry.year, entry.month, entry.day, entry.hour);
    __time64_t t = static_cast<__time64_t>(entry.ts);
    struct tm tmLoc {};
    if (_localtime64_s(&tmLoc, &t) == 0) {
        std::snprintf(tsBuf, sizeof(tsBuf), "%04d-%02d-%02dT%02d:%02d:%02d",
                      tmLoc.tm_year + 1900, tmLoc.tm_mon + 1, tmLoc.tm_mday,
                      tmLoc.tm_hour, tmLoc.tm_min, tmLoc.tm_sec);
    }

    char numBuf[128];
    std::snprintf(numBuf, sizeof(numBuf), "%.2f,\"listened\":%.2f,\"mark\":%d",
                  entry.durationSec, entry.listenedSec, entry.userMark);

    std::string line = "{";
    line += "\"ts\":" + std::to_string(entry.ts);
    line += ",\"iso\":\"" + std::string(tsBuf) + "\"";
    line += ",\"year\":" + std::to_string(entry.year);
    line += ",\"month\":" + std::to_string(entry.month);
    line += ",\"day\":" + std::to_string(entry.day);
    line += ",\"hour\":" + std::to_string(entry.hour);
    line += ",\"event\":\"" + JsonEscape(entry.eventType) + "\"";
    line += ",\"title\":\"" + JsonEscape(entry.title) + "\"";
    line += ",\"artist\":\"" + JsonEscape(entry.artist) + "\"";
    line += ",\"album\":\"" + JsonEscape(entry.album) + "\"";
    line += ",\"genre\":\"" + JsonEscape(entry.genre) + "\"";
    line += ",\"year_tag\":\"" + JsonEscape(entry.yearTag) + "\"";
    line += ",\"format\":\"" + JsonEscape(entry.fileFormat) + "\"";
    line += ",\"file\":\"" + JsonEscape(entry.filePath) + "\"";
    line += ",\"duration\":" + std::string(numBuf);
    line += "}\r\n";

    DWORD written = 0;
    BOOL ok = WriteFile(h, line.data(), static_cast<DWORD>(line.size()), &written, nullptr);
    CloseHandle(h);
    return ok != FALSE;
}

bool HistoryStore::AppendPlay(const PlayLogEntry& entry) {
    if (historyDbPath_.empty()) return false;
    sqlite3* db = nullptr;
    if (sqlite3_open_v2(WideToUtf8(historyDbPath_).c_str(), &db, SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE, nullptr) != SQLITE_OK) {
        if (db) sqlite3_close(db);
        return false;
    }

    const char* sql =
        "INSERT INTO plays (ts, year, month, day, hour, event, file_path, title, artist, album, album_artist, genre, year_tag, file_format, duration_sec, listened_sec, user_mark) "
        "VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?);";

    sqlite3_stmt* stmt = nullptr;
    bool ok = false;
    if (sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr) == SQLITE_OK) {
        sqlite3_bind_int64(stmt, 1, entry.ts);
        sqlite3_bind_int(stmt, 2, entry.year);
        sqlite3_bind_int(stmt, 3, entry.month);
        sqlite3_bind_int(stmt, 4, entry.day);
        sqlite3_bind_int(stmt, 5, entry.hour);
        sqlite3_bind_text(stmt, 6, entry.eventType.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(stmt, 7, entry.filePath.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(stmt, 8, entry.title.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(stmt, 9, entry.artist.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(stmt, 10, entry.album.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(stmt, 11, entry.albumArtist.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(stmt, 12, entry.genre.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(stmt, 13, entry.yearTag.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(stmt, 14, entry.fileFormat.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_double(stmt, 15, entry.durationSec);
        sqlite3_bind_double(stmt, 16, entry.listenedSec);
        sqlite3_bind_int(stmt, 17, ClampMark(entry.userMark));

        ok = (sqlite3_step(stmt) == SQLITE_DONE);
        sqlite3_finalize(stmt);
    }
    sqlite3_close(db);

    AppendJsonl(entry);
    return ok;
}

void HistoryStore::LoadHistoryFromDb(const std::wstring& dbPath, std::vector<PlayLogEntry>& out) const {
    DWORD attrs = GetFileAttributesW(dbPath.c_str());
    if (attrs == INVALID_FILE_ATTRIBUTES) return;

    sqlite3* db = nullptr;
    if (sqlite3_open_v2(WideToUtf8(dbPath).c_str(), &db, SQLITE_OPEN_READONLY, nullptr) != SQLITE_OK) {
        if (db) sqlite3_close(db);
        return;
    }

    const char* sql =
        "SELECT ts, year, month, day, hour, event, file_path, title, artist, album, album_artist, genre, year_tag, file_format, duration_sec, listened_sec, user_mark "
        "FROM plays ORDER BY ts ASC;";
    sqlite3_stmt* stmt = nullptr;
    if (sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr) == SQLITE_OK) {
        while (sqlite3_step(stmt) == SQLITE_ROW) {
            PlayLogEntry e;
            e.ts = sqlite3_column_int64(stmt, 0);
            e.year = sqlite3_column_int(stmt, 1);
            e.month = sqlite3_column_int(stmt, 2);
            e.day = sqlite3_column_int(stmt, 3);
            e.hour = sqlite3_column_int(stmt, 4);
            e.eventType = SqliteText(stmt, 5);
            e.filePath = SqliteText(stmt, 6);
            e.filePathLower = ToLowerUtf8(e.filePath);
            e.title = SqliteText(stmt, 7);
            e.artist = SqliteText(stmt, 8);
            e.album = SqliteText(stmt, 9);
            e.albumArtist = SqliteText(stmt, 10);
            e.genre = SqliteText(stmt, 11);
            e.yearTag = SqliteText(stmt, 12);
            e.fileFormat = SqliteText(stmt, 13);
            e.durationSec = sqlite3_column_double(stmt, 14);
            e.listenedSec = sqlite3_column_double(stmt, 15);
            e.userMark = ClampMark(sqlite3_column_int(stmt, 16));
            if (e.title.empty()) e.title = ExtractFilenameTitle(e.filePath);
            if (e.fileFormat.empty()) e.fileFormat = ExtractFileExtUpper(e.filePath);
            if (artist_utils::IsMissingArtist(e.artist)) e.artist = e.albumArtist;
            e.artist = artist_utils::ResolveArtist(e.artist, e.filePath, e.title);
            out.push_back(std::move(e));
        }
        sqlite3_finalize(stmt);
    }
    sqlite3_close(db);
}

void HistoryStore::PrepareLibraryQueryOnMainThread(IAIMPCore* core, LibraryQueryContext& ctx) const {
    if (!core) {
        ctx.mlInitHr = E_POINTER;
        ctx.mlInitStep = "core=null";
        return;
    }

    ComPtr<IAIMPServiceMusicLibrary> mlService;
    ctx.mlInitHr = core->QueryInterface(IID_IAIMPServiceMusicLibrary, mlService.putVoid());
    if (FAILED(ctx.mlInitHr) || !mlService) {
        ctx.mlInitStep = "QueryInterface(IAIMPServiceMusicLibrary)";
        return;
    }

    ComPtr<IAIMPString> storageId = MakeAIMPString(core, AIMPML_LOCALDATASTORAGE_ID);
    ctx.mlInitHr = mlService->GetStorageByID(storageId.get(), IID_IAIMPMLDataStorage2, ctx.storage2.putVoid());
    if (FAILED(ctx.mlInitHr) || !ctx.storage2) {
        ctx.mlInitHr = mlService->GetActiveStorage(IID_IAIMPMLDataStorage2, ctx.storage2.putVoid());
    }
    if ((FAILED(ctx.mlInitHr) || !ctx.storage2) && mlService->GetStorageCount() > 0) {
        ctx.mlInitHr = mlService->GetStorage(0, IID_IAIMPMLDataStorage2, ctx.storage2.putVoid());
    }
    if (FAILED(ctx.mlInitHr) || !ctx.storage2) {
        ctx.mlInitStep = "GetStorageByID/GetActiveStorage";
        return;
    }

    ctx.mlInitHr = core->CreateObject(IID_IAIMPObjectList, ctx.fields.putVoid());
    if (FAILED(ctx.mlInitHr) || !ctx.fields) {
        ctx.mlInitStep = "CreateObject(IAIMPObjectList)";
        return;
    }

    const wchar_t* fieldNames[] = {
        AIMPML_LOCALDATASTORAGE_FIELD_FILENAME,      // 0
        AIMPML_LOCALDATASTORAGE_FIELD_TITLE,         // 1
        AIMPML_LOCALDATASTORAGE_FIELD_ARTIST,        // 2
        AIMPML_LOCALDATASTORAGE_FIELD_ALBUMARTIST,   // 3
        AIMPML_LOCALDATASTORAGE_FIELD_ALBUM,         // 4
        AIMPML_LOCALDATASTORAGE_FIELD_GENRE,         // 5
        AIMPML_LOCALDATASTORAGE_FIELD_YEAR,          // 6
        AIMPML_LOCALDATASTORAGE_FIELD_FILEFORMAT,    // 7
        AIMPML_LOCALDATASTORAGE_FIELD_DURATION,      // 8
        AIMPML_LOCALDATASTORAGE_FIELD_PLAYBACKCOUNT, // 9
        AIMPML_LOCALDATASTORAGE_FIELD_LASTPLAYBACK,  // 10
        AIMPML_LOCALDATASTORAGE_FIELD_ADDDED,        // 11
        AIMPML_LOCALDATASTORAGE_FIELD_USERMARK,      // 12
        AIMPML_LOCALDATASTORAGE_FIELD_RATING         // 13
    };
    for (const wchar_t* fn : fieldNames) {
        ComPtr<IAIMPString> s = MakeAIMPString(core, fn);
        ctx.fields->Add(s.get());
    }

    ctx.storage2->CreateObject(IID_IAIMPMLDataFilter, ctx.emptyFilter.putVoid());
    ctx.mlInitHr = S_OK;
    ctx.mlInitStep = "ok";
}

void HistoryStore::LoadLibraryFromAimpSdk(const LibraryQueryContext& ctx, std::vector<LibraryTrack>& out, std::string& sourceInfo) const {
    if (!ctx.storage2 || !ctx.fields) {
        if (!ctx.mlInitStep.empty() && ctx.mlInitStep != "core=null") {
            char buf[96];
            std::snprintf(buf, sizeof(buf), "Local.adb: %s (0x%08X)", ctx.mlInitStep.c_str(), static_cast<unsigned>(ctx.mlInitHr));
            if (!sourceInfo.empty()) sourceInfo += " + ";
            sourceInfo += buf;
        }
        return;
    }

    auto readSelection = [&](IUnknown* rawData) -> int {
        if (!rawData) return 0;
        ComPtr<IAIMPMLDataProviderSelection> sel;
        if (FAILED(rawData->QueryInterface(IID_IAIMPMLDataProviderSelection, sel.putVoid())) || !sel) {
            return 0;
        }
        int addedCount = 0;
        do {
            LibraryTrack t;
            t.filePath = SelectionString(sel.get(), 0);
            t.title = SelectionString(sel.get(), 1);
            if (t.filePath.empty() && t.title.empty()) {
                continue;
            }
            t.filePathLower = ToLowerUtf8(t.filePath);
            if (t.title.empty()) t.title = ExtractFilenameTitle(t.filePath);
            t.artist = SelectionString(sel.get(), 2);
            t.albumArtist = SelectionString(sel.get(), 3);
            if (artist_utils::IsMissingArtist(t.artist)) t.artist = t.albumArtist;
            t.artist = artist_utils::ResolveArtist(t.artist, t.filePath, t.title);
            t.album = SelectionString(sel.get(), 4);
            t.genre = SelectionString(sel.get(), 5);
            t.yearTag = SelectionString(sel.get(), 6);
            t.fileFormat = ToUpperAscii(SelectionString(sel.get(), 7));
            if (t.fileFormat.empty()) t.fileFormat = ExtractFileExtUpper(t.filePath);
            t.durationSec = std::max(0.0, sel->GetValueAsFloat(8));
            t.playbackCount = std::max(0, sel->GetValueAsInt32(9));
            t.lastPlaybackTs = DelphiDateTimeToUnix(sel->GetValueAsFloat(10), &t.lastPlaybackYear);
            DelphiDateTimeToUnix(sel->GetValueAsFloat(11), &t.addedYear);
            t.userMark = ClampMark(sel->GetValueAsInt32(12));
            t.autoRating = sel->GetValueAsInt32(13);

            out.push_back(std::move(t));
            ++addedCount;
        } while (sel->NextRow());
        return addedCount;
    };

    int count = 0;
    HRESULT lastHr = E_FAIL;

    ComPtr<IAIMPMLDataProvider> provider;
    if (SUCCEEDED(ctx.storage2->QueryInterface(IID_IAIMPMLDataProvider, provider.putVoid())) && provider) {
        ComPtr<IUnknown> rawData;
        lastHr = provider->GetData(ctx.fields.get(), nullptr, rawData.put());
        if ((FAILED(lastHr) || !rawData) && ctx.emptyFilter) {
            lastHr = provider->GetData(ctx.fields.get(), ctx.emptyFilter.get(), rawData.put());
        }
        if (SUCCEEDED(lastHr) && rawData) {
            count += readSelection(rawData.get());
        }
    }

    if (count == 0) {
        ComPtr<IAIMPMLDataProvider2> provider2;
        if (SUCCEEDED(ctx.storage2->QueryInterface(IID_IAIMPMLDataProvider2, provider2.putVoid())) && provider2) {
            IUnknown* pageId = nullptr;
            for (int page = 0; page < 10000; ++page) {
                ComPtr<IUnknown> rawData;
                lastHr = provider2->GetData(ctx.fields.get(), nullptr, nullptr, &pageId, rawData.put());
                if (FAILED(lastHr) && ctx.emptyFilter) {
                    lastHr = provider2->GetData(ctx.fields.get(), ctx.emptyFilter.get(), nullptr, &pageId, rawData.put());
                }
                if (SUCCEEDED(lastHr) && rawData) {
                    count += readSelection(rawData.get());
                }
                if (FAILED(lastHr) || !pageId) break;
            }
            if (pageId) pageId->Release();
        }
    }

    if (count > 0) {
        if (!sourceInfo.empty()) sourceInfo += " + ";
        sourceInfo += "AIMP Local.adb (" + std::to_string(count) + " треков)";
    } else if (FAILED(lastHr)) {
        char buf[96];
        std::snprintf(buf, sizeof(buf), "Local.adb GetData err 0x%08X", static_cast<unsigned>(lastHr));
        if (!sourceInfo.empty()) sourceInfo += " + ";
        sourceInfo += buf;
    }
}

void HistoryStore::LoadLibraryFromAimpDbFile(const std::wstring& aimpDbPath, std::vector<LibraryTrack>& out, std::string& sourceInfo) const {
    if (aimpDbPath.empty() || GetFileAttributesW(aimpDbPath.c_str()) == INVALID_FILE_ATTRIBUTES) {
        return;
    }

    wchar_t tmpDir[MAX_PATH] = {};
    GetTempPathW(MAX_PATH, tmpDir);
    wchar_t tmpFile[MAX_PATH] = {};
    std::swprintf(tmpFile, MAX_PATH, L"%saimp_wrapped_aimpdb_%lu_%llu.db", tmpDir, GetCurrentProcessId(), GetTickCount64());

    if (!CopyFileW(aimpDbPath.c_str(), tmpFile, FALSE)) {
        return;
    }

    sqlite3* db = nullptr;
    if (sqlite3_open_v2(WideToUtf8(tmpFile).c_str(), &db, SQLITE_OPEN_READONLY, nullptr) == SQLITE_OK) {
        std::vector<std::string> candidateTables;
        {
            sqlite3_stmt* st = nullptr;
            if (sqlite3_prepare_v2(db, "SELECT name FROM sqlite_master WHERE type='table';", -1, &st, nullptr) == SQLITE_OK) {
                while (sqlite3_step(st) == SQLITE_ROW) {
                    std::string tn = SqliteText(st, 0);
                    if (!tn.empty() && tn.rfind("sqlite_", 0) != 0) {
                        candidateTables.push_back(tn);
                    }
                }
                sqlite3_finalize(st);
            }
        }

        int loaded = 0;
        for (const std::string& table : candidateTables) {
            std::map<std::string, int> cols;
            std::string pragmaSql = "PRAGMA table_info(\"" + table + "\");";
            sqlite3_stmt* pSt = nullptr;
            if (sqlite3_prepare_v2(db, pragmaSql.c_str(), -1, &pSt, nullptr) == SQLITE_OK) {
                while (sqlite3_step(pSt) == SQLITE_ROW) {
                    int cid = sqlite3_column_int(pSt, 0);
                    std::string cname = ToLowerUtf8(SqliteText(pSt, 1));
                    cols[cname] = cid;
                }
                sqlite3_finalize(pSt);
            }

            auto findCol = [&](std::initializer_list<const char*> names) -> int {
                for (const char* n : names) {
                    auto it = cols.find(n);
                    if (it != cols.end()) return it->second;
                }
                return -1;
            };

            int cFile = findCol({"filename", "sfilename", "file", "uri", "url", "path"});
            int cTitle = findCol({"title", "stitle"});
            int cArtist = findCol({"artist", "sartist"});
            int cAlbum = findCol({"album", "salbum"});
            int cAlbumArtist = findCol({"albumartist", "salbumartist"});
            int cGenre = findCol({"genre", "sgenre"});
            int cYear = findCol({"year", "syear"});
            int cDuration = findCol({"duration", "nduration"});
            int cPlays = findCol({"playbackcount", "playcount", "nplaycount", "plays"});
            int cMark = findCol({"usermark", "mark", "nmark", "rating", "nrating"});
            int cLastPlay = findCol({"lastplayback", "lastplay", "nlastplay"});
            int cAdded = findCol({"added", "nadded"});

            if (cTitle < 0 && cFile < 0) continue;
            if (cPlays < 0 && cDuration < 0 && cArtist < 0) continue;

            std::string q = "SELECT * FROM \"" + table + "\";";
            sqlite3_stmt* qSt = nullptr;
            if (sqlite3_prepare_v2(db, q.c_str(), -1, &qSt, nullptr) == SQLITE_OK) {
                while (sqlite3_step(qSt) == SQLITE_ROW) {
                    LibraryTrack t;
                    t.filePath = SqliteText(qSt, cFile);
                    t.title = SqliteText(qSt, cTitle);
                    if (t.filePath.empty() && t.title.empty()) continue;
                    t.filePathLower = ToLowerUtf8(t.filePath);
                    if (t.title.empty()) t.title = ExtractFilenameTitle(t.filePath);
                    t.artist = SqliteText(qSt, cArtist);
                    t.albumArtist = SqliteText(qSt, cAlbumArtist);
                    if (artist_utils::IsMissingArtist(t.artist)) t.artist = t.albumArtist;
                    t.artist = artist_utils::ResolveArtist(t.artist, t.filePath, t.title);
                    t.album = SqliteText(qSt, cAlbum);
                    t.genre = SqliteText(qSt, cGenre);
                    t.yearTag = SqliteText(qSt, cYear);
                    t.fileFormat = ExtractFileExtUpper(t.filePath);
                    if (cDuration >= 0) t.durationSec = std::max(0.0, sqlite3_column_double(qSt, cDuration));
                    if (cPlays >= 0) t.playbackCount = std::max(0, sqlite3_column_int(qSt, cPlays));
                    if (cMark >= 0) t.userMark = ClampMark(sqlite3_column_int(qSt, cMark));
                    if (cLastPlay >= 0) t.lastPlaybackTs = DelphiDateTimeToUnix(sqlite3_column_double(qSt, cLastPlay), &t.lastPlaybackYear);
                    if (cAdded >= 0) DelphiDateTimeToUnix(sqlite3_column_double(qSt, cAdded), &t.addedYear);
                    out.push_back(std::move(t));
                    ++loaded;
                }
                sqlite3_finalize(qSt);
            }
        }
        if (loaded > 0) {
            if (!sourceInfo.empty()) sourceInfo += " + ";
            sourceInfo += "AIMP.db (" + std::to_string(loaded) + " треков)";
        }
        sqlite3_close(db);
    }

    DeleteFileW(tmpFile);
}

std::wstring HistoryStore::GetReportOutputPath() const {
    if (!activeDataDir_.empty() && CanWriteToDirectory(activeDataDir_)) {
        return activeDataDir_ + L"aimp_wrapped_report.html";
    }
    wchar_t tmp[MAX_PATH] = {};
    GetTempPathW(MAX_PATH, tmp);
    return std::wstring(tmp) + L"aimp_wrapped_report.html";
}

WrappedReportData HistoryStore::BuildReportData(const LibraryQueryContext& ctx) {
    WrappedReportData report;

    __time64_t now = _time64(nullptr);
    struct tm tmNow {};
    if (_localtime64_s(&tmNow, &now) == 0) {
        report.currentYear = tmNow.tm_year + 1900;
        char buf[64];
        std::snprintf(buf, sizeof(buf), "%04d-%02d-%02d %02d:%02d",
                      tmNow.tm_year + 1900, tmNow.tm_mon + 1, tmNow.tm_mday,
                      tmNow.tm_hour, tmNow.tm_min);
        report.generatedIso = buf;
    }

    std::vector<LibraryTrack> dbTracks;
    std::string sourceInfo;
    LoadLibraryFromAimpSdk(ctx, dbTracks, sourceInfo);

    // Also check for legacy/custom AIMP.db via temp copy
    std::vector<std::wstring> aimpDbCandidates;
    if (!audioLibDir_.empty()) {
        std::wstring p = audioLibDir_;
        if (p.back() != L'\\' && p.back() != L'/') p += L'\\';
        aimpDbCandidates.push_back(p + L"AIMP.db");
    }
    if (!profileDataDir_.empty()) {
        // profileDataDir_ ends with \aimp_wrapped, check parent AIMP dir too
        size_t slash = profileDataDir_.find_last_of(L"\\/");
        if (slash != std::wstring::npos) {
            aimpDbCandidates.push_back(profileDataDir_.substr(0, slash + 1) + L"AIMP.db");
        }
    }
    for (const auto& cand : aimpDbCandidates) {
        LoadLibraryFromAimpDbFile(cand, dbTracks, sourceInfo);
    }

    // Deduplicate dbTracks by filePathLower (if both SDK and AIMP.db somehow loaded same tracks)
    std::unordered_map<std::string, LibraryTrack> dbByPath;
    dbByPath.reserve(dbTracks.size() + 16);
    for (auto& t : dbTracks) {
        std::string key = !t.filePathLower.empty() ? t.filePathLower : ToLowerUtf8(t.artist + "|" + t.title);
        auto it = dbByPath.find(key);
        if (it == dbByPath.end()) {
            dbByPath.emplace(key, t);
        } else {
            it->second.playbackCount = std::max(it->second.playbackCount, t.playbackCount);
            if (it->second.userMark == 0) it->second.userMark = t.userMark;
            if (it->second.durationSec <= 0.0) it->second.durationSec = t.durationSec;
        }
    }

    // Load local timestamped play log(s)
    std::vector<PlayLogEntry> logEntries;
    LoadHistoryFromDb(historyDbPath_, logEntries);
    if (!profileDataDir_.empty()) {
        std::wstring altDb = profileDataDir_ + L"\\aimp_wrapped_history.db";
        if (altDb != historyDbPath_) {
            LoadHistoryFromDb(altDb, logEntries);
        }
    }
    if (!logEntries.empty()) {
        if (!sourceInfo.empty()) sourceInfo += " + ";
        sourceInfo += "Лог прослушиваний (" + std::to_string(logEntries.size()) + " событий)";
    }
    if (sourceInfo.empty()) {
        sourceInfo = "Локальный лог (фоновый сбор начат)";
    }
    report.dataSourceSummary = sourceInfo;

    struct TrackAgg {
        std::string title;
        std::string artist;
        std::string album;
        std::string genre;
        std::string fileFormat;
        double durationSec = 0.0;
        int plays = 0;
        double totalSeconds = 0.0;
        int userMark = 0;
    };

    auto computePeriod = [&](bool onlyCurrentYear) -> WrappedPeriodStats {
        WrappedPeriodStats st;
        std::unordered_map<std::string, TrackAgg> tracksMap;
        std::unordered_map<std::string, int> logPlaysByKey;
        std::unordered_map<std::string, double> logSecsByKey;

        for (const auto& e : logEntries) {
            if (onlyCurrentYear && e.year != report.currentYear) continue;
            ++st.logEventsCount;
            if (e.month >= 1 && e.month <= 12) {
                ++st.monthlyPlays[e.month - 1];
                st.monthlySeconds[e.month - 1] += std::max(0.0, e.listenedSec);
            }
            if (e.hour >= 0 && e.hour <= 23) {
                ++st.hourlyPlays[e.hour];
            }

            std::string key = !e.filePathLower.empty() ? e.filePathLower : ToLowerUtf8(e.artist + "|" + e.title);
            logPlaysByKey[key] += 1;
            logSecsByKey[key] += (e.listenedSec > 0.0 ? e.listenedSec : e.durationSec);

            auto& ta = tracksMap[key];
            if (ta.title.empty()) ta.title = e.title;
            if (ta.artist.empty()) ta.artist = e.artist;
            if (ta.album.empty()) ta.album = e.album;
            if (ta.genre.empty()) ta.genre = e.genre;
            if (ta.fileFormat.empty()) ta.fileFormat = e.fileFormat;
            if (ta.durationSec <= 0.0) ta.durationSec = e.durationSec;
            if (e.userMark > 0) ta.userMark = e.userMark;
        }

        // Merge with AIMP DB tracks
        for (const auto& kv : dbByPath) {
            const std::string& key = kv.first;
            const LibraryTrack& dbt = kv.second;

            if (!onlyCurrentYear) {
                ++st.libraryTotalTracks;
                ++st.ratingCounts[ClampMark(dbt.userMark)];
                if (dbt.userMark > 0) ++st.ratedTracks;
            } else {
                if (dbt.lastPlaybackYear == report.currentYear || dbt.addedYear == report.currentYear) {
                    ++st.libraryTotalTracks;
                    ++st.ratingCounts[ClampMark(dbt.userMark)];
                    if (dbt.userMark > 0) ++st.ratedTracks;
                }
            }

            int logP = logPlaysByKey.count(key) ? logPlaysByKey[key] : 0;
            double logS = logSecsByKey.count(key) ? logSecsByKey[key] : 0.0;

            int effPlays = 0;
            double effSec = 0.0;

            if (!onlyCurrentYear) {
                effPlays = std::max(dbt.playbackCount, logP);
                if (logP >= dbt.playbackCount && logS > 0.0) {
                    effSec = logS;
                } else {
                    effSec = effPlays * dbt.durationSec;
                }
            } else {
                if (dbt.addedYear == report.currentYear) {
                    effPlays = std::max(dbt.playbackCount, logP);
                    effSec = (logP >= dbt.playbackCount && logS > 0.0) ? logS : (effPlays * dbt.durationSec);
                } else if (dbt.lastPlaybackYear == report.currentYear) {
                    if (logP > 0) {
                        effPlays = logP;
                        effSec = logS;
                    } else if (dbt.playbackCount > 0) {
                        effPlays = 1;
                        effSec = dbt.durationSec;
                    }
                } else if (logP > 0) {
                    effPlays = logP;
                    effSec = logS;
                }
            }

            if (effPlays > 0 || (!onlyCurrentYear && !dbt.title.empty())) {
                auto& ta = tracksMap[key];
                ta.title = dbt.title;
                if (!dbt.artist.empty()) ta.artist = dbt.artist;
                if (!dbt.album.empty()) ta.album = dbt.album;
                if (!dbt.genre.empty()) ta.genre = dbt.genre;
                if (!dbt.fileFormat.empty()) ta.fileFormat = dbt.fileFormat;
                if (dbt.durationSec > 0.0) ta.durationSec = dbt.durationSec;
                if (dbt.userMark > 0) ta.userMark = dbt.userMark;
                ta.plays = effPlays;
                ta.totalSeconds = effSec;
            }
        }

        // Apply pure log-only tracks (not in DB)
        for (const auto& kv : logPlaysByKey) {
            if (dbByPath.find(kv.first) == dbByPath.end()) {
                auto& ta = tracksMap[kv.first];
                ta.plays = kv.second;
                ta.totalSeconds = logSecsByKey[kv.first];
                if (onlyCurrentYear) {
                    ++st.libraryTotalTracks;
                    ++st.ratingCounts[ClampMark(ta.userMark)];
                    if (ta.userMark > 0) ++st.ratedTracks;
                }
            }
        }

        struct GroupAgg {
            std::string displayName;
            std::string subtitle;
            int plays = 0;
            double totalSeconds = 0.0;
            int trackCount = 0;
        };

        std::unordered_map<std::string, GroupAgg> artistsAgg;
        std::unordered_map<std::string, GroupAgg> albumsAgg;
        std::unordered_map<std::string, GroupAgg> genresAgg;
        std::unordered_map<std::string, GroupAgg> formatsAgg;
        std::unordered_set<std::string> uniqueArtistKeys;
        std::unordered_set<std::string> uniqueAlbumKeys;

        double durationSumPlayed = 0.0;
        int playedUniqueTracks = 0;

        std::vector<RankedItem> trackList;
        trackList.reserve(tracksMap.size());

        for (const auto& kv : tracksMap) {
            const TrackAgg& ta = kv.second;
            if (!ta.fileFormat.empty()) {
                auto& fa = formatsAgg[ta.fileFormat];
                fa.displayName = ta.fileFormat;
                fa.plays += ta.plays;
                fa.totalSeconds += ta.totalSeconds;
                fa.trackCount += 1;
            }

            if (ta.plays <= 0) continue;

            ++playedUniqueTracks;
            st.totalPlays += ta.plays;
            st.totalSeconds += ta.totalSeconds;
            durationSumPlayed += ta.durationSec;

            RankedItem ri;
            ri.name = ta.title.empty() ? "Без названия" : ta.title;
            ri.subtitle = ta.artist.empty() ? "Неизвестный исполнитель" : ta.artist;
            ri.extra = ta.album;
            ri.plays = ta.plays;
            ri.totalSeconds = ta.totalSeconds;
            ri.trackCount = 1;
            ri.mark = ta.userMark;
            trackList.push_back(std::move(ri));

            // Artists
            auto artists = SplitMultiValue(ta.artist);
            if (artists.empty()) artists.push_back("Неизвестный исполнитель");
            for (const auto& a : artists) {
                std::string ak = ToLowerUtf8(a);
                uniqueArtistKeys.insert(ak);
                auto& ga = artistsAgg[ak];
                if (ga.displayName.empty()) ga.displayName = a;
                ga.plays += ta.plays;
                ga.totalSeconds += ta.totalSeconds;
                ga.trackCount += 1;
            }

            // Albums
            if (!ta.album.empty()) {
                std::string albKey = ToLowerUtf8(ta.album + "|" + (artists.empty() ? "" : artists[0]));
                uniqueAlbumKeys.insert(albKey);
                auto& al = albumsAgg[albKey];
                if (al.displayName.empty()) {
                    al.displayName = ta.album;
                    al.subtitle = ta.artist.empty() ? "Сборник / Разные исполнители" : ta.artist;
                }
                al.plays += ta.plays;
                al.totalSeconds += ta.totalSeconds;
                al.trackCount += 1;
            }

            // Genres
            auto genres = SplitMultiValue(ta.genre);
            for (const auto& g : genres) {
                std::string gk = ToLowerUtf8(g);
                auto& gg = genresAgg[gk];
                if (gg.displayName.empty()) gg.displayName = g;
                gg.plays += ta.plays;
                gg.totalSeconds += ta.totalSeconds;
                gg.trackCount += 1;
            }
        }

        st.uniqueTracks = playedUniqueTracks;
        st.uniqueArtists = static_cast<int>(uniqueArtistKeys.size());
        st.uniqueAlbums = static_cast<int>(uniqueAlbumKeys.size());
        st.avgDurationSec = (playedUniqueTracks > 0) ? (durationSumPlayed / playedUniqueTracks) : 0.0;

        auto sortAndSlice = [](std::vector<RankedItem>& vec, size_t limit) {
            std::sort(vec.begin(), vec.end(), [](const RankedItem& a, const RankedItem& b) {
                if (a.plays != b.plays) return a.plays > b.plays;
                if (std::abs(a.totalSeconds - b.totalSeconds) > 0.5) return a.totalSeconds > b.totalSeconds;
                if (a.trackCount != b.trackCount) return a.trackCount > b.trackCount;
                return a.name < b.name;
            });
            if (vec.size() > limit) vec.resize(limit);
        };

        sortAndSlice(trackList, 15);
        st.topTracks = std::move(trackList);

        for (const auto& kv : artistsAgg) {
            st.topArtists.push_back({kv.second.displayName, "", "", kv.second.plays, kv.second.totalSeconds, kv.second.trackCount, 0});
        }
        sortAndSlice(st.topArtists, 15);

        for (const auto& kv : albumsAgg) {
            st.topAlbums.push_back({kv.second.displayName, kv.second.subtitle, "", kv.second.plays, kv.second.totalSeconds, kv.second.trackCount, 0});
        }
        sortAndSlice(st.topAlbums, 12);

        for (const auto& kv : genresAgg) {
            st.topGenres.push_back({kv.second.displayName, "", "", kv.second.plays, kv.second.totalSeconds, kv.second.trackCount, 0});
        }
        sortAndSlice(st.topGenres, 10);

        for (const auto& kv : formatsAgg) {
            st.topFormats.push_back({kv.second.displayName, "", "", kv.second.plays, kv.second.totalSeconds, kv.second.trackCount, 0});
        }
        std::sort(st.topFormats.begin(), st.topFormats.end(), [](const RankedItem& a, const RankedItem& b) {
            if (a.plays != b.plays) return a.plays > b.plays;
            return a.trackCount > b.trackCount;
        });
        if (st.topFormats.size() > 6) st.topFormats.resize(6);

        // Fallback when library has tracks (e.g. Local.adb loaded), but PlaybackCount == 0 across all tracks
        if (!onlyCurrentYear && st.totalPlays == 0 && !tracksMap.empty()) {
            st.fallbackByLibrary = true;
            double libDurSum = 0.0;
            std::unordered_map<std::string, GroupAgg> fbArtists;
            std::unordered_map<std::string, GroupAgg> fbAlbums;
            std::unordered_map<std::string, GroupAgg> fbGenres;
            std::unordered_set<std::string> fbArtistKeys;
            std::unordered_set<std::string> fbAlbumKeys;
            std::vector<RankedItem> fbTracks;
            fbTracks.reserve(tracksMap.size());

            for (const auto& kv : tracksMap) {
                const TrackAgg& ta = kv.second;
                libDurSum += ta.durationSec;

                RankedItem ri;
                ri.name = ta.title.empty() ? "Без названия" : ta.title;
                ri.subtitle = ta.artist.empty() ? "Неизвестный исполнитель" : ta.artist;
                ri.extra = ta.album;
                ri.plays = 0;
                ri.totalSeconds = ta.durationSec;
                ri.trackCount = 1;
                ri.mark = ta.userMark;
                fbTracks.push_back(std::move(ri));

                auto artists = SplitMultiValue(ta.artist);
                if (artists.empty()) artists.push_back("Неизвестный исполнитель");
                for (const auto& a : artists) {
                    std::string ak = ToLowerUtf8(a);
                    fbArtistKeys.insert(ak);
                    auto& ga = fbArtists[ak];
                    if (ga.displayName.empty()) ga.displayName = a;
                    ga.totalSeconds += ta.durationSec;
                    ga.trackCount += 1;
                }

                if (!ta.album.empty()) {
                    std::string albKey = ToLowerUtf8(ta.album + "|" + artists[0]);
                    fbAlbumKeys.insert(albKey);
                    auto& al = fbAlbums[albKey];
                    if (al.displayName.empty()) {
                        al.displayName = ta.album;
                        al.subtitle = ta.artist.empty() ? "Сборник / Разные исполнители" : ta.artist;
                    }
                    al.totalSeconds += ta.durationSec;
                    al.trackCount += 1;
                }

                auto genres = SplitMultiValue(ta.genre);
                for (const auto& g : genres) {
                    std::string gk = ToLowerUtf8(g);
                    auto& gg = fbGenres[gk];
                    if (gg.displayName.empty()) gg.displayName = g;
                    gg.totalSeconds += ta.durationSec;
                    gg.trackCount += 1;
                }
            }

            st.uniqueTracks = static_cast<int>(tracksMap.size());
            st.uniqueArtists = static_cast<int>(fbArtistKeys.size());
            st.uniqueAlbums = static_cast<int>(fbAlbumKeys.size());
            st.avgDurationSec = st.uniqueTracks > 0 ? (libDurSum / st.uniqueTracks) : 0.0;

            std::sort(fbTracks.begin(), fbTracks.end(), [](const RankedItem& a, const RankedItem& b) {
                if (a.mark != b.mark) return a.mark > b.mark;
                if (std::abs(a.totalSeconds - b.totalSeconds) > 0.5) return a.totalSeconds > b.totalSeconds;
                return a.name < b.name;
            });
            if (fbTracks.size() > 15) fbTracks.resize(15);
            st.topTracks = std::move(fbTracks);

            auto sortFbGroup = [](std::vector<RankedItem>& vec, size_t limit) {
                std::sort(vec.begin(), vec.end(), [](const RankedItem& a, const RankedItem& b) {
                    if (a.trackCount != b.trackCount) return a.trackCount > b.trackCount;
                    if (std::abs(a.totalSeconds - b.totalSeconds) > 0.5) return a.totalSeconds > b.totalSeconds;
                    return a.name < b.name;
                });
                if (vec.size() > limit) vec.resize(limit);
            };

            for (const auto& kv : fbArtists) {
                st.topArtists.push_back({kv.second.displayName, "", "", 0, kv.second.totalSeconds, kv.second.trackCount, 0});
            }
            sortFbGroup(st.topArtists, 15);

            for (const auto& kv : fbAlbums) {
                st.topAlbums.push_back({kv.second.displayName, kv.second.subtitle, "", 0, kv.second.totalSeconds, kv.second.trackCount, 0});
            }
            sortFbGroup(st.topAlbums, 12);

            for (const auto& kv : fbGenres) {
                st.topGenres.push_back({kv.second.displayName, "", "", 0, kv.second.totalSeconds, kv.second.trackCount, 0});
            }
            sortFbGroup(st.topGenres, 10);
        }

        return st;
    };

    report.allTime = computePeriod(false);
    report.thisYear = computePeriod(true);
    return report;
}
