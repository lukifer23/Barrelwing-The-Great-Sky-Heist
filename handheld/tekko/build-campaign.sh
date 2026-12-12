#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/../.."
sdk=${TEKKO_SDK:?Set TEKKO_SDK to the private ARM SDL2 library directory}
test -r "$sdk/libSDL2.so"
npm run export:native
node --import tsx tests/native-flight.ts
bash tests/tekko-home.sh
tools=artifacts/tekko-tools/python
out=$(mktemp -d artifacts/tekko-native-XXXXXXXX)
echo "$out"
PYTHONPATH="$tools" python3 handheld/tekko/font.py >"$out/font.inc"
assets=build/native/content
flags=(-O2 -std=c++20 -I"$out" -I/usr/include/SDL2 -I"$assets" -Ihandheld/native
       handheld/tekko/campaign.cpp handheld/native/campaign.cpp handheld/native/journal.cpp -Ihandheld/gba/include handheld/gba/src/course.cpp handheld/gba/src/challenge.cpp)
g++ -Wall -Wextra -Wno-missing-field-initializers -Werror "${flags[@]}" -lSDL2 -pthread -o "$out/verify"
SDL_VIDEODRIVER=dummy SDL_RENDER_DRIVER=software SDL_AUDIODRIVER=dummy "$out/verify" "$assets" "$out/host" --verify
SDL_VIDEODRIVER=dummy SDL_RENDER_DRIVER=software SDL_AUDIODRIVER=dummy "$out/verify" "$assets" "$out/pace" --pace
g++ -O2 -std=c++20 -Ihandheld/native -I"$assets" handheld/tekko/mechanics.cpp handheld/native/campaign.cpp -o "$out/mechanics"
"$out/mechanics"
"$tools/ziglang/zig" c++ -target arm-linux-gnueabihf.2.36 -mcpu=cortex_a7 "${flags[@]}" -L"$sdk" -lSDL2 -s -o "$out/bw-campaign"
readelf -d "$out/bw-campaign" | grep NEEDED
readelf -l "$out/bw-campaign" | grep 'ld-linux-armhf.so.3'
mkdir "$out/content"
while IFS= read -r file; do
    [[ $file =~ ^[a-z0-9_]+\.(pcm|rgba|wav)$ ]]
    test -s "$assets/$file"
    cp "$assets/$file" "$out/content/"
done < "$assets/runtime-files.txt"
(cd "$out" && sha256sum bw-campaign content/* > SHA256SUMS && tar --mtime=@0 --sort=name --owner=0 --group=0 -czf campaign.tgz bw-campaign content SHA256SUMS && sha256sum campaign.tgz)

TEKKO_HOME_OUT="$out/home" bash handheld/tekko/build.sh
cp "$out/home/barrelwing-home" "$out/menu"
cp handheld/tekko/launcher.sh "$out/"
{
    git rev-parse HEAD
    if git diff --quiet HEAD && test -z "$(git ls-files -o --exclude-standard)"; then echo clean; else echo dirty; fi
    "$tools/ziglang/zig" version
    node --version
    pkg-config --modversion sdl2
    sha256sum < "$sdk/libSDL2.so"
} > "$out/build.txt"
(
    cd "$out"
    sha256sum menu launcher.sh >> SHA256SUMS
    sha256sum --quiet -c SHA256SUMS
    tar --mtime=@0 --sort=name --owner=0 --group=0 -czf native.tgz menu launcher.sh bw-campaign content SHA256SUMS
    sha256sum native.tgz > native.tgz.sha256
    sha256sum -c native.tgz.sha256
)
echo "Home and campaign package $out/native.tgz"
