# Barrelwing home for goodluckOS 0.1.0

All four [native modes](../../docs/NATIVE_PORT.md) share a single Barrelwing entry when the optional native bundle is installed. An additional local cartridge stays available. Without the bundle the existing GBA home remains the fallback.

A on Barrelwing launches the native title. Choose Campaign, Sky Sprint, Family Challenge or Barrel Brawl, then a profile. B at the title returns home. On the Games page press Down to move through games to Settings. Left and Right select Tools or Power on the bottom row. B returns to the first game. A confirms. Power requires a second press after releasing the button. Tools opens Puppy. Use Start and Save and Exit in the native campaign. In mGBA use Select + Start to exit. The home uses the supplied pixel fonts and app icon.

## Test on Linux

Install the Node dependencies with `npm ci`. The local SDL2 checks use a C++20 compiler, SDL2 headers and libraries with virtual gamepad support, Python with Pillow, FontTools with WOFF2 support and FFmpeg with the game's music codecs. See [workstation setup](../../docs/LINUX_SETUP.md). No connection to a Tekko is needed.

```sh
uv pip install --target artifacts/tekko-tools/python 'fonttools[woff]==4.60.1' pillow
npm run test:tekko
```

The command exports the [240-delivery campaign](../../docs/TEKKO_CAMPAIGN.md) and runs the mechanics, progression, virtual pad, graphics, mixer and journal checks in a fresh `artifacts/tekko-native-*` directory. Set `TEKKO_CAPTURE=1` for tour screenshots or `TEKKO_SANITIZE=1` for memory and undefined-behavior checks. To play the SDL2 preview, use the printed output directory as `out` and run `"$out/verify" "$out/no-external-assets" "$out/play-saves"` from the repository root. Graphics and audio are embedded. Use the arrow keys or WASD, Enter to select, Space to jump, J to dash, K for the next chapter, J for the previous chapter, P for Start and Escape to go back.

The route tests also interrupt the pilot with mistimed controls, twice from each spawn and checkpoint. Set `TEKKO_STRESS=100` for 72,100 reproducible attempts. These trials check collisions, health, movement and progress even when Pip misses a jump or loses a life. The separate playthroughs verify every finish, award and checkpoint.

With SDL's offscreen driver and Mesa GLES support available, run `TEKKO_GLES=1 npm run test:tekko` to capture both tours. The test compares the 640×480 OpenGL ES 2 images in `gles` with the 480×360 software images in `tour`. It allows for color rounding and ignores the asynchronous saving indicator. Physical panel timing still needs a hardware check.

## Build for Tekko

Use the private goodluckOS 0.1.0 A23 filesystem to supply copies of libSDL2-2.0.so.0.3200.10 and libz.so.1.3.2 as libSDL2.so and libz.so under TEKKO_SDK outside Git. Only use matching ARM hard-float libraries. The bundle build also needs a C compiler, zlib, binutils and Zig.

```sh
uv pip install --target artifacts/tekko-tools/python ziglang==0.14.1
bash handheld/tekko/build-campaign.sh
```

The game build repeats the Linux checks and produces a standalone `bw-campaign` under a fresh `artifacts/tekko-native-*` directory. **Use [game-only.tgz](GAME_UPDATE.md) to update an existing installation.** The build verifies the extracted game against the executable it tested. Keep `game-only.tgz.sha256` beside the archive. The separate `native.tgz` includes an optional home bundle. Use `bash handheld/tekko/build.sh` for the home alone. For a console with a shared game library, keep its launcher and follow [the update and recovery guide](../../docs/NATIVE_PORT.md#installation-and-recovery).

For optional local emulation, set `TEKKO_SYSROOT` to a matching ARM hard-float library tree containing the loader at `lib/ld-linux-armhf.so.3`, SDL2 and its runtime dependencies. The build uses `qemu-arm-static` or the executable named by `QEMU_ARM`. It reruns the course, award, encounter, stress and menu checks as ARM binaries and runs the packaged game with `--verify-surface`. That mode draws to a 640×480 memory surface without opening a video device. It uses dummy audio and a separate new journal. Panel timing and physical sound still require hardware.

Set TEKKO_SECOND_TITLE to the local display name at build time. The second entry appears only when a nonempty roms/gba/library-2.gba is present. Its save basename is separate. Keep local titles, cartridge files and generated previews outside version control.

The build generates PNG previews under artifacts/tekko-home, tests the software renderer on the host and cross-compiles barrelwing-home for Cortex-A7 hard-float. The target program, volume.cfg and launcher.sh belong under HOME/.local. Preserve the previous launcher.sh privately and as launcher-stock.sh on HOME. Do not enable Puppy autolaunch if you want to see the home screen on boot. To revert, restore the previous launcher.sh and reopen the launcher.

## Wired updates

Check the mounted HOME and the installed ROM before writing. Back up the current ROM, saves and states privately. This device sorts saves under .config/retroarch/saves/gba/mGBA and states under .config/retroarch/states/gba/mGBA. Check for per-game changes each time. Leave the default RetroArch configuration intact. It requests core-provided aspect, nearest sampling and non-integer fitting. Confirm the actual viewport physically.

For the stand-alone GBA fallback only, transfer the verified ROM beside roms/gba/barrelwing-sky-sprint.gba using the additional suffix .next. Transfer a matching .update text file containing the current SHA-256 on the first line and the new SHA-256 on the second. Read both files back after upload. The wrapper promotes the staged file only when RetroArch is absent and both digests match. Read the active ROM back after the launcher restarts. A successful transfer alone does not establish activation. Preserve diagnostic output privately.

## Volume feedback

The home reads ALSA card 0 Headphone Playback Volume and Switch events using the same controls as goodluckOS volstep.sh. It shows a speaker and meter for 1.5 seconds. Run barrelwing-home --level as player to compare the percentage to amixer. If the probe fails, the launcher still runs the game without an overlay.

For RetroArch launches the fallback home binary runs in --volume mode. It waits for mixer events and emits only SHOW_MSG lines to RetroArch via a private pipe. Closing the emulator closes the pipe. The optional volume.cfg enables stdin for this launch and disables automatic saving of RetroArch configuration on exit to keep these settings local. SRAM still uses the normal emulator paths. This does not provide an overlay in Settings or Puppy. Remove volume.cfg to revert to plain RetroArch launches.
