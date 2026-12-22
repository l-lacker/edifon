#!/bin/sh
# Builds Edifon for this Linux or macOS and packs it: dist/edifon-<version>-<system>-<machine>.tar.gz (or .zip on macOS).
#
#   tools/dev/package-unix.sh [--sdl <SDL 2 source folder>] [--host <edifon-engine.exe>] [--no-tests]
#
# The engine host is a 32-bit Windows program. It is built here when i686-w64-mingw32-g++ is on the path; else name one
# with --host, for example from the Windows package of the same version. --sdl links SDL 2 in, so that the package runs
# where SDL is not installed. Yamaha's files are never part of a package.
set -eu
start=$PWD
cd "$(dirname "$0")/../.."
sdl="" host="" tests=1
while [ $# -gt 0 ]; do
  case "$1" in
    --sdl) sdl=$(cd "$start" && cd "$2" && pwd); shift 2 ;;
    --host) host=$(cd "$start" && cd "$(dirname "$2")" && pwd)/$(basename "$2"); shift 2 ;;
    --no-tests) tests=0; shift ;;
    *) echo "unknown argument: $1" >&2; exit 2 ;;
  esac
done
version=$(sed -n 's/^#define EDIFON_VERSION_STRING "\(.*\)"/\1/p' src/core/version.h)
system=$(uname -s | tr 'A-Z' 'a-z')
machine=$(uname -m)
preset=linux-release
if [ "$system" = darwin ]; then system=macos machine=universal preset=macos-release; fi

if [ -z "$host" ]; then
  if command -v i686-w64-mingw32-g++ >/dev/null 2>&1; then
    cmake --preset mingw-i686-release -DEDIFON_BUILD_TESTS=OFF -B build/engine-host >/dev/null
    cmake --build build/engine-host --target edifon-engine
    i686-w64-mingw32-strip -o build/engine-host/edifon-engine-stripped.exe build/engine-host/bin/edifon-engine.exe
    host=$PWD/build/engine-host/edifon-engine-stripped.exe
  else
    echo "No engine host: install MinGW-w64 for i686 or name an edifon-engine.exe with --host." >&2
    exit 1
  fi
fi
cmake --preset "$preset" -DEDIFON_ENGINE_HOST="$host" -DEDIFON_SDL2_SOURCE="$sdl" >/dev/null
cmake --build --preset "$preset"
if [ "$tests" = 1 ]; then ctest --preset "$preset"; fi

name=edifon-$version-$system-$machine
rm -rf "dist/$name"
mkdir -p "dist/$name"
if [ "$system" = macos ]; then
  cmake --install "build/$preset" --prefix "dist/$name" --strip >/dev/null
  # without a signature of any kind a Mac with Apple's own processor refuses to start a program
  codesign --force --deep --sign - "dist/$name/Edifon.app"
  (cd dist && rm -f "$name.zip" && ditto -c -k --keepParent "$name" "$name.zip")
  echo "dist/$name.zip"
else
  cmake --install "build/$preset" --prefix "dist/$name" --strip >/dev/null
  tar -C dist --owner=0 --group=0 -czf "dist/$name.tar.gz" "$name"
  echo "dist/$name.tar.gz"
fi
