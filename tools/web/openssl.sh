#!/usr/bin/env bash
# [rc4l] Builds a pinned OpenSSL's static libcrypto and libssl with the pinned Emscripten, installed into build-web-deps/openssl/.
# [rc4l] CMake finds it with -DCMAKE_FIND_ROOT_PATH=<that dir>, since Emscripten's toolchain searches only under its find roots, which OPENSSL_ROOT_DIR alone is not.
# [rc4l] MAKE names the make to use, such as emsdk's mingw32-make on Windows, and JOBS caps the compile.
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(cd "$HERE/../.." && pwd)"
VER=3.5.10
SHA256=809c73022dfbda5dc7c6c6908cb838d59cbbace61c02f4e6b5cbf0b3c456ca03
DEPS="$ROOT/build-web-deps"
PREFIX="$DEPS/openssl"
SRC="$DEPS/openssl-$VER"
TARBALL="$DEPS/openssl-$VER.tar.gz"

# [rc4l] -pthread because the engine's wasm shares its memory between threads, which wasm-ld allows only when every object was built for it.
OPTIONS="linux-generic32 no-asm no-shared no-pic no-tests no-apps no-engine no-docs no-dso no-afalgeng no-ui-console -pthread"
if [ "$(cat "$PREFIX/options" 2>/dev/null)" = "$VER $OPTIONS" ] && [ -f "$PREFIX/lib/libcrypto.a" ]; then
  echo "OpenSSL $VER already in $PREFIX"; exit 0
fi

: "${EMSDK:?set EMSDK to an emsdk checkout with 4.0.0 activated (tools/web/README.md)}"
# [rc4l] On Windows emsdk's own Python is a python.exe, which its shell setup does not look for.
if [ -z "${EMSDK_PYTHON:-}" ]; then
  for p in "$EMSDK"/python/*/python.exe; do [ -f "$p" ] && export EMSDK_PYTHON="$p"; done
fi
EMSDK_QUIET=1 source "$EMSDK/emsdk_env.sh"

mkdir -p "$DEPS"
[ -f "$TARBALL" ] || curl -fsSL -o "$TARBALL" "https://github.com/openssl/openssl/releases/download/openssl-$VER/openssl-$VER.tar.gz"
echo "$SHA256  $TARBALL" | sha256sum -c -
rm -rf "$SRC" "$PREFIX"
tar xzf "$TARBALL" -C "$DEPS"
# [rc4l] Git for Windows' perl cannot load IPC::Cmd or Pod::Usage, which OpenSSL's build loads but never calls with a named target, so empty ones stand in.
if ! perl -MIPC::Cmd -MPod::Usage -e1 2>/dev/null; then
  mkdir -p "$DEPS/perl5/IPC" "$DEPS/perl5/Pod"
  echo 'package IPC::Cmd; sub can_run {} 1;' > "$DEPS/perl5/IPC/Cmd.pm"
  echo 'package Pod::Usage; 1;' > "$DEPS/perl5/Pod/Usage.pm"
  # [rc4l] MSYS2_ENV_CONV_EXCL keeps msys from rewriting the path to C:/..., which perl would split at the colon.
  export PERL5LIB="$DEPS/perl5" MSYS2_ENV_CONV_EXCL=PERL5LIB
fi
cd "$SRC"
# shellcheck disable=SC2086
perl ./Configure $OPTIONS --prefix="$PREFIX" --libdir=lib CC=emcc AR=emar RANLIB=emranlib
# [rc4l] On Windows libcrypto's archive commands pass the 32K command-line limit, so make writes each object list to its own response file for emar.
case "$(uname -s)" in MINGW*|MSYS*|CYGWIN*)
  perl -pi -e 's/^\t\$\(AR\) \$\(ARFLAGS\) (\S+) (.*)/\t\$(file >$1.$..rsp,$2)\n\t\$(AR) \$(ARFLAGS) $1 \@$1.$..rsp/' Makefile ;;
esac
"${MAKE:-make}" -j"${JOBS:-$(nproc)}" build_libs
"${MAKE:-make}" install_dev
echo "$VER $OPTIONS" > "$PREFIX/options"
