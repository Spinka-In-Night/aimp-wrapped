#pragma once

#include <string>
#include <vector>
#include "com_helpers.h"

namespace artist_utils {

inline std::wstring TrimWide(const std::wstring& s) {
    size_t start = 0;
    while (start < s.size() && s[start] <= L' ') ++start;
    size_t end = s.size();
    while (end > start && s[end - 1] <= L' ') --end;
    return s.substr(start, end - start);
}

inline std::wstring ToLowerWide(std::wstring s) {
    if (!s.empty()) {
        CharLowerBuffW(&s[0], static_cast<DWORD>(s.size()));
    }
    return s;
}

inline std::wstring CollapseSpacesWide(const std::wstring& s) {
    std::wstring out;
    out.reserve(s.size());
    bool prevSpace = false;
    for (wchar_t c : s) {
        if (c == L' ' || c == L'\t') {
            if (!prevSpace) {
                out.push_back(L' ');
                prevSpace = true;
            }
        } else {
            out.push_back(c);
            prevSpace = false;
        }
    }
    return TrimWide(out);
}

inline bool IsMissingArtist(const std::string& rawArtist) {
    std::wstring w = TrimWide(Utf8ToWide(rawArtist));
    if (w.empty() || w == L"." || w == L".." || w == L"-") return true;
    std::wstring low = ToLowerWide(w);
    return low == L"неизвестный исполнитель" ||
           low == L"unknown artist" ||
           low == L"unknown";
}

inline std::wstring StripBracketed(const std::wstring& input, wchar_t openCh, wchar_t closeCh) {
    std::wstring out;
    out.reserve(input.size());
    size_t i = 0;
    while (i < input.size()) {
        if (input[i] == openCh) {
            size_t closePos = input.find(closeCh, i + 1);
            if (closePos != std::wstring::npos) {
                out.push_back(L' ');
                i = closePos + 1;
                continue;
            }
        }
        out.push_back(input[i]);
        ++i;
    }
    return out;
}

inline std::wstring CleanFolderArtistWide(const std::wstring& folderRaw) {
    std::wstring s = TrimWide(folderRaw);
    if (s.empty()) return {};

    // Remove everything in [...] and (...) brackets, e.g. [Vinyl], (mp3), [FLAC], (2006-2018)
    s = StripBracketed(s, L'[', L']');
    s = StripBracketed(s, L'(', L')');

    // Remove everything starting from bullet symbol (● Дискография, • Дискография)
    for (size_t i = 0; i < s.size(); ++i) {
        if (s[i] == L'\u25CF' || s[i] == L'\u2022') {
            s.resize(i);
            break;
        }
    }

    s = CollapseSpacesWide(s);

    // Strip dashed / keyword suffixes case-insensitively (handles Cyrillic via CharLowerBuffW)
    static const wchar_t* kDashSuffixes[] = {
        L"cd-коллекция",
        L"cd-дискография",
        L"дискография",
        L"коллекция",
        L"discography",
        L"collection"
    };

    // Check for " - <suffix>" or " -- <suffix>" (or " — <suffix>")
    bool dashMatched = false;
    for (size_t pos = 0; pos < s.size() && !dashMatched; ++pos) {
        if (s[pos] == L'-' || s[pos] == L'\u2013' || s[pos] == L'\u2014') {
            // Look ahead after dashes and spaces
            size_t j = pos;
            while (j < s.size() && (s[j] == L'-' || s[j] == L'\u2013' || s[j] == L'\u2014' || s[j] == L' ')) {
                ++j;
            }
            std::wstring tailLow = ToLowerWide(s.substr(j));
            for (const wchar_t* kw : kDashSuffixes) {
                size_t kwLen = wcslen(kw);
                if (tailLow.compare(0, kwLen, kw) == 0) {
                    s = TrimWide(s.substr(0, pos));
                    dashMatched = true;
                    break;
                }
            }
        }
    }

    // Strip trailing standalone format/collection keywords case-insensitively (handles Cyrillic too)
    bool changed = true;
    while (changed) {
        changed = false;
        s = CollapseSpacesWide(s);
        std::wstring low = ToLowerWide(s);
        static const wchar_t* kTrailWords[] = {
            L"cd-коллекция", L"cd-дискография", L"дискография", L"коллекция",
            L"discography", L"collection", L"flac lossless", L"aac 320",
            L"lossless", L"flac", L"alac", L"mp3", L"aac", L"cd", L"lps", L"320"
        };
        for (const wchar_t* kw : kTrailWords) {
            size_t kwLen = wcslen(kw);
            if (low.size() > kwLen && low.compare(low.size() - kwLen, kwLen, kw) == 0) {
                wchar_t prev = low[low.size() - kwLen - 1];
                if (prev == L' ' || prev == L'.' || prev == L'-' || prev == L'\u2013' || prev == L'\u2014') {
                    s = TrimWide(s.substr(0, s.size() - kwLen));
                    while (!s.empty() && (s.back() == L'-' || s.back() == L'\u2013' || s.back() == L'\u2014' || s.back() == L'.' || s.back() == L' ')) {
                        s.pop_back();
                    }
                    changed = true;
                    break;
                }
            }
        }
    }

    // Trim any leftover trailing dashes or separators
    while (!s.empty() && (s.back() == L'-' || s.back() == L'\u2013' || s.back() == L'\u2014' || s.back() == L' ')) {
        s.pop_back();
    }
    return CollapseSpacesWide(s);
}

inline std::wstring ExtractArtistFromFilenameBeforeDash(const std::wstring& stem) {
    std::wstring s = TrimWide(stem);
    if (s.empty()) return {};
    size_t dash = s.find(L'-');
    if (dash == std::wstring::npos || dash == 0) return {};

    std::wstring candidate = TrimWide(s.substr(0, dash));
    // If prefix before first '-' is purely a track number (e.g. "01"), try segment before second '-'
    bool allDigits = !candidate.empty() && candidate.size() <= 3;
    for (wchar_t c : candidate) {
        if (c < L'0' || c > L'9') {
            allDigits = false;
            break;
        }
    }
    if (allDigits) {
        size_t nextDash = s.find(L'-', dash + 1);
        if (nextDash != std::wstring::npos && nextDash > dash + 1) {
            candidate = TrimWide(s.substr(dash + 1, nextDash - (dash + 1)));
        } else {
            return {};
        }
    }
    return CollapseSpacesWide(candidate);
}

inline std::string InferArtistFromPath(const std::string& filePath, const std::string& title) {
    std::wstring wpath = Utf8ToWide(filePath);
    for (wchar_t& c : wpath) {
        if (c == L'/') c = L'\\';
    }

    // Split into path segments
    std::vector<std::wstring> parts;
    size_t start = 0;
    while (start <= wpath.size()) {
        size_t slash = wpath.find(L'\\', start);
        std::wstring seg = (slash == std::wstring::npos) ? wpath.substr(start) : wpath.substr(start, slash - start);
        if (!seg.empty()) parts.push_back(seg);
        if (slash == std::wstring::npos) break;
        start = slash + 1;
    }

    auto getFileStem = [&]() -> std::wstring {
        if (parts.empty()) return {};
        std::wstring fn = parts.back();
        size_t dot = fn.find_last_of(L'.');
        if (dot != std::wstring::npos && dot > 0) fn = fn.substr(0, dot);
        return fn;
    };

    bool isFiles1OrDownloads = false;
    for (size_t i = 0; i + 1 < parts.size(); ++i) {
        std::wstring low = ToLowerWide(parts[i]);
        if (low == L"files1" || low == L"downloads") {
            isFiles1OrDownloads = true;
            break;
        }
    }

    if (isFiles1OrDownloads) {
        std::wstring fromFn = ExtractArtistFromFilenameBeforeDash(getFileStem());
        if (!fromFn.empty()) return WideToUtf8(fromFn);
        // Fallback: if title contains "Artist - Track"
        std::wstring fromTitle = ExtractArtistFromFilenameBeforeDash(Utf8ToWide(title));
        if (!fromTitle.empty()) return WideToUtf8(fromTitle);
        return {};
    }

    // Check D:\<folder>\...
    if (parts.size() >= 3) {
        std::wstring driveLow = ToLowerWide(parts[0]);
        if (driveLow == L"d:") {
            std::wstring cleaned = CleanFolderArtistWide(parts[1]);
            if (!cleaned.empty()) return WideToUtf8(cleaned);
        }
    }

    // Fallback for files outside D:\ (e.g. Documents\xarakter - no homo.mp3)
    std::wstring fromFn = ExtractArtistFromFilenameBeforeDash(getFileStem());
    if (!fromFn.empty()) return WideToUtf8(fromFn);
    std::wstring fromTitle = ExtractArtistFromFilenameBeforeDash(Utf8ToWide(title));
    if (!fromTitle.empty()) return WideToUtf8(fromTitle);

    return {};
}

inline std::string ResolveArtist(const std::string& rawArtist, const std::string& filePath, const std::string& title) {
    if (!IsMissingArtist(rawArtist)) {
        return TrimWide(Utf8ToWide(rawArtist)).empty() ? rawArtist : WideToUtf8(TrimWide(Utf8ToWide(rawArtist)));
    }
    return InferArtistFromPath(filePath, title);
}

} // namespace artist_utils
