$ErrorActionPreference = "Stop"
$root = $PSScriptRoot
$dllX64 = Join-Path $root "build\x64\aimp_wrapped.dll"
$dllX86 = Join-Path $root "build\x86\aimp_wrapped.dll"

if (-not (Test-Path $dllX64) -and -not (Test-Path $dllX86)) {
    throw "No compiled DLLs found. Run build_all.bat (or build_x64.bat / build_x86.bat) first."
}

$packStage = Join-Path $root "build\pack_stage"
$pkgRoot = Join-Path $packStage "aimp_wrapped"
Remove-Item $packStage -Recurse -Force -ErrorAction SilentlyContinue
New-Item -ItemType Directory -Force -Path $pkgRoot | Out-Null

# Per official AIMP Add-on Package spec:
# - 32-bit (x86) binaries live in aimp_wrapped\
# - 64-bit (x64) binaries live in aimp_wrapped\x64\
if (Test-Path $dllX86) {
    Copy-Item -Force -Path $dllX86 -Destination (Join-Path $pkgRoot "aimp_wrapped.dll")
    Write-Host "[+] Added x86 DLL: aimp_wrapped\aimp_wrapped.dll"
}
if (Test-Path $dllX64) {
    $pkgX64 = Join-Path $pkgRoot "x64"
    New-Item -ItemType Directory -Force -Path $pkgX64 | Out-Null
    Copy-Item -Force -Path $dllX64 -Destination (Join-Path $pkgX64 "aimp_wrapped.dll")
    Write-Host "[+] Added x64 DLL: aimp_wrapped\x64\aimp_wrapped.dll"
}

$zipTmp = Join-Path $root "build\aimp_wrapped.zip"
$packOut = Join-Path $root "build\aimp_wrapped.aimppack"
Remove-Item $zipTmp, $packOut -ErrorAction SilentlyContinue

Compress-Archive -Path $pkgRoot -DestinationPath $zipTmp -Force
Rename-Item -Path $zipTmp -NewName "aimp_wrapped.aimppack" -Force
Remove-Item $packStage -Recurse -Force

Write-Host "[OK] Packaged: $packOut"
