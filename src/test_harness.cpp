#define NOMINMAX
#include <windows.h>
#include <atomic>
#include <clocale>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <limits>
#include <string>
#include <thread>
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
    std::vector<wchar_t> buf(MAX_PATH);
    for (;;) {
        DWORD len = GetModuleFileNameW(nullptr, buf.data(), static_cast<DWORD>(buf.size()));
        if (len == 0) return L".";
        if (len < buf.size() - 1) {
            std::wstring path(buf.data(), len);
            size_t pos = path.find_last_of(L"\\/");
            return (pos == std::wstring::npos) ? L"." : path.substr(0, pos);
        }
        buf.resize(buf.size() * 2);
    }
}

static void DeleteTreeBestEffort(const std::wstring& dir) {
    std::wstring pattern = dir + L"\\*";
    WIN32_FIND_DATAW fd{};
    HANDLE h = FindFirstFileW(pattern.c_str(), &fd);
    if (h != INVALID_HANDLE_VALUE) {
        do {
            if (wcscmp(fd.cFileName, L".") == 0 || wcscmp(fd.cFileName, L"..") == 0) continue;
            std::wstring full = dir + L"\\" + fd.cFileName;
            if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
                DeleteTreeBestEffort(full);
            } else {
                DeleteFileW(full.c_str());
            }
        } while (FindNextFileW(h, &fd));
        FindClose(h);
    }
    RemoveDirectoryW(dir.c_str());
}

int wmain() {
    // 1. Artist inference unit tests (12 core + edge/fuzz cases)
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

    // Fuzz / pathological artist parser cases (must not throw, hang, or crash)
    allOk &= CheckArtistCase("", "D:\\[[[Unclosed ((Brackets\\01.mp3", "Track", "[[[Unclosed ((Brackets");
    allOk &= CheckArtistCase("", "D:\\● OnlyBullet\\01.mp3", "Track", "");
    allOk &= CheckArtistCase("..", "", "", "");
    allOk &= CheckArtistCase("-", "D:\\---\\01.mp3", "Track", "");
    {
        std::string longPath = "D:\\" + std::string(1000, 'A') + " [FLAC] (2026)\\track.mp3";
        std::string res = artist_utils::ResolveArtist("", longPath, "Track");
        if (res.size() != 1000) {
            std::printf("FAIL: longPath artist len=%zu expected 1000\n", res.size());
            allOk = false;
        }
    }

    if (!allOk) return 10;
    std::printf("[PASS] Artist inference + fuzz tests (17 cases)\n");

    // 2. DLL lifecycle smoke test
    std::wstring exeDir = GetExeDirectory();
    std::wstring dllPath = exeDir + L"\\aimp_music_recap.dll";
    HMODULE mod = LoadLibraryW(dllPath.c_str());
    if (!mod) {
        std::printf("FAIL: LoadLibraryW failed: %lu\n", GetLastError());
        return 1;
    }

    auto getHeader = reinterpret_cast<TAIMPPluginGetHeaderProc>(GetProcAddress(mod, "AIMPPluginGetHeader"));
    if (!getHeader) {
        std::printf("FAIL: GetProcAddress(AIMPPluginGetHeader) failed\n");
        FreeLibrary(mod);
        return 2;
    }

    IAIMPPlugin* plugin = nullptr;
    HRESULT hr = getHeader(&plugin);
    if (FAILED(hr) || !plugin) {
        std::printf("FAIL: AIMPPluginGetHeader failed: 0x%08X\n", static_cast<unsigned>(hr));
        FreeLibrary(mod);
        return 3;
    }

    const wchar_t* name = plugin->InfoGet(AIMP_PLUGIN_INFO_NAME);
    const wchar_t* author = plugin->InfoGet(AIMP_PLUGIN_INFO_AUTHOR);
    const wchar_t* shortD = plugin->InfoGet(AIMP_PLUGIN_INFO_SHORT_DESCRIPTION);
    const wchar_t* fullD = plugin->InfoGet(AIMP_PLUGIN_INFO_FULL_DESCRIPTION);
    const wchar_t* invalidD = plugin->InfoGet(999);
    if (!name || !author || !shortD || !fullD || invalidD != nullptr) {
        std::printf("FAIL: InfoGet returned unexpected pointer\n");
        plugin->Release();
        FreeLibrary(mod);
        return 3;
    }
    // Calling Finalize without Initialize must be a safe no-op
    plugin->Finalize();
    std::wprintf(L"[PASS] DLL smoke test: %s (cat=%lu)\n", name, plugin->InfoGetCategories());
    plugin->Release();
    FreeLibrary(mod);

    // 3. Profile-only storage isolation
    wchar_t tmpDir[MAX_PATH] = {};
    GetTempPathW(MAX_PATH, tmpDir);
    std::wstring testRoot = std::wstring(tmpDir) + L"aimp_recap_audit_suite";
    DeleteTreeBestEffort(testRoot);
    std::wstring fakePluginDir = testRoot + L"\\plugin_dir";
    std::wstring fakeProfileDir = testRoot + L"\\profile_dir";
    CreateDirectoryW(testRoot.c_str(), nullptr);
    CreateDirectoryW(fakePluginDir.c_str(), nullptr);
    CreateDirectoryW(fakeProfileDir.c_str(), nullptr);

    HistoryStore store;
    store.Init(fakePluginDir, fakeProfileDir, L"");

    std::wstring activeDir = store.GetActiveDataDir();
    if (activeDir.find(fakeProfileDir) != 0) {
        std::wprintf(L"FAIL: activeDataDir '%s' is not inside profileDir '%s'\n", activeDir.c_str(), fakeProfileDir.c_str());
        return 4;
    }
    std::wstring unwantedDb = fakePluginDir + L"\\aimp_music_recap_history.db";
    if (GetFileAttributesW(unwantedDb.c_str()) != INVALID_FILE_ATTRIBUTES) {
        std::printf("FAIL: History DB was written inside pluginDir!\n");
        return 4;
    }
    std::wprintf(L"[PASS] Profile-only storage verified: %s\n", activeDir.c_str());

    // 4. Comma-locale + NaN/Inf + strict-weak-ordering + XSS/U+2028 test
    std::setlocale(LC_NUMERIC, "Russian_Russia.1251");
    {
        const double trickySecs[] = {
            10.0, 10.4, 10.8, 10.2, 10.6, 11.0,
            std::numeric_limits<double>::quiet_NaN(),
            std::numeric_limits<double>::infinity(),
            -50.0, 0.0, 215.75
        };
        for (int i = 0; i < 66; ++i) {
            PlayLogEntry e;
            e.ts = 1796400000LL + i * 10;
            e.year = 2026;
            e.month = (i % 12) + 1;
            e.day = (i % 28) + 1;
            e.hour = i % 24;
            e.eventType = "end";
            e.filePath = "D:\\Audit\\track_" + std::to_string(i) + ".flac";
            e.title = (i == 0)
                ? std::string("</script><script>alert(1)</script>\xE2\x80\xA8\xE2\x80\xA9")
                : ("Track " + std::to_string(i));
            e.artist = "Artist " + std::to_string(i % 20);
            e.album = "Album " + std::to_string(i % 10);
            e.genre = "Rock; Post-Punk";
            e.fileFormat = "FLAC";
            e.durationSec = (i == 0) ? 999.0 : trickySecs[i % (sizeof(trickySecs) / sizeof(trickySecs[0]))];
            e.listenedSec = (i == 0) ? 999.0 : trickySecs[(i + 3) % (sizeof(trickySecs) / sizeof(trickySecs[0]))];
            e.userMark = (i % 8) - 1; // intentionally tests -1..6 clamping
            if (!store.AppendPlay(e)) {
                std::printf("FAIL: AppendPlay failed at i=%d\n", i);
                return 5;
            }
        }
    }

    // Verify JSONL has valid decimal dots (not commas) even under Russian LC_NUMERIC
    {
        std::wstring jsonlPath = activeDir + L"aimp_music_recap_history.jsonl";
        std::ifstream f(jsonlPath);
        std::string line;
        int lineCount = 0;
        while (std::getline(f, line)) {
            if (line.empty()) continue;
            ++lineCount;
            if (line.find("\"duration\":215,75") != std::string::npos ||
                line.find("\"listened\":215,75") != std::string::npos ||
                line.find("nan") != std::string::npos ||
                line.find("inf") != std::string::npos) {
                std::printf("FAIL: Invalid JSONL number formatting: %s\n", line.c_str());
                return 6;
            }
        }
        if (lineCount != 66) {
            std::printf("FAIL: Expected 66 JSONL lines, got %d\n", lineCount);
            return 6;
        }
    }
    std::printf("[PASS] Comma-locale JSONL + NaN/Inf/XSS/SWO ingestion (66 entries)\n");

    // 5. Multi-threaded concurrency stress test (4 writers + 2 readers)
    std::atomic<int> writeFailures{0};
    std::atomic<int> readFailures{0};
    std::vector<std::thread> threads;

    for (int w = 0; w < 4; ++w) {
        threads.emplace_back([&store, &writeFailures, w]() {
            for (int k = 0; k < 25; ++k) {
                PlayLogEntry e;
                e.ts = 1796500000LL + w * 1000 + k;
                e.year = 2026;
                e.month = 12;
                e.day = 25;
                e.hour = (w * 6 + k) % 24;
                e.eventType = "end";
                e.filePath = "D:\\Concurrent\\w" + std::to_string(w) + "_t" + std::to_string(k) + ".mp3";
                e.title = "Concurrent Track " + std::to_string(w) + "_" + std::to_string(k);
                e.artist = "Concurrent Artist " + std::to_string(k % 7);
                e.album = "Stress Album";
                e.genre = "Electronic";
                e.fileFormat = "MP3";
                e.durationSec = 180.25;
                e.listenedSec = 180.25;
                e.userMark = 5;
                if (!store.AppendPlay(e)) {
                    ++writeFailures;
                }
            }
        });
    }

    for (int r = 0; r < 2; ++r) {
        threads.emplace_back([&store, &readFailures, r]() {
            LibraryQueryContext ctx;
            for (int k = 0; k < 10; ++k) {
                WrappedReportData d = store.BuildReportData(ctx);
                d.lang = (r == 0) ? "ru" : "en";
                if (d.logLoadedEvents < 66) {
                    ++readFailures;
                }
            }
        });
    }

    for (auto& th : threads) th.join();

    if (writeFailures.load() != 0 || readFailures.load() != 0) {
        std::printf("FAIL: Concurrency stress test writeFailures=%d readFailures=%d\n",
                    writeFailures.load(), readFailures.load());
        return 7;
    }

    LibraryQueryContext ctx;
    WrappedReportData data = store.BuildReportData(ctx);
    if (data.logLoadedEvents != 166) {
        std::printf("FAIL: Expected 166 total events after concurrency test, got %d\n", data.logLoadedEvents);
        return 8;
    }
    std::printf("[PASS] Concurrency stress test (4 writers x 25 + 2 readers x 10 = %d persisted events, 0 busy drops)\n",
                data.logLoadedEvents);

    // 6. Report generation + XSS escaping verification
    data.lang = "en";
    std::wstring htmlPath = store.GetReportOutputPath();
    if (!WriteWrappedHtmlReport(htmlPath, data)) {
        std::printf("FAIL: WriteWrappedHtmlReport failed\n");
        return 9;
    }
    if (htmlPath.find(fakeProfileDir) != 0) {
        std::wprintf(L"FAIL: Report path '%s' is not inside profileDir!\n", htmlPath.c_str());
        return 9;
    }
    {
        std::ifstream hf(htmlPath, std::ios::binary);
        std::string content((std::istreambuf_iterator<char>(hf)), std::istreambuf_iterator<char>());
        if (content.find("</script><script>alert(1)") != std::string::npos) {
            std::printf("FAIL: Unescaped </script> found in generated HTML!\n");
            return 11;
        }
        if (content.find("\\u003C/script\\u003E") == std::string::npos) {
            std::printf("FAIL: Expected escaped script tag in embedded JSON!\n");
            return 11;
        }
        if (content.find("btn-shot") != std::string::npos) {
            std::printf("FAIL: Removed screenshot mode button still present in HTML!\n");
            return 11;
        }
    }
    std::wprintf(L"[PASS] Report generation & XSS/JSON safety verified: %s\n", htmlPath.c_str());
    return 0;
}
