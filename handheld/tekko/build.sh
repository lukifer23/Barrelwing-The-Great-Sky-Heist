#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/../.."
out=${TEKKO_HOME_OUT:-artifacts/tekko-home}
tools=artifacts/tekko-tools/python
sdk=${TEKKO_SDK:?Provide the private target SDL2 and zlib library directory}
test -f "$sdk/libSDL2.so" && test -f "$sdk/libz.so"
PYTHONPATH="$tools" python3 handheld/tekko/art.py "$out"
sh -n handheld/tekko/launcher.sh
flags=(-std=c11 -Wall -Wextra -Werror -O2 -I"$out" -I/usr/include/SDL2 handheld/tekko/home.c)
cc "${flags[@]}" -lSDL2 -lz -o "$out/verify-home"
SDL_VIDEODRIVER=dummy SDL_RENDER_DRIVER=software "$out/verify-home" --verify
"$tools/ziglang/zig" cc -target arm-linux-gnueabihf.2.36 -mcpu=cortex_a7 "${flags[@]}" -L"$sdk" -lSDL2 -lz -s -o "$out/barrelwing-home"
readelf -d "$out/barrelwing-home" | grep NEEDED
readelf -l "$out/barrelwing-home" | grep 'ld-linux-armhf.so.3'
sha256sum "$out/barrelwing-home" handheld/tekko/launcher.sh
