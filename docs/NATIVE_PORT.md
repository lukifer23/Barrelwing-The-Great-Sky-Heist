# Tekko native game

One Barrelwing entry launches one SDL2 game on the tested goodluckOS Tekko. Campaign, Sky Sprint, Family Challenge and Barrel Brawl share the title screen, profile selection, controls, sound and journal. The other cartridge remains a separate home entry.

## Play

Open Barrelwing and select a mode, then one of three courier profiles. Use the D-pad to select, A to confirm and B to go back. B on the title exits to the device home.

The [campaign guide](TEKKO_CAMPAIGN.md) covers all 240 deliveries. Use the D-pad on the map, X and Y for chapters, Start to find the next delivery and A to play. In a stage, run and climb with the D-pad, jump or flap with A, dash with B and pause with Start. The pause screen shows a route tip. Save to Main Menu preserves your delivery while switching modes. Save and Exit returns to the device home. Resume restores the last checkpoint and recorded progress.

### Scoreboard and Controls

Scoreboard shows deliveries, gems, Express awards, ranked Sprint scores, Brawl wins and losses, knockouts and best win streak. Up and Down inspect a player without changing the active profile. Left and Right switch between the overview, Family Challenge codes, stamp album and chapter scores. A jumps to the album or back to the overview. A dash marks a zero score. Controls changes the Brawl attack button between X and Y and toggles live FPS. Both preferences apply across profiles. The SDL mode is the driver's nominal rate. The panel scan rate can differ. The FPS counter shows the average presentation rate over the last sampling interval of about one second.

### Barrel Brawl

Choose a profile and use Up or Down to highlight an option. Left and Right change the player, CPU, rules, arena or difficulty. Start launches the match. A jumps with two additional jumps in the air. B dashes, Up + B recovers, Down + B parries and Down + A drops through an upper platform. Hold X (or Y if selected) to attack and aim with Up or Down. On keyboard use arrows, Space, J, K and P.

Knock the CPU off the stage. Higher damage increases launch distance. Stock gives each fighter three lives with a three-minute limit. If time runs out, more stocks win, then lower damage breaks a tie. KO Race counts ring-outs over 90 seconds. Unresolved ties go to Sudden Delivery. Start pauses. Leaving before the result discards the match. Setup and completed results persist separately from the campaign checkpoint. The native version has five couriers and three arenas. It does not yet implement the browser version's suspended matches or barrel deliveries.

### Sky Sprint and Family Challenge

Choose Sky Sprint, then select one of the same three profiles used by Campaign. Classic starts gently with three hearts. Gale starts faster with one heart. Practice slows the course and removes spikes and records. Tap A to rise, hold A for repeated flaps and release to descend. Posts block forward travel until Pip fits through the opening. Red spike beds cost hearts. Start pauses. Finish Run banks an eligible score after at least one gate. Quit to Title discards the active run. Retry repeats the seed.

The ready screen and report show a BW1 code. Share the six characters after the prefix with another player. Choose Family Challenge, select a profile, move the cursor with Left and Right and change each character with Up and Down. A checks the code and opens Ready, then A launches. Try BW1-000V8C for Gale. Compare scores manually. Ordinary and seeded records are separate. Neither mode resumes an interrupted flight.

The Tekko game links the cartridge course and challenge sources into its native executable. Controller handling, music, drawing, menus and persistence stay in one process. The GBA cartridge and SRAM remain separate as a fallback. Its older delivery routes and records are not imported into native profiles.

### Verifying Sprint replay parity

Build the CMake target `barrelwing_verify_sprint`. Run `python3 scripts/check-native-sprint.py build/native/desktop/barrelwing_verify_sprint PATH_TO_REPLAY_JSON` with a ruleset 5 recording of both classes from mGBA. This checks every frame through defeat. The recorded tap sequences do not cover every possible held-button pattern.

### Cloudvine Drift

Choose Next Delivery after Barrel Bridge, or choose Cloudvine Drift from an unlocked profile with no active run. Run right and jump onto the raised bank. In the blue channels Pip flies forward automatically. Tap A to rise and let go to descend. Aim for the white chevrons. Gold trim marks moving openings. If Pip meets a post, forward movement pauses until the body fits through the opening. Posts cost no hearts. Birds, the wisp and its shots can hurt Pip. B dashes through enemies. Red wind crystals give brief protection and restore flap charges. Swift increases ground speed. Touch the flag between channels and reach the door after the second channel.

## Implementation

* `handheld/tekko/campaign.cpp` supplies the SDL2 display, monotonic clock, input dispatch, volume feedback, exit and optional bounded verification mode. The live loop schedules 60 simulation updates per second independently of presentation. It discards excessive backlog after a stall of more than four intervals.
* `handheld/native/desktop.cpp` contains shared scene transitions, HUD, drawing and save requests with separate SDL2 and SDL3 calls. The campaign and journal have no SDL dependency. The native game draws in a 480×360 logical area on a 640×480 panel.
* `handheld/tekko/audio.hpp` reads six mono signed 16-bit 22,050 Hz music tracks directly from the embedded bank and mixes them with the sound effects. The 20 effects include distinct sounds for letters, shields, shutters, warnings and delivery. Music changes use a 120 ms crossfade. The earlier on-device audio driver reported ALSA.
* `handheld/tekko/controls.hpp` maps SDL controller events and held states. The volume display observes the existing headphone mixer. Physical volume keys and sustained analog movement need a human check.
* `handheld/tekko/levels` defines the chapter atlas, route builder, validation and pixel art. `handheld/tekko/route-pilot.hpp` drives the comprehensive campaign checks. `handheld/native/pilot.hpp` supplies the short smoke tests. The live executable takes ordinary SDL input.

## Rebuild on Linux

Follow [the Linux prerequisites](LINUX_SETUP.md) and [the private SDL2 SDK setup](../handheld/tekko/README.md). Use the verified matching library copies. The ARM build uses Zig 0.14.1, C++20, Cortex-A7, arm-linux-gnueabihf.2.36, hard float and /lib/ld-linux-armhf.so.3. Dynamic dependencies include libSDL2-2.0.so.0, libm.so.6 and libc.so.6. The game uses the firmware's libraries in place. Keep the private SDK, second game title and resulting personal build artifacts outside Git.

~~~sh
npm ci
npm run test:tekko
bash handheld/tekko/build-campaign.sh
~~~

The first test command runs all [Linux checks](TEKKO_CAMPAIGN.md#linux-verification) without the private SDK. The final command repeats those checks, cross-compiles the ARM game and builds the optional home package. It requires TEKKO_SDK and accepts optional TEKKO_SECOND_TITLE. Setting TEKKO_SYSROOT adds QEMU checks including a tour of all 240 stages and an offscreen test of the packaged game.

Each invocation creates a fresh ignored `artifacts/tekko-native-*` directory. For an existing installation, use [game-only.tgz](../handheld/tekko/GAME_UPDATE.md) and its companion checksum. The separate `native.tgz` includes a menu and launcher for fresh installations. The single playable file is `bw-campaign`. Its graphics, sounds and music are embedded by `embed.py`. Run it with no arguments on the Tekko for normal play. The old content argument remains accepted for launcher compatibility and is ignored. Preserve custom multi-game launchers when upgrading. Keep `build.txt` alongside the package. The build never writes to the device.

## Checking live cadence

Run `bw-campaign CONTENT NEW_OUTPUT --pace` under the same launcher and user as Campaign. It reserves a new directory and saves only beneath it. This bounded Acorn Trail route uses scripted actions in the live loop, including SDL event polling, fixed updates, audio, presentation and sleep. It skips the system mixer during this timed check. It stops at the first checkpoint. The host build runs it with dummy drivers as a functional check. Use the panel for timing.

The PACE line counts updates, intervals between returns from presentation, frames with multiple updates and backlog resets. Times are in microseconds. Controller-to-pixel delay and scanout require separate measurements. The camera and courier interpolate horizontal movement and vertical climbing between samples. This can put the rendered position up to one simulation tick behind physics. Jumps, collisions and saves still use current simulation state.

## Native input and save regression checks

A ground dash jump keeps both air flaps. After a clear or defeat, allow 24 ticks and release jump before confirming a choice. Holding a direction alone should not prevent confirmation. During 3,600 idle ticks the host test now observes zero periodic save requests, down from 24. Progress changes can still request a periodic save. Checkpoint, pause and exit paths retain their explicit persistence checks. These counts measure requests in software, not physical flash writes.

BWN1 through BWN6 journals load with their existing progress. The next successful write uses [BWN7](SAVES.md#handheld-formats). Keep both delivery files together in a backup before upgrading. Earlier executables cannot read BWN7. For rollback preserve new progress separately and restore the matching backup.

## Installation and recovery

See [game-only updates](../handheld/tekko/GAME_UPDATE.md) for staged verification, backups and rollback. The standard launcher is HOME/.local/launcher.sh. The existing barrelwing-home and volume.cfg remain in place. The optional HOME/.local/bw-native directory contains menu, bw-campaign, launcher.sh and SHA256SUMS. Older wrappers still check for content/pip.rgba, so retain legacy content when using one. The game keeps its journal in the sibling HOME/.local/bw-saves directory. The launcher uses goodluckOS appctl to run the app as player, then the supervisor returns to the menu on exit.

For the existing shared launcher, back up the active installation and both save slots. Test the staged executable with an isolated journal. While the launcher is idle, replace only `bw-campaign` and update its checksum in the installed manifest. Keep every other manifest entry. Verify all entries, read the binary back and compare its hash with the tested build and the running process. The full bundle procedure below is for the optional Barrelwing home.

1. Back up the active wrapper, home, configuration, native bundle and any saves privately. Stop if their identities differ from the expected installation. Keep a verified recovery copy off the card.
2. Transfer a freshly verified package over MTP. Compare SHA-256 on the device. Extract into a new staging directory on the same volume with tar --no-same-owner -xzf. This HOME uses FAT. Verify every member with sha256sum -c SHA256SUMS, check the shell syntax and confirm both executables have execute access.
3. With home idle use appctl to test the staged menu with --verify. Run bw-campaign with absolute content path, a new output path under /tmp and --verify. An optional final real parent directory creates a fresh random bw-check-* journal directory for card acceptance. Never point a test at the user's journal. Retain test logs and screenshots privately before removing only the known test files.
4. With no game open, retain the old directory under a unique rollback name. Promote the staged directory, sync, then promote the checked wrapper by same-volume rename and sync. Restart the launcher via the supported supervisor. Verify file hashes again. Reopen MTP before reading back files that were renamed on the console.
5. To disable the native choice, set the native directory aside while idle. The wrapper falls back to the original home. For full rollback restore the verified prior wrapper from the private backup. Preserve bw-saves and both emulator save locations. No firmware or partition update is needed.

## What is still missing

The expanded campaign uses Pip. Additional playable couriers, Workshop and the browser Sky Trials remain outside this build. Linux checks cover every exit, checkpoint and gem, plus separate Clean and Express runs. They do not exercise every optional path. Check save-and-exit through a power cycle, physical control feel, audio quality, latency and sustained performance on the target. A direct USB game link between handhelds remains unverified.

## Standalone flight and stress checks

Run `bash handheld/tekko/check-mechanics.sh` with the same Node and Zig setup as the campaign build. It exports authored content, tests malformed flight data and prints a fresh directory and ARM checksums. The mechanics executable uses no window or save. The host equivalent is compiled by build-campaign.sh.

Cloudvine geometry comes from the authored level and the flight constants in game config. Fixed input sequences begin at each channel entrance with local tick zero. They test opening boundaries, movement and successful passage with space to land. The separate full-route test starts on the ground and reaches the door with all three gems. The application verifier also reloads the central checkpoint and checks the third score after shutdown. See [save migration](SAVES.md). The campaign exporter rejects unsupported enemy, powerup, barrel and decoration variants for playable deliveries.
