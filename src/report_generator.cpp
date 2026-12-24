#include "report_generator.h"
#include "com_helpers.h"

#include <cstdio>
#include <sstream>

namespace {

std::string EscapeJsonForHtmlScript(const std::string& s) {
    std::string out;
    out.reserve(s.size() + 16);
    for (size_t i = 0; i < s.size(); ++i) {
        unsigned char c = static_cast<unsigned char>(s[i]);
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
           << "\"seconds\":" << static_cast<long long>(it.totalSeconds + 0.5) << ","
           << "\"tracks\":" << it.trackCount << ","
           << "\"mark\":" << it.mark
           << "}";
    }
    os << "]";
}

void AppendPeriodJson(std::ostringstream& os, const WrappedPeriodStats& p) {
    os << "{";
    os << "\"totalPlays\":" << p.totalPlays << ",";
    os << "\"totalSeconds\":" << static_cast<long long>(p.totalSeconds + 0.5) << ",";
    os << "\"uniqueTracks\":" << p.uniqueTracks << ",";
    os << "\"uniqueArtists\":" << p.uniqueArtists << ",";
    os << "\"uniqueAlbums\":" << p.uniqueAlbums << ",";
    os << "\"libraryTotalTracks\":" << p.libraryTotalTracks << ",";
    os << "\"ratedTracks\":" << p.ratedTracks << ",";
    os << "\"avgDurationSec\":" << static_cast<long long>(p.avgDurationSec + 0.5) << ",";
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
        os << static_cast<long long>(p.monthlySeconds[i] + 0.5);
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
    os << "\"generatedIso\":\"" << EscapeJsonForHtmlScript(data.generatedIso) << "\",";
    os << "\"dataSourceSummary\":\"" << EscapeJsonForHtmlScript(data.dataSourceSummary) << "\",";
    os << "\"allTime\":"; AppendPeriodJson(os, data.allTime); os << ",";
    os << "\"thisYear\":"; AppendPeriodJson(os, data.thisYear);
    os << "}";
    return os.str();
}

} // namespace

bool WriteWrappedHtmlReport(const std::wstring& outputPath, const WrappedReportData& data) {
    std::string jsonData = BuildEmbeddedJson(data);

    std::string html;
    html.reserve(48000 + jsonData.size());

    html += R"HTML(<!DOCTYPE html>
<html lang="ru">
<head>
<meta charset="UTF-8">
<meta name="viewport" content="width=device-width, initial-scale=1.0">
<title>AIMP Spotify Wrapped — Музыкальные итоги</title>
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
    grid-template-columns: 1fr 1fr;
    gap: 14px;
    margin-bottom: 18px;
  }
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

  /* Screenshot Focus Modal Mode */
  body.screenshot-mode .container > *:not(.screenshot-stage) { display: none !important; }
  .screenshot-stage {
    display: none;
    min-height: 90vh;
    place-items: center;
    flex-direction: column;
    gap: 18px;
  }
  body.screenshot-mode .screenshot-stage { display: flex; }

  @media (max-width: 960px) {
    .hero-grid { grid-template-columns: 1fr; }
    .span-7, .span-5, .span-6, .span-4, .span-8 { grid-column: span 12; }
  }
</style>
</head>
<body>
<div class="aurora">
  <div class="blob blob-1"></div>
  <div class="blob blob-2"></div>
  <div class="blob blob-3"></div>
  <div class="blob blob-4"></div>
</div>

<div class="container">
  <header class="topbar">
    <div class="brand">
      <div class="logo-badge">AW</div>
      <div class="brand-text">
        <h1>AIMP Spotify Wrapped</h1>
        <p id="source-line">Загрузка статистики…</p>
      </div>
    </div>
    <div class="controls">
      <div class="segmented" role="tablist">
        <button class="seg-btn active" id="btn-all" onclick="setPeriod('allTime')">За всё время</button>
        <button class="seg-btn" id="btn-year" onclick="setPeriod('thisYear')">Этот год</button>
      </div>
      <button class="action-btn" onclick="toggleScreenshotMode()">📸 Режим скриншота</button>
      <button class="action-btn" onclick="downloadSharePng()">⬇ Сохранить PNG</button>
    </div>
  </header>

  <section class="hero">
    <div class="hero-grid">
      <div>
        <div class="hero-kicker" id="hero-kicker">Итоги за всё время</div>
        <div class="hero-title" id="hero-headline">Ваш саундтрек в цифрах</div>
        <p class="hero-sub" id="hero-sub"></p>
      </div>
      <div class="kpi-grid">
        <div class="kpi-card">
          <div class="kpi-val accent-green" id="kpi-time">0 ч</div>
          <div class="kpi-label">Время прослушивания</div>
        </div>
        <div class="kpi-card">
          <div class="kpi-val accent-pink" id="kpi-plays">0</div>
          <div class="kpi-label">Всего прослушиваний</div>
        </div>
        <div class="kpi-card">
          <div class="kpi-val" id="kpi-artists">0</div>
          <div class="kpi-label">Исполнителей</div>
        </div>
        <div class="kpi-card">
          <div class="kpi-val" id="kpi-tracks">0</div>
          <div class="kpi-label">Уникальных треков</div>
        </div>
      </div>
    </div>
  </section>

  <main class="bento">
    <section class="card span-6">
      <div class="card-head">
        <div class="card-title">🔥 Топ треков</div>
        <span class="card-badge" id="badge-tracks">TOP 10</span>
      </div>
      <div class="rank-list" id="top-tracks-list"></div>
    </section>

    <section class="card span-6">
      <div class="card-head">
        <div class="card-title">🎤 Топ исполнителей</div>
        <span class="card-badge" id="badge-artists">TOP 10</span>
      </div>
      <div class="rank-list" id="top-artists-list"></div>
    </section>

    <section class="card span-7">
      <div class="card-head">
        <div class="card-title">💿 Топ альбомов</div>
        <span class="card-badge">По числу запусков</span>
      </div>
      <div class="rank-list" id="top-albums-list"></div>
    </section>

    <section class="card span-5 share-section">
      <div class="card-head" style="width:100%; margin-bottom:4px;">
        <div class="card-title">🪪 Карточка для скриншота</div>
        <span class="card-badge" id="sc-badge-period">All Time</span>
      </div>
      <div id="share-card-host" style="width:100%; display:flex; justify-content:center;"></div>
    </section>

    <section class="card span-6">
      <div class="card-head">
        <div class="card-title">⭐ Распределение по оценкам</div>
        <span class="card-badge" id="badge-rated">0 оценено</span>
      </div>
      <div class="rating-bars" id="ratings-list"></div>
    </section>

    <section class="card span-6">
      <div class="card-head">
        <div class="card-title">🎧 Жанры и форматы</div>
        <span class="card-badge" id="badge-avg-dur">Ср. трек: 0:00</span>
      </div>
      <div class="pill-wrap" id="genres-list"></div>
      <div class="rank-list" id="formats-list"></div>
    </section>

    <section class="card span-6">
      <div class="card-head">
        <div class="card-title">📅 Активность по месяцам</div>
        <span class="card-badge" id="badge-log-events">Лог плагина</span>
      </div>
      <div id="months-chart-wrap"></div>
    </section>

    <section class="card span-6">
      <div class="card-head">
        <div class="card-title">🕒 Суточный ритм (по часам)</div>
        <span class="card-badge">00:00 – 23:00</span>
      </div>
      <div id="hours-chart-wrap"></div>
    </section>
  </main>

  <div class="screenshot-stage" id="screenshot-stage">
    <div id="screenshot-card-slot"></div>
    <div class="controls">
      <button class="action-btn" onclick="downloadSharePng()">⬇ Сохранить PNG</button>
      <button class="action-btn" onclick="toggleScreenshotMode()">← Вернуться к отчёту</button>
    </div>
  </div>

  <footer class="footer-meta" id="footer-meta"></footer>
</div>

<script id="wrapped-data" type="application/json">)HTML";

    html += jsonData;

    html += R"HTML(</script>
<script>
const DATA = JSON.parse(document.getElementById('wrapped-data').textContent);
let currentPeriod = 'allTime';

function esc(s) {
  return String(s ?? '').replace(/[&<>"']/g, c => ({'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;',"'":'&#39;'}[c]));
}

function fmtDurationLong(sec) {
  sec = Math.max(0, Math.round(sec));
  const h = Math.floor(sec / 3600);
  const m = Math.floor((sec % 3600) / 60);
  if (h > 0) return `${h.toLocaleString('ru-RU')} ч ${m} мин`;
  return `${m} мин`;
}

function fmtMMSS(sec) {
  sec = Math.max(0, Math.round(sec));
  const m = Math.floor(sec / 60);
  const s = sec % 60;
  return `${m}:${String(s).padStart(2, '0')}`;
}

function fmtPlays(n) {
  const mod10 = n % 10, mod100 = n % 100;
  if (mod10 === 1 && mod100 !== 11) return `${n} запуск`;
  if (mod10 >= 2 && mod10 <= 4 && (mod100 < 10 || mod100 >= 20)) return `${n} запуска`;
  return `${n} запусков`;
}

function buildShareCardHtml(p, periodLabel) {
  const topA = (p.topArtists || []).slice(0, 5);
  const topT = (p.topTracks || []).slice(0, 5);
  const topGenre = (p.topGenres && p.topGenres.length) ? p.topGenres[0].name : 'Разная музыка';
  const topArtist = topA.length ? topA[0].name : '—';

  const aItems = topA.length
    ? topA.map((x, i) => `<li><span>${i+1}</span>${esc(x.name)}</li>`).join('')
    : '<li style="opacity:.6">Пока нет данных</li>';
  const tItems = topT.length
    ? topT.map((x, i) => `<li><span>${i+1}</span>${esc(x.name)}</li>`).join('')
    : '<li style="opacity:.6">Пока нет данных</li>';

  return `
    <div class="share-card" id="active-share-card">
      <div class="sc-head">
        <div class="sc-brand">AIMP SPOTIFY WRAPPED</div>
        <div class="sc-year">${esc(periodLabel)}</div>
      </div>
      <div class="sc-hero-stat">
        <div class="sc-hero-lbl">Артист #1</div>
        <div class="sc-hero-val">${esc(topArtist)}</div>
      </div>
      <div class="sc-cols">
        <div class="sc-col">
          <h4>Топ исполнителей</h4>
          <ul class="sc-list">${aItems}</ul>
        </div>
        <div class="sc-col">
          <h4>Топ треков</h4>
          <ul class="sc-list">${tItems}</ul>
        </div>
      </div>
      <div class="sc-foot">
        <span>⏱ ${fmtDurationLong(p.totalSeconds)}</span>
        <span>▶ ${Number(p.totalPlays).toLocaleString('ru-RU')}</span>
        <span>🎵 ${esc(topGenre)}</span>
      </div>
    </div>
  `;
}

function renderRankList(elId, items, barClass, maxItems, mode) {
  const el = document.getElementById(elId);
  const list = (items || []).slice(0, maxItems);
  if (!list.length) {
    el.innerHTML = '<div class="empty-note">Пока недостаточно прослушиваний за этот период. Включите музыку в AIMP — статистика начнёт копиться автоматически!</div>';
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
    if (mode === 'artists') sub = `${it.tracks} треков в фонотеке`;
    if (mode === 'formats') sub = `${it.tracks} файлов в фонотеке`;
    const rightMain = (it.plays > 0)
      ? fmtPlays(it.plays)
      : (mode === 'tracks' ? (it.mark > 0 ? `${it.mark} ★` : fmtMMSS(it.seconds)) : `${it.tracks} трек.`);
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
  const counts = p.ratingCounts || [0,0,0,0,0,0];
  const total = counts.reduce((a, b) => a + b, 0) || 1;
  document.getElementById('badge-rated').textContent = `${p.ratedTracks} оценено из ${p.libraryTotalTracks}`;
  const order = [5, 4, 3, 2, 1, 0];
  document.getElementById('ratings-list').innerHTML = order.map(star => {
    const cnt = counts[star] || 0;
    const pct = Math.round((cnt / total) * 100);
    const label = star > 0 ? '★'.repeat(star) : 'Без оценки';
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
    gEl.innerHTML = '<div class="empty-note" style="width:100%">Жанры появятся после прослушивания треков с заполненным тегом Genre.</div>';
  }
  renderRankList('formats-list', p.topFormats, 'amber', 6, 'formats');
}

function renderCharts(p) {
  const mNames = ['Янв','Фев','Мар','Апр','Май','Июн','Июл','Авг','Сен','Окт','Ноя','Дек'];
  const mPlays = p.monthlyPlays || Array(12).fill(0);
  const hPlays = p.hourlyPlays || Array(24).fill(0);
  document.getElementById('badge-log-events').textContent = p.logEventsCount > 0
    ? `${p.logEventsCount} событий в логе`
    : 'Сбор лога активен';

  const mWrap = document.getElementById('months-chart-wrap');
  if (p.logEventsCount === 0) {
    mWrap.innerHTML = '<div class="empty-note">График по месяцам строится по точному локальному логу плагина. Как только треки завершатся или переключатся после 15+ сек, здесь появятся столбцы по месяцам.</div>';
  } else {
    const maxM = Math.max(...mPlays, 1);
    mWrap.innerHTML = `<div class="chart-bars months">` + mPlays.map((v, i) => {
      const h = v > 0 ? Math.max(10, Math.round((v / maxM) * 100)) : 4;
      return `<div class="bar-col" title="${mNames[i]}: ${v} прослушиваний"><div class="bar-stick green" style="height:${h}%"></div><div class="bar-lbl">${mNames[i]}</div></div>`;
    }).join('') + `</div>`;
  }

  const hWrap = document.getElementById('hours-chart-wrap');
  if (p.logEventsCount === 0) {
    hWrap.innerHTML = '<div class="empty-note">Суточный ритм пока пуст — плагин записывает время каждого прослушивания в фоновом режиме.</div>';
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
  const p = DATA[currentPeriod];
  const isYear = currentPeriod === 'thisYear';
  const periodTitle = isYear ? `Этот год (${DATA.currentYear})` : 'За всё время';
  const periodShort = isYear ? `${DATA.currentYear}` : 'ALL TIME';

  document.getElementById('btn-all').classList.toggle('active', !isYear);
  document.getElementById('btn-year').classList.toggle('active', isYear);
  document.getElementById('btn-year').textContent = `Этот год (${DATA.currentYear})`;

  document.getElementById('source-line').textContent = `Источники: ${DATA.dataSourceSummary}`;
  document.getElementById('hero-kicker').textContent = isYear ? `Итоги ${DATA.currentYear} года` : 'Итоги за всё время';

  const topArtistName = (p.topArtists && p.topArtists.length) ? p.topArtists[0].name : null;
  document.getElementById('hero-headline').textContent = topArtistName
    ? `${topArtistName} — ваш главный звук`
    : 'Ваша музыкальная история в AIMP';

  const daysEq = (p.totalSeconds / 86400).toFixed(1);
  if (p.totalPlays > 0) {
    document.getElementById('hero-sub').textContent =
      `Вы прослушали ${fmtDurationLong(p.totalSeconds)} музыки (это около ${daysEq} суток непрерывного звука) — ${p.libraryTotalTracks.toLocaleString('ru-RU')} треков в выборке.`;
  } else if (p.fallbackByLibrary && p.libraryTotalTracks > 0) {
    document.getElementById('hero-sub').textContent =
      `В фонотеке найдено ${p.libraryTotalTracks.toLocaleString('ru-RU')} треков. Счётчик запусков в базе пока 0 — ниже показан срез фонотеки и оценок, а новые прослушивания уже пишутся в лог.`;
  } else {
    document.getElementById('hero-sub').textContent =
      `В фонотеке найдено ${p.libraryTotalTracks.toLocaleString('ru-RU')} треков. Начинайте слушать — плагин уже записывает каждое прослушивание с точными датами!`;
  }

  document.getElementById('kpi-time').textContent = fmtDurationLong(p.totalSeconds);
  document.getElementById('kpi-plays').textContent = Number(p.totalPlays).toLocaleString('ru-RU');
  document.getElementById('kpi-artists').textContent = Number(p.uniqueArtists).toLocaleString('ru-RU');
  document.getElementById('kpi-tracks').textContent = Number(p.uniqueTracks).toLocaleString('ru-RU');
  document.getElementById('badge-avg-dur').textContent = `Ср. трек: ${fmtMMSS(p.avgDurationSec)}`;

  renderRankList('top-tracks-list', p.topTracks, '', 10, 'tracks');
  renderRankList('top-artists-list', p.topArtists, 'pink', 10, 'artists');
  renderRankList('top-albums-list', p.topAlbums, 'amber', 10, 'albums');
  renderRatings(p);
  renderGenresAndFormats(p);
  renderCharts(p);

  const cardHtml = buildShareCardHtml(p, periodShort);
  document.getElementById('sc-badge-period').textContent = periodTitle;
  document.getElementById('share-card-host').innerHTML = cardHtml;
  document.getElementById('screenshot-card-slot').innerHTML = cardHtml;
  document.getElementById('footer-meta').textContent = `Сгенерировано плагином AIMP Spotify Wrapped • ${DATA.generatedIso}`;
}

function setPeriod(period) {
  currentPeriod = period;
  render();
}

function toggleScreenshotMode() {
  document.body.classList.toggle('screenshot-mode');
}

function downloadSharePng() {
  const p = DATA[currentPeriod];
  const isYear = currentPeriod === 'thisYear';
  const periodLabel = isYear ? String(DATA.currentYear) : 'ALL TIME';
  const c = document.createElement('canvas');
  c.width = 1080;
  c.height = 1350;
  const ctx = c.getContext('2d');

  // Background
  ctx.fillStyle = '#090a14';
  ctx.fillRect(0, 0, c.width, c.height);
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

  // Header
  ctx.fillStyle = '#ffffff';
  ctx.font = '900 44px Segoe UI, sans-serif';
  ctx.fillText('AIMP SPOTIFY WRAPPED', 80, 120);
  ctx.fillStyle = '#1ed760';
  ctx.font = '800 32px Segoe UI, sans-serif';
  ctx.textAlign = 'right';
  ctx.fillText(periodLabel, 1000, 120);
  ctx.textAlign = 'left';

  // Hero card
  ctx.fillStyle = 'rgba(255,255,255,0.07)';
  ctx.beginPath();
  ctx.roundRect(80, 170, 920, 185, 28);
  ctx.fill();
  ctx.fillStyle = '#a8b3cf';
  ctx.font = '700 24px Segoe UI, sans-serif';
  ctx.fillText('АРТИСТ #1', 120, 225);
  const topArtist = (p.topArtists && p.topArtists.length) ? p.topArtists[0].name : '—';
  ctx.fillStyle = '#1ed760';
  ctx.font = '900 54px Segoe UI, sans-serif';
  ctx.fillText(topArtist.slice(0, 26), 120, 305);

  const drawTopCol = (title, items, x, yStart) => {
    ctx.fillStyle = '#a8b3cf';
    ctx.font = '700 24px Segoe UI, sans-serif';
    ctx.fillText(title, x, yStart);
    (items || []).slice(0, 5).forEach((it, idx) => {
      const y = yStart + 70 + idx * 96;
      ctx.fillStyle = '#ff2e93';
      ctx.font = '900 34px Segoe UI, sans-serif';
      ctx.fillText(String(idx + 1), x, y);
      ctx.fillStyle = '#ffffff';
      ctx.font = '700 30px Segoe UI, sans-serif';
      const txt = it.name.length > 20 ? it.name.slice(0, 19) + '…' : it.name;
      ctx.fillText(txt, x + 46, y);
      ctx.fillStyle = '#8f9bb8';
      ctx.font = '600 22px Segoe UI, sans-serif';
      ctx.fillText(it.plays > 0 ? `${it.plays} зап.` : `${it.tracks} трек.`, x + 46, y + 32);
    });
  };

  drawTopCol('ТОП ИСПОЛНИТЕЛЕЙ', p.topArtists, 80, 440);
  drawTopCol('ТОП ТРЕКОВ', p.topTracks, 560, 440);

  // Footer stats
  ctx.fillStyle = 'rgba(255,255,255,0.08)';
  ctx.beginPath();
  ctx.roundRect(80, 1070, 920, 175, 28);
  ctx.fill();

  const stats = [
    ['ВРЕМЯ', fmtDurationLong(p.totalSeconds), 120],
    ['ПРОСЛУШИВАНИЙ', Number(p.totalPlays).toLocaleString('ru-RU'), 460],
    ['ТОП ЖАНР', ((p.topGenres && p.topGenres.length) ? p.topGenres[0].name : '—').slice(0, 14), 760]
  ];
  stats.forEach(([lbl, val, x]) => {
    ctx.fillStyle = '#a8b3cf';
    ctx.font = '700 20px Segoe UI, sans-serif';
    ctx.fillText(lbl, x, 1130);
    ctx.fillStyle = '#ffffff';
    ctx.font = '900 34px Segoe UI, sans-serif';
    ctx.fillText(val, x, 1190);
  });

  const a = document.createElement('a');
  a.download = `aimp-wrapped-${periodLabel.toLowerCase().replace(/\s+/g, '-')}.png`;
  a.href = c.toDataURL('image/png');
  a.click();
}

render();
</script>
</body>
</html>
)HTML";

    HANDLE h = CreateFileW(outputPath.c_str(), GENERIC_WRITE, FILE_SHARE_READ, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) {
        return false;
    }
    DWORD written = 0;
    BOOL ok = WriteFile(h, html.data(), static_cast<DWORD>(html.size()), &written, nullptr);
    CloseHandle(h);
    return ok != FALSE && written == html.size();
}
