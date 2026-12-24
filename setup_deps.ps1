$ErrorActionPreference = "Stop"
$root = $PSScriptRoot

# 1. Download official AIMP SDK v5.40
$sdkDir = Join-Path $root "sdk"
if (-not (Test-Path (Join-Path $sdkDir "Sources\Cpp\apiPlugin.h"))) {
    Write-Host "Downloading AIMP SDK v5.40..."
    $sdkZip = Join-Path $root "aimp_sdk_540.zip"
    Invoke-WebRequest -Uri "https://www.aimp.ru/?do=download.file&id=15" -OutFile $sdkZip -UseBasicParsing
    New-Item -ItemType Directory -Force -Path $sdkDir | Out-Null
    Expand-Archive -Force -Path $sdkZip -DestinationPath $sdkDir
    Remove-Item $sdkZip -Force
    Write-Host "[OK] AIMP SDK extracted to $sdkDir"
} else {
    Write-Host "[SKIP] AIMP SDK already present in $sdkDir"
}

# 2. Download SQLite3 amalgamation
$sqliteDir = Join-Path $root "third_party\sqlite"
if (-not (Test-Path (Join-Path $sqliteDir "sqlite3.c"))) {
    Write-Host "Downloading SQLite3 amalgamation..."
    $dlHtml = (Invoke-WebRequest -Uri "https://www.sqlite.org/download.html" -UseBasicParsing).Content
    $m = [regex]::Match($dlHtml, "\d{4}/sqlite-amalgamation-\d+\.zip")
    if (-not $m.Success) {
        throw "Could not find sqlite-amalgamation link on sqlite.org"
    }
    $sqliteZip = Join-Path $root "sqlite_amalgamation.zip"
    $sqliteTmp = Join-Path $root "third_party\sqlite_tmp"
    Invoke-WebRequest -Uri ("https://www.sqlite.org/" + $m.Value) -OutFile $sqliteZip -UseBasicParsing
    New-Item -ItemType Directory -Force -Path $sqliteDir | Out-Null
    Expand-Archive -Force -Path $sqliteZip -DestinationPath $sqliteTmp
    Get-ChildItem $sqliteTmp -Recurse -File | Move-Item -Destination $sqliteDir -Force
    Remove-Item $sqliteTmp, $sqliteZip -Recurse -Force
    Write-Host "[OK] SQLite3 amalgamation extracted to $sqliteDir"
} else {
    Write-Host "[SKIP] SQLite3 amalgamation already present in $sqliteDir"
}
