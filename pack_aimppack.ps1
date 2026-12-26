$ErrorActionPreference = "Stop"
$root = $PSScriptRoot
$dllX64 = Join-Path $root "build\x64\aimp_music_recap.dll"
$dllX86 = Join-Path $root "build\x86\aimp_music_recap.dll"

if (-not (Test-Path $dllX64) -and -not (Test-Path $dllX86)) {
    throw "No compiled DLLs found. Run build_all.bat (or build_x64.bat / build_x86.bat) first."
}

$packStage = Join-Path $root "build\pack_stage"
$pkgRoot = Join-Path $packStage "aimp_music_recap"
Remove-Item $packStage -Recurse -Force -ErrorAction SilentlyContinue
New-Item -ItemType Directory -Force -Path $pkgRoot | Out-Null

# Per official AIMP Add-on Package spec:
# - 32-bit (x86) binaries live in aimp_music_recap\
# - 64-bit (x64) binaries live in aimp_music_recap\x64\
if (Test-Path $dllX86) {
    Copy-Item -Force -Path $dllX86 -Destination (Join-Path $pkgRoot "aimp_music_recap.dll")
    Write-Host "[+] Added x86 DLL: aimp_music_recap\aimp_music_recap.dll"
}
if (Test-Path $dllX64) {
    $pkgX64 = Join-Path $pkgRoot "x64"
    New-Item -ItemType Directory -Force -Path $pkgX64 | Out-Null
    Copy-Item -Force -Path $dllX64 -Destination (Join-Path $pkgX64 "aimp_music_recap.dll")
    Write-Host "[+] Added x64 DLL: aimp_music_recap\x64\aimp_music_recap.dll"
}
$readmePath = Join-Path $root "ReadMe.txt"
if (Test-Path $readmePath) {
    Copy-Item -Force -Path $readmePath -Destination (Join-Path $pkgRoot "ReadMe.txt")
    Write-Host "[+] Added ReadMe.txt"
}
$licensePath = Join-Path $root "LICENSE"
if (Test-Path $licensePath) {
    Copy-Item -Force -Path $licensePath -Destination (Join-Path $pkgRoot "LICENSE.txt")
    Write-Host "[+] Added LICENSE.txt"
}
$langsDir = Join-Path $root "Langs"
if (Test-Path $langsDir) {
    $pkgLangs = Join-Path $pkgRoot "Langs"
    New-Item -ItemType Directory -Force -Path $pkgLangs | Out-Null
    Get-ChildItem -Path $langsDir -Filter "*.lng" | ForEach-Object {
        Copy-Item -Force -Path $_.FullName -Destination (Join-Path $pkgLangs $_.Name)
        Write-Host "[+] Added localization: aimp_music_recap\Langs\$($_.Name)"
    }
}

$zipOut = Join-Path $root "build\aimp_music_recap.zip"
$packOut = Join-Path $root "build\aimp_music_recap.aimppack"
Remove-Item $zipOut, $packOut -ErrorAction SilentlyContinue

Add-Type -AssemblyName System.IO.Compression
Add-Type -AssemblyName System.IO.Compression.FileSystem
$zip = [System.IO.Compression.ZipFile]::Open($zipOut, [System.IO.Compression.ZipArchiveMode]::Create)
try {
    Get-ChildItem -Path $pkgRoot -File -Recurse | ForEach-Object {
        $rel = $_.FullName.Substring($packStage.Length + 1).Replace('\', '/')
        [System.IO.Compression.ZipFileExtensions]::CreateEntryFromFile($zip, $_.FullName, $rel, [System.IO.Compression.CompressionLevel]::Optimal) | Out-Null
    }
} finally {
    $zip.Dispose()
}
Copy-Item -Force -Path $zipOut -Destination $packOut
Remove-Item $packStage -Recurse -Force

Write-Host "[OK] Packaged: $packOut"
Write-Host "[OK] Packaged: $zipOut"
