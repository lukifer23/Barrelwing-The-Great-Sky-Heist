# Barrelwing handheld builds

## Tekko One native game

The [single native game](NATIVE_PORT.md) includes Campaign, Sky Sprint, Family Challenge and Barrel Brawl. The [Tekko campaign](TEKKO_CAMPAIGN.md) has 20 chapters of 12 deliveries. All four modes share the title screen, profiles and scoreboard. The optional GBA cartridge uses its own saves and routes.

## GBA route progression

Select Deliveries and press A to start. Left and Right select unlocked routes on Ready. During play they move the courier in either direction. Hold A for a higher jump, tap A again in midair to flap, use B to dash and Up or Down to climb. Follow the HUD toward missing cargo or ladders and POSTBOX once the job is done. Return to the red box to finish. Start pauses and B from pause returns to the title.

| Delivery | Goal | Terrain |
| --- | --- | --- |
| Canopy Post | Both blue gems | Jump to the first. Run underneath the second ledge or use Down+A above the lower gem. |
| Orchard Run | 12 of 24 acorns and two different ladder tops | Hold Up to finish each climb. Upper paths carry extra acorns. |
| Storm Express | Dash through all three blue gems with B | Ride the lifts. Release the D-pad to brake after a dash. |

After a finish, release the controls. Results stay up for at least half a second. A continues or retries and B returns to the title.

Falls return you to safe ground without losing a heart. Dodge, stomp or dash through barrels. Avoid spikes. These are three short original platform routes for the Tekko cartridge. The 12-stage campaign is separate.

## Flying through gates in endless, Practice and Family Challenge

Ordinary pillars stop travel without damage. Tap A for an immediate lift, hold to keep climbing or release to drop. Classic openings are 48–56 GBA pixels tall, Gale 36–43 and Practice 62. In endless runs, red floor spikes appear after the second gate and every third gate thereafter. Stay above the white tips. Practice has no spikes and never saves a score. Start pauses, B from pause returns to the title and Select + Start exits through goodluckOS.

## GBA Sky Sprint edition

The GBA ROM contains Deliveries, Classic and Gale Sky Sprint, unscored Practice and Family Challenge. See [controls and exit](TEKKO_ONE.md). The web and Android game contains the campaign, Trials and Barrel Brawl. The separate SDL desktop preview runs the portable native campaign code.

Build with Node 22 or newer, FFmpeg with the libopenmpt demuxer, Butano 21.10.1 and devkitARM GCC 16.1.0. Use an installed devkitARM toolchain or Docker or Podman with the pinned image.

~~~sh
npm ci
ffmpeg -hide_banner -demuxers | grep -w libopenmpt
git clone --branch 21.10.1 --depth 1 https://github.com/GValiente/butano.git "$HOME/.local/butano/butano-21.10.1"
docker pull docker.io/devkitpro/devkitarm:20260610
npm run export:handheld:verify
npm run rom:gba
~~~

The build writes the ROM, SHA-256 checksum and toolchain manifest under artifacts/handheld. The exporter writes the campaign catalog, geometry, semantic links, persistence IDs, ground and flight tuning, Sprint vectors, GBA sprite cells and audio to build/handheld/v1. The GBA runtime uses the exported Pip anchor and separate compatible background palette banks.

Use the D-pad for class selection and the code editor. A confirms and flaps. B on Ready returns to the title without recording a run. Start launches, pauses and resumes. B opens code entry from the title or goes back. Left and Right move the code cursor. Up and Down change the letter. A advances the cursor and submits the last letter. The course code appears on the Ready and Results screens.

The ROM keeps ordinary bests by class and stores 12 recent seed-and-class bests. Two revisioned SRAM records with CRC32 preserve the previous completed write. Ordinary scores can migrate from a valid experimental v1 save. The earlier pooled Family Challenge fields lacked a reliable link to the seed that produced the best score.

### Emulator and replay

Build the mGBA 0.10.5 libretro core and keep the matching unstripped ELF from handheld/gba. Run the emulator acceptance against the exact packaged ROM.

~~~sh
python3 scripts/validate-gba.py \
  --core /path/to/mgba_libretro.so \
  --rom artifacts/handheld/barrelwing-sky-sprint.gba \
  --elf handheld/gba/barrelwing-sky-sprint.elf \
  --nm "$DEVKITARM/bin/arm-none-eabi-nm" \
  --out artifacts/gba-emulator
npx tsx scripts/verify-sprint-replay.ts artifacts/gba-emulator/replay.json
~~~

The emulator harness drives joypad input and reads gameplay counters. It checks both classes over 30 gates, collects acorns, reaches lethal spike beds, pauses and resumes, enters a Gale code, retries Classic and reloads SRAM. The replay compares the terminal frame, positions, gate passes, acorns, damage and score with the TypeScript simulation.

## Desktop native preview

Build with a C++20 compiler and SDL3. SDL3 3.4.22 was used on Windows x64. The native build uses the shared export and original game textures and sounds. Its campaign simulation and journal are independent of SDL.

~~~sh
npm ci
npm run export:native
cmake -S handheld/native -B build/native/desktop -DCMAKE_BUILD_TYPE=Release -DSDL3_DIR=/path/to/SDL3/cmake
cmake --build build/native/desktop --config Release
~~~

Run barrelwing beside its content directory and SDL library. Use Left/Right or A/D for movement, Up/Down or W/S for vines, Space to jump and flap, J to dash, K to attack in Brawl, Escape or P to pause and M to mute. A standard SDL gamepad uses the D-pad or left stick, south to confirm or jump, east to go back or dash and Start to pause. In Brawl, the west button attacks by default. Controls can switch attack to the north button.

The save directory comes from SDL_GetPrefPath and usually puts it under %APPDATA%/Barrelwing/Native on Windows. Keep that directory when updating or removing the game. The optional first and second command-line arguments override the content and save directories. The journal keeps one pending snapshot and alternates between two checksummed revisions on a background thread.

Run barrelwing_verify with a new isolated save directory for the portable simulation checks. Run barrelwing_verify_frontend with the exported content path and a new output directory to exercise SDL menu navigation and the save path and capture rendered screens.

## Tekko One stock firmware

Boot normally and connect the marked OTG port to a USB-A port on the computer with a data cable. Check whether a new device, serial interface or volume appears. If USB exposes no data interface, power off and present the original TF1-OS card in a reader. Dismiss any format or repair prompts.

Record the firmware, launcher, partitions, board or device tree, user-space ABI and interpreter, RAM, video and audio modes, and button events. Work from a verified private copy of the card. Keep stock software, bundled games, saves and identifiers out of the repository.

If the stock loader exposes a GBA game directory, transfer the ROM into that directory and open it from the normal GBA menu. To update, back up the SRAM file, retain the existing ROM basename and replace the ROM. To remove the game while preserving progress, remove the ROM and retain its save. Confirm the save location and naming on the unit first.

Identify the stock unit’s native loader before selecting an ARM executable, libretro or PortMaster deployment. A matching goodluckOS image on a spare card is a separate decision. [Tekko support](https://thetekko.com/pages/help-center) · [goodluckOS firmware reference](https://github.com/CodeZombie/goodluckOS) · [GA36 ports and transfer guide](https://ga36.genserek.net/help/)
