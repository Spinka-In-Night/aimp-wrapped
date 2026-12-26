#pragma once

#include <string>
#include <vector>
#include <cstdint>

struct LibraryTrack {
    std::string filePath;
    std::string filePathLower;
    std::string title;
    std::string artist;
    std::string albumArtist;
    std::string album;
    std::string genre;
    std::string yearTag;
    std::string fileFormat;
    double durationSec = 0.0;
    int playbackCount = 0;
    int64_t lastPlaybackTs = 0;
    int lastPlaybackYear = 0;
    int addedYear = 0;
    int userMark = 0;   // 0..5
    int autoRating = 0; // 0..100
};

struct PlayLogEntry {
    int64_t ts = 0;
    int year = 0;
    int month = 0; // 1..12
    int day = 0;   // 1..31
    int hour = 0;  // 0..23
    std::string eventType; // "end" or "switch"
    std::string filePath;
    std::string filePathLower;
    std::string title;
    std::string artist;
    std::string album;
    std::string albumArtist;
    std::string genre;
    std::string yearTag;
    std::string fileFormat;
    double durationSec = 0.0;
    double listenedSec = 0.0;
    int userMark = 0;
};

struct RankedItem {
    std::string name;
    std::string subtitle;
    std::string extra;
    int plays = 0;
    double totalSeconds = 0.0;
    int trackCount = 0;
    int mark = 0;
};

struct WrappedPeriodStats {
    int64_t totalPlays = 0;
    double totalSeconds = 0.0;
    int uniqueTracks = 0;
    int uniqueArtists = 0;
    int uniqueAlbums = 0;
    int libraryTotalTracks = 0;
    int ratedTracks = 0;
    double avgDurationSec = 0.0;
    int logEventsCount = 0;
    bool fallbackByLibrary = false;
    int ratingCounts[6] = {0, 0, 0, 0, 0, 0}; // 0=unrated, 1..5 stars
    int monthlyPlays[12] = {0};
    double monthlySeconds[12] = {0};
    int hourlyPlays[24] = {0};

    std::vector<RankedItem> topTracks;
    std::vector<RankedItem> topArtists;
    std::vector<RankedItem> topAlbums;
    std::vector<RankedItem> topGenres;
    std::vector<RankedItem> topFormats;
};

struct WrappedReportData {
    int currentYear = 2026;
    std::string lang = "ru"; // "ru" or "en"
    std::string generatedIso;
    std::string dataSourceSummary;
    int sdkLoadedTracks = 0;
    int logLoadedEvents = 0;
    std::string sdkError;
    WrappedPeriodStats allTime;
    WrappedPeriodStats thisYear;
};
