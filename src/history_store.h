#pragma once

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <string>
#include <vector>
#include "wrapped_types.h"
#include "com_helpers.h"
#include "apiCore.h"
#include "apiMusicLibrary.h"
#include "apiObjects.h"

struct LibraryQueryContext {
    ComPtr<IAIMPMLDataStorage2> storage2;
    ComPtr<IAIMPObjectList> fields;
    ComPtr<IAIMPMLDataFilter> emptyFilter;
    HRESULT mlInitHr = E_FAIL;
    std::string mlInitStep;
};

class HistoryStore {
public:
    HistoryStore();
    ~HistoryStore();
    HistoryStore(const HistoryStore&) = delete;
    HistoryStore& operator=(const HistoryStore&) = delete;

    void Init(const std::wstring& pluginDir, const std::wstring& aimpProfileDir, const std::wstring& aimpAudioLibDir);

    bool AppendPlay(const PlayLogEntry& entry);

    std::wstring GetReportOutputPath() const;
    std::wstring GetActiveDataDir() const { return activeDataDir_; }

    void PrepareLibraryQueryOnMainThread(IAIMPCore* core, LibraryQueryContext& ctx) const;
    WrappedReportData BuildReportData(const LibraryQueryContext& ctx);

private:
    mutable CRITICAL_SECTION dbCs_{};
    std::wstring pluginDir_;
    std::wstring profileDataDir_;
    std::wstring legacyProfileDataDir_;
    std::wstring activeDataDir_;
    std::wstring historyDbPath_;
    std::wstring historyJsonlPath_;

    bool EnsureSchema(const std::wstring& dbPath);
    bool AppendJsonl(const PlayLogEntry& entry);
    void LoadHistoryFromDb(const std::wstring& dbPath, std::vector<PlayLogEntry>& out) const;
    void LoadLibraryFromAimpSdk(const LibraryQueryContext& ctx, std::vector<LibraryTrack>& out, std::string& sourceInfo, int& sdkCount, std::string& sdkErr) const;
};
