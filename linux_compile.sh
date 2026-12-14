#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 rc4l

# [rc4l] Compile ZandroX on Linux from the in-repo source — the native, no-Docker path.
#
# A Linux contributor runs this directly to build and package ZandroX. It is also the
# single source of truth for the build: package-linux.sh runs THIS script inside an
# Ubuntu 22.04 container to produce the release tarball with wide glibc compatibility,
# so a dev build and a release build share exactly one code path.
#
# De-Zandronum principle — this is ZandroX, not upstream Zandronum: OpenAL only (never
# FMOD), and it compiles the source already in this repo (src/zandronum) rather than
# downloading Zandronum. FMOD/GTK stay off.
#
#   ./linux_compile.sh                     # full client build + tarball
#   SERVERONLY=ON ./linux_compile.sh       # headless server build
#   ./linux_compile.sh --profile offline   # another build profile: desktop, server or offline
#   VERSION=v0.1.0 ./linux_compile.sh      # stamp a version into the tarball name
#   ./linux_compile.sh --install-deps      # apt-install the build dependencies first (uses sudo)
#   ./linux_compile.sh --no-package        # compile only, skip the tarball
set -euo pipefail
cd "$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"

SERVERONLY="${SERVERONLY:-OFF}"
PROFILE="${PROFILE:-}"
VERSION="${VERSION:-}"
NO_PACKAGE=OFF
INSTALL_DEPS=OFF

while [ $# -gt 0 ]; do
  case "$1" in
    --serveronly)   SERVERONLY=ON ;;
    --profile)      PROFILE="${2:-}"; shift ;;
    --no-package)   NO_PACKAGE=ON ;;
    --install-deps) INSTALL_DEPS=ON ;;
    --version)      VERSION="${2:-}"; shift ;;
    *) echo "unknown option: $1" >&2; exit 2 ;;
  esac
  shift
done

# [rc4l] A profile is a linux-<profile> preset in src/zandronum/CMakePresets.json, where its switches live; --serveronly is the server's.
if [ -z "$PROFILE" ]; then
  if [ "$SERVERONLY" = "ON" ]; then PROFILE=server; else PROFILE=desktop; fi
fi
if [ "$PROFILE" = "server" ]; then SERVERONLY=ON; fi
if [ "$SERVERONLY" = "ON" ] && [ "$PROFILE" != "server" ]; then echo "--serveronly is the server profile, not $PROFILE" >&2; exit 2; fi

# [rc4l] Deps mirror Dockerfile.linux-build so native and containerised builds match:
# OpenSSL/Opus/zlib/bzip2/jpeg + Python3, SDL2 + OpenGL/GLU/GLEW + GME for the client,
# and the OpenAL stack (libopenal + libsndfile + libmpg123) that replaces FMOD.
# [rc4l] The X11, XCB and Wayland headers are the Vulkan backend's, since Vulkan's surface headers include them.
DEPS=(
  build-essential cmake ninja-build git python3 pkg-config ca-certificates
  libssl-dev libopus-dev zlib1g-dev libbz2-dev libjpeg-dev
  libsdl2-dev libgl1-mesa-dev libglu1-mesa-dev libglew-dev libgme-dev
  libx11-dev libx11-xcb-dev libxcb1-dev libxrandr-dev libwayland-dev
  libopenal-dev libsndfile1-dev libmpg123-dev
  libavcodec-dev libavformat-dev libavutil-dev libswscale-dev
  libcurl4-openssl-dev
)

if [ "$INSTALL_DEPS" = "ON" ]; then
  echo "==> Installing build dependencies (apt)"
  sudo apt-get update
  sudo apt-get install -y --no-install-recommends "${DEPS[@]}"
fi

# [rc4l] Fail early with the exact package list rather than deep in a confusing CMake error.
for tool in cmake ninja git python3; do
  command -v "$tool" >/dev/null 2>&1 || {
    echo "ERROR: '$tool' not found. Install the build dependencies first:" >&2
    echo "       sudo apt-get install -y ${DEPS[*]}" >&2
    echo "       (or re-run with --install-deps)" >&2
    exit 1
  }
done

echo "==> Configuring the linux-$PROFILE preset"
# [rc4l] Drop the cache but keep object files: a cache written before libopenal-dev was present
# keeps NO_OPENAL=OFF with no OPENAL_LIBRARY, silently producing a soundless binary.
rm -f build-linux/CMakeCache.txt

# [rc4l] ZX_WITH_SYMBOLS=1 (set by release CI) builds with debug info and splits it into
# forkundera.debug via RELEASE_WITH_DEBUG_FILE, keeping the shipped binary stripped/lean. The
# .debug file is uploaded to GlitchTip so crashes symbolicate. --build-id links the two.
# [rc4l] Only a build whose symbols get published may report crashes; see ZX_OFFICIAL_BUILD in
# src/zandronum/CMakeLists.txt. Set by CI, never by a local build.
OFFICIAL_ARGS=()
if [ "${ZX_OFFICIAL_BUILD:-0}" = "1" ]; then
  echo "==> official build: crash reporting enabled"
  OFFICIAL_ARGS=( -DZX_OFFICIAL_BUILD=ON )
fi

SYM_ARGS=()
if [ "${ZX_WITH_SYMBOLS:-0}" = "1" ]; then
  echo "==> building with debug symbols (ZX_WITH_SYMBOLS=1)"
  SYM_ARGS=( -DRELEASE_WITH_DEBUG_FILE=ON
             -DCMAKE_CXX_FLAGS=-g -DCMAKE_C_FLAGS=-g
             -DCMAKE_EXE_LINKER_FLAGS=-Wl,--build-id )
fi

# [rc4l] Dev-only in-engine MCP control bridge, same opt-in as mac_compile.sh (ZX_MCP_BRIDGE=1), off
# by default so release builds carry no remote-control surface.
BRIDGE_ARGS=( -DFUA_MCP_BRIDGE=OFF )
if [ "${ZX_MCP_BRIDGE:-0}" = "1" ]; then
  BRIDGE_ARGS=( -DFUA_MCP_BRIDGE=ON )
  echo "==> MCP bridge: ENABLED (dev build -- do not ship)"
fi

# [Doruk-Aksoy] Telemetry, seams and the dev-mode tools (docs/diagnostics.md) only in a test build (ZX_DIAGNOSTICS=1), passed OFF otherwise so a cached ON never reaches a public build; the bridge turns it on by itself.
DIAG_ARGS=( -DFUA_DIAGNOSTICS=OFF )
if [ "${ZX_DIAGNOSTICS:-0}" = "1" ]; then
  DIAG_ARGS=( -DFUA_DIAGNOSTICS=ON )
  echo "==> diagnostics: ENABLED (test build -- do not ship)"
fi

# [rc4l] ZX_TSAN=1 builds with ThreadSanitizer, for the game thread's CI job; never for a release.
TSAN_ARGS=()
if [ "${ZX_TSAN:-0}" = "1" ]; then
  echo "==> ThreadSanitizer build (ZX_TSAN=1) -- do not ship"
  TSAN_ARGS=( -DCMAKE_CXX_FLAGS="-fsanitize=thread -g -O1" -DCMAKE_C_FLAGS="-fsanitize=thread -g -O1"
              -DCMAKE_EXE_LINKER_FLAGS=-fsanitize=thread )
fi

cmake -S src/zandronum --preset "linux-$PROFILE" \
  "${BRIDGE_ARGS[@]}" "${DIAG_ARGS[@]}" "${SYM_ARGS[@]}" "${OFFICIAL_ARGS[@]}" "${TSAN_ARGS[@]}"

echo "==> Building"
# [rc4l] ZX_KEEP_GOING=1 compiles past a failing file, so one run reports every compile error.
cmake --build build-linux -j"$(nproc)" ${ZX_KEEP_GOING:+-- -k 0}

# [rc4l] Refuse to package a client that cannot make sound; this shipped once already.
if [ "$SERVERONLY" != "ON" ]; then
  if ! ldd build-linux/forkundera | grep -q libopenal; then
    echo "ERROR: forkundera is not linked against libopenal — the build has no sound." >&2
    echo "       Check the OpenAL detection in the configure output above." >&2
    exit 1
  fi
  echo "==> sound OK: $(ldd build-linux/forkundera | grep libopenal | tr -s ' ')"
fi

if [ "$NO_PACKAGE" = "ON" ]; then
  echo "==> Done (compile only; --no-package)"
  exit 0
fi

# --- Package ---------------------------------------------------------------
ARCH="$(uname -m)"

# [rc4l] The serveronly tarball must not be named like the client one. Both land in dist-linux/, and
# CI now builds both in the same job, so a shared name meant the second silently overwrote the first
# and the release carried one binary under a name promising the other.
if [ "$SERVERONLY" = "ON" ]; then KIND="-server"; else KIND=""; fi

if [ -n "$VERSION" ]; then
  NAME="ForkUnderA-$VERSION-linux-$ARCH$KIND"
else
  NAME="ForkUnderA-linux-$ARCH$KIND"
fi
STAGE="dist-linux/$NAME"
rm -rf "$STAGE"; mkdir -p "$STAGE"

# [rc4l] SERVERONLY renames the target to forkundera-server; copying the hardcoded client name
# shipped whatever stale client binary happened to be in the build directory.
if [ "$SERVERONLY" = "ON" ]; then BIN=forkundera-server; else BIN=forkundera; fi
[ -f "build-linux/$BIN" ] || { echo "ERROR: build-linux/$BIN not found" >&2; exit 1; }
cp "build-linux/$BIN" "$STAGE"/
cp build-linux/*.pk3 "$STAGE"/
[ -f README.md ] && cp README.md "$STAGE"/ || true

# [rc4l] The client's icon and a script that adds it to the desktop's application menu; the window icon itself comes from the core pk3.
if [ "$SERVERONLY" != "ON" ]; then
  cp src/zandronum/wadsrc/static/fua_appicon.png "$STAGE"/forkundera.png
  cp tools/install-desktop-entry.sh "$STAGE"/
  chmod +x "$STAGE"/install-desktop-entry.sh
fi

# [rc4l] Ship Freedoom so the tarball is playable without a separate IWAD. It is
# BSD-3-clause, whose clause 2 requires the notice to accompany binary distributions.
# Both phases: Phase 1 stands in for doom.wad and Phase 2 for doom2.wad, and the wildcard copy
# would happily ship half of them.
for wad in freedoom1.wad freedoom2.wad; do
  [ -f "tools/freedoom/$wad" ] || { echo "ERROR: tools/freedoom/$wad missing -- the tarball would ship without a game to fall back on" >&2; exit 1; }
done
# [rc4l] Into iwads/, not loose beside the binary. Somebody opening the tarball should see a program
# to run rather than a pile of game data they cannot tell from their own. The engine is told about
# the folder in features/wad-download/zx_wadsearch.cpp, on every launch rather than only on a fresh
# config, so an update that moves them does not strand an existing player.
mkdir -p "$STAGE"/iwads
cp tools/freedoom/*.wad "$STAGE"/iwads/

# The licence stays at the top level: clause 2 wants it to accompany the distribution, and a notice
# filed inside a data folder is one nobody opens.
cp tools/freedoom/License.txt "$STAGE"/FREEDOOM-LICENSE.txt

# [rc4l] Our own base data for total conversions that ship no base file of their own. Built by
# tools/mkiwad and entirely generated, so it carries nobody else's work. Checked for the same
# reason the two above are: without it that catalogue entry is unhostable.
[ -f tools/mkiwad/fuamega.wad ] || { echo "ERROR: tools/mkiwad/fuamega.wad missing, so rebuild it with tools/mkiwad/mkiwad.py" >&2; exit 1; }
cp tools/mkiwad/fuamega.wad "$STAGE"/iwads/

# [rc4l] The addon catalogue. Required rather than best-effort: the HOST tab reads it from beside
# the binary, and a build without it offers nothing to host.
[ -d catalogue ] || { echo "ERROR: catalogue/ missing -- the HOST tab would have nothing to offer" >&2; exit 1; }
cp -r catalogue "$STAGE"/

# [Doruk-Aksoy] The soundfont FluidSynth plays MIDI with ($PROGDIR/soundfonts), required since ZMusic finds no other.
[ -f tools/soundfonts/GeneralUser-GS.sf2 ] || { echo "ERROR: tools/soundfonts/GeneralUser-GS.sf2 missing -- MIDI would have no soundfont" >&2; exit 1; }
mkdir -p "$STAGE"/soundfonts
cp tools/soundfonts/GeneralUser-GS* "$STAGE"/soundfonts/
# [Doruk-Aksoy] The FM banks the ADL and OPN synths can pick ($PROGDIR/fm_banks), as UZDoom ships them.
mkdir -p "$STAGE"/fm_banks
cp tools/fm_banks/*.wopl tools/fm_banks/*.wopn tools/fm_banks/*.txt "$STAGE"/fm_banks/

# [Doruk-Aksoy] The modding docs site (docs/index.html), so every download carries the reference for its own build.
rm -rf "$STAGE"/docs
cp -r docs/modding "$STAGE"/docs

# [rc4l] GPL-3.0 sections 4-6: the binary must carry the license text and say where the
# corresponding source is, so these are required rather than best-effort.
cp LICENSE.txt "$STAGE"/
cp THIRD-PARTY-NOTICES.txt "$STAGE"/

tar czf "dist-linux/$NAME.tar.gz" -C dist-linux "$NAME"
echo "=== packaged: dist-linux/$NAME.tar.gz ==="
ls -la "dist-linux/$NAME.tar.gz"
echo "--- contents ---"
tar tzf "dist-linux/$NAME.tar.gz"
