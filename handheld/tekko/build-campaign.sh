#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/../.."
if (( $# > 1 )) || [[ $# = 1 && $1 != --host-only ]]; then
    echo 'Usage: build-campaign.sh [--host-only]' >&2
    exit 2
fi
if (( $# == 0 )); then
    sdk=${TEKKO_SDK:?Set TEKKO_SDK to the private ARM SDL2 library directory}
    test -r "$sdk/libSDL2.so"
fi
npm run export:native
node --import tsx tests/native-flight.ts
node --import tsx tests/tekko-campaign.ts
bash tests/tekko-home.sh
tools=artifacts/tekko-tools/python
mkdir -p artifacts
out=$(mktemp -d artifacts/tekko-native-XXXXXXXX)
echo "$out"
PYTHONPATH="$tools" python3 handheld/tekko/font.py >"$out/font.inc"
assets=build/native/content
python3 handheld/tekko/embed.py "$assets" >"$out/resources.inc"
flags=(-std=c++20 -I"$out" -I/usr/include/SDL2 -I"$assets" -Ihandheld/native -Ihandheld/gba/include)
sources=(handheld/native/campaign.cpp handheld/native/journal.cpp handheld/gba/src/course.cpp handheld/gba/src/challenge.cpp)

# All probes get separate throwaway saves, even if run on a Linux gaming desktop.
(
    export SDL_VIDEODRIVER=dummy SDL_RENDER_DRIVER=software SDL_AUDIODRIVER=dummy
    host=(-O2 -Wall -Wextra -Werror -Wno-missing-field-initializers -pthread "${flags[@]}")
    if [[ ${TEKKO_SANITIZE:-0} == 1 ]]; then
        host+=(-O1 -g1 -fsanitize=address,undefined -fno-sanitize-recover=all
               -fno-omit-frame-pointer -D_GLIBCXX_ASSERTIONS -fno-pie -no-pie)
    fi
    objects=()
    for source in "${sources[@]}"; do
        obj="$out/$(basename "$source" .cpp).o"
        g++ "${host[@]}" -c "$source" -o "$obj"
        objects+=("$obj")
    done
    probe() {
        local name=$1 file=$2
        shift 2
        g++ "${host[@]}" "$file" "${objects[@]}" -lSDL2 -o "$out/$name"
        "$out/$name" "$@"
    }
    for name in verify-routes verify-clean verify-gems mechanics verify-seams verify-audio; do
        probe "$name" "handheld/tekko/$name.cpp"
    done
    "$out/verify-routes" --stress "${TEKKO_STRESS:-2}"
    probe verify-encounters handheld/tekko/verify-encounters.cpp "$out/encounters"
    probe verify-controls handheld/tekko/verify-controls.cpp "$out/pad"
    probe verify-journal handheld/native/verify.cpp "$out/journal"
    capture=()
    if [[ ${TEKKO_CAPTURE:-0} == 1 || ${TEKKO_GLES:-0} == 1 ]]; then capture+=(--capture); fi
    probe verify-tour handheld/tekko/verify-tour.cpp "$out/tour" "${capture[@]}"
    if [[ ${TEKKO_GLES:-0} == 1 ]]; then
        LIBGL_ALWAYS_SOFTWARE=1 MESA_SHADER_CACHE_DIR="$PWD/$out" "$out/verify-tour" "$out/gles" --gles
        node --import tsx tests/tekko-render.ts "$out/tour" "$out/gles"
    fi
    probe verify handheld/tekko/campaign.cpp "$out/no-external-assets" "$out/host" --verify
    "$out/verify" "$out/no-external-assets" "$out/pace" --pace
)
echo "Tekko Linux checks passed in $out"
if (( $# )); then exit 0; fi

"$tools/ziglang/zig" c++ -target arm-linux-gnueabihf.2.36 -mcpu=cortex_a7 -O2 "${flags[@]}" \
    handheld/tekko/campaign.cpp "${sources[@]}" -L"$sdk" -lSDL2 -s -o "$out/bw-campaign"
readelf -d "$out/bw-campaign" | grep NEEDED
readelf -l "$out/bw-campaign" | grep 'ld-linux-armhf.so.3'
(cd "$out" && sha256sum bw-campaign > SHA256SUMS)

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
    tar --mtime=@0 --sort=name --owner=0 --group=0 -czf native.tgz menu launcher.sh bw-campaign SHA256SUMS
    sha256sum native.tgz > native.tgz.sha256
    sha256sum -c native.tgz.sha256
)
echo "Home and campaign package $out/native.tgz"

# An optional local ARM library tree permits the same simulation checks
# under QEMU. KMSDRM is often the only video driver in that SDL2 build.
# Exercise the packaged binary on a RAM surface without opening a display.
if [[ -n ${TEKKO_SYSROOT:-} ]]; then
    qemu=( "${QEMU_ARM:-qemu-arm-static}" -L "$TEKKO_SYSROOT" )
    arm=( "$tools/ziglang/zig" c++ -target arm-linux-gnueabihf.2.36 -mcpu=cortex_a7 -O2 "${flags[@]}" )
    qa="$out/emulated"
    mkdir "$qa"
    export SDL_AUDIODRIVER=dummy
    objects=()
    for source in "${sources[@]}"; do
        obj="$qa/$(basename "$source" .cpp).o"
        "${arm[@]}" -c "$source" -o "$obj"
        objects+=("$obj")
    done
    for name in verify-routes verify-clean verify-gems verify-encounters mechanics verify-seams verify-audio verify-tour; do
        args=()
        case "$name" in
            verify-tour) args+=("$qa/tour") ;;
            verify-encounters) args+=("$qa/encounters") ;;
        esac
        "${arm[@]}" "handheld/tekko/$name.cpp" "${objects[@]}" -L"$sdk" -lSDL2 -s -o "$qa/$name"
        "${qemu[@]}" "$qa/$name" "${args[@]}"
        if [[ $name == verify-routes ]]; then
            "${qemu[@]}" "$qa/$name" --stress "${TEKKO_STRESS:-2}"
        fi
    done
    "${qemu[@]}" "$out/bw-campaign" "$out/no-external-assets" "$qa/frames" --verify-surface
    echo "Tekko ARM emulation passed in $qa"
fi

# Existing consoles may have a custom multi-game home. Provide a separate
# update that cannot replace its launcher, manifest or save directories.
cp handheld/tekko/GAME_UPDATE.md "$out/"
(
    cd "$out"
    sha256sum --strict --check SHA256SUMS
    sha256sum bw-campaign > bw-campaign.sha256
    tar --mtime=@0 --sort=name --owner=0 --group=0 --mode=u+rwX,go+rX,go-w \
        -czf game-only.tgz bw-campaign bw-campaign.sha256 GAME_UPDATE.md
    sha256sum game-only.tgz > game-only.tgz.sha256
    sha256sum --strict --check game-only.tgz.sha256
    mkdir update-check
    tar -xzf game-only.tgz -C update-check
    cd update-check
    test -x bw-campaign
    sha256sum --strict --check bw-campaign.sha256
    cmp ../bw-campaign bw-campaign
)
echo "Tekko game-only update $out/game-only.tgz"
