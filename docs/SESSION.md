# Development handoff

## 2026-12-27 Tekko campaign and polish pass on Linux

The [Tekko campaign](TEKKO_CAMPAIGN.md) has 20 chapters with 12 deliveries each. The first three save identities remain intact. Postroot Crossing is next after Cloudvine Drift. Use `npm run test:tekko` to check the full game locally and see the [build guide](../handheld/tekko/README.md) for optional captures, sanitizers and ARM emulation. The polished build writes [BWN7](SAVES.md#handheld-formats) and reads older journals. It keeps active powers across a save and resume. The [game-only package](../handheld/tekko/GAME_UPDATE.md) leaves the launcher in place. The separate web, Android and cartridge campaigns are unchanged.

This work stayed on Linux while another session used the console. The [December 17 hardware record](TEKKO_ONE.md) is historical. Before a future installation, identify the active launcher and executable, back up both journal revisions and test with an isolated save. Preserve the shared launcher. Check the physical controls, sound, panel cadence, cold boot and save recovery when hardware is available.

## 2026-12-17 Tekko One release

The active branch is `main`. The installed build contains Campaign, Sky Sprint, Family Challenge and Barrel Brawl in one ARM executable. Scoreboard compares three profiles. Controls changes the Brawl attack button and live FPS display. The shared system launcher is managed separately. Preserve it and the existing profile directory on updates.

Start with [hardware results and release hash](TEKKO_ONE.md), [native build and controls](NATIVE_PORT.md), [save migration](SAVES.md#handheld-formats) and [remaining scope](FEATURE_PARITY.md). Next check cold boot and resume, physical button feel, Brawl balance and long-session frame timing. Postroot Crossing remains the next authored delivery (ID 19). The entries below describe earlier builds.

## 2026-12-11 One native game

Installed `378e415` and verified the [Tekko launch and mode tests](TEKKO_ONE.md). One A press opens the shared title. See [controls](NATIVE_PORT.md), [BWN4 compatibility](SAVES.md) and [remaining coverage](FEATURE_PARITY.md). Earlier selector and split runtime notes below are historical.

Next test a cold launch, switch between modes with one profile, check resume after shutdown and repeatedly exit after extended play. Collect Sprint frame pacing on the real display. Next authored delivery is Postroot Crossing (ID 19).

## 2026-12-11 Three playable native deliveries

Installed `abc6afa` with Cloudvine Drift on the connected Tekko. [Device results](TEKKO_ONE.md), [controls and build](NATIVE_PORT.md), [BWN3 migration](SAVES.md) and [parity](FEATURE_PARITY.md) describe the project. The test-only follow-up adds a three-gem route and Continue without changing the installed application.

Local ignored evidence includes `artifacts/tekko-native-K9nLdHgU` (build record, package, captured screens), `artifacts/linux/fresh-port7`, `artifacts/linux/drift-pcnzbwZH` (portable, SDL3 frontend, sanitizer and exporter checks) and `artifacts/tekko-mechanics-0bydm9kP` (ARM simulation). The four exporter tests and host ASan/UBSan checks passed.

Next test live Cloudvine gate recovery with the physical A button, the wisp warning, save and exit, a cold boot and profile resume. The earlier intermittent restart remains unexplained. Next delivery is Postroot Crossing, persistent ID 19. Use authored order, keep IDs stable and add tests before enabling it. Earlier status entries are historical.

## 2026-12-11 Native route and combat update

Installed clean b6e0a0d from artifacts/tekko-native-C6TBWTZs. The previous candidate had visible layer seams. Reviewed and corrected before deployment. See [physical tests](TEKKO_ONE.md). The host logs are under artifacts/linux/fresh-port6, wind-TdjUdE7e and soak-igAV4F9K. The ARM simulation binary is under artifacts/tekko-mechanics-M19lyJmZ. Flight work after the installed revision is separate from the two-stage menu.

Next integrate Cloudvine ground entry, gate rendering from the same openings as collision, non-damaging obstruction recovery, flight exit onto solid terrain and checkpoint restart. Add bird, wisp, Swift and wind crystals before exposing stage 3. Replace two-stage save and menu assumptions with stable ID records, migrate both older versions and test all three profiles. Revisit visual contrast, controller latency and the reported exit reboot with a sustained live playtest.

See [Linux setup and Tekko evidence](LINUX_SETUP.md) for the current local branch. Earlier branch instructions below are historical.

## 2026-12-11 Native pacing and movement

Installed f9bea81. See [physical results](TEKKO_ONE.md). Build output and captures are under `artifacts/tekko-native-4HdlPoZr`, host log in `artifacts/linux/fresh-port4`. An earlier build stopped when a new ladder regression failed. The clean rebuild passed after correcting both ladder grip and the missing landing. Player saves were excluded.

Next check physical stick navigation and D-pad transitions, camera feel, a diagonal exit from the second ladder, cold boot persistence and repeated exits. Review contrast in bridge.bmp where the courier blends with foreground foliage. Longer live runs and the earlier reported restart remain open.

## 2026-12-11 Native campaign update

Clean source 0a34ac6 is installed and verified. Host logs are under `artifacts/linux/reliability-9BW73n0k`. The ARM bundle, build record and ten hardware captures are in `artifacts/tekko-native-eathbnwT`. See [device results](TEKKO_ONE.md). Host checks reproduced unnecessary idle writes and a missing flap before the fixes. SDL3 verification and both scripted Tekko clears passed afterward.

Next, measure actual live frame intervals and the number of simulation updates per presentation. Check the camera at 55.131 Hz before tuning scroll speed. Test dash plus jump, rapid A presses at the finish, Save and Exit, a cold boot and profile resume by hand. The earlier reported reboot has no confirmed cause.

## 2026-12-11 Native Tekko milestone

Source 7fc38a0 runs both native deliveries on the goodluckOS Tekko. See [hardware evidence](TEKKO_ONE.md) and [rebuild and rollback](NATIVE_PORT.md). The clean local rebuild in artifacts/tekko-native-W3Ww56dd reproduced the installed archive byte for byte. Physical screenshots are in artifacts/tekko-native-B0BF85ML/device. The first idle device probe sent its first key before the neutral input frame. The corrected active test verifies both scores after a journal reload. The host ASan/UBSan repeat completed with exit code zero in artifacts/tekko-san-e6hUBmzH. The first sanitizer shell exited with signal 15 after printing the route pass. SDL3 desktop verification, typecheck and launcher checks also passed.

Next human test the first five minutes using only physical controls. Check the vine approaches, pause menu and Save and Exit, then cold boot and reopen the same profile. Check audio under simultaneous effects and volume changes. Follow up on delayed presses and any reproducible exit restart before expanding to Cloudvine Drift.

## 2026-12-11 Tekko cartridge audit and Results fix

Current ROM source d227889 on feat/tekko-linux-native. See [findings](AUDIT.md), [physical evidence and hash](TEKKO_ONE.md) and [controls](HANDHELD.md). Full `bash scripts/check-gba.sh` passed. Evidence in `artifacts/gba-emulator-C7rEeO8e` includes the ROM, ELF, build manifest, screenshots, replay and report. Emulator clears took 754, 914 and 873 ticks with three hearts and zero falls. Practice crossed the scrolling boundary in 22,000 frames with 98 gates. Classic and Gale matched 6,401 and 3,783 replay frames. Host delivery tests passed ASan and UBSan. No remote push.

Next verify that Results wait for release on hardware, check two distinct climbs in Orchard and test each Storm lift, charge and landing with real buttons. Record missed inputs, readability and pacing separately from emulator timing. Old platform bests are retained across this gameplay revision, so a previous best need not reflect the new objectives.

## Earlier 2026-12-11 Tekko platform review

The old flight routes stopped at blocked gates. A tap every 40 ticks cleared all three and holding A cleared Orchard. Build a913754 replaces those deliveries with player-controlled terrain, backtracking and explicit cargo goals. Flight remains available separately. See [physical USB results](TEKKO_ONE.md).

`bash scripts/check-gba.sh` passed in `artifacts/gba-emulator-Vgwok8vB`. The three mGBA routes took 719, 914 and 908 ticks with three hearts, no falls and peak two-pixel camera steps. The harness reported zero missed frames. Classic and Gale matched 6,401 and 3,783 replay frames. These short scripted clears leave pacing and replay value open for human review. Next test each route with physical controls, including turning back after passing cargo, and check recovery and saved unlocks after power cycling.

## Earlier 2026-12-11 Tekko deliveries

Tekko One is the active target. Start with [the installation and hardware audit](TEKKO_ONE.md). The earlier build passed scripts/check-gba.sh in artifacts/gba-emulator-N78d4Zff, including 6,401 Classic frames and 3,783 Gale frames matching the simulation to defeat. The emulator completed the three deliveries in 842, 960 and 1,192 ticks. First two routes had no stalls on the pilot path, the third had 51 blocked ticks. Unobstructed route motion was exactly one GBA pixel per update. The game also passed failure, retry, record isolation, damaged slot and cold-boot selection checks. Confirm human pacing and readability before changing difficulty again. Physical tests of the earlier version confirmed in-game volume text.

## Earlier 2026-12-11 Tekko USB development

The active target is [goodluckOS 0.1.0 on A23](TEKKO_ONE.md), with wired USB serial and MTP first. The owner approved replacing the stock card. Preserve the original images and the separate pre-switch archives. Panel 2 reached Puppy and launched the game. MTP read, write and rename passed. The player found that pillar contact in ruleset 3 made testing difficult. Ruleset 4 was installed with safe solid pillars and separate floor spikes. See [current console status](TEKKO_ONE.md).

The clean build from 923c3cf passed scripts/check-gba.sh. Evidence is under the ignored artifacts/gba-emulator-9hHiAIWQ directory. Classic and Gale each reached 33 gates with full health, then reached defeat on spikes. Exact replays covered Classic seed 539476 with 5,325 frames and Gale seed 27 with 7,941 frames. Practice completed 9,000 frames and 41 gates without changing saves. The host launcher tests and cross-build passed. The handheld volume helper runs outside the GBA game. Check physical play and volume feedback with the owner. Do not assume support for SSH, wireless networking or direct peer play.

## 2026-12-11 Linux and Tekko history

Use the current checkout on `feat/tekko-linux-native`. The [physical checklist](TEKKO_ONE.md) covers the current install candidate. The verified ROM includes B to leave Ready. The card image identified EmuELEC and a default mGBA configuration. Both complete image files matched byte for byte. The owner waived a second source read and approved the original card and removal manifest. Cleanup, Sky Sprint installation, read-back and safe ejection are complete. The private reports remain outside the repository. First physical run reached play and restarted during an exit attempt. The [second installation](TEKKO_ONE.md) passed read-back. Next verify game visibility, input, audio, exit and cold-boot scores. Preserve the original backups and obtain separate approval for further changes.

## 2026-12-11 integration history

`main` contains the handheld and release history. Its playable targets are the web game, Android APK, GBA Sky Sprint and an SDL desktop preview of Acorn Trail and Barrel Bridge. The [project audit](AUDIT.md) records the latest changes and playtest priorities.

For Tekko, identify the stock firmware, executable ABI and launcher. Start by connecting the marked OTG port after a normal boot and check what the computer detects. [Handheld guide](HANDHELD.md)

## 2026-11-27 handheld branch checkpoint

Branch `feat/barrelwing-handheld`, based on the reviewed `2e0781c` commit.

Completed:
- Baseline on Node 22.23.5: 24 content checks, production build and 59 Chromium tests passed before edits.
- Preserved and verified the in-progress boss/tutorial work as a separate commit.
- Shared gamepad action layer across menus, gameplay, pause/background handling and controller label settings. Virtual-gamepad regression passes; physical controller remains pending.
- Deterministic handheld exporter with clean-clone, missing-asset, stable-ID and unsupported-playable-stage tests.
- Butano 21.10.1 GBA project and devkitARM container setup. The official Butano example compiles.
- GBA title, class select, challenge-code entry, course, gates, acorns, hearts, HUD, pause, results, retry and SRAM save source.

At this checkpoint Butano rejected the browser-sized sprite sheets. The December ROM uses target-sized cells and passed mGBA verification. See the [validation record](VALIDATION.md).
- Podman is stopped after the handoff to free resources. Butano and the pulled image remain available under `$HOME/.local/butano` and Podman storage.

## 2026-11-23 local review

The current working tree adds Reed, lane drakes, Storm Coat, two Sky Trials and Gale Sprint. The [audit](AUDIT.md) records the implementation findings and remaining priorities. The [validation record](VALIDATION.md) identifies the browser routes, Brawl match, lifecycle checks and Android build for this revision. The November 20 entry below identifies the last hardware-tested milestone.

## 2026-11-20 unfolded Fold7

The installed application contains the gameplay, layout and HUD changes through `98eb9bc`. The final physical gesture runner is `b7cc4e7`. On the open inner display, 23 device checks passed. The original profile and settings matched their pre-update values in memory and in both on-disk save copies, apart from the revision counter. A full Hard stock match, a flight capture and a frame-interval report are available locally in `artifacts/device/2026-11-20-inner/accepted/`. The current APK and the previous installed APK are retained locally.

One fresh Mallow profile completed the nine-stage campaign through the normal menus. Mallow bought a heart upgrade after Acorn Trail, unlocked Clover after Barrel Bridge, and reached the ending with two deaths on the flagship. Detailed outcomes and acceptance limits are in [VALIDATION.md](VALIDATION.md).

## Earlier 2026-11-20 milestone

This pass added local profiles, campaign scoring, courier skills, the Sorting Office trial, full-height one-thumb cover play, a four-fighter Brawl roster, signature moves and KO Race. Ordinary keyboard routes reached all 16 exits across the pass. Current verification is recorded in [VALIDATION.md](VALIDATION.md). That milestone installed `df53c38`. Its durable Android write passed an immediate force-stop and disk-copy comparison. The November 16 notes below describe the earlier installed milestone.

## Archived checkpoint — 2026-11-16

Work stopped at the user's request. Implementation at that checkpoint was committed on `main`. The latest application-code milestone is `8e4ee11` (prompt Android lifecycle pause and native acceptance tooling). The final documentation commit records this stopping point.

### Preserved work

- Delivery stamps and optional shard rewards across all fifteen stages; durable run/save migration and recovery.
- Campaign physics, ladders, flight gates, pickup reach/identity, enemies, projectiles, boss reset ownership, and death interaction fixes.
- HUD redraw and preload cleanup; stronger unused-code checks; modal and ending navigation fixes.
- Production-browser route, soak, Brawl, and native-device acceptance tools. Full detail and unresolved acceptance work remain in [AUDIT.md](AUDIT.md) and [VALIDATION.md](VALIDATION.md).

### Verified milestone

- Production checks: 21 content/asset checks and 41 browser integration tests passed.
- Desktop soak: 45 stage cycles of 20 seconds; zero runtime errors; stable enemy/resume handler counts; post-GC JS heap within 8.04–9.81 MiB.
- Brawl: nine real-keyboard matches across all couriers and difficulties completed without runtime errors. Controller wins do not establish balance.
- Android: update retained existing progress; 13 native acceptance checks passed, including touch, Back, Home/resume, and flushed force-stop recovery. Early lifecycle pause reduced observed background-transition simulation from about 1.1 seconds to 94.5 ms.
- Physical inner-to-cover fold and subsequent upright rotation preserved the paused run exactly. Portrait cover viewport was 411 × 960 CSS pixels; Pause text stayed in bounds. This was paused-state validation, not active-fold gameplay acceptance.

### Device and local artifacts

The installed debug APK contains the application changes now committed in `8e4ee11`. It was built and tested before that commit; its build record identifies the prior base and pending source diff. No new APK was rebuilt merely for the stopping-point documentation.

Local evidence is intentionally ignored by Git. Preserve these directories when resuming:

- `artifacts/device/2026-11-16T20-39-43.054Z/`: original APK/data backup, update-retention record, candidate build provenance, `full-native-verification/device-smoke.json`, physical screenshots, and final save/native-preferences snapshots.
- `artifacts/soak/2026-11-16T20-34-14.982Z/report.json`: completed 45-cycle soak.
- `artifacts/brawl/2026-11-16T20-39-27.456Z/report.json`: completed nine-match matrix.
- `artifacts/routes/`: route attempts, traces, screenshots, and controller limitations. Incomplete automated routes are not established human blockers.
- `artifacts/barrelwing-debug.apk`: locally tested lifecycle-fix build. SHA-256: `09b800dbb3de3610cf7c28c43b63a80313c96d9a1743df186f547acfbab04283`.

At shutdown, the original normalized user progress/settings were restored and compared field-for-field (except the advancing save revision), then flushed to native storage. The existing level-2 checkpoint and two lives were retained. The device app was stopped without uninstalling or clearing data. The project Vite server and Gradle daemon were terminated, and the project WebView port forward was removed.

### Priorities recorded on November 16

1. Implement the requested optional one-handed portrait controls. No implementation has started. A candidate approach is a dominant-side control cluster, horizontal movement retained after lifting the thumb, and a large explicit Stop target; this needs real movement/jump/stop, cancellation, ladder, flight, Brawl, handedness, and small-screen verification before adoption.
2. Record sustained native gameplay frame intervals and simultaneous touch actions. Test thumb reach with a person; automation cannot establish comfort.
3. Continue difficult campaign/trial and boss routes with ordinary controls, then review fresh-campaign stamp/upgrade pacing and CPU balance.
4. Complete active-fold, extended audio, native write-interruption, and thermal acceptance. Existing desktop, paused-fold, and short native measurements do not prove these properties.
