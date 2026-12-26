$ErrorActionPreference = "Stop"

# Locate AIMP installation (prefer 64-bit Program Files, then Program Files (x86))
$aimpDir = $null
foreach ($candidate in @(
    (Join-Path $env:ProgramFiles "AIMP"),
    (Join-Path ${env:ProgramFiles(x86)} "AIMP")
)) {
    if ($candidate -and (Test-Path (Join-Path $candidate "AIMP.exe"))) {
        $aimpDir = $candidate
        break
    }
}
if (-not $aimpDir) {
    throw "AIMP.exe not found in Program Files or Program Files (x86)."
}

# Detect AIMP.exe PE machine architecture (0x8664 = x64, 0x014C = x86)
$exePath = Join-Path $aimpDir "AIMP.exe"
$bytes = [System.IO.File]::ReadAllBytes($exePath)
$peOffset = [BitConverter]::ToInt32($bytes, 0x3C)
$machine = [BitConverter]::ToUInt16($bytes, $peOffset + 4)

if ($machine -eq 0x8664) {
    $arch = "x64"
} elseif ($machine -eq 0x014C) {
    $arch = "x86"
} else {
    throw ("Unsupported AIMP.exe PE machine type: 0x{0:X4}" -f $machine)
}

$src = Join-Path $PSScriptRoot "build\$arch\aimp_music_recap.dll"
if (-not (Test-Path $src)) {
    throw "DLL for $arch not found at $src. Run build_$arch.bat or build_all.bat first."
}

$dstDir = Join-Path $aimpDir "Plugins\aimp_music_recap"
try {
    New-Item -ItemType Directory -Force -Path $dstDir | Out-Null
    Copy-Item -Force -Path $src -Destination (Join-Path $dstDir "aimp_music_recap.dll")
    $langsSrc = Join-Path $PSScriptRoot "Langs"
    if (Test-Path $langsSrc) {
        $langsDst = Join-Path $dstDir "Langs"
        New-Item -ItemType Directory -Force -Path $langsDst | Out-Null
        Copy-Item -Force -Path (Join-Path $langsSrc "*.lng") -Destination $langsDst
    }
    Write-Host "[OK] Detected AIMP ($arch). Installed to $dstDir\aimp_music_recap.dll"
    Write-Host "Plugin data and reports are stored per-user inside AIMP's profile folder."
    Write-Host "Restart AIMP if it is running to load the plugin."
} catch {
    Write-Error "Failed to write to $dstDir. Close AIMP and run install_plugin.ps1 as Administrator. Details: $($_.Exception.Message)"
    exit 1
}
