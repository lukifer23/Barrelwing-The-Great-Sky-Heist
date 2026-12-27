# Linux workstation and Tekko handoff

## Current Tekko workflow

Use [the native build guide](NATIVE_PORT.md) and the [private SDK prerequisites](../handheld/tekko/README.md) for the single ARM game. The latest [on-device results](TEKKO_ONE.md) cover four modes. The cartridge instructions below apply to the optional GBA build.

Run `npm run test:tekko` from the repository root for the [full campaign checks](TEKKO_CAMPAIGN.md#linux-verification) with SDL2. No handheld or ARM SDK is required. With TEKKO_SDK set, run `bash handheld/tekko/build-campaign.sh` to repeat the checks and cross-build. For the shared simulation and SDL3 preview run `SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy bash scripts/check-native.sh`. Run the native commands sequentially because they export to the same content directory.

## Workstation baseline

Use the existing checkout opened in the editor. Check `git rev-parse --show-toplevel` before starting work. Keep all builds under this root. Do not clone another tree for routine testing. Develop and publish from `main`. The December 11 Tekko work is included in its history.

## Rebuild

Tested on Omarchy 4.6.1 x86-64 with GCC 16.2.1, CMake 4.5.1, SDL 3.4.22, Python 3.14.10, FFmpeg 9.1, rootless Podman 6.2.1, Node 24.24.0 and npm 11.21.3. Check package availability first. On a current matching Arch installation use `sudo pacman -S --needed base-devel git cmake ninja pkgconf python sdl3 ffmpeg libopenmpt podman binutils`. Card inspection used usbutils, util-linux, ddrescue, e2fsprogs, dosfstools, exfatprogs, mtools and squashfs-tools.

```bash
mise install node@24.24.0
export PATH="$(mise where node@24.24.0)/bin:$PATH"
ffmpeg -hide_banner -demuxers | grep -w libopenmpt
npm ci
npx playwright install chromium
npm run typecheck
npm run check
bash scripts/check-native.sh
```

Run the desktop preview with `build/native/desktop/barrelwing`. Its optional arguments are the content directory followed by the save directory. The default uses SDL preferences. Use a fresh test directory for verification. The frontend renders at 480×360 in a letterboxed resizable window. It shares the 240 Tekko deliveries. Rerun `npm run export:native` before compiling to generate `acorn_trail.hpp`, `stages.inc` and the media bank.

For GBA, use existing matching SDKs or run these commands once at missing paths.

```bash
mkdir -p "$HOME/.local/butano" "$HOME/.local/src"
git clone --depth 1 --branch 21.10.1 https://github.com/GValiente/butano.git "$HOME/.local/butano/butano-21.10.1"
git clone --depth 1 --branch 0.10.5 https://github.com/mgba-emu/mgba.git "$HOME/.local/src/mgba-0.10.5"
test "$(git -C "$HOME/.local/src/mgba-0.10.5" rev-parse HEAD)" = 26b7884bc25a5933960f3cdcd98bac1ae14d42e2
cmake -S "$HOME/.local/src/mgba-0.10.5" -B "$HOME/.local/build/mgba-0.10.5" -DCMAKE_POLICY_VERSION_MINIMUM=3.5 -DCMAKE_BUILD_TYPE=Release -DBUILD_LIBRETRO=ON -DBUILD_QT=OFF -DBUILD_SDL=OFF -DUSE_FFMPEG=OFF
cmake --build "$HOME/.local/build/mgba-0.10.5" --target mgba_libretro -j4
podman pull docker.io/devkitpro/devkitarm:20260610
bash scripts/check-gba.sh
```

The script uses host GNU nm (binutils 2.47) or ARM_NM, and accepts MGBA_CORE. Keep the complete unique evidence directory. Only the .gba belongs in the game library. See [handheld controls](HANDHELD.md).

## Evidence from this workstation

| Check | Result |
| --- | --- |
| Baseline web | Typecheck, build, 28 content, four exporter, 33 deterministic files and 70 production Chromium tests passed |
| Web after profile fix | All 71 production Chromium checks passed in 3.1 minutes. The new progression check records all 12 completions, checks all nine Trial unlocks and reloads three inserted stages. It does not play all stages. |
| Browser pilots | Acorn Trail and Barrel Bridge cleared without deaths or Continues. Two soak cycles, no runtime errors. Three Pip Brawls finished. A path change interrupted the following capture. A standalone Fenn easy match passed after relocation. |
| Native | Release verifiers passed including interrupted journal recovery, protected future save, rapid profile writes, invalid path and retry. X11 software passed. Wayland software sanitizer reported a 128-byte leak with unresolved library frames. Investigate before claiming a clean sanitizer run. |
| Original Sprint | 252412 bytes, SHA-256 13207f34bc4c84d70648f1d0bdba3cd78b8536262c2a918d73f85b52f708f57f. Different from the supplied baseline hash. Both replays matched. |
| First Tekko installation | 253020 bytes, SHA-256 263dde1fbd7657e1369e64e961c17bbe4a6869eb3fe22be853835f1b7b548aaf. Build 283e9ad used devkitARM 16.1.0, Butano 67afc034335e2aa873091c6da20d9568984b8d0b. Classic 2942 frames, 34 gates, 34 acorns, 1967. Gale 2849 frames, 33 gates, 40 acorns, 2352. |
| Solid gates and Practice | Clean source 13deb6d, 254352 bytes, SHA-256 8c081e1e1db4a99f5694d3cd410736233ca186dd8728ce613a9d6410257ae095. Classic 3102 frames, 33 gates, 65 acorns, 2714. Gale 2848 frames, 33 gates, 72 acorns, 3151. Both replays exact. Practice 9000 frames, 41 gates, unchanged SRAM. Zero missed frames reported in emulation. Typecheck, 29 content checks, four exporter tests and 71 Chromium tests passed. |
| Emulator | mGBA 0.10.5, Python -O. Title, Ready, pause, settled results, identical retry pixels, invalid code and BW1-000V8C, non-silent samples, SRAM reload, corruption, legacy load and sequence wrap. Replay mutation checks passed. |
| Android | Debug APK assembled with OpenJDK 21, SDK 36 and Build Tools 35.0.0. No physical run. |
| Tekko | Two matching whole-card backup files, approved game-only cleanup and ROM installation completed. Read-back passed. First build played but the console restarted during exit. See [retest notes](TEKKO_ONE.md). Clone restore remains untested. |

## Stock software observations

Preliminary read-only analysis of copied partitions found a SquashFS SYSTEM identifying EmuELEC 4.7, glibc 2.36, SDL2 and ARMv7 hard-float ELF32 little-endian RetroArch and EmulationStation executables using /lib/ld-linux-armhf.so.3. A module reports 3.4.39 ARMv7 vermagic. Board, running kernel and physical display remain unconfirmed. Do not select firmware from a volume label or build target string.

The active storage configuration lists /storage/roms/gba with .gba, .zip, .7z and uppercase equivalents. It defaults to libretro mGBA. Confirm per-game overrides, SRAM paths and menu refresh physically. An ARM hard-float libretro core is a candidate for a diagnostic. A general executable loader and PortMaster support are unproven. Do not replace stock cores. No native handheld deployment is verified.

Keep raw media, inventories, restore logs and checksums outside Git. Verify full map coverage, length, matching backup file hashes, partitions and read-only content before making changes. Prefer a separately approved spare clone. Require explicit working-card and keep-list approval. Preserve BIOS, saves, states, dependencies and metadata. Never use a backup drive as a restore target.

### Private review and selective recovery

Run `bash tests/tekko-library.sh` to test the read-only image workflow on a disposable FAT32 fixture. The library tool has no deletion or device-write mode. Run it from a private folder outside the checkout. Set TOOL to the absolute path of scripts/tekko-library.py and BACKUP to the verified private folder with factory.img, bytes, SHA256SUMS, inventory.jsonl and a comparison record (source.sha256 for a second device read or images-match for matching backup files).

```bash
python3 "$TOOL" "$BACKUP"
python3 "$TOOL" "$BACKUP" --extract "$EXACT_RELATIVE_PATH"
```

Review generates by-system.json and review.jsonl in a new folder. Unknown systems are protected, and archives need dependency review. Extract checks the image digest against the comparison record, then stages the requested file in another new folder and records a SHA-256 digest. Include all companion paths as separate arguments. It leaves the media untouched. Review artwork, launcher metadata and dependencies before reinstalling. The inventory is specific to this FAT32 partition-one layout and must stay private.

The current emulator run also exercises B from Ready after retry, after choosing either class and after a family challenge. It verifies unchanged SRAM each time. The final check stages the verified ROM, app icon and a separate XML entry under a new artifacts/tekko-* directory. The XML entry must be merged with the verified launcher list on an approved working card. Never overwrite a gamelist with that fragment.
