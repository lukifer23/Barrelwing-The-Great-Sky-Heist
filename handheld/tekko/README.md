# Barrelwing home for goodluckOS 0.1.0

All four [native modes](../../docs/NATIVE_PORT.md) share a single Barrelwing entry when the optional native bundle is installed. An additional local cartridge stays available. Without the bundle the existing GBA home remains the fallback.

A on Barrelwing launches the native title. Choose Campaign, Sky Sprint, Family Challenge or Barrel Brawl, then a profile. B at the title returns home. On the Games page press Down to move through games to Settings. Left and Right select Tools or Power on the bottom row. B returns to the first game. A confirms. Power requires a second press after releasing the button. Tools opens Puppy. Use Start and Save and Exit in the native campaign. In mGBA use Select + Start to exit. The home uses the supplied pixel fonts and app icon.

## Build on Omarchy

Use the private goodluckOS 0.1.0 A23 filesystem to supply copies of libSDL2-2.0.so.0.3200.10 and libz.so.1.3.2 as libSDL2.so and libz.so under TEKKO_SDK outside Git. Only use matching ARM hard-float libraries. The host needs a C compiler, SDL2 headers (sdl2-compat), zlib, binutils, Python with Pillow and uv.

```sh
uv pip install --target artifacts/tekko-tools/python ziglang==0.14.1 'fonttools[woff]==4.60.1'
bash tests/tekko-home.sh
bash handheld/tekko/build-campaign.sh
```

The game build runs the host checks and produces a standalone `bw-campaign` under a fresh `artifacts/tekko-native-*` directory. It also builds the optional home bundle. Use `bash handheld/tekko/build.sh` for the home alone. For a console with a shared game library, keep its launcher and follow [the update and recovery guide](../../docs/NATIVE_PORT.md#installation-and-recovery).

Set TEKKO_SECOND_TITLE to the local display name at build time. The second entry appears only when a nonempty roms/gba/library-2.gba is present. Its save basename is separate. Keep local titles, cartridge files and generated previews outside version control.

The build generates PNG previews under artifacts/tekko-home, tests the software renderer on the host and cross-compiles barrelwing-home for Cortex-A7 hard-float. The target program, volume.cfg and launcher.sh belong under HOME/.local. Preserve the previous launcher.sh privately and as launcher-stock.sh on HOME. Do not enable Puppy autolaunch if you want to see the home screen on boot. To revert, restore the previous launcher.sh and reopen the launcher.

## Wired updates

Check the mounted HOME and the installed ROM before writing. Back up the current ROM, saves and states privately. This device sorts saves under .config/retroarch/saves/gba/mGBA and states under .config/retroarch/states/gba/mGBA. Check for per-game changes each time. Leave the default RetroArch configuration intact. It requests core-provided aspect, nearest sampling and non-integer fitting. Confirm the actual viewport physically.

For the stand-alone GBA fallback only, transfer the verified ROM beside roms/gba/barrelwing-sky-sprint.gba using the additional suffix .next. Transfer a matching .update text file containing the current SHA-256 on the first line and the new SHA-256 on the second. Read both files back after upload. The wrapper promotes the staged file only when RetroArch is absent and both digests match. Read the active ROM back after the launcher restarts. A successful transfer alone does not establish activation. Preserve diagnostic output privately.

## Volume feedback

The home reads ALSA card 0 Headphone Playback Volume and Switch events using the same controls as goodluckOS volstep.sh. It shows a speaker and meter for 1.5 seconds. Run barrelwing-home --level as player to compare the percentage to amixer. If the probe fails, the launcher still runs the game without an overlay.

For RetroArch launches the fallback home binary runs in --volume mode. It waits for mixer events and emits only SHOW_MSG lines to RetroArch via a private pipe. Closing the emulator closes the pipe. The optional volume.cfg enables stdin for this launch and disables automatic saving of RetroArch configuration on exit to keep these settings local. SRAM still uses the normal emulator paths. This does not provide an overlay in Settings or Puppy. Remove volume.cfg to revert to plain RetroArch launches.
