#!/usr/bin/env bash
# Copies SDL's Java sources out of a configured Android build. SDL refuses to start when they are
# not from the release that libmain.so was built with, so run this after an Aurora update changes
# AURORA_SDL3_VERSION.
set -euo pipefail

root="$(cd "$(dirname "$0")/../../.." && pwd)"
src="${1:-$root/build/android-arm64-relwithdebinfo/_deps/sdl-src}/android-project/app/src/main/java/org/libsdl/app"
dst="$root/platforms/android/app/src/main/java/org/libsdl/app"

if [[ ! -d "$src" ]]; then
  echo "SDL's Java sources are not in $src" >&2
  echo "Run 'cmake --preset android-arm64-relwithdebinfo' first, or pass SDL's source directory." >&2
  exit 1
fi

rm -f "$dst"/*.java
cp "$src"/*.java "$dst"/
echo "Copied SDL's Java sources from $src"
