# Barrelwing home for goodluckOS 0.1.0

This SDL2 front end targets the single-game Tekko build. It presents the installed Sky Sprint cartridge, an optional second local game and system actions at 640×480. Other games remain accessible through Puppy if added later. The GBA game continues to use mGBA. It is not the native campaign port.

Use Down to select the optional second cartridge, then Down for Settings and Left or Right for Tools and Power. Up or B returns focus to Play Game. A confirms. Power requires a second press after releasing the button. Tools opens the original Puppy launcher. Start + Select exits an application through goodluckOS. A launcher error or missing game falls back to Puppy. The home uses the supplied pixel fonts and app icon. It only redraws on an input or display event. The launcher exits before the emulator starts.

## Build on Omarchy

Use the private goodluckOS 0.1.0 A23 filesystem to supply copies of libSDL2-2.0.so.0.3200.10 and libz.so.1.3.2 as libSDL2.so and libz.so under TEKKO_SDK outside Git. Only use matching ARM hard-float libraries. The host needs a C compiler, SDL2 headers (sdl2-compat), zlib, binutils, Python with Pillow and uv.

```sh
uv pip install --target artifacts/tekko-tools/python ziglang==0.14.1 'fonttools[woff]==4.60.1'
bash tests/tekko-home.sh
bash handheld/tekko/build.sh
```

Set TEKKO_SECOND_TITLE to the local display name at build time. The second entry appears only when a nonempty roms/gba/library-2.gba is present. Its save basename is separate. Keep local titles, cartridge files and generated previews outside version control.

The build generates PNG previews under artifacts/tekko-home, tests the software renderer on the host and cross-compiles barrelwing-home for Cortex-A7 hard-float. The target program, volume.cfg and launcher.sh belong under HOME/.local. Preserve the previous launcher.sh privately and as launcher-stock.sh on HOME. Do not enable Puppy autolaunch if you want to see the home screen on boot. To revert, restore the previous launcher.sh and reopen the launcher.

## Wired updates

Check the mounted HOME and the installed ROM before writing. Back up the current ROM, saves and states privately. This device sorts saves under .config/retroarch/saves/gba/mGBA and states under .config/retroarch/states/gba/mGBA. Check for per-game changes each time. Leave the default RetroArch configuration intact. It requests core-provided aspect, nearest sampling and non-integer fitting. Confirm the actual viewport physically.

Transfer the verified ROM beside roms/gba/barrelwing-sky-sprint.gba using the additional suffix .next. Transfer a matching .update text file containing the current SHA-256 on the first line and the new SHA-256 on the second. Read both files back after upload. The wrapper promotes the staged file only when RetroArch is absent and both digests match. Read the active ROM back after the launcher restarts. A successful transfer alone does not establish activation. Preserve diagnostic output privately.

## Volume feedback

The home reads ALSA card 0 Headphone Playback Volume and Switch events using the same controls as goodluckOS volstep.sh. It shows a speaker and meter for 1.5 seconds. Run barrelwing-home --level as player to compare the percentage to amixer. If the probe fails, the launcher still runs the game without an overlay.

For game launches the same binary runs in --volume mode. It waits for mixer events and emits only SHOW_MSG lines to RetroArch via a private pipe. Closing the emulator closes the pipe. The optional volume.cfg enables stdin for this launch and disables automatic saving of RetroArch configuration on exit to keep these settings local. SRAM still uses the normal emulator paths. This does not provide an overlay in Settings or Puppy. Remove volume.cfg to revert to plain RetroArch launches.
