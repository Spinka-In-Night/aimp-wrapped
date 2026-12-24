#define NOMINMAX
#include <windows.h>
#include <cstdio>
#include <string>
#include <vector>
#include "apiPlugin.h"
#include "artist_utils.h"
#include "history_store.h"
#include "report_generator.h"

static bool CheckArtistCase(const char* rawArtist, const char* path, const char* title, const char* expected) {
    std::string actual = artist_utils::ResolveArtist(rawArtist, path, title);
    if (actual != expected) {
        std::printf("FAIL: raw='%s' path='%s' -> got '%s', expected '%s'\n", rawArtist, path, actual.c_str(), expected);
        return false;
    }
    return true;
}

static std::wstring GetExeDirectory() {
    wchar_t buf[MAX_PATH] = {};
    DWORD len = GetModuleFileNameW(nullptr, buf, MAX_PATH);
    if (len == 0 || len >= MAX_PATH) return L".";
    std::wstring path(buf, len);
    size_t pos = path.find_last_of(L"\\/");
    return (pos == std::wstring::npos) ? L"." : path.substr(0, pos);
}

int wmain() {
    bool allOk = true;
    allOk &= CheckArtistCase("", "D:\\Дельфин [Vinyl]\\1999 - Глубина резкости\\02 - Я Буду Жить.flac", "Я Буду Жить", "Дельфин");
    allOk &= CheckArtistCase(".", "D:\\Black Sabbath (mp3)\\1970 - Paranoid\\01.mp3", "War Pigs", "Black Sabbath");
    allOk &= CheckArtistCase("", "D:\\Александр Башлачёв ● Дискография\\1984\\01.flac", "Палата №6", "Александр Башлачёв");
    allOk &= CheckArtistCase("", "D:\\Звуки Му - CD-коллекция\\2022\\02.flac", "Пилюлькин", "Звуки Му");
    allOk &= CheckArtistCase("", "D:\\(2006-2018) Cheese People - Дискография\\01.mp3", "Track", "Cheese People");
    allOk &= CheckArtistCase("", "D:\\Anacondaz - Коллекция (ALAC)\\01.m4a", "Track", "Anacondaz");
    allOk &= CheckArtistCase(".", "D:\\Queen\\1975 - A Night At The Opera (UK)\\11 - Bohemian Rhapsody.flac", "Bohemian Rhapsody", "Queen");
    allOk &= CheckArtistCase("", "D:\\files1\\xarakter - no homo.mp3", "xarakter - no homo", "xarakter");
    allOk &= CheckArtistCase(".", "C:\\Users\\User\\Downloads\\Aphex Twin - Alberto Balsalm.flac", "Alberto Balsalm", "Aphex Twin");
    allOk &= CheckArtistCase("", "D:\\files1\\02 - Linkin Park - Given Up.mp3", "Given Up", "Linkin Park");
    allOk &= CheckArtistCase("Петля Пристрастия", "D:\\Петля Пристрастия\\track.flac", "Track", "Петля Пристрастия");
    allOk &= CheckArtistCase("", "D:\\Пик - Клаксон - Дискография\\01.mp3", "Track", "Пик - Клаксон");

    if (!allOk) {
        return 10;
    }
    std::printf("All 12 artist inference unit tests passed!\n");

    std::wstring exeDir = GetExeDirectory();
    std::wstring dllPath = exeDir + L"\\aimp_music_recap.dll";
    HMODULE mod = LoadLibraryW(dllPath.c_str());
    if (!mod) {
        std::printf("LoadLibraryW failed: %lu\n", GetLastError());
        return 1;
    }

    auto getHeader = reinterpret_cast<TAIMPPluginGetHeaderProc>(GetProcAddress(mod, "AIMPPluginGetHeader"));
    if (!getHeader) {
        std::printf("GetProcAddress(AIMPPluginGetHeader) failed\n");
        FreeLibrary(mod);
        return 2;
    }

    IAIMPPlugin* plugin = nullptr;
    HRESULT hr = getHeader(&plugin);
    if (FAILED(hr) || !plugin) {
        std::printf("AIMPPluginGetHeader failed: 0x%08X\n", static_cast<unsigned>(hr));
        FreeLibrary(mod);
        return 3;
    }

    std::wprintf(L"Plugin Name: %s\n", plugin->InfoGet(AIMP_PLUGIN_INFO_NAME));
    std::wprintf(L"Categories: %lu\n", plugin->InfoGetCategories());
    plugin->Release();
    FreeLibrary(mod);

    wchar_t tmpDir[MAX_PATH] = {};
    GetTempPathW(MAX_PATH, tmpDir);
    std::wstring testDir = std::wstring(tmpDir) + L"aimp_wrapped_test_data";
    HistoryStore store;
    store.Init(testDir, testDir, L"");

    LibraryQueryContext ctx;
    WrappedReportData data = store.BuildReportData(ctx);
    std::wstring htmlPath = store.GetReportOutputPath();
    if (!WriteWrappedHtmlReport(htmlPath, data)) {
        std::printf("WriteWrappedHtmlReport failed\n");
        return 5;
    }

    std::wprintf(L"Test passed! Report written to: %s\n", htmlPath.c_str());
    return 0;
}
