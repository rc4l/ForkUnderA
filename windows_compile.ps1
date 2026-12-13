#Requires -Version 5.1
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 rc4l

<#
.SYNOPSIS
    Compile ZandroX on Windows from the in-repo source.

.DESCRIPTION
    Builds ZandroX (x64) the same way CI does: vcpkg-supplied OpenAL audio stack,
    the DirectX headers reshaped out of the modern Windows SDK, MSVC with Ninja
    from Visual Studio's developer shell (into build-win-ninja/), then packages a
    runnable dist-windows/ zip.

    This is the "compile from source" path — it (re)builds the dependencies with
    vcpkg. For a fast build from prebuilt, committed dependencies, use
    windows_build.ps1 instead.

    De-Zandronum principle — this script is for ZandroX, not upstream Zandronum,
    and must not regress to Zandronumisms:
      * OpenAL only. FMOD is gone; never reintroduce it (NO_FMOD=ON).
      * It compiles the source already in this repo (src/zandronum). It does NOT
        download or check out Zandronum, and there is no ZA_3.2.1 default ref.
      * Output is branded ZandroX.

.PARAMETER Configuration
    Debug or Release (default: Release).

.PARAMETER Version
    Version string baked into the zip name (default: dev-<short git sha>).

.PARAMETER Clean
    Remove the build and dist directories before building.

.PARAMETER SkipDeps
    Skip the vcpkg dependency install (faster for an incremental rebuild).

.PARAMETER NoPackage
    Stop after compiling; do not assemble or zip dist-windows/.

.PARAMETER Generator
    The CMake generator (default: Ninja Multi-Config, as CI builds, where each compile can go through
    a launcher such as sccache). "Visual Studio 17 2022" builds into build-win/ instead, the tree
    windows_build.ps1 uses.

.EXAMPLE
    .\windows_compile.ps1
    .\windows_compile.ps1 -Configuration Debug -NoPackage
    .\windows_compile.ps1 -Clean -Version v0.2.0
#>

param(
    [ValidateSet("Debug", "Release")]
    [string]$Configuration = "Release",

    [string]$Version = "",

    [switch]$Clean,
    [switch]$SkipDeps,
    [switch]$NoPackage,

    [string]$Generator = "Ninja Multi-Config"
)

Set-StrictMode -Version Latest
$ErrorActionPreference = "Stop"

$ScriptRoot = $PSScriptRoot
# [rc4l] Ninja builds into a tree of its own, since build-win/ is the Visual Studio tree windows_build.ps1 and windows_build_run.ps1 share, and CMake refuses to switch a tree's generator.
$isVS       = $Generator -like "Visual Studio*"
$BuildDir   = Join-Path $ScriptRoot $(if ($isVS) { "build-win" } else { "build-win-ninja" })
$DistDir    = Join-Path $ScriptRoot "dist-windows"
$DepsDir    = Join-Path $ScriptRoot "deps"
# [Doruk-Aksoy] Passed to CMake rather than left to its cached default, which a build tree configured before the rename still holds as zandronum.
$ExeName    = "forkundera"

function Write-Status { param([string]$Message) Write-Host "==> $Message" -ForegroundColor Green }
function Write-Note   { param([string]$Message) Write-Host "    $Message" -ForegroundColor DarkGray }

function Get-DefaultVersion {
    # [rc4l] dev-<short sha> when the caller did not pass a version, matching the workflow's
    # naming for non-release builds. Falls back to plain "dev" outside a git checkout.
    try {
        $sha = (& git -C $ScriptRoot rev-parse --short=8 HEAD 2>$null)
        if ($LASTEXITCODE -eq 0 -and $sha) { return "dev-$sha" }
    } catch { }
    return "dev"
}

function Require-Command {
    param([string]$Name, [string]$Hint)
    $cmd = Get-Command $Name -ErrorAction SilentlyContinue
    if (-not $cmd) { throw "$Name not found on PATH. $Hint" }
    return $cmd.Source
}

function Resolve-Vcpkg {
    # [rc4l] Prefer an existing vcpkg (CI sets VCPKG_INSTALLATION_ROOT; devs often have it on
    # PATH). Otherwise bootstrap a private copy under deps/ so a fresh machine still works.
    if ($env:VCPKG_INSTALLATION_ROOT -and (Test-Path (Join-Path $env:VCPKG_INSTALLATION_ROOT "vcpkg.exe"))) {
        Write-Note "Using vcpkg from VCPKG_INSTALLATION_ROOT: $env:VCPKG_INSTALLATION_ROOT"
        return $env:VCPKG_INSTALLATION_ROOT
    }
    $onPath = Get-Command vcpkg.exe -ErrorAction SilentlyContinue
    if ($onPath) {
        $root = Split-Path $onPath.Source -Parent
        Write-Note "Using vcpkg from PATH: $root"
        return $root
    }
    $local = Join-Path $DepsDir "vcpkg"
    if (-not (Test-Path (Join-Path $local "vcpkg.exe"))) {
        Write-Status "Bootstrapping a local vcpkg into $local"
        Require-Command "git" "Install Git for Windows." | Out-Null
        New-Item -ItemType Directory -Force -Path $DepsDir | Out-Null
        if (-not (Test-Path (Join-Path $local ".git"))) {
            & git clone --depth 1 https://github.com/microsoft/vcpkg.git $local
            if ($LASTEXITCODE -ne 0) { throw "git clone of vcpkg failed" }
        }
        # [KI] Out-Host, or the bat's stdout joins this function's return value and the caller binds Join-Path to an empty first element.
        & (Join-Path $local "bootstrap-vcpkg.bat") -disableMetrics | Out-Host
        if ($LASTEXITCODE -ne 0) { throw "bootstrap-vcpkg.bat failed" }
    }
    return $local
}

# --- Clean -----------------------------------------------------------------
if ($Clean) {
    Write-Status "Cleaning build and dist directories"
    foreach ($d in @($BuildDir, $DistDir)) {
        if (Test-Path $d) { Remove-Item -Recurse -Force $d }
    }
}

if (-not $Version) { $Version = Get-DefaultVersion }
Write-Status "ZandroX Windows compile — configuration=$Configuration version=$Version"

# --- Tooling ---------------------------------------------------------------
Require-Command "cmake" "Install CMake and Visual Studio 2022 (with the C++ workload)." | Out-Null
$VcpkgRoot      = Resolve-Vcpkg
$VcpkgExe       = Join-Path $VcpkgRoot "vcpkg.exe"
$VcpkgInstalled = Join-Path $VcpkgRoot "installed\x64-windows-static"

# --- Dependencies (OpenAL stack — never FMOD) ------------------------------
if ($SkipDeps) {
    Write-Status "Skipping vcpkg install (-SkipDeps)"
} else {
    Write-Status "Installing OpenAL audio dependencies via vcpkg (first run is slow)"
    # [rc4l] Flight 1: glew replaces the hand-rolled GL loader (gl/api) on Windows too -- one
    # loader on every platform, per upstream 69af73d9b/94b06900c.
    & $VcpkgExe install `
        openal-soft:x64-windows-static libsndfile:x64-windows-static mpg123:x64-windows-static `
        opus:x64-windows-static openssl:x64-windows-static glew:x64-windows-static `
        ffmpeg[x264]:x64-windows-static fluidsynth[sndfile]:x64-windows-static
    if ($LASTEXITCODE -ne 0) { throw "vcpkg install failed" }
}

# --- DirectX headers/libs from the Windows SDK -----------------------------
# [rc4l] Zandronum's build wants the legacy DirectX SDK layout ($DXSDK_DIR/Include/d3d9.h,
# $DXSDK_DIR/Lib/x64/dxguid.lib). Those files live in the modern Windows SDK — reshape them.
Write-Status "Setting up DirectX headers/libs from the Windows SDK"
$kits = "${env:ProgramFiles(x86)}\Windows Kits\10"
if (-not (Test-Path $kits)) { $kits = "${env:ProgramFiles}\Windows Kits\10" }
if (-not (Test-Path $kits)) { throw "Windows 10 SDK not found — install it via the Visual Studio installer." }
$ver = (Get-ChildItem "$kits\Include" -Directory |
        Where-Object { $_.Name -match '^\d+\.\d+' } |
        Sort-Object Name -Descending | Select-Object -First 1).Name
Write-Note "Windows SDK version: $ver"
$dx = Join-Path $ScriptRoot "dxsdk"
New-Item -ItemType Directory -Force -Path "$dx\Include", "$dx\Lib\x64" | Out-Null
Copy-Item "$kits\Include\$ver\shared\*" "$dx\Include\" -Recurse -Force -ErrorAction SilentlyContinue
Copy-Item "$kits\Include\$ver\um\*"     "$dx\Include\" -Recurse -Force -ErrorAction SilentlyContinue
Copy-Item "$kits\Lib\$ver\um\x64\*"     "$dx\Lib\x64\" -Force -ErrorAction SilentlyContinue
if (-not (Test-Path "$dx\Include\d3d9.h"))     { throw "d3d9.h not found in Windows SDK $ver" }
if (-not (Test-Path "$dx\Lib\x64\dxguid.lib")) { throw "dxguid.lib not found in Windows SDK $ver" }
$env:DXSDK_DIR = $dx
Write-Note "DXSDK_DIR set to $dx"

# --- Configure (MSVC x64, NO_FMOD, OpenAL) ---------------------------------
# [rc4l] Explicit -D dep paths instead of the vcpkg toolchain file — the toolchain's
# cmake_policy() calls collide with Zandronum's old CMake minimums and break the VS generator.
Write-Status "Configuring CMake ($Generator, x64, OpenAL, STATIC deps)"
# [rc4l] Kept so the replay assertion below has something to read.
New-Item -ItemType Directory -Force -Path $BuildDir | Out-Null
$ConfigureLog = Join-Path $BuildDir "configure.log"
$dep = $VcpkgInstalled
# [rc4l] Static deps (x64-windows-static): link the whole vcpkg static lib set -- the linker
# discards what it doesn't reference -- so libsndfile's transitive codecs (FLAC/vorbis/ogg/opus/
# mpg123/LAME) resolve without hand-listing, plus the Win32 system libs static OpenAL-soft/OpenSSL
# need beyond what the engine already links (advapi32/bcrypt/avrt). Fed via SNDFILE_LIBRARY, whose
# entries are consumed as file PATHS -- so the system libs must be full paths too (bare names get
# resolved relative to the build dir and fail). The SDK's um\x64 libs were copied into $dx\Lib\x64.
# [rc4l] avrt/bcrypt cover the audio stack; the mf*/secur32/strmiids/ws2_32 set is what static ffmpeg
# (libav*) pulls in on Windows for its Media Foundation + networking + DirectShow glue.
# [Doruk-Aksoy] dsound/ksuser are static FluidSynth's audio drivers, linked in though the engine only renders through it.
$sysLibs = @('advapi32','bcrypt','ncrypt','avrt','secur32','ws2_32','mfplat','mfuuid','strmiids','ole32','user32','shlwapi','dsound','ksuser') |
    ForEach-Object { Join-Path "$dx\Lib\x64" ($_ + '.lib') }
$staticLibs = ((Get-ChildItem "$dep\lib\*.lib").FullName + $sysLibs) -join ';'
# [rc4l] Flight 1 needs GLEW on Windows too. vcpkg names the static lib libglew32.lib (not
# glew32.lib), which CMake's find_library(NAMES GLEW glew32) won't match by default -- resolve it by
# glob and pass GLEW_INCLUDE_DIR/GLEW_LIBRARY explicitly. (It also lands in $staticLibs via the glob.)
$glewLib = (Get-ChildItem "$dep\lib" -Filter "*glew*.lib" -ErrorAction SilentlyContinue | Select-Object -First 1)
if (-not $glewLib) { throw "no *glew*.lib found in $dep\lib" }
Write-Note "Resolved GLEW static lib: $($glewLib.Name)"
# [rc4l] ZX_WITH_SYMBOLS=1 (release CI) emits a program PDB for symbol upload. We pass it as a
# cache var, NOT via CMAKE_CXX_FLAGS: overriding CMAKE_CXX_FLAGS wipes MSVC's default /DWIN32
# /D_WINDOWS defines and breaks the build. src/CMakeLists.txt adds /Zi + /DEBUG per-target instead.
$symArgs = @()
if ($env:ZX_WITH_SYMBOLS -eq "1") {
    Write-Status "building with debug symbols (PDB)"
    $symArgs = @("-DZX_WITH_SYMBOLS=ON")
}

# [rc4l] Only a build whose symbols get published may report crashes; see ZX_OFFICIAL_BUILD in
# src/zandronum/CMakeLists.txt. Set by CI, never by a local build.
if ($env:ZX_OFFICIAL_BUILD -eq "1") {
    Write-Status "official build: crash reporting enabled"
    $symArgs += "-DZX_OFFICIAL_BUILD=ON"
}

# [MobiusU9B] Dev-only MCP bridge on the same ZX_MCP_BRIDGE=1 opt-in as mac_compile.sh, passed OFF otherwise so a cached ON never leaks into a normal build.
$bridgeArgs = @("-DFUA_MCP_BRIDGE=OFF")
if ($env:ZX_MCP_BRIDGE -eq "1") {
    Write-Status "MCP bridge: ENABLED (dev build -- do not ship)"
    $bridgeArgs = @("-DFUA_MCP_BRIDGE=ON")
}
# [Doruk-Aksoy] Telemetry, seams and the dev-mode tools (docs/diagnostics.md) only in a test build (ZX_DIAGNOSTICS=1), passed OFF otherwise so a cached ON never reaches a public build.
$diagArgs = @("-DFUA_DIAGNOSTICS=OFF")
if ($env:ZX_DIAGNOSTICS -eq "1") {
    Write-Status "diagnostics: ENABLED (test build - do not ship)"
    $diagArgs = @("-DFUA_DIAGNOSTICS=ON")
}
# [rc4l] Ninja needs MSVC on PATH, which a plain PowerShell lacks, so the script enters Visual Studio's developer shell itself when it is not in one already (CI's is).
if (-not $isVS -and -not (Get-Command cl.exe -ErrorAction SilentlyContinue)) {
    $vswhere = Join-Path ${env:ProgramFiles(x86)} "Microsoft Visual Studio\Installer\vswhere.exe"
    $vsPath = if (Test-Path $vswhere) { & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath } else { $null }
    if (-not $vsPath) { throw "Visual Studio with the C++ workload not found; install it, or pass -Generator 'Visual Studio 17 2022'." }
    Write-Status "Entering the Visual Studio developer shell ($vsPath)"
    & (Join-Path $vsPath "Common7\Tools\Launch-VsDevShell.ps1") -Arch amd64 -HostArch amd64 -SkipAutomaticLocation | Out-Null
}
# [rc4l] Visual Studio takes its platform and toolset here; Ninja Multi-Config gets them from the developer shell and builds the one configuration asked for, since a Debug one breaks on a generated source.
# [Kaori-Chani] CMake's compiler check builds that configuration too, not Debug, whose /Zi
# program database sccache fails to cache.
$genArgs = @(if ($isVS) { "-A", "x64", "-T", "v143" } else { "-DCMAKE_CONFIGURATION_TYPES=$Configuration", "-DCMAKE_TRY_COMPILE_CONFIGURATION=$Configuration" })
& cmake -S (Join-Path $ScriptRoot "src\zandronum") -B $BuildDir -G $Generator @genArgs `
    "-DCMAKE_POLICY_VERSION_MINIMUM=3.5" `
    "-DCMAKE_PREFIX_PATH=$dep" `
    "-DZDOOM_EXE_NAME:STRING=$ExeName" `
    -DNO_FMOD=ON -DNO_OPENAL=OFF `
    -DFORCE_INTERNAL_JPEG=ON -DFORCE_INTERNAL_BZIP2=ON -DFORCE_INTERNAL_ZLIB=ON `
    -DFORCE_INTERNAL_GME=ON `
    "-DCMAKE_CXX_FLAGS=/DWIN32 /D_WINDOWS /EHsc /DAL_LIBTYPE_STATIC /DGLEW_STATIC" `
    "-DCMAKE_C_FLAGS=/DWIN32 /D_WINDOWS /DAL_LIBTYPE_STATIC /DGLEW_STATIC" `
    "-DOPENAL_INCLUDE_DIR=$dep/include/AL" `
    "-DOPENAL_LIBRARY=$dep/lib/OpenAL32.lib" `
    "-DSNDFILE_INCLUDE_DIR=$dep/include" `
    "-DSNDFILE_LIBRARY=$staticLibs" `
    "-DMPG123_INCLUDE_DIR=$dep/include" `
    "-DMPG123_LIBRARIES=$dep/lib/mpg123.lib" `
    "-DOPUS_INCLUDE_DIR=$dep/include/opus" `
    "-DOPUS_LIBRARIES=$dep/lib/opus.lib" `
    "-DGLEW_INCLUDE_DIR=$dep/include" `
    "-DGLEW_LIBRARY=$($glewLib.FullName)" `
    "-DOPENSSL_ROOT_DIR=$dep" "-DOPENSSL_USE_STATIC_LIBS=ON" `
    "-DDYN_FLUIDSYNTH=OFF" "-DFLUIDSYNTH_INCLUDE_DIR=$dep/include" "-DFLUIDSYNTH_LIBRARIES=$dep/lib/libfluidsynth-3.lib" `
    @symArgs @bridgeArgs @diagArgs | Tee-Object -FilePath $ConfigureLog
if ($LASTEXITCODE -ne 0) { throw "cmake configure failed" }

# [rc4l] Instant replay is OPTIONAL to CMake -- without FFmpeg it compiles as a no-capture stub and
# nothing fails -- so the only way to tell a full build from a feature-stripped one is this line in
# the configure output. CI already asserts on it (_build.yml greps build.log); asserting here too
# means a local run of this script cannot quietly produce something a release never would.
if (-not (Select-String -Path $ConfigureLog -Pattern "FUA replay: FFmpeg found" -Quiet)) {
    throw "CMake did not enable instant replay (no 'FUA replay: FFmpeg found' in $ConfigureLog). Re-run without -SkipDeps so vcpkg installs ffmpeg[x264]."
}

# --- Build -----------------------------------------------------------------
Write-Status "Building ($Configuration)"
$buildArgs = @(if ($isVS) { "--", "-m" })
& cmake --build $BuildDir --config $Configuration @buildArgs
if ($LASTEXITCODE -ne 0) { throw "cmake build failed" }

$exe = Join-Path $BuildDir "$Configuration\$ExeName.exe"
if (-not (Test-Path $exe)) { throw "$ExeName.exe missing — the build failed" }
Write-Status "Compiled: $exe"

if ($NoPackage) {
    Write-Status "Done (compile only; -NoPackage)"
    return
}

# --- Package (mirrors CI so a dev build matches a release) ------------------
Write-Status "Packaging dist-windows/"
$out = Join-Path $BuildDir $Configuration
New-Item -ItemType Directory -Force -Path $DistDir | Out-Null
Copy-Item "$out\$ExeName.exe" $DistDir\
Copy-Item "$out\*.pk3" $DistDir\ -ErrorAction SilentlyContinue

# [rc4l] Ship Freedoom so the zip is playable without a separate IWAD (BSD-3-clause, clause 2
# requires the notice to accompany binary distributions).
# Both phases: Phase 1 is what stands in for doom.wad, and the wildcard copy below would happily
# ship half of them.
foreach ($wad in @("freedoom1.wad", "freedoom2.wad")) {
    if (-not (Test-Path (Join-Path $ScriptRoot "tools\freedoom\$wad"))) {
        throw "tools/freedoom/$wad missing — the zip would ship without a game to fall back on"
    }
}
# [rc4l] Into iwads/, not loose beside the exe. A player opening the folder should see a program to
# run, not a pile of game data they did not put there. The engine is told about the folder in
# features/wad-download/zx_wadsearch.cpp.
#
# THIS IS THE SCRIPT CI ACTUALLY RUNS. The same move was made in windows_build.ps1,
# windows10_compile.ps1, linux_compile.sh and mac_compile.sh, and missing this one meant the release
# zip still shipped them loose -- and shipped no fuamega.wad at all, because only this path had never
# learned to. Four packaging scripts were changed and the fifth was the one that mattered.
$IwadDir = Join-Path $DistDir "iwads"
New-Item -ItemType Directory -Force -Path $IwadDir | Out-Null
Copy-Item (Join-Path $ScriptRoot "tools\freedoom\*.wad") $IwadDir\

# The notice stays at the top level: clause 2 wants it to accompany the distribution, and a notice
# filed inside a data folder is one nobody opens.
Copy-Item (Join-Path $ScriptRoot "tools\freedoom\License.txt") "$DistDir\FREEDOOM-LICENSE.txt"

# [rc4l] Our own base data for total conversions that ship no base file of their own. Checked rather
# than copied blind, the same as Freedoom above: without it Mega Man 8-bit Deathmatch is unhostable,
# which is exactly what every release built by this script has been.
if (-not (Test-Path (Join-Path $ScriptRoot "tools\mkiwad\fuamega.wad"))) {
    throw "tools/mkiwad/fuamega.wad missing, so rebuild it with tools/mkiwad/mkiwad.py"
}
Copy-Item (Join-Path $ScriptRoot "tools\mkiwad\fuamega.wad") $IwadDir\

# [rc4l] The addon catalogue. Required rather than best-effort: the HOST tab reads it from beside the
# exe, and a build without it offers nothing to host.
$catalogue = Join-Path $ScriptRoot "catalogue"
if (-not (Test-Path $catalogue)) { throw "catalogue/ missing -- the HOST tab would have nothing to offer" }
Copy-Item $catalogue $DistDir -Recurse -Force

# [Doruk-Aksoy] The soundfont FluidSynth plays MIDI with ($PROGDIR/soundfonts), required since without it music falls back to OPL.
if (-not (Test-Path (Join-Path $ScriptRoot "tools\soundfonts\GeneralUser-GS.sf2"))) { throw "tools/soundfonts/GeneralUser-GS.sf2 missing -- MIDI would fall back to OPL" }
$SoundfontDir = Join-Path $DistDir "soundfonts"
New-Item -ItemType Directory -Force -Path $SoundfontDir | Out-Null
Copy-Item (Join-Path $ScriptRoot "tools\soundfonts\GeneralUser-GS*") $SoundfontDir\

# [Doruk-Aksoy] The modding docs site (docs/index.html), so every download carries the reference for its own build.
$docs = Join-Path $DistDir "docs"
if (Test-Path $docs) { Remove-Item -Recurse -Force $docs }
Copy-Item (Join-Path $ScriptRoot "docs\modding") $docs -Recurse

# [rc4l] GPL-3.0 sections 4-6: the binary must carry the license text and point at the source.
Copy-Item (Join-Path $ScriptRoot "LICENSE.txt") $DistDir\
Copy-Item (Join-Path $ScriptRoot "THIRD-PARTY-NOTICES.txt") $DistDir\

# [rc4l] Deps are statically linked (x64-windows-static), so there are NO runtime DLLs to ship;
# the app folder is just the exe + pk3s. Guard against a silent regression to dynamic linking.
if (Get-ChildItem "$DistDir\*.dll" -ErrorAction SilentlyContinue) {
    throw "unexpected DLL(s) in dist-windows — deps should be static; check the vcpkg triplet"
}
Write-Note "static build: no runtime DLLs in dist-windows"

$zip = Join-Path $ScriptRoot "ForkUnderA-$Version-windows-x64.zip"
if (Test-Path $zip) { Remove-Item -Force $zip }
Compress-Archive -Path "$DistDir\*" -DestinationPath $zip -Force
Write-Status "Done: $zip"
