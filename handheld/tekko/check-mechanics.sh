#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/../.."
out=artifacts/tekko-home
mkdir -p "$out"
zig=artifacts/tekko-tools/python/ziglang/zig
flags=(-target arm-linux-gnueabihf.2.36 -mcpu=cortex_a7 -O2 -s)
"$zig" cc "${flags[@]}" -Wall -Wextra -Werror handheld/tekko/refresh.c -o "$out/refresh"
"$zig" c++ "${flags[@]}" -std=c++20 -Ihandheld/native -Ibuild/native/content handheld/tekko/mechanics.cpp handheld/native/campaign.cpp -o "$out/mechanics"
sha256sum "$out/refresh" "$out/mechanics"
