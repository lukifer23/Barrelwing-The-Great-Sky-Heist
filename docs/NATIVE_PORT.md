# Tekko native campaign

The active goodluckOS installation runs Campaign as a Linux application. Sky Sprint remains a GBA cartridge in mGBA. One Barrelwing icon opens a mode selector. The second cartridge has its own entry on the 640×480 home. This installation targets the tested device and OS combination. Other Tekko variants and the factory firmware have not been validated for this executable.

## Play

Choose Barrelwing, Campaign, Play and one of three profiles. Acorn Trail leads to Barrel Bridge, then Cloudvine Drift. Use the D-pad to run and climb, A to jump and flap, B to dash and Start to pause. A confirms. B returns from a menu. Use Save and Exit from pause. B on the title exits to home. A resume restores the last checkpoint and saved progress. Profiles are independent of Sky Sprint SRAM. For Sky Sprint, open Barrelwing with A, then press Down and A. B returns from the selector. Use Start + Select to exit Sky Sprint.

### Cloudvine Drift

Choose Next Delivery after Barrel Bridge, or choose Cloudvine Drift from an unlocked profile with no active run. Run right and jump onto the raised bank. In the blue channels Pip flies forward automatically. Tap A to rise and let go to descend. Aim for the white chevrons. Gold trim marks moving openings. If Pip meets a post, forward movement pauses until the body fits through the opening. Posts cost no hearts. Birds, the wisp and its shots can hurt Pip. B dashes through enemies. Red wind crystals give brief protection and restore flap charges. Swift increases ground speed. Touch the flag between channels and reach the door after the second channel.

## Implementation

* `handheld/tekko/campaign.cpp` supplies the SDL2 display, monotonic clock, input dispatch, volume feedback, exit and optional bounded verification mode. The live loop schedules 60 simulation updates per second independently of presentation. It discards excessive backlog after a stall of more than four intervals.
* `handheld/native/desktop.cpp` contains shared scene transitions, HUD, drawing and save requests with separate SDL2 and SDL3 calls. The campaign and journal have no SDL dependency. The native game draws in a 480×360 logical area on a 640×480 panel.
* `handheld/tekko/audio.hpp` mixes preloaded mono signed 16-bit 22,050 Hz tracks and effects. The on-device audio driver reported ALSA. No audio recordings or subjective listening results were collected.
* `handheld/tekko/controls.hpp` maps SDL controller events and held states. The volume display observes the existing headphone mixer. Physical volume keys and sustained analog movement need a human check.
* `handheld/native/pilot.hpp` drives both platform verifiers with gameplay inputs. Only verification uses scripted play. The live executable takes ordinary SDL input.

## Rebuild on Linux

Follow [the Linux prerequisites](LINUX_SETUP.md) and [the private SDL2 SDK setup](../handheld/tekko/README.md). Use the verified matching library copies. The ARM build uses Zig 0.14.1, C++20, Cortex-A7, arm-linux-gnueabihf.2.36, hard float and /lib/ld-linux-armhf.so.3. Dynamic dependencies include libSDL2-2.0.so.0, libm.so.6 and libc.so.6. The game uses the firmware's libraries in place. Keep the private SDK, second game title and resulting personal build artifacts outside Git.

~~~sh
npm ci
bash handheld/tekko/build-campaign.sh
~~~

The script requires TEKKO_SDK, accepts optional TEKKO_SECOND_TITLE and creates a fresh ignored artifacts/tekko-native-* directory. It exports the runtime assets, checks launcher routing, renders three stages in the host test, builds the ARM application, builds and verifies the home, and produces native.tgz with SHA256SUMS and a separate archive checksum. The smaller campaign.tgz is for standalone tests. Record the version information in build.txt alongside the package. The build never writes to the device.

## Checking live cadence

Run `bw-campaign CONTENT NEW_OUTPUT --pace` under the same launcher and user as Campaign. It reserves a new directory and saves only beneath it. This bounded Acorn Trail route uses scripted actions in the live loop, including SDL event polling, fixed updates, audio, volume polling, presentation and sleep. It stops at the first checkpoint. The host build runs it with dummy drivers as a functional check. Use the panel for timing.

The PACE line counts updates, intervals between returns from presentation, frames with multiple updates and backlog resets. Times are in microseconds. Controller-to-pixel delay and scanout require separate measurements. The camera and courier interpolate horizontal movement and vertical climbing between samples. This can put the rendered position up to one simulation tick behind physics. Jumps, collisions and saves still use current simulation state.

## Native input and save regression checks

A ground dash jump keeps both air flaps. After a clear or defeat, allow 24 ticks and release jump before confirming a choice. Holding a direction alone should not prevent confirmation. During 3,600 idle ticks the host test now observes zero periodic save requests, down from 24. Progress changes can still request a periodic save. Checkpoint, pause and exit paths retain their explicit persistence checks. These counts measure requests in software, not physical flash writes.

## Installation and recovery

The installed launcher is HOME/.local/launcher.sh. The existing barrelwing-home and volume.cfg remain in place. The optional HOME/.local/bw-native directory contains menu, bw-campaign, content, launcher.sh and SHA256SUMS. The active game keeps its BWN3 journal in the sibling HOME/.local/bw-saves directory. The launcher uses goodluckOS appctl to run the app as player, then the supervisor returns to the menu on exit.

1. Back up the active wrapper, home, configuration, native bundle and any saves privately. Stop if their identities differ from the expected installation. Keep a verified recovery copy off the card.
2. Transfer a freshly verified package over MTP. Compare SHA-256 on the device. Extract into a new staging directory on the same volume with tar --no-same-owner -xzf. This HOME uses FAT. Verify every member with sha256sum -c SHA256SUMS, check the shell syntax and confirm both executables have execute access.
3. With home idle use appctl to test the staged menu with --verify. Run bw-campaign with absolute content path, a new output path under /tmp and --verify. An optional final real parent directory creates a fresh random bw-check-* journal directory for card acceptance. Never point a test at the user's journal. Retain test logs and screenshots privately before removing only the known test files.
4. With no game open, retain the old directory under a unique rollback name. Promote the staged directory, sync, then promote the checked wrapper by same-volume rename and sync. Restart the launcher via the supported supervisor. Verify file hashes again. Reopen MTP before reading back files that were renamed on the console.
5. To disable the native choice, set the native directory aside while idle. The wrapper falls back to the original home. For full rollback restore the verified prior wrapper from the private backup. Preserve bw-saves and both emulator save locations. No firmware or partition update is needed.

## What is still missing

The native preview has three stages and Pip. Remaining work includes Postroot Crossing and later stages, additional couriers and abilities, powerup parity, scene transitions, dialogue, Trials and Brawl. The first three scripted clears do not prove every pickup, hazard or alternate route works. Check save-and-exit through a power cycle, physical control feel, audio quality, latency and sustained performance. A direct USB game link between handhelds remains unverified.

## Standalone flight and stress checks

Run `bash handheld/tekko/check-mechanics.sh` with the same Node and Zig setup as the campaign build. It exports authored content, tests malformed flight data and prints a fresh directory and ARM checksums. The mechanics executable uses no window or save. The host equivalent is compiled by build-campaign.sh.

Cloudvine geometry comes from the authored level and the flight constants in game config. Fixed input sequences begin at each channel entrance with local tick zero. They test opening boundaries, movement and successful passage with space to land. The separate full-route test starts on the ground and reaches the door with all three gems. The application verifier also reloads the central checkpoint and checks the third score after shutdown. See [save migration](SAVES.md). The campaign exporter rejects unsupported enemy, powerup, barrel and decoration variants for playable deliveries.
