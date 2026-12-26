#include "report_generator.h"
#include "com_helpers.h"

#include <cmath>
#include <cstdio>
#include <sstream>

namespace {

long long SafeRoundLL(double v) {
    if (!std::isfinite(v) || v <= 0.0) return 0;
    if (v > 1e15) return 1000000000000000LL;
    return std::llround(v);
}

std::string EscapeJsonForHtmlScript(const std::string& s) {
    std::string out;
    out.reserve(s.size() + 16);
    for (size_t i = 0; i < s.size(); ++i) {
        unsigned char c = static_cast<unsigned char>(s[i]);
        // Escape UTF-8 U+2028 (E2 80 A8) and U+2029 (E2 80 A9) line/paragraph separators
        if (c == 0xE2 && i + 2 < s.size() &&
            static_cast<unsigned char>(s[i + 1]) == 0x80 &&
            (static_cast<unsigned char>(s[i + 2]) == 0xA8 || static_cast<unsigned char>(s[i + 2]) == 0xA9)) {
            out += (static_cast<unsigned char>(s[i + 2]) == 0xA8) ? "\\u2028" : "\\u2029";
            i += 2;
            continue;
        }
        switch (c) {
            case '"':  out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\b': out += "\\b"; break;
            case '\f': out += "\\f"; break;
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            case '\t': out += "\\t"; break;
            case '<':  out += "\\u003C"; break;
            case '>':  out += "\\u003E"; break;
            case '&':  out += "\\u0026"; break;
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

void AppendRankedArray(std::ostringstream& os, const std::vector<RankedItem>& items) {
    os << "[";
    for (size_t i = 0; i < items.size(); ++i) {
        if (i > 0) os << ",";
        const auto& it = items[i];
        os << "{"
           << "\"name\":\"" << EscapeJsonForHtmlScript(it.name) << "\","
           << "\"subtitle\":\"" << EscapeJsonForHtmlScript(it.subtitle) << "\","
           << "\"extra\":\"" << EscapeJsonForHtmlScript(it.extra) << "\","
           << "\"plays\":" << it.plays << ","
           << "\"seconds\":" << SafeRoundLL(it.totalSeconds) << ","
           << "\"tracks\":" << it.trackCount << ","
           << "\"mark\":" << it.mark
           << "}";
    }
    os << "]";
}

void AppendPeriodJson(std::ostringstream& os, const WrappedPeriodStats& p) {
    os << "{";
    os << "\"totalPlays\":" << p.totalPlays << ",";
    os << "\"totalSeconds\":" << SafeRoundLL(p.totalSeconds) << ",";
    os << "\"uniqueTracks\":" << p.uniqueTracks << ",";
    os << "\"uniqueArtists\":" << p.uniqueArtists << ",";
    os << "\"uniqueAlbums\":" << p.uniqueAlbums << ",";
    os << "\"libraryTotalTracks\":" << p.libraryTotalTracks << ",";
    os << "\"ratedTracks\":" << p.ratedTracks << ",";
    os << "\"avgDurationSec\":" << SafeRoundLL(p.avgDurationSec) << ",";
    os << "\"logEventsCount\":" << p.logEventsCount << ",";
    os << "\"fallbackByLibrary\":" << (p.fallbackByLibrary ? "true" : "false") << ",";

    os << "\"ratingCounts\":[";
    for (int i = 0; i < 6; ++i) {
        if (i > 0) os << ",";
        os << p.ratingCounts[i];
    }
    os << "],";

    os << "\"monthlyPlays\":[";
    for (int i = 0; i < 12; ++i) {
        if (i > 0) os << ",";
        os << p.monthlyPlays[i];
    }
    os << "],";

    os << "\"monthlySeconds\":[";
    for (int i = 0; i < 12; ++i) {
        if (i > 0) os << ",";
        os << SafeRoundLL(p.monthlySeconds[i]);
    }
    os << "],";

    os << "\"hourlyPlays\":[";
    for (int i = 0; i < 24; ++i) {
        if (i > 0) os << ",";
        os << p.hourlyPlays[i];
    }
    os << "],";

    os << "\"topTracks\":"; AppendRankedArray(os, p.topTracks); os << ",";
    os << "\"topArtists\":"; AppendRankedArray(os, p.topArtists); os << ",";
    os << "\"topAlbums\":"; AppendRankedArray(os, p.topAlbums); os << ",";
    os << "\"topGenres\":"; AppendRankedArray(os, p.topGenres); os << ",";
    os << "\"topFormats\":"; AppendRankedArray(os, p.topFormats);
    os << "}";
}

std::string BuildEmbeddedJson(const WrappedReportData& data) {
    std::ostringstream os;
    os << "{";
    os << "\"currentYear\":" << data.currentYear << ",";
    os << "\"lang\":\"" << EscapeJsonForHtmlScript(data.lang.empty() ? "ru" : data.lang) << "\",";
    os << "\"generatedIso\":\"" << EscapeJsonForHtmlScript(data.generatedIso) << "\",";
    os << "\"dataSourceSummary\":\"" << EscapeJsonForHtmlScript(data.dataSourceSummary) << "\",";
    os << "\"sdkLoadedTracks\":" << data.sdkLoadedTracks << ",";
    os << "\"logLoadedEvents\":" << data.logLoadedEvents << ",";
    os << "\"sdkError\":\"" << EscapeJsonForHtmlScript(data.sdkError) << "\",";
    os << "\"allTime\":"; AppendPeriodJson(os, data.allTime); os << ",";
    os << "\"thisYear\":"; AppendPeriodJson(os, data.thisYear);
    os << "}";
    return os.str();
}

} // namespace

bool WriteWrappedHtmlReport(const std::wstring& outputPath, const WrappedReportData& data) {
    std::string jsonData = BuildEmbeddedJson(data);

    std::string html;
    html.reserve(105000 + jsonData.size());

    html += R"HTML(<!DOCTYPE html>
<html lang="ru">
<head>
<meta charset="UTF-8">
<meta name="viewport" content="width=device-width, initial-scale=1.0">
<title>AIMP Music Recap — Музыкальные итоги</title>
<style>
  :root {
    --bg: #07070e;
    --surface: rgba(18, 19, 32, 0.78);
    --surface-strong: rgba(25, 27, 45, 0.92);
    --border: rgba(255, 255, 255, 0.09);
    --text: #f5f7ff;
    --muted: #9aa3bd;
    --green: #1ed760;
    --pink: #ff2e93;
    --purple: #8b5cf6;
    --cyan: #00d4ff;
    --amber: #ffb703;
    --radius: 22px;
  }

  * { box-sizing: border-box; margin: 0; padding: 0; }

  body {
    font-family: 'Segoe UI', -apple-system, BlinkMacSystemFont, Inter, Roboto, sans-serif;
    background: var(--bg);
    color: var(--text);
    min-height: 100vh;
    overflow-x: hidden;
    line-height: 1.5;
  }

  .aurora {
    position: fixed;
    inset: 0;
    z-index: -1;
    overflow: hidden;
    pointer-events: none;
  }
  .blob {
    position: absolute;
    border-radius: 50%;
    filter: blur(110px);
    opacity: 0.34;
    animation: floatBlob 18s ease-in-out infinite alternate;
  }
  .blob-1 { width: 520px; height: 520px; background: var(--pink); top: -140px; left: -120px; }
  .blob-2 { width: 560px; height: 560px; background: var(--purple); top: 18%; right: -160px; animation-delay: -5s; }
  .blob-3 { width: 480px; height: 480px; background: var(--green); bottom: -160px; left: 25%; animation-delay: -10s; opacity: 0.25; }
  .blob-4 { width: 380px; height: 380px; background: var(--cyan); bottom: 12%; left: -100px; animation-delay: -7s; opacity: 0.22; }

  @keyframes floatBlob {
    0% { transform: translate(0, 0) scale(1); }
    100% { transform: translate(40px, -30px) scale(1.12); }
  }

  .container {
    max-width: 1220px;
    margin: 0 auto;
    padding: 36px 22px 80px;
  }

  /* Header */
  .topbar {
    display: flex;
    flex-wrap: wrap;
    align-items: center;
    justify-content: space-between;
    gap: 18px;
    margin-bottom: 34px;
  }
  .brand {
    display: flex;
    align-items: center;
    gap: 14px;
  }
  .logo-badge {
    width: 48px;
    height: 48px;
    border-radius: 15px;
    background: linear-gradient(135deg, var(--green), var(--cyan), var(--pink));
    display: grid;
    place-items: center;
    box-shadow: 0 10px 30px rgba(30, 215, 96, 0.28);
    font-weight: 900;
    font-size: 20px;
    color: #05060b;
  }
  .brand-text h1 {
    font-size: 26px;
    font-weight: 800;
    letter-spacing: -0.03em;
    background: linear-gradient(90deg, #fff 0%, #c8d2ff 55%, var(--green) 100%);
    -webkit-background-clip: text;
    background-clip: text;
    color: transparent;
  }
  .brand-text p {
    font-size: 12.5px;
    color: var(--muted);
  }

  .controls {
    display: flex;
    flex-wrap: wrap;
    align-items: center;
    gap: 10px;
  }

  .segmented {
    display: inline-flex;
    background: rgba(255, 255, 255, 0.06);
    border: 1px solid var(--border);
    padding: 4px;
    border-radius: 999px;
    backdrop-filter: blur(14px);
  }
  .seg-btn {
    border: none;
    background: transparent;
    color: var(--muted);
    padding: 9px 18px;
    border-radius: 999px;
    font-weight: 600;
    font-size: 13.5px;
    cursor: pointer;
    transition: all 0.25s ease;
  }
  .seg-btn.active {
    background: linear-gradient(135deg, var(--green), #12b886);
    color: #05080c;
    box-shadow: 0 6px 20px rgba(30, 215, 96, 0.35);
  }
  .seg-btn:not(.active):hover { color: #fff; }

  .action-btn {
    border: 1px solid var(--border);
    background: rgba(255,255,255,0.07);
    color: #fff;
    padding: 10px 16px;
    border-radius: 999px;
    font-size: 13px;
    font-weight: 600;
    cursor: pointer;
    transition: 0.2s ease;
    display: inline-flex;
    align-items: center;
    gap: 7px;
  }
  .action-btn:hover {
    background: rgba(255,255,255,0.14);
    transform: translateY(-1px);
  }

  /* Hero */
  .hero {
    position: relative;
    border-radius: 28px;
    padding: 36px 34px;
    background: linear-gradient(135deg, rgba(139, 92, 246, 0.24), rgba(255, 46, 147, 0.16) 50%, rgba(30, 215, 96, 0.16));
    border: 1px solid rgba(255, 255, 255, 0.14);
    backdrop-filter: blur(22px);
    overflow: hidden;
    margin-bottom: 26px;
    box-shadow: 0 24px 70px rgba(0, 0, 0, 0.45);
  }
  .hero-grid {
    display: grid;
    grid-template-columns: 1.35fr 1fr;
    gap: 28px;
    align-items: center;
  }
  .hero-kicker {
    display: inline-flex;
    align-items: center;
    gap: 8px;
    padding: 5px 12px;
    border-radius: 999px;
    background: rgba(0, 0, 0, 0.32);
    border: 1px solid rgba(255,255,255,0.14);
    font-size: 12px;
    font-weight: 700;
    letter-spacing: 0.06em;
    text-transform: uppercase;
    color: var(--green);
    margin-bottom: 14px;
  }
  .hero-title {
    font-size: clamp(32px, 4.5vw, 52px);
    font-weight: 900;
    line-height: 1.08;
    letter-spacing: -0.03em;
    margin-bottom: 12px;
  }
  .hero-sub {
    color: #d6dcf2;
    font-size: 15.5px;
    max-width: 580px;
  }

  .kpi-grid {
    display: grid;
    grid-template-columns: repeat(2, 1fr);
    gap: 14px;
  }
  .kpi-card {
    background: rgba(8, 9, 18, 0.56);
    border: 1px solid rgba(255,255,255,0.1);
    border-radius: 18px;
    padding: 18px;
    transition: transform 0.25s ease, border-color 0.25s ease;
  }
  .kpi-card:hover {
    transform: translateY(-3px);
    border-color: rgba(255,255,255,0.22);
  }
  .kpi-val {
    font-size: 28px;
    font-weight: 800;
    letter-spacing: -0.02em;
    background: linear-gradient(90deg, #fff, #cbd5ff);
    -webkit-background-clip: text;
    background-clip: text;
    color: transparent;
  }
  .kpi-val.accent-green { background: linear-gradient(90deg, var(--green), var(--cyan)); -webkit-background-clip: text; background-clip: text; }
  .kpi-val.accent-pink { background: linear-gradient(90deg, var(--pink), var(--amber)); -webkit-background-clip: text; background-clip: text; }
  .kpi-label {
    font-size: 12.5px;
    color: var(--muted);
    margin-top: 3px;
  }

  /* Main Bento Grid */
  .bento {
    display: grid;
    grid-template-columns: repeat(12, 1fr);
    gap: 20px;
  }
  .card {
    background: var(--surface);
    border: 1px solid var(--border);
    border-radius: var(--radius);
    padding: 24px;
    backdrop-filter: blur(18px);
    box-shadow: 0 14px 40px rgba(0, 0, 0, 0.3);
    opacity: 0;
    transform: translateY(18px);
    animation: revealUp 0.55s cubic-bezier(0.22, 1, 0.36, 1) forwards;
  }
  .card:nth-child(2) { animation-delay: 0.05s; }
  .card:nth-child(3) { animation-delay: 0.10s; }
  .card:nth-child(4) { animation-delay: 0.15s; }
  .card:nth-child(5) { animation-delay: 0.20s; }
  .card:nth-child(6) { animation-delay: 0.25s; }
  .card:nth-child(7) { animation-delay: 0.30s; }
  .card:nth-child(8) { animation-delay: 0.35s; }

  @keyframes revealUp {
    to { opacity: 1; transform: translateY(0); }
  }

  .span-6 { grid-column: span 6; }
  .span-7 { grid-column: span 7; }
  .span-5 { grid-column: span 5; }
  .span-4 { grid-column: span 4; }
  .span-8 { grid-column: span 8; }
  .span-12 { grid-column: span 12; }

  .card-head {
    display: flex;
    align-items: center;
    justify-content: space-between;
    gap: 12px;
    margin-bottom: 18px;
  }
  .card-title {
    font-size: 18px;
    font-weight: 800;
    letter-spacing: -0.01em;
    display: flex;
    align-items: center;
    gap: 9px;
  }
  .card-badge {
    font-size: 11.5px;
    font-weight: 600;
    color: var(--muted);
    background: rgba(255,255,255,0.06);
    padding: 4px 10px;
    border-radius: 999px;
  }

  /* Ranked Lists */
  .rank-list {
    display: flex;
    flex-direction: column;
    gap: 10px;
  }
  .rank-row {
    position: relative;
    display: grid;
    grid-template-columns: 32px 1fr auto;
    align-items: center;
    gap: 12px;
    padding: 10px 12px;
    border-radius: 14px;
    background: rgba(255, 255, 255, 0.03);
    border: 1px solid rgba(255, 255, 255, 0.04);
    overflow: hidden;
    transition: transform 0.2s ease, background 0.2s ease;
  }
  .rank-row:hover {
    transform: translateX(4px);
    background: rgba(255, 255, 255, 0.065);
  }
  .rank-bar {
    position: absolute;
    left: 0;
    top: 0;
    bottom: 0;
    background: linear-gradient(90deg, rgba(30, 215, 96, 0.16), rgba(0, 212, 255, 0.06));
    pointer-events: none;
    transition: width 0.7s cubic-bezier(0.22, 1, 0.36, 1);
  }
  .rank-bar.pink {
    background: linear-gradient(90deg, rgba(255, 46, 147, 0.18), rgba(139, 92, 246, 0.06));
  }
  .rank-bar.amber {
    background: linear-gradient(90deg, rgba(255, 183, 3, 0.18), rgba(255, 46, 147, 0.06));
  }
  .rank-num {
    position: relative;
    z-index: 1;
    width: 28px;
    height: 28px;
    border-radius: 9px;
    display: grid;
    place-items: center;
    font-weight: 800;
    font-size: 13px;
    color: var(--muted);
    background: rgba(255,255,255,0.06);
  }
  .rank-row.top-1 .rank-num {
    background: linear-gradient(135deg, #ffd166, #ff9f1c);
    color: #140f00;
  }
  .rank-row.top-2 .rank-num {
    background: linear-gradient(135deg, #e2e8f0, #94a3b8);
    color: #0b1120;
  }
  .rank-row.top-3 .rank-num {
    background: linear-gradient(135deg, #f4a261, #b5651d);
    color: #1a0c00;
  }
  .rank-info {
    position: relative;
    z-index: 1;
    min-width: 0;
  }
  .rank-name {
    font-weight: 700;
    font-size: 14.5px;
    white-space: nowrap;
    overflow: hidden;
    text-overflow: ellipsis;
  }
  .rank-sub {
    font-size: 12px;
    color: var(--muted);
    white-space: nowrap;
    overflow: hidden;
    text-overflow: ellipsis;
  }
  .rank-meta {
    position: relative;
    z-index: 1;
    text-align: right;
    font-size: 12.5px;
    white-space: nowrap;
  }
  .rank-plays {
    font-weight: 800;
    color: #fff;
  }
  .rank-time {
    font-size: 11.5px;
    color: var(--muted);
  }

  /* Ratings */
  .rating-bars {
    display: flex;
    flex-direction: column;
    gap: 11px;
  }
  .rating-row {
    display: grid;
    grid-template-columns: 74px 1fr 78px;
    align-items: center;
    gap: 12px;
    font-size: 13px;
  }
  .stars {
    color: var(--amber);
    font-weight: 700;
    letter-spacing: 1px;
  }
  .stars.muted { color: var(--muted); letter-spacing: 0; font-weight: 600; font-size: 12px; }
  .meter-track {
    height: 11px;
    border-radius: 999px;
    background: rgba(255,255,255,0.07);
    overflow: hidden;
  }
  .meter-fill {
    height: 100%;
    border-radius: 999px;
    background: linear-gradient(90deg, var(--amber), var(--pink));
    transition: width 0.7s ease;
  }
  .meter-fill.unrated { background: rgba(154, 163, 189, 0.35); }
  .rating-val {
    text-align: right;
    font-weight: 700;
    color: var(--muted);
    font-size: 12.5px;
  }

  /* Genres & Formats */
  .pill-wrap {
    display: flex;
    flex-wrap: wrap;
    gap: 9px;
    margin-bottom: 18px;
  }
  .genre-pill {
    padding: 8px 14px;
    border-radius: 999px;
    font-size: 13px;
    font-weight: 700;
    background: rgba(255,255,255,0.06);
    border: 1px solid rgba(255,255,255,0.1);
    display: inline-flex;
    align-items: center;
    gap: 8px;
  }
  .genre-pill.g0 { background: linear-gradient(135deg, rgba(30,215,96,0.24), rgba(0,212,255,0.18)); border-color: rgba(30,215,96,0.45); }
  .genre-pill.g1 { background: linear-gradient(135deg, rgba(255,46,147,0.24), rgba(139,92,246,0.18)); border-color: rgba(255,46,147,0.45); }
  .genre-pill.g2 { background: linear-gradient(135deg, rgba(0,212,255,0.24), rgba(139,92,246,0.18)); border-color: rgba(0,212,255,0.45); }
  .genre-count {
    font-size: 11.5px;
    opacity: 0.78;
  }

  /* Charts */
  .chart-bars {
    display: grid;
    align-items: end;
    gap: 8px;
    height: 150px;
    padding-top: 16px;
  }
  .chart-bars.months { grid-template-columns: repeat(12, 1fr); }
  .chart-bars.hours { grid-template-columns: repeat(24, 1fr); gap: 4px; }
  .bar-col {
    display: flex;
    flex-direction: column;
    align-items: center;
    height: 100%;
    justify-content: flex-end;
    gap: 6px;
  }
  .bar-stick {
    width: 100%;
    min-height: 4px;
    border-radius: 6px 6px 2px 2px;
    background: linear-gradient(180deg, var(--cyan), var(--purple));
    transition: height 0.6s ease;
    position: relative;
  }
  .bar-stick.green { background: linear-gradient(180deg, var(--green), #0ea5e9); }
  .bar-lbl {
    font-size: 10.5px;
    color: var(--muted);
    font-weight: 600;
  }

  /* Share Card */
  .share-section {
    display: flex;
    flex-direction: column;
    align-items: center;
    gap: 16px;
  }
  .share-card {
    width: 100%;
    max-width: 400px;
    border-radius: 26px;
    padding: 26px 24px;
    background:
      radial-gradient(circle at 12% 10%, rgba(30,215,96,0.34), transparent 46%),
      radial-gradient(circle at 88% 18%, rgba(255,46,147,0.36), transparent 48%),
      radial-gradient(circle at 50% 92%, rgba(0,212,255,0.28), transparent 52%),
      #0c0d18;
    border: 1px solid rgba(255,255,255,0.18);
    box-shadow: 0 28px 65px rgba(0, 0, 0, 0.65);
    position: relative;
    overflow: hidden;
  }
  .sc-head {
    display: flex;
    justify-content: space-between;
    align-items: center;
    margin-bottom: 18px;
  }
  .sc-brand {
    font-weight: 900;
    font-size: 16px;
    letter-spacing: 0.04em;
    text-transform: uppercase;
  }
  .sc-year {
    padding: 4px 11px;
    border-radius: 999px;
    background: rgba(255,255,255,0.14);
    font-weight: 800;
    font-size: 12px;
  }
  .sc-hero-stat {
    margin-bottom: 18px;
    padding: 14px 16px;
    border-radius: 16px;
    background: rgba(0,0,0,0.32);
    border: 1px solid rgba(255,255,255,0.1);
  }
  .sc-hero-lbl { font-size: 11.5px; color: #b8c2df; text-transform: uppercase; letter-spacing: 0.06em; }
  .sc-hero-val { font-size: 26px; font-weight: 900; color: var(--green); line-height: 1.2; margin-top: 2px; }
  .sc-cols {
    display: grid;
    grid-template-columns: minmax(0, 1fr) minmax(0, 1fr);
    gap: 14px;
    margin-bottom: 18px;
  }
  .sc-col { min-width: 0; overflow: hidden; }
  .sc-foot { gap: 8px; flex-wrap: nowrap; }
  .sc-foot > span { white-space: nowrap; overflow: hidden; text-overflow: ellipsis; }
  .sc-col h4 {
    font-size: 11px;
    text-transform: uppercase;
    letter-spacing: 0.07em;
    color: #b8c2df;
    margin-bottom: 8px;
  }
  .sc-list {
    list-style: none;
    display: flex;
    flex-direction: column;
    gap: 6px;
    font-size: 12.5px;
    font-weight: 600;
  }
  .sc-list li {
    white-space: nowrap;
    overflow: hidden;
    text-overflow: ellipsis;
  }
  .sc-list span {
    color: var(--pink);
    font-weight: 800;
    margin-right: 4px;
  }
  .sc-foot {
    display: flex;
    justify-content: space-between;
    align-items: center;
    padding-top: 12px;
    border-top: 1px solid rgba(255,255,255,0.12);
    font-size: 11.5px;
    color: #c2cbe6;
  }

  .empty-note {
    padding: 18px;
    border-radius: 14px;
    background: rgba(255,255,255,0.035);
    border: 1px dashed rgba(255,255,255,0.14);
    color: var(--muted);
    font-size: 13.5px;
    text-align: center;
  }

  .footer-meta {
    margin-top: 28px;
    text-align: center;
    font-size: 12px;
    color: var(--muted);
  }

  @media (max-width: 960px) {
    .hero-grid { grid-template-columns: 1fr; }
    .span-7, .span-5, .span-6, .span-4, .span-8 { grid-column: span 12; }
  }

  /* ============================================================
     Theme Switcher Bar
     ============================================================ */
  .theme-bar {
    display: inline-flex;
    align-items: center;
    gap: 2px;
    background: rgba(255, 255, 255, 0.06);
    border: 1px solid var(--border);
    padding: 3px;
    border-radius: 999px;
    backdrop-filter: blur(14px);
  }
  .theme-btn {
    border: none;
    background: transparent;
    color: var(--muted);
    padding: 7px 12px;
    border-radius: 999px;
    font-weight: 700;
    font-size: 12px;
    cursor: pointer;
    transition: all 0.2s ease;
    white-space: nowrap;
  }
  .theme-btn:hover { color: var(--text); }
  .theme-btn.active {
    background: rgba(255, 255, 255, 0.16);
    color: #fff;
  }

  /* ============================================================
     Theme: AIMP Classic (AIMP 2-4 Player Deck + Playlist + EQ)
     Layout reshaped into classic horizontal player chrome,
     recessed LCD screen, compact playlist table, docked panels
     and segmented green->yellow->orange LED spectrum bars.
     ============================================================ */
  body[data-theme="classic"] {
    --bg: #141414;
    --surface: #202020;
    --surface-strong: #191919;
    --border: #3a3a3a;
    --text: #e2e2e2;
    --muted: #969696;
    --green: #a6e22e;
    --pink: #e6a92e;
    --purple: #9e6b1d;
    --cyan: #f5c542;
    --amber: #f5c542;
    --radius: 2px;
    background: #141414;
  }
  body[data-theme="classic"] .aurora { display: none; }
  body[data-theme="classic"] .container {
    max-width: 1220px;
    padding: 36px 22px 80px;
  }
  /* Window-like gunmetal titlebar */
  body[data-theme="classic"] .topbar {
    background: linear-gradient(180deg, #353535 0%, #242424 52%, #1d1d1d 100%);
    border: 1px solid #454545;
    border-bottom: 1px solid #0e0e0e;
    box-shadow: inset 0 1px 0 rgba(255,255,255,0.12), 0 3px 10px rgba(0,0,0,0.65);
    padding: 8px 12px;
    margin-bottom: 8px;
    border-radius: 3px 3px 0 0;
    gap: 10px;
  }
  body[data-theme="classic"] .logo-badge {
    width: 30px;
    height: 30px;
    border-radius: 3px;
    background: linear-gradient(180deg, #ffe066 0%, #f5c518 55%, #d69e00 100%);
    color: #171408;
    font-size: 13px;
    font-weight: 900;
    box-shadow: inset 0 1px 0 rgba(255,255,255,0.6), 0 1px 3px rgba(0,0,0,0.7);
  }
  body[data-theme="classic"] .brand-text h1 {
    background: none;
    color: #f0f0f0;
    font-size: 15px;
    font-weight: 700;
    letter-spacing: 0.02em;
    text-shadow: 0 1px 0 #000;
  }
  body[data-theme="classic"] .brand-text p {
    font-family: Consolas, 'Lucida Console', monospace;
    font-size: 11px;
    color: #9f9f9f;
  }
  body[data-theme="classic"] .segmented,
  body[data-theme="classic"] .theme-bar {
    border-radius: 2px;
    background: #141414;
    border: 1px solid #3c3c3c;
    padding: 2px;
    box-shadow: inset 0 1px 2px rgba(0,0,0,0.8);
    backdrop-filter: none;
  }
  body[data-theme="classic"] .seg-btn,
  body[data-theme="classic"] .theme-btn {
    border-radius: 2px;
    font-size: 11.5px;
    padding: 5px 10px;
    font-weight: 600;
    color: #b0b0b0;
  }
  body[data-theme="classic"] .seg-btn.active,
  body[data-theme="classic"] .theme-btn.active {
    background: linear-gradient(180deg, #6e481c 0%, #4d3112 100%);
    color: #f5d89e;
    border: 1px solid #916228;
    box-shadow: inset 0 1px 0 rgba(255,220,150,0.22);
  }
  body[data-theme="classic"] .action-btn {
    border-radius: 2px;
    background: linear-gradient(180deg, #3a3a3a 0%, #262626 100%);
    border: 1px solid #4d4d4d;
    box-shadow: inset 0 1px 0 rgba(255,255,255,0.1);
    color: #e0e0e0;
    font-size: 11.5px;
    padding: 5px 10px;
  }
  body[data-theme="classic"] .action-btn:hover {
    background: linear-gradient(180deg, #474747 0%, #2f2f2f 100%);
    border-color: #c79a2e;
    transform: none;
  }
  /* Horizontal Classic Player Deck + LCD Readout */
  body[data-theme="classic"] .hero {
    border-radius: 0;
    padding: 12px;
    margin-bottom: 8px;
    background: linear-gradient(180deg, #2a2a2a 0%, #1d1d1d 100%);
    border: 1px solid #3f3f3f;
    box-shadow: inset 0 1px 0 rgba(255,255,255,0.08), 0 4px 12px rgba(0,0,0,0.55);
    backdrop-filter: none;
  }
  body[data-theme="classic"] .hero-grid {
    grid-template-columns: 1.55fr 1fr;
    gap: 10px;
    align-items: stretch;
  }
  body[data-theme="classic"] .hero-grid > div:first-child {
    background: linear-gradient(180deg, #0b0d0b 0%, #111411 100%);
    border: 1px solid #363a36;
    box-shadow: inset 0 2px 8px rgba(0,0,0,0.9);
    padding: 12px 16px;
    display: flex;
    flex-direction: column;
    justify-content: center;
    position: relative;
  }
  /* Classic waveform / seekbar decoration along bottom of LCD */
  body[data-theme="classic"] .hero-grid > div:first-child::after {
    content: "";
    display: block;
    height: 14px;
    margin-top: 10px;
    background: repeating-linear-gradient(
      90deg,
      #8cb828 0px, #8cb828 2px,
      transparent 2px, transparent 5px
    );
    opacity: 0.45;
    border-top: 1px solid #242924;
    border-bottom: 1px solid #242924;
  }
  body[data-theme="classic"] .hero-kicker {
    border-radius: 0;
    background: transparent;
    border: none;
    padding: 0;
    margin-bottom: 4px;
    color: #8cb828;
    font-family: Consolas, 'Lucida Console', monospace;
    font-size: 11px;
    letter-spacing: 0.08em;
  }
  body[data-theme="classic"] .hero-title {
    font-family: Consolas, 'Lucida Console', monospace;
    font-size: clamp(20px, 2.5vw, 28px);
    font-weight: 700;
    color: #f5c542;
    letter-spacing: 0.01em;
    margin-bottom: 4px;
    text-shadow: 0 0 8px rgba(245, 197, 66, 0.25);
  }
  body[data-theme="classic"] .hero-sub {
    font-family: Consolas, 'Lucida Console', monospace;
    font-size: 11.5px;
    color: #a9b5a0;
    max-width: none;
  }
  body[data-theme="classic"] .kpi-grid {
    gap: 6px;
  }
  body[data-theme="classic"] .kpi-card {
    border-radius: 0;
    background: #0e0f0e;
    border: 1px solid #353835;
    box-shadow: inset 0 2px 5px rgba(0,0,0,0.85);
    padding: 9px 12px;
    display: flex;
    flex-direction: column;
    justify-content: center;
  }
  body[data-theme="classic"] .kpi-card:hover { transform: none; border-color: #c79a2e; }
  body[data-theme="classic"] .kpi-val {
    font-family: Consolas, 'Lucida Console', monospace;
    font-size: 19px;
    background: none;
    color: #f5c542;
    text-shadow: 0 0 6px rgba(245, 197, 66, 0.2);
  }
  body[data-theme="classic"] .kpi-val.accent-green {
    background: none;
    color: #a6e22e;
    text-shadow: 0 0 6px rgba(166, 226, 46, 0.22);
  }
  body[data-theme="classic"] .kpi-val.accent-pink {
    background: none;
    color: #f0be4a;
  }
  body[data-theme="classic"] .kpi-label {
    font-family: Consolas, 'Lucida Console', monospace;
    font-size: 10px;
    text-transform: uppercase;
    letter-spacing: 0.05em;
    color: #888f84;
  }
  /* Classic docked workspace grid: playlist left + sidebar right */
  body[data-theme="classic"] .bento {
    gap: 8px;
  }
  /* Reorder Classic cards so Playlist (Top Tracks) sits beside Album/Share Sidebar */
  body[data-theme="classic"] .bento > .card:nth-child(1) { grid-column: span 8; order: 1; } /* Top Tracks playlist */
  body[data-theme="classic"] .bento > .card:nth-child(4) { grid-column: span 4; order: 2; } /* Info/Share sidebar */
  body[data-theme="classic"] .bento > .card:nth-child(2) { grid-column: span 6; order: 3; } /* Top Artists */
  body[data-theme="classic"] .bento > .card:nth-child(3) { grid-column: span 6; order: 4; } /* Top Albums */
  body[data-theme="classic"] .bento > .card:nth-child(5) { grid-column: span 6; order: 5; } /* Ratings */
  body[data-theme="classic"] .bento > .card:nth-child(6) { grid-column: span 6; order: 6; } /* Genres/Formats */
  body[data-theme="classic"] .bento > .card:nth-child(7) { grid-column: span 6; order: 7; } /* EQ Months */
  body[data-theme="classic"] .bento > .card:nth-child(8) { grid-column: span 6; order: 8; } /* EQ Hours */

  body[data-theme="classic"] .card {
    border-radius: 0;
    padding: 0;
    background: #1c1c1c;
    border: 1px solid #3c3c3c;
    box-shadow: inset 0 1px 0 rgba(255,255,255,0.05), 0 3px 10px rgba(0,0,0,0.45);
    backdrop-filter: none;
    overflow: hidden;
  }
  /* Docked panel header bar chrome */
  body[data-theme="classic"] .card-head {
    background: linear-gradient(180deg, #323232 0%, #232323 100%);
    border-bottom: 1px solid #121212;
    box-shadow: inset 0 1px 0 rgba(255,255,255,0.09);
    padding: 7px 12px;
    margin-bottom: 0;
  }
  body[data-theme="classic"] .card > *:not(.card-head) {
    padding: 10px;
  }
  body[data-theme="classic"] .card.share-section { gap: 0; }
  body[data-theme="classic"] .card.share-section > #share-card-host { padding: 12px; }
  body[data-theme="classic"] .card-title {
    font-size: 12px;
    font-weight: 700;
    text-transform: uppercase;
    letter-spacing: 0.06em;
    color: #e6e6e6;
  }
  body[data-theme="classic"] .card-badge {
    border-radius: 2px;
    background: #151515;
    border: 1px solid #3a3a3a;
    color: #d4b054;
    font-family: Consolas, 'Lucida Console', monospace;
    font-size: 10.5px;
    padding: 2px 7px;
  }
  /* Tight zebra-striped classic playlist rows */
  body[data-theme="classic"] .rank-list { gap: 0; border: 1px solid #2a2a2a; }
  body[data-theme="classic"] .rank-row {
    border-radius: 0;
    padding: 5px 8px;
    gap: 8px;
    grid-template-columns: 26px 1fr auto;
    background: #1a1a1a;
    border: none;
    border-bottom: 1px solid #262626;
  }
  body[data-theme="classic"] .rank-row:nth-child(even) { background: #1f1f1f; }
  body[data-theme="classic"] .rank-row:hover {
    transform: none;
    background: #3d2a13;
    box-shadow: inset 0 0 0 1px #7e521e;
  }
  body[data-theme="classic"] .rank-bar,
  body[data-theme="classic"] .rank-bar.pink,
  body[data-theme="classic"] .rank-bar.amber {
    background: rgba(199, 125, 44, 0.14);
    border-right: 1px solid rgba(245, 197, 66, 0.25);
  }
  body[data-theme="classic"] .rank-row.top-1 {
    background: rgba(126, 74, 16, 0.38);
    box-shadow: inset 2px 0 0 #f5c542;
  }
  body[data-theme="classic"] .rank-num {
    border-radius: 0;
    width: 24px;
    height: 20px;
    background: transparent;
    color: #888;
    font-family: Consolas, 'Lucida Console', monospace;
    font-size: 11px;
  }
  body[data-theme="classic"] .rank-row.top-1 .rank-num { background: transparent; color: #f5c542; font-weight: 900; }
  body[data-theme="classic"] .rank-row.top-2 .rank-num { background: transparent; color: #d0d0d0; }
  body[data-theme="classic"] .rank-row.top-3 .rank-num { background: transparent; color: #c79045; }
  body[data-theme="classic"] .rank-name { font-size: 12.5px; font-weight: 600; }
  body[data-theme="classic"] .rank-row.top-1 .rank-name { color: #f5d89e; }
  body[data-theme="classic"] .rank-sub { font-size: 11px; color: #8c8c8c; }
  body[data-theme="classic"] .rank-plays { font-family: Consolas, 'Lucida Console', monospace; font-size: 11.5px; color: #d9d9d9; }
  body[data-theme="classic"] .rank-time { font-family: Consolas, 'Lucida Console', monospace; font-size: 10.5px; color: #8a8a8a; }
  /* Classic segmented LED meters for ratings */
  body[data-theme="classic"] .rating-bars { gap: 7px; }
  body[data-theme="classic"] .rating-row { font-size: 12px; }
  body[data-theme="classic"] .stars { color: #f5c542; font-size: 11.5px; }
  body[data-theme="classic"] .meter-track {
    border-radius: 0;
    background: #0c0d0c;
    border: 1px solid #303030;
    height: 11px;
  }
  body[data-theme="classic"] .meter-fill {
    border-radius: 0;
    background: repeating-linear-gradient(90deg, #9ad428 0px, #9ad428 5px, #0c0d0c 5px, #0c0d0c 7px);
  }
  body[data-theme="classic"] .meter-fill.unrated {
    background: repeating-linear-gradient(90deg, #525252 0px, #525252 5px, #0c0d0c 5px, #0c0d0c 7px);
  }
  body[data-theme="classic"] .rating-val { font-family: Consolas, 'Lucida Console', monospace; font-size: 11px; }
  body[data-theme="classic"] .pill-wrap { gap: 5px; margin-bottom: 10px; }
  body[data-theme="classic"] .genre-pill,
  body[data-theme="classic"] .genre-pill.g0,
  body[data-theme="classic"] .genre-pill.g1,
  body[data-theme="classic"] .genre-pill.g2 {
    border-radius: 2px;
    background: #252525;
    border: 1px solid #3d3d3d;
    font-size: 11px;
    padding: 4px 8px;
    color: #d8d8d8;
  }
  body[data-theme="classic"] .genre-pill:first-child {
    background: #3d2a13;
    border-color: #7e521e;
    color: #f0d098;
  }
  /* Classic Spectrum Analyzer / EQ bars */
  body[data-theme="classic"] .chart-bars {
    background: #0c0e0c;
    border: 1px solid #323632;
    box-shadow: inset 0 2px 6px rgba(0,0,0,0.85);
    padding: 12px 10px 6px;
    height: 148px;
  }
  body[data-theme="classic"] .bar-stick,
  body[data-theme="classic"] .bar-stick.green {
    border-radius: 0;
    background:
      repeating-linear-gradient(0deg, transparent 0px, transparent 4px, #0c0e0c 4px, #0c0e0c 6px),
      linear-gradient(0deg, #6fa81e 0%, #c8d92b 58%, #f5a623 88%, #d94e1f 100%);
  }
  body[data-theme="classic"] .bar-lbl { font-family: Consolas, 'Lucida Console', monospace; font-size: 10px; color: #8c9684; }
  /* Classic docked Share Card */
  body[data-theme="classic"] .share-card {
    border-radius: 2px;
    padding: 16px;
    background: #141414;
    border: 1px solid #444;
    border-top: 2px solid #f5c542;
    box-shadow: inset 0 1px 0 rgba(255,255,255,0.06);
  }
  body[data-theme="classic"] .sc-brand { font-size: 13px; color: #f5c542; font-family: Consolas, 'Lucida Console', monospace; }
  body[data-theme="classic"] .sc-year {
    border-radius: 2px;
    background: #4d3112;
    border: 1px solid #8a5b20;
    color: #f5d89e;
    font-family: Consolas, 'Lucida Console', monospace;
    font-size: 10.5px;
    padding: 2px 7px;
  }
  body[data-theme="classic"] .sc-hero-stat {
    border-radius: 0;
    background: #0c0e0c;
    border: 1px solid #303530;
    box-shadow: inset 0 2px 5px rgba(0,0,0,0.85);
    padding: 10px 12px;
  }
  body[data-theme="classic"] .sc-hero-val { color: #a6e22e; font-size: 20px; font-family: Consolas, 'Lucida Console', monospace; }
  body[data-theme="classic"] .sc-list { font-size: 11.5px; }
  body[data-theme="classic"] .sc-list span { color: #f5c542; font-family: Consolas, 'Lucida Console', monospace; }
  body[data-theme="classic"] .empty-note { border-radius: 0; background: #141414; border-color: #363636; font-size: 12px; }
  @media (max-width: 960px) {
    body[data-theme="classic"] .bento > .card:nth-child(n) { grid-column: span 12; }
  }

  /* ============================================================
     Theme: AIMP Modern (Monolithic 3-Pane AIMP 6 Desktop Shell)
     - Fixed, properly aligned 58px top bar (#1F1F1F)
     - Left 300px Player/Info rail (#191919) + waveform + 2x2 KPI
     - Center Library workspace (#242424) split by 1px hairlines
     - Right 364px Playlist dock (#1E1E1E) with Top Tracks & Card
     - Distinct zebra (#242424 / #313131), unified warm palette,
       inverted official AIMP MR emblem, zero emojis.
     ============================================================ */
  body[data-theme="modern"] {
    --bg: #191919;
    --surface: #242424;
    --surface-strong: #2c2c2c;
    --border: #343434;
    --text: #ece9e4;
    --muted: #a09b93;
    --green: #c77d2c;
    --pink: #c77d2c;
    --purple: #7e4a10;
    --cyan: #e6c29e;
    --amber: #c78a3e;
    --radius: 0px;
    background: #191919;
  }
  body[data-theme="modern"] .aurora { display: none; }
  body[data-theme="modern"] .container {
    max-width: 1176px;
    margin: 36px auto 80px;
    padding: 0;
    min-height: 0;
    display: grid;
    grid-template-columns: 248px minmax(0, 1fr);
    grid-template-rows: auto 1fr auto;
    border: 1px solid #353535;
    box-shadow: 0 18px 48px rgba(0, 0, 0, 0.55);
    background: #191919;
  }
  /* Sleek flat top bar with generous vertical breathing room (zero clipping!) */
  body[data-theme="modern"] .topbar {
    grid-column: 1 / -1;
    grid-row: 1;
    background: #1f1f1f;
    border: none;
    border-bottom: 1px solid #333333;
    padding: 10px 14px;
    min-height: 56px;
    margin: 0;
    gap: 10px;
    align-items: center;
  }
  body[data-theme="modern"] .brand { gap: 11px; }
  body[data-theme="modern"] .logo-badge {
    width: 36px;
    height: 36px;
    border-radius: 50%;
    background: radial-gradient(circle at 38% 32%, #fdc334 0%, #f5a616 70%, #e08b08 100%);
    border: 2.5px solid #171717;
    color: #171717;
    box-shadow: inset 0 1px 2px rgba(255, 255, 255, 0.25), 0 1px 6px rgba(0, 0, 0, 0.5);
    font-size: 13px;
    font-weight: 900;
    letter-spacing: -0.03em;
    flex-shrink: 0;
  }
  body[data-theme="modern"] .brand-text h1 {
    background: none;
    color: #f0ede8;
    font-size: 15.5px;
    font-weight: 700;
    line-height: 1.2;
  }
  body[data-theme="modern"] .brand-text p {
    font-size: 11px;
    color: #969088;
    line-height: 1.25;
  }
  body[data-theme="modern"] .controls { gap: 8px; align-items: center; }
  body[data-theme="modern"] .segmented,
  body[data-theme="modern"] .theme-bar {
    border-radius: 0;
    background: transparent;
    border: none;
    padding: 0;
    gap: 2px;
    backdrop-filter: none;
  }
  body[data-theme="modern"] .seg-btn,
  body[data-theme="modern"] .theme-btn {
    border-radius: 0;
    font-size: 12px;
    font-weight: 500;
    padding: 7px 9px;
    color: #a09b93;
    border: none;
    border-bottom: 2px solid transparent;
    margin: 0;
  }
  body[data-theme="modern"] .seg-btn:not(.active):hover,
  body[data-theme="modern"] .theme-btn:not(.active):hover { color: #f0ede8; }
  body[data-theme="modern"] .seg-btn.active,
  body[data-theme="modern"] .theme-btn.active {
    background: transparent;
    color: #f0d7ba;
    border-bottom: 2px solid #c77d2c;
    box-shadow: none;
    font-weight: 600;
  }
  body[data-theme="modern"] .action-btn {
    border-radius: 3px;
    background: #292929;
    border: 1px solid #3c3c3c;
    color: #e6e3de;
    font-size: 12px;
    font-weight: 500;
    padding: 7px 12px;
  }
  body[data-theme="modern"] .action-btn:hover {
    background: #362a1e;
    border-color: #7e4a10;
    color: #f0d7ba;
    transform: none;
  }

  /* Left Fixed Info / Now-Playing Rail */
  body[data-theme="modern"] .hero {
    grid-column: 1;
    grid-row: 2;
    border-radius: 0;
    padding: 18px 16px;
    margin: 0;
    background: #191919;
    border: none;
    border-right: 1px solid #333333;
    box-shadow: none;
    backdrop-filter: none;
    display: flex;
    flex-direction: column;
  }
  body[data-theme="modern"] .hero-grid {
    display: flex;
    flex-direction: column;
    gap: 14px;
    align-items: stretch;
    text-align: center;
  }
  body[data-theme="modern"] .hero-grid > div:first-child {
    background: #232323;
    border: 1px solid #343434;
    padding: 22px 16px 16px;
    display: flex;
    flex-direction: column;
    align-items: center;
  }
  /* Iconic AIMP 6 thin white vertical waveform strip */
  body[data-theme="modern"] .hero-grid > div:first-child::after {
    content: "";
    display: block;
    width: 100%;
    height: 30px;
    margin-top: 16px;
    background: repeating-linear-gradient(
      90deg,
      #dad6cf 0px, #dad6cf 2px,
      transparent 2px, transparent 5px
    );
    mask-image: linear-gradient(90deg, rgba(0,0,0,0.4) 0%, #000 18%, rgba(0,0,0,0.68) 42%, #000 64%, rgba(0,0,0,0.34) 86%, rgba(0,0,0,0.18) 100%);
    -webkit-mask-image: linear-gradient(90deg, rgba(0,0,0,0.4) 0%, #000 18%, rgba(0,0,0,0.68) 42%, #000 64%, rgba(0,0,0,0.34) 86%, rgba(0,0,0,0.18) 100%);
    opacity: 0.78;
    border-top: 1px solid #333333;
    padding-top: 6px;
  }
  body[data-theme="modern"] .hero-kicker {
    border-radius: 2px;
    background: rgba(115, 65, 16, 0.4);
    border: 1px solid #7e4a10;
    color: #e6c29e;
    font-size: 10.5px;
    font-weight: 600;
    padding: 3px 8px;
    margin-bottom: 11px;
  }
  body[data-theme="modern"] .hero-title {
    font-size: 21px;
    font-weight: 700;
    line-height: 1.24;
    color: #f0ede8;
    margin-bottom: 8px;
  }
  body[data-theme="modern"] .hero-sub {
    color: #a09b93;
    font-size: 12px;
    line-height: 1.45;
  }
  body[data-theme="modern"] .kpi-grid {
    display: grid;
    grid-template-columns: 1fr 1fr;
    gap: 1px;
    background: #333333;
    border: 1px solid #333333;
  }
  body[data-theme="modern"] .kpi-card {
    border-radius: 0;
    background: #202020;
    border: none;
    padding: 13px 10px;
    text-align: center;
  }
  body[data-theme="modern"] .kpi-card:hover { transform: none; background: #2c2722; }
  body[data-theme="modern"] .kpi-val {
    background: none;
    color: #f0ede8;
    font-size: 16.5px;
    font-weight: 700;
  }
  body[data-theme="modern"] .kpi-val.accent-green { background: none; color: #e6c29e; }
  body[data-theme="modern"] .kpi-val.accent-pink { background: none; color: #d89a3e; }
  body[data-theme="modern"] .kpi-label { font-size: 10.5px; color: #9c968e; margin-top: 2px; }

  /* Monolithic Right Workspace: Center Library (2 cols) + Right Playlist Dock (364px) */
  body[data-theme="modern"] .bento {
    grid-column: 2;
    grid-row: 2;
    display: grid;
    grid-template-columns: minmax(0, 1fr) minmax(0, 1fr) 320px;
    grid-auto-rows: min-content;
    gap: 0;
    background: #242424;
    align-content: start;
  }
  body[data-theme="modern"] .bento > .card:nth-child(2) { grid-column: 1; grid-row: 1; } /* Top Artists */
  body[data-theme="modern"] .bento > .card:nth-child(3) { grid-column: 2; grid-row: 1; } /* Top Albums */
  body[data-theme="modern"] .bento > .card:nth-child(6) { grid-column: 1; grid-row: 2; } /* Genres & Formats */
  body[data-theme="modern"] .bento > .card:nth-child(5) { grid-column: 2; grid-row: 2; } /* Ratings */
  body[data-theme="modern"] .bento > .card:nth-child(7) { grid-column: 1; grid-row: 3; } /* Months */
  body[data-theme="modern"] .bento > .card:nth-child(8) { grid-column: 2; grid-row: 3; } /* Hours */
  body[data-theme="modern"] .bento > .card:nth-child(1) {
    grid-column: 3;
    grid-row: 1 / span 2;
    background: #1e1e1e;
    border-left: 1px solid #333333;
  }
  body[data-theme="modern"] .bento > .card:nth-child(4) {
    grid-column: 3;
    grid-row: 3;
    background: #1e1e1e;
    border-left: 1px solid #333333;
  }
  body[data-theme="modern"] .card {
    border-radius: 0;
    padding: 0;
    background: #242424;
    border: none;
    border-right: 1px solid #333333;
    border-bottom: 1px solid #333333;
    box-shadow: none;
    backdrop-filter: none;
    opacity: 1;
    transform: none;
    animation: none;
    min-width: 0;
    overflow: hidden;
  }
  body[data-theme="modern"] .bento > .card:nth-child(1),
  body[data-theme="modern"] .bento > .card:nth-child(4) {
    border-right: none;
  }
  body[data-theme="modern"] .card-head {
    background: #1e1e1e;
    border-bottom: 1px solid #333333;
    padding: 9px 14px;
    margin: 0;
  }
  body[data-theme="modern"] .card-title {
    font-size: 12.5px;
    font-weight: 600;
    letter-spacing: 0.01em;
    color: #ece9e4;
  }
  body[data-theme="modern"] .card-badge {
    border-radius: 0;
    background: transparent;
    border: none;
    padding: 0;
    color: #969088;
    font-size: 11px;
    font-weight: 500;
  }
  body[data-theme="modern"] .card > *:not(.card-head) {
    padding: 0;
  }
  body[data-theme="modern"] .card.share-section { gap: 0; }
  body[data-theme="modern"] .card.share-section > #share-card-host { padding: 10px; }
  body[data-theme="modern"] #months-chart-wrap,
  body[data-theme="modern"] #hours-chart-wrap { padding: 12px; }
  body[data-theme="modern"] .rating-bars { gap: 10px; padding: 14px; }

  /* Pronounced AIMP zebra stripes (#242424 / #313131) with crisp 2px bottom hairline */
  body[data-theme="modern"] .rank-list { gap: 0; border: none; border-radius: 0; }
  body[data-theme="modern"] .rank-row {
    border-radius: 0;
    padding: 7px 11px;
    gap: 9px;
    grid-template-columns: 24px 1fr auto;
    background: #242424;
    border: none;
  }
  body[data-theme="modern"] .rank-row:nth-child(even) { background: #313131; }
  body[data-theme="modern"] .bento > .card:nth-child(1) .rank-row { background: #1f1f1f; }
  body[data-theme="modern"] .bento > .card:nth-child(1) .rank-row:nth-child(even) { background: #2b2b2b; }
  body[data-theme="modern"] .rank-row:hover {
    transform: none;
    background: #3a3026 !important;
  }
  body[data-theme="modern"] .rank-bar,
  body[data-theme="modern"] .rank-bar.pink,
  body[data-theme="modern"] .rank-bar.amber {
    top: auto;
    height: 2px;
    background: #5c564e;
    opacity: 0.72;
  }
  body[data-theme="modern"] .rank-row.top-1 {
    background: rgba(115, 65, 16, 0.42) !important;
    box-shadow: inset 3px 0 0 #c77d2c;
  }
  body[data-theme="modern"] .rank-row.top-1 .rank-bar { background: #c77d2c; opacity: 0.95; }
  body[data-theme="modern"] .rank-num {
    border-radius: 0;
    width: 22px;
    height: 20px;
    background: transparent;
    color: #969088;
    font-size: 11.5px;
    font-weight: 600;
  }
  body[data-theme="modern"] .rank-row.top-1 .rank-num { background: transparent; color: #f0d7ba; font-weight: 700; }
  body[data-theme="modern"] .rank-row.top-2 .rank-num { background: transparent; color: #e2dfd9; }
  body[data-theme="modern"] .rank-row.top-3 .rank-num { background: transparent; color: #d8b58a; }
  body[data-theme="modern"] .rank-name { font-size: 12.5px; font-weight: 500; color: #f0ede8; }
  body[data-theme="modern"] .rank-row.top-1 .rank-name { color: #f5e2c4; font-weight: 600; }
  body[data-theme="modern"] .rank-sub { font-size: 11px; color: #9c968e; }
  body[data-theme="modern"] .rank-plays { font-size: 11.5px; color: #ece9e4; font-weight: 600; }
  body[data-theme="modern"] .rank-time { font-size: 10.5px; color: #969088; }

  /* Subtle AIMP 6 ratings */
  .star-dots { display: none; }
  body[data-theme="modern"] .stars:not(.muted) {
    display: inline-grid;
    grid-template-columns: repeat(5, 14px);
    align-items: center;
    justify-items: center;
    color: #ece9e4;
    font-size: 12px;
    letter-spacing: 0;
    line-height: 1;
  }
  body[data-theme="modern"] .star-dots {
    display: inline-block;
    color: #726d66;
    font-size: 12px;
    line-height: 1;
  }
  body[data-theme="modern"] .stars.muted { color: #8c867e; }
  body[data-theme="modern"] .meter-track { border-radius: 2px; background: #1a1a1a; height: 8px; border: 1px solid #303030; }
  body[data-theme="modern"] .meter-fill { border-radius: 2px; background: #a86b24; }
  body[data-theme="modern"] .meter-fill.unrated { background: #464440; }
  body[data-theme="modern"] .rating-row { grid-template-columns: 82px 1fr 76px; }
  body[data-theme="modern"] .rating-val { font-size: 11.5px; color: #a39e96; }

  /* Tree-style genres — highlight ONLY #1 active item (not every 3rd .g0!) */
  body[data-theme="modern"] .pill-wrap {
    flex-direction: column;
    gap: 0;
    margin: 0;
    padding: 0;
    border-bottom: 1px solid #333333;
  }
  body[data-theme="modern"] .genre-pill,
  body[data-theme="modern"] .genre-pill.g0,
  body[data-theme="modern"] .genre-pill.g1,
  body[data-theme="modern"] .genre-pill.g2 {
    border-radius: 0;
    justify-content: space-between;
    background: #242424;
    border: none;
    color: #d6d2cb;
    font-size: 12px;
    font-weight: 500;
    padding: 6px 12px;
  }
  body[data-theme="modern"] .genre-pill:nth-child(even) { background: #313131; }
  body[data-theme="modern"] .genre-pill:first-child {
    background: #6b4114 !important;
    color: #f3dfbe;
    font-weight: 600;
  }
  body[data-theme="modern"] .genre-pill:hover { background: #3a3026 !important; }
  body[data-theme="modern"] .genre-count { color: #a39e96; font-size: 11px; }
  body[data-theme="modern"] .genre-pill:first-child .genre-count { color: #f0d7ba; }

  /* Minimalist vertical tick waveform bars for activity charts */
  body[data-theme="modern"] .chart-bars {
    height: 132px;
    gap: 4px;
    padding: 10px 6px 4px;
    background: #1d1d1d;
    border: 1px solid #333333;
  }
  body[data-theme="modern"] .bar-stick {
    width: 6px;
    border-radius: 1px;
    background: #d8d4cd;
    opacity: 0.78;
  }
  body[data-theme="modern"] .bar-stick.green {
    width: 8px;
    background: #c77d2c;
    opacity: 0.92;
  }
  body[data-theme="modern"] .bar-lbl { font-size: 10px; color: #9c968e; }

  /* Share Card — unified warm charcoal + muted bronze palette inside 364px right dock */
  body[data-theme="modern"] .share-card {
    border-radius: 4px;
    padding: 12px;
    max-width: none;
    width: 100%;
    background: #242424;
    border: 1px solid #383838;
    box-shadow: none;
    color: #ece9e4;
    overflow: hidden;
  }
  body[data-theme="modern"] .sc-head { margin-bottom: 10px; }
  body[data-theme="modern"] .sc-brand { font-size: 12px; color: #e6c29e; letter-spacing: 0.04em; }
  body[data-theme="modern"] .sc-year {
    border-radius: 2px;
    background: #6b4114;
    border: 1px solid #8c561b;
    color: #f3dfbe;
    font-size: 10px;
    padding: 2px 6px;
  }
  body[data-theme="modern"] .sc-hero-stat {
    border-radius: 2px;
    padding: 10px 12px;
    margin-bottom: 12px;
    background: #1b1b1b;
    border: 1px solid #333333;
  }
  body[data-theme="modern"] .sc-hero-lbl { color: #a09b93; font-size: 10.5px; }
  body[data-theme="modern"] .sc-hero-val { color: #f2efe9; font-size: 20px; }
  body[data-theme="modern"] .sc-cols { grid-template-columns: minmax(0, 1fr) minmax(0, 1fr); gap: 10px; margin-bottom: 12px; }
  body[data-theme="modern"] .sc-col h4 { color: #a09b93; font-size: 10px; }
  body[data-theme="modern"] .sc-list { color: #ece9e4; font-size: 11px; gap: 4px; }
  body[data-theme="modern"] .sc-list span { color: #d89a3e; }
  body[data-theme="modern"] .sc-foot {
    color: #a09b93;
    border-top-color: #353535;
    font-size: 10.5px;
    padding-top: 8px;
    gap: 6px;
  }
  body[data-theme="modern"] .empty-note { border-radius: 0; background: #1d1d1d; border-color: #353535; color: #a09b93; font-size: 12px; }
  body[data-theme="modern"] .footer-meta {
    grid-column: 1 / -1;
    grid-row: 3;
    margin: 0;
    padding: 9px 16px;
    background: #1a1a1a;
    border-top: 1px solid #303030;
    text-align: right;
    font-size: 11px;
    color: #8c867e;
  }
  @media (max-width: 1180px) {
    body[data-theme="modern"] .container { grid-template-columns: 1fr; }
    body[data-theme="modern"] .hero { grid-column: 1; grid-row: 2; border-right: none; border-bottom: 1px solid #333333; }
    body[data-theme="modern"] .bento { grid-column: 1; grid-row: 3; grid-template-columns: 1fr 1fr; }
    body[data-theme="modern"] .bento > .card:nth-child(n) { grid-column: auto !important; grid-row: auto !important; }
    body[data-theme="modern"] .footer-meta { grid-row: 4; }
  }
  @media (max-width: 780px) {
    body[data-theme="modern"] .bento { grid-template-columns: 1fr; }
  }

  /* ============================================================
     Theme: Light (Daylight twin of Dark / original Wrapped)
     Pastel aurora blobs, frosted white glass cards, rounded
     pills, vibrant Wrapped gradients, emojis enabled.
     ============================================================ */
  body[data-theme="light"] {
    --bg: #f4f6fc;
    --surface: rgba(255, 255, 255, 0.78);
    --surface-strong: rgba(255, 255, 255, 0.94);
    --border: rgba(20, 26, 48, 0.09);
    --text: #14182b;
    --muted: #5a637e;
    --green: #10b981;
    --pink: #ec4899;
    --purple: #7c3aed;
    --cyan: #0891b2;
    --amber: #f59e0b;
    --radius: 22px;
    background: var(--bg);
    color: var(--text);
  }
  body[data-theme="light"] .aurora { display: block; }
  body[data-theme="light"] .blob { opacity: 0.22; filter: blur(115px); }
  body[data-theme="light"] .blob-1 { background: #ff5ca8; }
  body[data-theme="light"] .blob-2 { background: #a78bfa; }
  body[data-theme="light"] .blob-3 { background: #34d399; opacity: 0.24; }
  body[data-theme="light"] .blob-4 { background: #38bdf8; opacity: 0.22; }
  body[data-theme="light"] .logo-badge {
    width: 48px;
    height: 48px;
    border-radius: 15px;
    background: linear-gradient(135deg, #1ed760, #00c2ff, #ff2e93);
    border: none;
    color: #0b1020;
    box-shadow: 0 10px 26px rgba(16, 185, 129, 0.25);
    font-size: 19px;
    font-weight: 900;
  }
  body[data-theme="light"] .brand-text h1 {
    background: linear-gradient(90deg, #111827 0%, #5b21b6 60%, #059669 100%);
    -webkit-background-clip: text;
    background-clip: text;
    color: transparent;
  }
  body[data-theme="light"] .segmented,
  body[data-theme="light"] .theme-bar {
    background: rgba(255, 255, 255, 0.72);
    border: 1px solid rgba(20, 26, 48, 0.1);
    box-shadow: 0 4px 16px rgba(15, 23, 42, 0.06);
  }
  body[data-theme="light"] .seg-btn,
  body[data-theme="light"] .theme-btn { color: #525c78; }
  body[data-theme="light"] .seg-btn:not(.active):hover,
  body[data-theme="light"] .theme-btn:not(.active):hover { color: #111827; }
  body[data-theme="light"] .seg-btn.active {
    background: linear-gradient(135deg, #10b981, #06b6d4);
    color: #ffffff;
    box-shadow: 0 6px 18px rgba(16, 185, 129, 0.3);
  }
  body[data-theme="light"] .theme-btn.active {
    background: rgba(20, 26, 48, 0.1);
    color: #111827;
  }
  body[data-theme="light"] .action-btn {
    background: rgba(255, 255, 255, 0.8);
    border: 1px solid rgba(20, 26, 48, 0.1);
    color: #14182b;
    box-shadow: 0 4px 14px rgba(15, 23, 42, 0.05);
  }
  body[data-theme="light"] .action-btn:hover {
    background: #ffffff;
    border-color: rgba(16, 185, 129, 0.4);
  }
  body[data-theme="light"] .hero {
    background: linear-gradient(135deg, rgba(139, 92, 246, 0.14), rgba(255, 46, 147, 0.10) 52%, rgba(30, 215, 96, 0.14));
    border: 1px solid rgba(255, 255, 255, 0.85);
    box-shadow: 0 22px 60px rgba(30, 41, 80, 0.10);
  }
  body[data-theme="light"] .hero-kicker {
    background: rgba(255, 255, 255, 0.72);
    border: 1px solid rgba(16, 185, 129, 0.35);
    color: #059669;
  }
  body[data-theme="light"] .hero-title { color: #111827; }
  body[data-theme="light"] .hero-sub { color: #434d68; }
  body[data-theme="light"] .kpi-card {
    background: rgba(255, 255, 255, 0.78);
    border: 1px solid rgba(20, 26, 48, 0.08);
    box-shadow: 0 6px 20px rgba(30, 41, 80, 0.05);
  }
  body[data-theme="light"] .kpi-card:hover { border-color: rgba(124, 58, 237, 0.28); }
  body[data-theme="light"] .kpi-val {
    background: linear-gradient(90deg, #111827, #4c1d95);
    -webkit-background-clip: text;
    background-clip: text;
    color: transparent;
  }
  body[data-theme="light"] .kpi-val.accent-green {
    background: linear-gradient(90deg, #059669, #0891b2);
    -webkit-background-clip: text;
    background-clip: text;
  }
  body[data-theme="light"] .kpi-val.accent-pink {
    background: linear-gradient(90deg, #db2777, #ea580c);
    -webkit-background-clip: text;
    background-clip: text;
  }
  body[data-theme="light"] .card {
    background: rgba(255, 255, 255, 0.78);
    border: 1px solid rgba(255, 255, 255, 0.85);
    box-shadow: 0 14px 36px rgba(30, 41, 80, 0.08);
  }
  body[data-theme="light"] .card-badge {
    background: rgba(20, 26, 48, 0.06);
    color: #525c78;
  }
  body[data-theme="light"] .rank-row {
    background: rgba(20, 26, 48, 0.03);
    border: 1px solid rgba(20, 26, 48, 0.05);
  }
  body[data-theme="light"] .rank-row:hover {
    background: rgba(255, 255, 255, 0.92);
  }
  body[data-theme="light"] .rank-bar {
    background: linear-gradient(90deg, rgba(16, 185, 129, 0.16), rgba(6, 182, 212, 0.06));
  }
  body[data-theme="light"] .rank-bar.pink {
    background: linear-gradient(90deg, rgba(236, 72, 153, 0.16), rgba(124, 58, 237, 0.06));
  }
  body[data-theme="light"] .rank-bar.amber {
    background: linear-gradient(90deg, rgba(245, 158, 11, 0.18), rgba(236, 72, 153, 0.06));
  }
  body[data-theme="light"] .rank-num { background: rgba(20, 26, 48, 0.07); color: #525c78; }
  body[data-theme="light"] .rank-plays { color: #111827; }
  body[data-theme="light"] .meter-track { background: rgba(20, 26, 48, 0.08); }
  body[data-theme="light"] .meter-fill { background: linear-gradient(90deg, #f59e0b, #ec4899); }
  body[data-theme="light"] .meter-fill.unrated { background: rgba(90, 99, 126, 0.28); }
  body[data-theme="light"] .genre-pill {
    background: rgba(255, 255, 255, 0.72);
    border: 1px solid rgba(20, 26, 48, 0.09);
    color: #14182b;
  }
  body[data-theme="light"] .genre-pill.g0 {
    background: linear-gradient(135deg, rgba(16, 185, 129, 0.18), rgba(6, 182, 212, 0.14));
    border-color: rgba(16, 185, 129, 0.4);
  }
  body[data-theme="light"] .genre-pill.g1 {
    background: linear-gradient(135deg, rgba(236, 72, 153, 0.18), rgba(124, 58, 237, 0.14));
    border-color: rgba(236, 72, 153, 0.36);
  }
  body[data-theme="light"] .genre-pill.g2 {
    background: linear-gradient(135deg, rgba(6, 182, 212, 0.18), rgba(124, 58, 237, 0.14));
    border-color: rgba(6, 182, 212, 0.38);
  }
  body[data-theme="light"] .share-card {
    background:
      radial-gradient(circle at 12% 10%, rgba(16, 185, 129, 0.24), transparent 46%),
      radial-gradient(circle at 88% 18%, rgba(236, 72, 153, 0.24), transparent 48%),
      radial-gradient(circle at 50% 92%, rgba(6, 182, 212, 0.22), transparent 52%),
      #ffffff;
    border: 1px solid rgba(20, 26, 48, 0.12);
    box-shadow: 0 22px 54px rgba(30, 41, 80, 0.16);
    color: #14182b;
  }
  body[data-theme="light"] .sc-year { background: rgba(20, 26, 48, 0.08); color: #14182b; }
  body[data-theme="light"] .sc-hero-stat { background: rgba(255, 255, 255, 0.72); border-color: rgba(20, 26, 48, 0.08); }
  body[data-theme="light"] .sc-hero-lbl,
  body[data-theme="light"] .sc-col h4,
  body[data-theme="light"] .sc-foot { color: #525c78; border-top-color: rgba(20, 26, 48, 0.1); }
  body[data-theme="light"] .sc-hero-val { color: #059669; }
  body[data-theme="light"] .sc-list span { color: #db2777; }
  body[data-theme="light"] .empty-note { background: rgba(255, 255, 255, 0.65); border-color: rgba(20, 26, 48, 0.14); color: #5a637e; }

  /* Hide decorative emojis in AIMP-native themes (keep them only in Wrapped) */
  body[data-theme="classic"] .em,
  body[data-theme="modern"] .em {
    display: none !important;
  }

  /* Classic: exact AIMP zebra stripes (#252525 / #282828) too, subtle bottom hairline bar */
  body[data-theme="classic"] .rank-row {
    background: #222222;
    border-bottom: none;
  }
  body[data-theme="classic"] .rank-row:nth-child(even) {
    background: #2e2e2e;
  }
  body[data-theme="classic"] .rank-bar,
  body[data-theme="classic"] .rank-bar.pink,
  body[data-theme="classic"] .rank-bar.amber {
    top: auto;
    height: 2px;
    background: #6c6c6c;
    border-right: none;
  }
  body[data-theme="classic"] .rank-row.top-1 .rank-bar {
    background: #f5c542;
  }
  body[data-theme="classic"] .rank-row:hover {
    background: #3a2a16 !important;
  }
  body[data-theme="classic"] .card {
    min-width: 0;
    overflow: hidden;
  }
  body[data-theme="classic"] .sc-cols {
    grid-template-columns: minmax(0, 1fr) minmax(0, 1fr);
  }
  .no-em { display: none; }
  body[data-theme="classic"] .no-em,
  body[data-theme="modern"] .no-em {
    display: inline;
    opacity: 0.72;
  }
  /* ============================================================
     Seasonal Micro-Snow (Dec 20 - Jan 10 only, toggleable)
     ============================================================ */
  #snow-canvas {
    position: fixed;
    inset: 0;
    width: 100%;
    height: 100%;
    pointer-events: none;
    z-index: 999;
    display: none;
  }
  body.snow-on #snow-canvas { display: block; }
  .snow-btn { display: none; }
  body.ny-season .snow-btn { display: inline-flex; }
  .snow-btn.active {
    border-color: rgba(160, 216, 255, 0.45);
  }
  body[data-theme="modern"] .snow-btn.active {
    border-color: #7e4a10;
    color: #f0d7ba;
  }
  body[data-theme="classic"] .snow-btn.active {
    border-color: #c79a2e;
    color: #f5d89e;
  }
</style>
</head>
<body>
<canvas id="snow-canvas" aria-hidden="true"></canvas>
<div class="aurora">
  <div class="blob blob-1"></div>
  <div class="blob blob-2"></div>
  <div class="blob blob-3"></div>
  <div class="blob blob-4"></div>
</div>

<div class="container">
  <header class="topbar">
    <div class="brand">
      <div class="logo-badge">MR</div>
      <div class="brand-text">
        <h1>AIMP Music Recap</h1>
        <p id="source-line">...</p>
      </div>
    </div>
    <div class="controls">
      <div class="theme-bar" id="theme-bar" role="group" aria-label="Theme">
        <button class="theme-btn active" id="th-wrapped" onclick="setTheme('wrapped')">Dark</button>
        <button class="theme-btn" id="th-light" onclick="setTheme('light')">Light</button>
        <button class="theme-btn" id="th-modern" onclick="setTheme('modern')">Modern</button>
        <button class="theme-btn" id="th-classic" onclick="setTheme('classic')">Classic</button>
      </div>
      <div class="segmented" role="tablist">
        <button class="seg-btn active" id="btn-all" onclick="setPeriod('allTime')">All Time</button>
        <button class="seg-btn" id="btn-year" onclick="setPeriod('thisYear')">This Year</button>
      </div>
      <button class="action-btn" id="btn-lang" onclick="toggleLang()" title="Language / Язык">EN</button>
      <button class="action-btn snow-btn" id="btn-snow" onclick="toggleSnow()"><span class="em">❄ </span>Snow</button>
      <button class="action-btn" id="btn-png" onclick="downloadSharePng()"><span class="em">⬇ </span><span id="lbl-png">Save PNG</span></button>
    </div>
  </header>

  <section class="hero">
    <div class="hero-grid">
      <div>
        <div class="hero-kicker" id="hero-kicker">...</div>
        <div class="hero-title" id="hero-headline">...</div>
        <p class="hero-sub" id="hero-sub"></p>
      </div>
      <div class="kpi-grid">
        <div class="kpi-card">
          <div class="kpi-val accent-green" id="kpi-time">0</div>
          <div class="kpi-label" id="lbl-kpi-time">Listening time</div>
        </div>
        <div class="kpi-card">
          <div class="kpi-val accent-pink" id="kpi-plays">0</div>
          <div class="kpi-label" id="lbl-kpi-plays">Total plays</div>
        </div>
        <div class="kpi-card">
          <div class="kpi-val" id="kpi-artists">0</div>
          <div class="kpi-label" id="lbl-kpi-artists">Artists</div>
        </div>
        <div class="kpi-card">
          <div class="kpi-val" id="kpi-tracks">0</div>
          <div class="kpi-label" id="lbl-kpi-tracks">Unique tracks</div>
        </div>
      </div>
    </div>
  </section>

  <main class="bento">
    <section class="card span-6">
      <div class="card-head">
        <div class="card-title"><span class="em">🔥 </span><span id="ttl-tracks">Top Tracks</span></div>
        <span class="card-badge" id="badge-tracks">TOP 10</span>
      </div>
      <div class="rank-list" id="top-tracks-list"></div>
    </section>

    <section class="card span-6">
      <div class="card-head">
        <div class="card-title"><span class="em">🎤 </span><span id="ttl-artists">Top Artists</span></div>
        <span class="card-badge" id="badge-artists">TOP 10</span>
      </div>
      <div class="rank-list" id="top-artists-list"></div>
    </section>

    <section class="card span-7">
      <div class="card-head">
        <div class="card-title"><span class="em">💿 </span><span id="ttl-albums">Top Albums</span></div>
        <span class="card-badge" id="badge-albums">By play count</span>
      </div>
      <div class="rank-list" id="top-albums-list"></div>
    </section>

    <section class="card span-5 share-section">
      <div class="card-head" style="width:100%; margin-bottom:4px;">
        <div class="card-title"><span class="em">🪪 </span><span id="ttl-card">Share Card</span></div>
        <span class="card-badge" id="sc-badge-period">All Time</span>
      </div>
      <div id="share-card-host" style="width:100%; display:flex; justify-content:center;"></div>
    </section>

    <section class="card span-6">
      <div class="card-head">
        <div class="card-title"><span class="em">⭐ </span><span id="ttl-ratings">Ratings Distribution</span></div>
        <span class="card-badge" id="badge-rated">0</span>
      </div>
      <div class="rating-bars" id="ratings-list"></div>
    </section>

    <section class="card span-6">
      <div class="card-head">
        <div class="card-title"><span class="em">🎧 </span><span id="ttl-genres">Genres & Formats</span></div>
        <span class="card-badge" id="badge-avg-dur">Avg track: 0:00</span>
      </div>
      <div class="pill-wrap" id="genres-list"></div>
      <div class="rank-list" id="formats-list"></div>
    </section>

    <section class="card span-6">
      <div class="card-head">
        <div class="card-title"><span class="em">📅 </span><span id="ttl-months">Monthly Activity</span></div>
        <span class="card-badge" id="badge-log-events">Plugin log</span>
      </div>
      <div id="months-chart-wrap"></div>
    </section>

    <section class="card span-6">
      <div class="card-head">
        <div class="card-title"><span class="em">🕒 </span><span id="ttl-hours">Daily Rhythm (by Hour)</span></div>
        <span class="card-badge">00:00 – 23:00</span>
      </div>
      <div id="hours-chart-wrap"></div>
    </section>
  </main>

  <footer class="footer-meta" id="footer-meta"></footer>
</div>

<script id="wrapped-data" type="application/json">)HTML";

    html += jsonData;

    html += R"HTML(</script>
<script>
const DATA = JSON.parse(document.getElementById('wrapped-data').textContent);
const VALID_THEMES = ['wrapped', 'classic', 'modern', 'light'];
let currentPeriod = 'allTime';
let currentLang = (DATA.lang === 'en') ? 'en' : 'ru';
let currentTheme = (() => {
  try {
    const saved = localStorage.getItem('aimp_wrapped_theme');
    return VALID_THEMES.includes(saved) ? saved : 'wrapped';
  } catch (e) {
    return 'wrapped';
  }
})();

const I18N = {
  ru: {
    locale: 'ru-RU',
    pageTitle: 'AIMP Music Recap — Музыкальные итоги',
    allTime: 'За всё время',
    thisYear: y => `Этот год (${y})`,
    allTimeShort: 'ALL TIME',
    savePng: 'Сохранить PNG',
    snowOn: 'Снег: вкл',
    snowOff: 'Снег: выкл',
    snowTip: 'Новогодний снег (20 дек – 10 янв)',
    kpiTime: 'Время прослушивания',
    kpiPlays: 'Всего прослушиваний',
    kpiArtists: 'Исполнителей',
    kpiTracks: 'Уникальных треков',
    ttlTracks: 'Топ треков',
    ttlArtists: 'Топ исполнителей',
    ttlAlbums: 'Топ альбомов',
    badgeAlbums: 'По числу запусков',
    ttlCard: 'Карточка для скриншота',
    ttlRatings: 'Распределение по оценкам',
    ttlGenres: 'Жанры и форматы',
    ttlMonths: 'Активность по месяцам',
    ttlHours: 'Суточный ритм (по часам)',
    sourcesPrefix: 'Источники: ',
    srcLib: n => `Фонотека AIMP (${n} треков)`,
    srcLog: n => `Лог прослушиваний (${n} событий)`,
    srcEmpty: 'Локальный лог (фоновый сбор начат)',
    heroKickerYear: y => `Итоги ${y} года`,
    heroKickerAll: 'Итоги за всё время',
    heroTopArtist: a => `${a} — ваш главный звук`,
    heroDefault: 'Ваша музыкальная история в AIMP',
    heroSubPlays: (dur, days, lib) => `Вы прослушали ${dur} музыки (это около ${days} суток непрерывного звука) — ${lib} треков в выборке.`,
    heroSubFallback: lib => `В фонотеке найдено ${lib} треков. Счётчик запусков в базе пока 0 — ниже показан срез фонотеки и оценок, а новые прослушивания уже пишутся в лог.`,
    heroSubEmpty: lib => `В фонотеке найдено ${lib} треков. Начинайте слушать — плагин уже записывает каждое прослушивание с точными датами!`,
    avgTrack: mmss => `Ср. трек: ${mmss}`,
    ratedBadge: (r, t) => `${r} оценено из ${t}`,
    unrated: 'Без оценки',
    emptyList: 'Пока недостаточно прослушиваний за этот период. Включите музыку в AIMP — статистика начнёт копиться автоматически!',
    emptyGenres: 'Жанры появятся после прослушивания треков с заполненным тегом Genre.',
    emptyMonths: 'График по месяцам строится по точному локальному логу плагина. Как только треки завершатся или переключатся после 15+ сек, здесь появятся столбцы по месяцам.',
    emptyHours: 'Суточный ритм пока пуст — плагин записывает время каждого прослушивания в фоновом режиме.',
    logEventsBadge: n => n > 0 ? `${n} событий в логе` : 'Сбор лога активен',
    months: ['Янв','Фев','Мар','Апр','Май','Июн','Июл','Авг','Сен','Окт','Ноя','Дек'],
    monthTip: (m, v) => `${m}: ${v} прослушиваний`,
    artistsSub: n => `${n} треков в фонотеке`,
    formatsSub: n => `${n} файлов в фонотеке`,
    tracksShort: n => `${n} трек.`,
    playsShort: n => `${n} зап.`,
    playsPrefix: 'зап.: ',
    scTopGenreFallback: 'Разная музыка',
    scNoData: 'Пока нет данных',
    scArtist1: 'Артист #1',
    scTopArtists: 'Топ исполнителей',
    scTopTracks: 'Топ треков',
    pngArtist1: 'АРТИСТ #1',
    pngTopArtists: 'ТОП ИСПОЛНИТЕЛЕЙ',
    pngTopTracks: 'ТОП ТРЕКОВ',
    pngTime: 'ВРЕМЯ',
    pngPlays: 'ПРОСЛУШИВАНИЙ',
    pngTopGenre: 'ТОП ЖАНР',
    footer: iso => `Сгенерировано плагином AIMP Music Recap • ${iso}`,
    fmtDur: sec => {
      sec = Math.max(0, Math.round(sec));
      const h = Math.floor(sec / 3600);
      const m = Math.floor((sec % 3600) / 60);
      if (h > 0) return `${h.toLocaleString('ru-RU')} ч ${m} мин`;
      return `${m} мин`;
    },
    fmtPlays: n => {
      const mod10 = n % 10, mod100 = n % 100;
      if (mod10 === 1 && mod100 !== 11) return `${n} запуск`;
      if (mod10 >= 2 && mod10 <= 4 && (mod100 < 10 || mod100 >= 20)) return `${n} запуска`;
      return `${n} запусков`;
    }
  },
  en: {
    locale: 'en-US',
    pageTitle: 'AIMP Music Recap — Listening Summary',
    allTime: 'All Time',
    thisYear: y => `This Year (${y})`,
    allTimeShort: 'ALL TIME',
    savePng: 'Save PNG',
    snowOn: 'Snow: On',
    snowOff: 'Snow: Off',
    snowTip: 'Holiday snow (Dec 20 – Jan 10)',
    kpiTime: 'Listening time',
    kpiPlays: 'Total plays',
    kpiArtists: 'Artists',
    kpiTracks: 'Unique tracks',
    ttlTracks: 'Top Tracks',
    ttlArtists: 'Top Artists',
    ttlAlbums: 'Top Albums',
    badgeAlbums: 'By play count',
    ttlCard: 'Share Card',
    ttlRatings: 'Ratings Distribution',
    ttlGenres: 'Genres & Formats',
    ttlMonths: 'Monthly Activity',
    ttlHours: 'Daily Rhythm (by Hour)',
    sourcesPrefix: 'Sources: ',
    srcLib: n => `AIMP Library (${n} tracks)`,
    srcLog: n => `Play log (${n} events)`,
    srcEmpty: 'Local log (background tracking active)',
    heroKickerYear: y => `${y} Year in Review`,
    heroKickerAll: 'All-Time Summary',
    heroTopArtist: a => `${a} — your top sound`,
    heroDefault: 'Your AIMP listening history',
    heroSubPlays: (dur, days, lib) => `You listened to ${dur} of music (about ${days} days of non-stop audio) across ${lib} tracks.`,
    heroSubFallback: lib => `Found ${lib} tracks in your library. Play counts are still 0 — showing your library & ratings snapshot while new plays are being logged.`,
    heroSubEmpty: lib => `Found ${lib} tracks in your library. Start playing music — the plugin automatically logs every track with exact timestamps!`,
    avgTrack: mmss => `Avg track: ${mmss}`,
    ratedBadge: (r, t) => `${r} rated of ${t}`,
    unrated: 'Unrated',
    emptyList: 'Not enough plays for this period yet. Play some music in AIMP — stats will populate automatically!',
    emptyGenres: 'Genres will appear once you play tracks with a Genre tag.',
    emptyMonths: 'Monthly activity is built from the plugin\'s timestamped local log. Plays will appear here as tracks finish or switch after 15+ sec.',
    emptyHours: 'Hourly rhythm is empty so far — the plugin records timestamps in the background as you listen.',
    logEventsBadge: n => n > 0 ? `${n} logged events` : 'Log tracking active',
    months: ['Jan','Feb','Mar','Apr','May','Jun','Jul','Aug','Sep','Oct','Nov','Dec'],
    monthTip: (m, v) => `${m}: ${v} plays`,
    artistsSub: n => n === 1 ? '1 track in library' : `${n} tracks in library`,
    formatsSub: n => n === 1 ? '1 file in library' : `${n} files in library`,
    tracksShort: n => n === 1 ? '1 track' : `${n} tracks`,
    playsShort: n => n === 1 ? '1 play' : `${n} plays`,
    playsPrefix: 'plays: ',
    scTopGenreFallback: 'Various',
    scNoData: 'No data yet',
    scArtist1: 'Artist #1',
    scTopArtists: 'Top Artists',
    scTopTracks: 'Top Tracks',
    pngArtist1: 'ARTIST #1',
    pngTopArtists: 'TOP ARTISTS',
    pngTopTracks: 'TOP TRACKS',
    pngTime: 'TIME',
    pngPlays: 'PLAYS',
    pngTopGenre: 'TOP GENRE',
    footer: iso => `Generated by AIMP Music Recap • ${iso}`,
    fmtDur: sec => {
      sec = Math.max(0, Math.round(sec));
      const h = Math.floor(sec / 3600);
      const m = Math.floor((sec % 3600) / 60);
      if (h > 0) return `${h.toLocaleString('en-US')}h ${m}m`;
      return `${m}m`;
    },
    fmtPlays: n => n === 1 ? '1 play' : `${n} plays`
  }
};

function T() {
  return I18N[currentLang] || I18N.en;
}

function applyTheme(theme) {
  currentTheme = VALID_THEMES.includes(theme) ? theme : 'wrapped';
  document.body.setAttribute('data-theme', currentTheme);
  VALID_THEMES.forEach(t => {
    const el = document.getElementById('th-' + t);
    if (el) el.classList.toggle('active', t === currentTheme);
  });
}

function setTheme(theme) {
  applyTheme(theme);
  try { localStorage.setItem('aimp_wrapped_theme', currentTheme); } catch (e) {}
}

function toggleLang() {
  currentLang = (currentLang === 'ru') ? 'en' : 'ru';
  updateSnowUi();
  render();
}

function esc(s) {
  return String(s ?? '').replace(/[&<>"']/g, c => ({'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;',"'":'&#39;'}[c]));
}

function fmtDurationLong(sec) {
  return T().fmtDur(sec);
}

function fmtMMSS(sec) {
  sec = Math.max(0, Math.round(sec));
  const m = Math.floor(sec / 60);
  const s = sec % 60;
  return `${m}:${String(s).padStart(2, '0')}`;
}

function fmtPlays(n) {
  return T().fmtPlays(n);
}

function buildSourceLine() {
  const t = T();
  const parts = [];
  if (typeof DATA.sdkLoadedTracks === 'number' && DATA.sdkLoadedTracks > 0) {
    parts.push(t.srcLib(DATA.sdkLoadedTracks.toLocaleString(t.locale)));
  } else if (DATA.sdkError) {
    parts.push(DATA.sdkError);
  }
  if (typeof DATA.logLoadedEvents === 'number' && DATA.logLoadedEvents > 0) {
    parts.push(t.srcLog(DATA.logLoadedEvents.toLocaleString(t.locale)));
  }
  if (!parts.length) {
    return t.sourcesPrefix + (DATA.dataSourceSummary || t.srcEmpty);
  }
  return t.sourcesPrefix + parts.join(' + ');
}

function buildShareCardHtml(p, periodLabel) {
  const t = T();
  const topA = (p.topArtists || []).slice(0, 5);
  const topT = (p.topTracks || []).slice(0, 5);
  const topGenre = (p.topGenres && p.topGenres.length) ? p.topGenres[0].name : t.scTopGenreFallback;
  const topArtist = topA.length ? topA[0].name : '—';

  const aItems = topA.length
    ? topA.map((x, i) => `<li><span>${i+1}</span>${esc(x.name)}</li>`).join('')
    : `<li style="opacity:.6">${esc(t.scNoData)}</li>`;
  const tItems = topT.length
    ? topT.map((x, i) => `<li><span>${i+1}</span>${esc(x.name)}</li>`).join('')
    : `<li style="opacity:.6">${esc(t.scNoData)}</li>`;

  return `
    <div class="share-card" id="active-share-card">
      <div class="sc-head">
        <div class="sc-brand">AIMP MUSIC RECAP</div>
        <div class="sc-year">${esc(periodLabel)}</div>
      </div>
      <div class="sc-hero-stat">
        <div class="sc-hero-lbl">${esc(t.scArtist1)}</div>
        <div class="sc-hero-val">${esc(topArtist)}</div>
      </div>
      <div class="sc-cols">
        <div class="sc-col">
          <h4>${esc(t.scTopArtists)}</h4>
          <ul class="sc-list">${aItems}</ul>
        </div>
        <div class="sc-col">
          <h4>${esc(t.scTopTracks)}</h4>
          <ul class="sc-list">${tItems}</ul>
        </div>
      </div>
      <div class="sc-foot">
        <span><span class="em">⏱ </span>${esc(fmtDurationLong(p.totalSeconds))}</span>
        <span><span class="em">▶ </span><span class="no-em">${esc(t.playsPrefix)}</span>${Number(p.totalPlays).toLocaleString(t.locale)}</span>
        <span><span class="em">🎵 </span>${esc(topGenre)}</span>
      </div>
    </div>
  `;
}

function renderRankList(elId, items, barClass, maxItems, mode) {
  const t = T();
  const el = document.getElementById(elId);
  const list = (items || []).slice(0, maxItems);
  if (!list.length) {
    el.innerHTML = `<div class="empty-note">${esc(t.emptyList)}</div>`;
    return;
  }
  const maxVal = Math.max(...list.map(x => (x.plays > 0 ? x.plays : x.tracks) || 1), 1);
  el.innerHTML = list.map((it, idx) => {
    const val = (it.plays > 0 ? it.plays : it.tracks);
    const pct = Math.max(6, Math.round((val / maxVal) * 100));
    const topCls = idx === 0 ? 'top-1' : idx === 1 ? 'top-2' : idx === 2 ? 'top-3' : '';
    const starBadge = it.mark > 0 ? ` · ${'★'.repeat(it.mark)}` : '';
    let sub = it.subtitle || '';
    if (mode === 'tracks' && it.extra) sub = sub ? `${sub} — ${it.extra}` : it.extra;
    if (mode === 'artists') sub = t.artistsSub(it.tracks);
    if (mode === 'formats') sub = t.formatsSub(it.tracks);
    const rightMain = (it.plays > 0)
      ? fmtPlays(it.plays)
      : (mode === 'tracks' ? (it.mark > 0 ? `${it.mark} ★` : fmtMMSS(it.seconds)) : t.tracksShort(it.tracks));
    const rightSub = it.seconds > 0 ? fmtDurationLong(it.seconds) : '';
    return `
      <div class="rank-row ${topCls}">
        <div class="rank-bar ${barClass}" style="width:${pct}%"></div>
        <div class="rank-num">${idx + 1}</div>
        <div class="rank-info">
          <div class="rank-name">${esc(it.name)}</div>
          <div class="rank-sub">${esc(sub)}${esc(starBadge)}</div>
        </div>
        <div class="rank-meta">
          <div class="rank-plays">${esc(rightMain)}</div>
          <div class="rank-time">${esc(rightSub)}</div>
        </div>
      </div>
    `;
  }).join('');
}

function renderRatings(p) {
  const t = T();
  const counts = p.ratingCounts || [0,0,0,0,0,0];
  const total = counts.reduce((a, b) => a + b, 0) || 1;
  document.getElementById('badge-rated').textContent = t.ratedBadge(p.ratedTracks, p.libraryTotalTracks);
  const order = [5, 4, 3, 2, 1, 0];
  document.getElementById('ratings-list').innerHTML = order.map(star => {
    const cnt = counts[star] || 0;
    const pct = Math.round((cnt / total) * 100);
    const label = star > 0
      ? Array.from({length: 5}, (_, i) => i < star ? '<span class="sg-on">★</span>' : '<span class="star-dots">•</span>').join('')
      : esc(t.unrated);
    const cls = star > 0 ? 'stars' : 'stars muted';
    const fillCls = star > 0 ? 'meter-fill' : 'meter-fill unrated';
    return `
      <div class="rating-row">
        <div class="${cls}">${label}</div>
        <div class="meter-track"><div class="${fillCls}" style="width:${pct}%"></div></div>
        <div class="rating-val">${cnt} (${pct}%)</div>
      </div>
    `;
  }).join('');
}

function renderGenresAndFormats(p) {
  const t = T();
  const genres = p.topGenres || [];
  const gEl = document.getElementById('genres-list');
  if (genres.length) {
    gEl.innerHTML = genres.map((g, i) => `
      <div class="genre-pill g${i % 3}">
        <span>${esc(g.name)}</span>
        <span class="genre-count">${g.plays > 0 ? g.plays : g.tracks}</span>
      </div>
    `).join('');
  } else {
    gEl.innerHTML = `<div class="empty-note" style="width:100%">${esc(t.emptyGenres)}</div>`;
  }
  renderRankList('formats-list', p.topFormats, 'amber', 6, 'formats');
}

function renderCharts(p) {
  const t = T();
  const mNames = t.months;
  const mPlays = p.monthlyPlays || Array(12).fill(0);
  const hPlays = p.hourlyPlays || Array(24).fill(0);
  document.getElementById('badge-log-events').textContent = t.logEventsBadge(p.logEventsCount);

  const mWrap = document.getElementById('months-chart-wrap');
  if (p.logEventsCount === 0) {
    mWrap.innerHTML = `<div class="empty-note">${esc(t.emptyMonths)}</div>`;
  } else {
    const maxM = Math.max(...mPlays, 1);
    mWrap.innerHTML = `<div class="chart-bars months">` + mPlays.map((v, i) => {
      const h = v > 0 ? Math.max(10, Math.round((v / maxM) * 100)) : 4;
      return `<div class="bar-col" title="${esc(t.monthTip(mNames[i], v))}"><div class="bar-stick green" style="height:${h}%"></div><div class="bar-lbl">${mNames[i]}</div></div>`;
    }).join('') + `</div>`;
  }

  const hWrap = document.getElementById('hours-chart-wrap');
  if (p.logEventsCount === 0) {
    hWrap.innerHTML = `<div class="empty-note">${esc(t.emptyHours)}</div>`;
  } else {
    const maxH = Math.max(...hPlays, 1);
    hWrap.innerHTML = `<div class="chart-bars hours">` + hPlays.map((v, i) => {
      const h = v > 0 ? Math.max(10, Math.round((v / maxH) * 100)) : 4;
      const lbl = (i % 3 === 0) ? String(i).padStart(2, '0') : '';
      return `<div class="bar-col" title="${String(i).padStart(2,'0')}:00 — ${v}"><div class="bar-stick" style="height:${h}%"></div><div class="bar-lbl">${lbl}</div></div>`;
    }).join('') + `</div>`;
  }
}

function render() {
  const t = T();
  const p = DATA[currentPeriod];
  const isYear = currentPeriod === 'thisYear';
  const periodTitle = isYear ? t.thisYear(DATA.currentYear) : t.allTime;
  const periodShort = isYear ? `${DATA.currentYear}` : t.allTimeShort;

  document.documentElement.lang = currentLang;
  document.title = t.pageTitle;
  document.getElementById('btn-lang').textContent = currentLang.toUpperCase();

  document.getElementById('btn-all').textContent = t.allTime;
  document.getElementById('btn-all').classList.toggle('active', !isYear);
  document.getElementById('btn-year').classList.toggle('active', isYear);
  document.getElementById('btn-year').textContent = t.thisYear(DATA.currentYear);

  document.getElementById('lbl-png').textContent = t.savePng;

  document.getElementById('lbl-kpi-time').textContent = t.kpiTime;
  document.getElementById('lbl-kpi-plays').textContent = t.kpiPlays;
  document.getElementById('lbl-kpi-artists').textContent = t.kpiArtists;
  document.getElementById('lbl-kpi-tracks').textContent = t.kpiTracks;

  document.getElementById('ttl-tracks').textContent = t.ttlTracks;
  document.getElementById('ttl-artists').textContent = t.ttlArtists;
  document.getElementById('ttl-albums').textContent = t.ttlAlbums;
  document.getElementById('badge-albums').textContent = t.badgeAlbums;
  document.getElementById('ttl-card').textContent = t.ttlCard;
  document.getElementById('ttl-ratings').textContent = t.ttlRatings;
  document.getElementById('ttl-genres').textContent = t.ttlGenres;
  document.getElementById('ttl-months').textContent = t.ttlMonths;
  document.getElementById('ttl-hours').textContent = t.ttlHours;

  document.getElementById('source-line').textContent = buildSourceLine();
  document.getElementById('hero-kicker').textContent = isYear ? t.heroKickerYear(DATA.currentYear) : t.heroKickerAll;

  const topArtistName = (p.topArtists && p.topArtists.length) ? p.topArtists[0].name : null;
  document.getElementById('hero-headline').textContent = topArtistName
    ? t.heroTopArtist(topArtistName)
    : t.heroDefault;

  const daysEq = (p.totalSeconds / 86400).toFixed(1);
  const libStr = p.libraryTotalTracks.toLocaleString(t.locale);
  if (p.totalPlays > 0) {
    document.getElementById('hero-sub').textContent = t.heroSubPlays(fmtDurationLong(p.totalSeconds), daysEq, libStr);
  } else if (p.fallbackByLibrary && p.libraryTotalTracks > 0) {
    document.getElementById('hero-sub').textContent = t.heroSubFallback(libStr);
  } else {
    document.getElementById('hero-sub').textContent = t.heroSubEmpty(libStr);
  }

  document.getElementById('kpi-time').textContent = fmtDurationLong(p.totalSeconds);
  document.getElementById('kpi-plays').textContent = Number(p.totalPlays).toLocaleString(t.locale);
  document.getElementById('kpi-artists').textContent = Number(p.uniqueArtists).toLocaleString(t.locale);
  document.getElementById('kpi-tracks').textContent = Number(p.uniqueTracks).toLocaleString(t.locale);
  document.getElementById('badge-avg-dur').textContent = t.avgTrack(fmtMMSS(p.avgDurationSec));

  renderRankList('top-tracks-list', p.topTracks, '', 10, 'tracks');
  renderRankList('top-artists-list', p.topArtists, 'pink', 10, 'artists');
  renderRankList('top-albums-list', p.topAlbums, 'amber', 10, 'albums');
  renderRatings(p);
  renderGenresAndFormats(p);
  renderCharts(p);

  const cardHtml = buildShareCardHtml(p, periodShort);
  document.getElementById('sc-badge-period').textContent = periodTitle;
  document.getElementById('share-card-host').innerHTML = cardHtml;
  document.getElementById('footer-meta').textContent = t.footer(DATA.generatedIso);
}

function setPeriod(period) {
  currentPeriod = period;
  render();
}

function drawRoundRect(ctx, x, y, w, h, r) {
  ctx.beginPath();
  if (typeof ctx.roundRect === 'function') {
    ctx.roundRect(x, y, w, h, r);
    return;
  }
  const rr = Math.min(r, w / 2, h / 2);
  ctx.moveTo(x + rr, y);
  ctx.arcTo(x + w, y, x + w, y + h, rr);
  ctx.arcTo(x + w, y + h, x, y + h, rr);
  ctx.arcTo(x, y + h, x, y, rr);
  ctx.arcTo(x, y, x + w, y, rr);
  ctx.closePath();
}

function downloadSharePng() {
  const t = T();
  const p = DATA[currentPeriod] || DATA.allTime;
  const isYear = currentPeriod === 'thisYear';
  const periodLabel = isYear ? String(DATA.currentYear) : t.allTimeShort;
  const c = document.createElement('canvas');
  c.width = 1080;
  c.height = 1350;
  const ctx = c.getContext('2d');

  const pal = {
    wrapped: {
      bg: '#090a14', glow: true, card: 'rgba(255,255,255,0.07)', foot: 'rgba(255,255,255,0.08)',
      border: null, topBar: null, title: '#ffffff', period: '#1ed760', hero: '#1ed760',
      label: '#a8b3cf', text: '#ffffff', sub: '#8f9bb8', num: '#ff2e93', radius: 28,
      fontNum: 'Segoe UI, sans-serif'
    },
    classic: {
      bg: '#141414', glow: false, card: '#0e0f0e', foot: '#202020',
      border: '#3f3f3f', topBar: '#f5c518', title: '#f5c542', period: '#a6e22e', hero: '#a6e22e',
      label: '#8c9684', text: '#e6e6e6', sub: '#8e8e8e', num: '#f5c542', radius: 3,
      fontNum: 'Consolas, Lucida Console, monospace'
    },
    modern: {
      bg: '#1c1c1c', glow: false, card: '#282828', foot: '#242424',
      border: '#383838', topBar: '#c77d2c', title: '#e6c29e', period: '#f3dfbe', hero: '#f2efe9',
      label: '#a09b93', text: '#ece9e4', sub: '#9c968e', num: '#d89a3e', radius: 6,
      fontNum: 'Segoe UI, sans-serif'
    },
    light: {
      bg: '#f4f6fc', glow: true, card: 'rgba(255,255,255,0.85)', foot: 'rgba(255,255,255,0.88)',
      border: '#dfe3ef', topBar: null, title: '#111827', period: '#059669', hero: '#059669',
      label: '#5a637e', text: '#14182b', sub: '#5a637e', num: '#db2777', radius: 28,
      fontNum: 'Segoe UI, sans-serif'
    }
  }[currentTheme] || {
    bg: '#090a14', glow: true, card: 'rgba(255,255,255,0.07)', foot: 'rgba(255,255,255,0.08)',
    border: null, topBar: null, title: '#ffffff', period: '#1ed760', hero: '#1ed760',
    label: '#a8b3cf', text: '#ffffff', sub: '#8f9bb8', num: '#ff2e93', radius: 28,
    fontNum: 'Segoe UI, sans-serif'
  };

  ctx.fillStyle = pal.bg;
  ctx.fillRect(0, 0, c.width, c.height);
  if (pal.glow) {
    const drawGlow = (x, y, r, color) => {
      const g = ctx.createRadialGradient(x, y, 0, x, y, r);
      g.addColorStop(0, color);
      g.addColorStop(1, 'rgba(9,10,20,0)');
      ctx.fillStyle = g;
      ctx.fillRect(0, 0, c.width, c.height);
    };
    drawGlow(180, 180, 560, 'rgba(30,215,96,0.34)');
    drawGlow(920, 260, 560, 'rgba(255,46,147,0.35)');
    drawGlow(540, 1180, 620, 'rgba(0,212,255,0.28)');
  }
  if (pal.topBar) {
    ctx.fillStyle = pal.topBar;
    ctx.fillRect(0, 0, c.width, 10);
  }

  ctx.fillStyle = pal.title;
  ctx.font = `900 40px ${pal.fontNum}`;
  ctx.fillText('AIMP MUSIC RECAP', 80, 120);
  ctx.fillStyle = pal.period;
  ctx.font = `800 32px ${pal.fontNum}`;
  ctx.textAlign = 'right';
  ctx.fillText(periodLabel, 1000, 120);
  ctx.textAlign = 'left';

  ctx.fillStyle = pal.card;
  drawRoundRect(ctx, 80, 170, 920, 185, pal.radius);
  ctx.fill();
  if (pal.border) {
    ctx.strokeStyle = pal.border;
    ctx.lineWidth = 2;
    ctx.stroke();
  }
  ctx.fillStyle = pal.label;
  ctx.font = `700 24px ${pal.fontNum}`;
  ctx.fillText(t.pngArtist1, 120, 225);
  const topArtist = String((p.topArtists && p.topArtists.length && p.topArtists[0].name) ? p.topArtists[0].name : '—');
  ctx.fillStyle = pal.hero;
  ctx.font = `900 52px ${pal.fontNum}`;
  ctx.fillText(topArtist.slice(0, 26), 120, 305);

  const drawTopCol = (title, items, x, yStart) => {
    ctx.fillStyle = pal.label;
    ctx.font = `700 24px ${pal.fontNum}`;
    ctx.fillText(title, x, yStart);
    (items || []).slice(0, 5).forEach((it, idx) => {
      const y = yStart + 70 + idx * 96;
      ctx.fillStyle = pal.num;
      ctx.font = `900 34px ${pal.fontNum}`;
      ctx.fillText(String(idx + 1), x, y);
      ctx.fillStyle = pal.text;
      ctx.font = '700 30px Segoe UI, sans-serif';
      const rawName = String((it && it.name) || '');
      const txt = rawName.length > 20 ? rawName.slice(0, 19) + '…' : rawName;
      ctx.fillText(txt, x + 46, y);
      ctx.fillStyle = pal.sub;
      ctx.font = `600 22px ${pal.fontNum}`;
      ctx.fillText(it.plays > 0 ? t.playsShort(it.plays) : t.tracksShort(it.tracks), x + 46, y + 32);
    });
  };

  drawTopCol(t.pngTopArtists, p.topArtists, 80, 440);
  drawTopCol(t.pngTopTracks, p.topTracks, 560, 440);

  ctx.fillStyle = pal.foot;
  drawRoundRect(ctx, 80, 1070, 920, 175, pal.radius);
  ctx.fill();
  if (pal.border) {
    ctx.strokeStyle = pal.border;
    ctx.lineWidth = 2;
    ctx.stroke();
  }

  const stats = [
    [t.pngTime, fmtDurationLong(p.totalSeconds), 120],
    [t.pngPlays, Number(p.totalPlays).toLocaleString(t.locale), 460],
    [t.pngTopGenre, ((p.topGenres && p.topGenres.length) ? p.topGenres[0].name : '—').slice(0, 14), 760]
  ];
  stats.forEach(([lbl, val, x]) => {
    ctx.fillStyle = pal.label;
    ctx.font = `700 20px ${pal.fontNum}`;
    ctx.fillText(lbl, x, 1130);
    ctx.fillStyle = pal.text;
    ctx.font = `900 34px ${pal.fontNum}`;
    ctx.fillText(val, x, 1190);
  });

  const a = document.createElement('a');
  const themeSlug = currentTheme === 'wrapped' ? 'dark' : currentTheme;
  a.download = `aimp-music-recap-${themeSlug}-${periodLabel.toLowerCase().replace(/\s+/g, '-')}.png`;
  a.href = c.toDataURL('image/png');
  a.click();
}

// Seasonal micro-snowflakes (only Dec 20 - Jan 10)
const isNySeason = (() => {
  const d = new Date();
  const m = d.getMonth() + 1;
  const day = d.getDate();
  return (m === 12 && day >= 20) || (m === 1 && day <= 10);
})();

let snowEnabled = (() => {
  if (!isNySeason) return false;
  try {
    const saved = localStorage.getItem('aimp_recap_snow');
    if (saved === '0') return false;
    if (saved === '1') return true;
  } catch (e) {}
  return !(window.matchMedia && window.matchMedia('(prefers-reduced-motion: reduce)').matches);
})();

let snowRaf = null;
let snowW = 0;
let snowH = 0;

window.addEventListener('resize', () => {
  if (!snowEnabled) return;
  const canvas = document.getElementById('snow-canvas');
  if (!canvas) return;
  snowW = canvas.width = window.innerWidth;
  snowH = canvas.height = window.innerHeight;
}, { passive: true });

function stopSnowLoop() {
  if (snowRaf !== null) {
    cancelAnimationFrame(snowRaf);
    snowRaf = null;
  }
}

function startSnowLoop() {
  stopSnowLoop();
  if (!isNySeason || !snowEnabled || document.hidden) return;
  const canvas = document.getElementById('snow-canvas');
  if (!canvas) return;
  const ctx = canvas.getContext('2d');
  snowW = canvas.width = window.innerWidth;
  snowH = canvas.height = window.innerHeight;
  const flakes = Array.from({length: 34}, () => ({
    x: Math.random() * snowW,
    y: Math.random() * snowH,
    r: 1.0 + Math.random() * 1.6,
    vy: 0.25 + Math.random() * 0.45,
    vx: (Math.random() - 0.5) * 0.25,
    a: 0.22 + Math.random() * 0.35
  }));
  const tick = () => {
    if (!snowEnabled || document.hidden) { snowRaf = null; return; }
    ctx.clearRect(0, 0, snowW, snowH);
    const isLight = currentTheme === 'light';
    ctx.fillStyle = isLight ? '#64748b' : '#ffffff';
    for (let i = 0; i < flakes.length; i++) {
      const f = flakes[i];
      f.y += f.vy;
      f.x += f.vx + Math.sin(f.y * 0.015) * 0.12;
      if (f.y > snowH + 4) { f.y = -4; f.x = Math.random() * snowW; }
      if (f.x > snowW + 4) f.x = -4;
      if (f.x < -4) f.x = snowW + 4;
      ctx.globalAlpha = isLight ? f.a * 0.65 : f.a;
      ctx.beginPath();
      ctx.arc(f.x, f.y, f.r, 0, Math.PI * 2);
      ctx.fill();
    }
    ctx.globalAlpha = 1;
    snowRaf = requestAnimationFrame(tick);
  };
  snowRaf = requestAnimationFrame(tick);
}

function updateSnowUi() {
  const t = T();
  document.body.classList.toggle('ny-season', isNySeason);
  document.body.classList.toggle('snow-on', isNySeason && snowEnabled);
  const btn = document.getElementById('btn-snow');
  if (btn) {
    btn.classList.toggle('active', snowEnabled);
    btn.title = t.snowTip;
    btn.innerHTML = `<span class="em">❄ </span>${esc(snowEnabled ? t.snowOn : t.snowOff)}`;
  }
  if (isNySeason && snowEnabled) startSnowLoop();
  else stopSnowLoop();
}

function toggleSnow() {
  if (!isNySeason) return;
  snowEnabled = !snowEnabled;
  try { localStorage.setItem('aimp_recap_snow', snowEnabled ? '1' : '0'); } catch (e) {}
  updateSnowUi();
}

document.addEventListener('visibilitychange', () => {
  if (document.hidden) stopSnowLoop();
  else if (isNySeason && snowEnabled) startSnowLoop();
});

updateSnowUi();
applyTheme(currentTheme);
render();
</script>
</body>
</html>
)HTML";

    HANDLE h = CreateFileW(outputPath.c_str(), GENERIC_WRITE, FILE_SHARE_READ, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) {
        return false;
    }
    const char* ptr = html.data();
    size_t remaining = html.size();
    bool ok = true;
    while (remaining > 0) {
        DWORD chunk = static_cast<DWORD>(remaining > 1048576u ? 1048576u : remaining);
        DWORD written = 0;
        if (!WriteFile(h, ptr, chunk, &written, nullptr) || written == 0) {
            ok = false;
            break;
        }
        ptr += written;
        remaining -= written;
    }
    CloseHandle(h);
    return ok && remaining == 0;
}
