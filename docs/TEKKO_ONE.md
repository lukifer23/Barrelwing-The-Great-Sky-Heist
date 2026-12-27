# Tekko One testing

## 2026-12-27 Expansion and polish checks on Linux

The [240-delivery build](TEKKO_CAMPAIGN.md) was developed and verified on Linux. No console was inspected, connected or modified for this release. The entries below are records of earlier hardware runs.

The local ARM executable has SHA-256 `f9ea47d9099f027a131d27b6df5eb64aa191ad2dbfaab3c1c24f5219ed82b97e`. The [game-only update](../handheld/tekko/GAME_UPDATE.md) was extracted and checked against this executable. A second build from a fresh source directory reproduced both the executable and archive byte for byte. The game passed 3,243 active frames on a 640×480 memory surface under QEMU. Linux and emulated ARM tests finished 240 deliveries, all five boss encounters, 481 checkpoint starts, both skill awards on every delivery and all 720 gems. They also covered the album, profile isolation, failed saves, retries and continuing after defeat.

The Linux test pilot completed the Express route in 401,679 ticks, about 1 hour 52 minutes at 60 Hz before menus and retries. Separate stress tests tried mistimed controls on 100 runs from each starting point and flag, totaling 72,100 attempts. No invalid states or wall clips were detected. See the [test commands](../handheld/tekko/README.md#test-on-linux) for repeatable local verification.

The graphics suite checked 2,256 background boundaries and compared 182 software and OpenGL ES captures, including 23 visits to residents. The mixer test covered 20 cues, six music loops, transitions, focus changes and peak limiting. The Linux suite also passed with AddressSanitizer and UndefinedBehaviorSanitizer. Leak detection was disabled.

On a future device run, use an isolated journal first and preserve the shared launcher and both earlier save slots. Back up each console separately before letting the new game write [BWN7](SAVES.md#handheld-formats). Recheck display cadence, physical controls, speaker sound, cold boot and save recovery on hardware.

## 2026-12-17 Four-mode native release

The installed single game file is `HOME/.local/bw-native/bw-campaign` with SHA-256 `4fbfac9a1304720e6cc6e56896df74b5e74e13349b2f1d6d18a1b4ff668b732c`. The USB readback and running process matched. The existing shared launcher and legacy content remain in place. This launcher still checks for pip.rgba before starting the game. The executable reads its own embedded data. The old binary, manifest and full backup are under `.local/rollback-bw1217`. Preserve the current journal separately before any rollback.

A rebuild from the complete checkout reproduced the installed ARM binary byte for byte. [Native controls and records](NATIVE_PORT.md) cover the new menus, Brawl and BWN5. A private copy of the two existing BWN4 saves passed a write and reload preserving all three profiles. Their on-device hashes were unchanged at activation.

* The ARM SDL2 verifier used a fresh card journal. It checked all three deliveries, checkpoint reloads, Classic, Practice, BW1 Gale, Brawl setup, stock defeat, pause, records and control settings. All 28 device captures were recovered. The separate mechanics tests ran 90 CPU matches across couriers, rules, arenas and difficulties, plus parry, recovery, simultaneous knockout, sudden death and 216,000 campaign ticks.
* On the 640×480 display the SDL mode reported 56 Hz. A 160-period DRM sample measured 55.130 Hz. The 60 Hz fixed simulation reached the flag in 398 ticks across 365 measured presentation intervals. There were 32 multi-update frames and no backlog resets. Median was 18.137 ms, p95 18.439 ms, p99 19.204 ms and maximum 24.603 ms. Across the separate 2,703 campaign step/draw/present samples the median was 18.049 ms and peak process memory was 26,464 KiB. Physical latency and long-session stability remain unmeasured.
* Independent rounding of negative and positive half-pixel positions separated adjacent backgrounds by 289 pixels. The host SDL texture test found an exposed column at all 288 half-pixel offsets before the fix and zero after snapping the shared origin. Tekko now scales the complete logical frame once on target-capable renderers. This test does not rule out unrelated panel artifacts.

## 2026-12-11 Native title and modes

Build `378e415` opens Campaign, Sky Sprint and Family Challenge in the same SDL2 application. See [controls](NATIVE_PORT.md). The installed home passes 23 host renders and launches without the GBA cartridge. The cartridge and its SRAM are preserved separately.

* Host simulation matched all 6,401 Classic and 3,783 Gale frames in the previously captured mGBA ruleset 5 replay. Portable sanitizer, journal, frontend and launcher checks passed.
* The Tekko ran the staged executable with isolated saves. It cleared Acorn Trail, Barrel Bridge and Cloudvine Drift with checkpoint reloads, then ran Classic, paused and resumed, finished a run, checked unranked Practice, rejected 000000 and accepted BW1-000V8C for Gale. Reload verified campaign progress and separate ranked and challenge scores.
* Campaign step, draw and present over 2,703 active samples took 18.061 ms median, 18.228 ms p95, 19.004 ms p99 and 22.466 ms maximum. Peak memory was 21,736 KiB. Sprint drew selected frames only. Display refresh, input latency and sustained Sprint pacing remain unmeasured.
* Local evidence under `artifacts/tekko-native-8TgP0A5H` includes 22 device captures and native.tgz with SHA-256 `412aab9001d4c3b28ea71a661180d633d442e5b15389ce37d1c4ebb60aea4724`.
* Verified the old bundle on card and retained off-device copies of replaced executables, manifests and wrappers. Verified the installed manifest and USB readback. During restart appctl warned about absent cgroup files on stop and recovered with a populated launcher group. USB A opened the exact tested binary without RetroArch. B at title restored the verified home executable. No live profile was created. Cold boot and extended manual exit testing remain open.

## Historical home selector

The launcher now shows one Barrelwing game with a Campaign and Sky Sprint selector. Both modes retain their original runtimes and save locations. The other cartridge, tools and power confirmation remain separate. The fallback home still launches the GBA game alone when the native bundle is unavailable.

All 25 host renders and navigation checks passed, including selection and Back in both paired and standalone configurations. Only menu and SHA256SUMS changed on the card. The old pair was backed up on and off the device. USB readback matched the new files. The supervisor reported missing cgroup files during stop, then reported a running service with a populated launcher group. The active executable matched SHA-256 `0dccbdb368fe51192513f79d30d36ab506c959fa1d228d7ee9a725d9f1c3b672`. USB A stayed in the selector, the next A launched Campaign and B at its title returned to home. Sky Sprint routing passed the host check. A physical Sky Sprint launch through the selector is still open.

## Cloudvine Drift on goodluckOS, 2026-12-11

Clean ARM build `abc6afa` ran all three stages through SDL2, OpenGL ES 2 and ALSA using scripted actions and an isolated journal on the card. Cloudvine reached its flag on tick 583. After reloading the game it crossed the second channel and finished on tick 1,146 with 4,429 points, 30 acorns, two gems and three lives. The post-run journal contained all three stage records. Fifteen screenshots were recovered and checked by archive hash. The wind channels, report and selection screen were inspected visually.

| Scripted update, draw and present | Measured |
| --- | ---: |
| Active samples | 2,703 |
| Median | 18.062 ms |
| p95 | 18.225 ms |
| p99 | 19.045 ms |
| Maximum | 19.558 ms |
| Peak resident memory | 21,748 KiB |

These samples exclude input polling, captures and transitions. They do not measure physical button latency. The separate ARM simulation used a different entry time to collect all three gems on one run, finishing with 5,186 points, 32 acorns and three lives. It also checked pit defeat and Continue, non-damaging gate contact, nine powerup placements, six ladders and 216,000 accelerated ground ticks.

The native profile directory was absent at installation. The old executable and manifest were retained on and off the card. Four new textures were added. The new manifest passed on the device and the six changed files matched USB readback. A launched Campaign and B exited from its title using USB events. Home, firmware and cartridges were unchanged. No cold boot or human acceptance is implied.

* Full bundle SHA-256 `7fa64708404bf6de2b36906867e5c079aa140a8d5756445ac67c6a1365b7dd77`
* Installed executable SHA-256 `cc14c0903d69228eb6e9f06ce872a3d0afb9a18770e6d454572ce1b0b1b46594`

Earlier sections describe previous builds.

## Route guidance and combat, 2026-12-11

Native b6e0a0d adds door and ladder directions, gem counts, route progress, shield and pickup messages, directional barrel warnings, foliage behind platforms and an ascending backdrop. Direct tests first failed on grounded knockback and overdue barrel bounces. The corrected mechanics passed on ARM. The scripted application cleared Acorn Trail with 6,336 points and Barrel Bridge with 3,835 points, one gem and six ladders. The isolated journal reloaded. Across 1,557 scripted updates including drawing and presentation, median was 18.061 ms, p95 18.276 ms, p99 18.982 ms and maximum 19.141 ms. Peak memory was 21,356 KiB.

The executable and manifest matched USB readback. Both previous files were preserved on and off the card. USB A launched Campaign and B returned from its title to home. One successful exit cannot rule out an intermittent restart. Bundle SHA-256 `caf0b94a48acfbb1e131643798bdd3f93f3d9ce055a43f85523c686537d82071`, installed executable `7ba6aa9d7874c7683d73563e137470af508f49a6b519daf02f2018ee712fbdae`.

A separate simulation exercise on ARM and the ASan/UBSan host ran 216,000 accelerated ticks, 139 Continues and 25 peak barrels under the same movement sequence. It exercises one hour of simulated ground play without rendering, audio or save I/O. The two isolated Cloudvine routes also passed. Physical input latency, actual hour-long gameplay and thermal behavior remain unmeasured.

## Native cadence and ladder update, 2026-12-11

Clean source `f9bea81` ran the [live-loop checkpoint test](NATIVE_PORT.md) on the panel. Across 398 simulation ticks and 365 presentation intervals, 32 frames included multiple ticks and no backlog reset occurred. Median 18.137 ms, p95 18.340 ms, p99 19.066 ms and maximum 19.217 ms. The host dummy driver had zero multi-update frames. The difference explains why testing the camera on the host alone missed this cadence. A synthetic 551-frame constant-speed check at 55.131 Hz covers the interpolated coordinates. Actual perceived smoothness and button latency need human tests.

The ARM mechanics check measured 30.65 logical pixels for a tapped jump and 85.13 held. Seven powerup placements and six ladder routes passed, including diagonal release at each base. Before the fix Down could pin the courier in place. Releasing the grip exposed missing ground at the second ladder. The native exporter extends the bank from x=224 to 304 at y=704. The 48-pixel chute remains open.

A separate two-stage scripted run used temporary journals, reloaded the checkpoint and finished Acorn Trail with 6,336 points and Barrel Bridge with 3,835 points, all six climbs and three lives. Peak RSS was 21,404 KiB. Ten captures were retrieved. The previous executable and manifest were retained on and off the card. Only these two installed files changed and USB readback matched. Bundle SHA-256 `f93171095389ef36112cd138ad8fd28d6986c32893954dac54729163c32c2926`, executable `ab5a5833a69439d298315319c4d043cfb75078b82e120ea68d7b817446d2436b`.

## Native update on goodluckOS, 2026-12-11

Source `0a34ac6` passed a scripted ARM run from temporary storage on the Tekko with an isolated card journal. Acorn Trail reopened the checkpoint and finished with 39 acorns and 6,336 points. Barrel Bridge climbed six ladders, reached 32 active barrels and finished with 20 acorns and 3,772 points. Results survived reload. The executable and manifest were the only changed installed files. Both were backed up on and off the card, checked against the prior build, replaced while idle, verified on-device and read back over USB. USB A opened Campaign and B returned from the title to home. Human control feel, cold boot and sustained stability remain open.

| Measurement | Median | p95 | p99 | Maximum |
| --- | ---: | ---: | ---: | ---: |
| Scripted update, draw and present, 1,877 samples | 18.059 ms | 18.239 ms | 18.988 ms | 19.879 ms |
| DRM display interval at native home, 160 samples | 18.139 ms | 18.140 ms | 18.141 ms | 18.143 ms |

Peak process memory was 21,416 KiB. The panel measured 55.131 Hz, matching the prior RetroArch samples. A 60 Hz fixed simulation with 55.131 presentations per second would need roughly five extra updates per second. This could cause uneven camera motion. The scripted timing loop runs only one update per presentation and cannot establish live frame pacing or input latency.

The full bundle SHA-256 is `77253695aaa42db15ff54a413a2422befad3ad675105cabdebaadd83a4668859`. The installed executable SHA-256 is `c21e2b6fc8cdf4c2faa88b17aee05316e8c9676c895088630c2aaa9da09b71ef`. Earlier hashes below identify previous revisions.

## Native campaign on goodluckOS, 2026-12-11

The default selection is now **Campaign**. Sky Sprint and the other cartridge remain available below. [Native instructions and recovery](NATIVE_PORT.md) cover the two-stage ARM application and the optional launcher bundle. Historical stock firmware findings below do not describe the current home.

An on-device run of source 7fc38a0 used the OpenGL ES 2 renderer, ALSA, a detected SDL controller, a new test journal on the card and scripted scene inputs. It collected 44 acorns in Acorn Trail, saved at a checkpoint, reopened the journal, resumed and finished with score 6,634. Barrel Bridge reached all six ladder tops with up to 32 barrels active. The score was 3,772 with 20 acorns. Both bests and completion state were read back. The regular campaign profile directory was excluded from testing.

| Sample | Measured value |
| --- | --- |
| Active update, draw and presentation calls | 1,891 |
| Median | 18.060 ms |
| p95 | 18.294 ms |
| p99 | 19.002 ms |
| Maximum | 20.441 ms |
| Process peak resident memory | 21,484 KiB |

The probe performs one simulation update per presentation. It excludes capture, menu transitions and input polling from the timing samples. The live loop schedules simulation independently. These measurements cannot establish end-to-end latency, exact displayed FPS or an absence of dropped frames. The native title opened and closed through the installed menu using USB button events. No human testing of this revision was assumed.

The verified bundle is 3,554,449 bytes with SHA-256 `8643f602ab8e13fcac3f8be9f88c2ab7a557005b90bde04b4b788288c4afa6d5`. The ARM executable hash is `14eb6d8b694ee9b8f3ff371a1dfa135b95a10ccb8d41905f471e5504132bf986`. FAT rejected extraction ownership metadata. All payload hashes, the shell syntax and executable access were verified before activation. Both the prior launcher and a private off-card copy were retained.

## Installed Tekko build, 2026-12-11

Installed clean build d227889 over USB. The 305,168-byte ROM has SHA-256 `3b8e409ef044477686e6cfe5dd40098c7dce4fa14a56000990df4ee173a41187`. Verified on-device SHA-256 and byte comparison after remount. Regular SRAM and RetroArch configuration matched the private snapshot. The console was left at home.

On the immediately preceding d5b35c1 build, isolated physical USB play reached both gems, the postbox and the Orchard unlock. Repeated inputs carried through the transition. The final build adds a 30-tick Results guard and neutral input check. The final guard passed in mGBA and awaits physical retest. See [audit](AUDIT.md) and [controls](HANDHELD.md).

### Earlier platform build

Installed clean build a913754 over USB. The 302,336-byte ROM has SHA-256 `381c2e355053b1975283f564646385b543211055af75b9750a5db5152bf034ec`. The old build stayed in place on returning to the menu. With RetroArch stopped, the verified candidate was promoted manually, synced and checked via local hash and fresh MTP readback. See [platform goals and controls](HANDHELD.md).

### Physical USB play test

Launched stock RetroArch and mGBA through appctl with an isolated temporary overlay, save directories in RAM and stdin screenshot commands via a private FIFO. Verified the gamepad by name and sent bounded A and Right events over the serial shell. Observed title, Ready, running, a jump and Canopy Post at 1/2 gems with three hearts. A single synthetic direction press produced little travel. Reasserting it during a bounded movement worked. This does not measure physical button latency. Refresh MTP before retrieving PNGs and verify each new filename and size. Earlier reads returned empty files and a stale local preview.

Returned to home, removed test captures from the console and compared the regular 32 KiB SRAM and global RetroArch configuration byte for byte with the private snapshots. No permanent remote controller service was installed. Physical full clears, timing, volume while playing this build, cold-boot records and human feel remain open.

### Previous flight build

The earlier Sky Sprint ROM from a611a11 is 261,604 bytes with SHA-256 `adc9e6e4ca94a7f559704b250935de0b61d46f904a1d57d66f8cc9f578ec9e99`. The console home supports two cartridges. Its second entry was restored privately from the factory backup. Both cartridges, home and launcher passed byte comparisons after reopening MTP. The original 32 KiB SRAM was preserved. On one transition the old ROM remained active despite a valid upload. After checking that the emulator had exited, the operator promoted the verified file. Launcher 0759061 now checks again on Play. Its installed script hash matched and the host tests cover that retry. A physical automatic update using this retry is pending.

Choose **Deliveries** for progression. Classic and Gale are endless. Practice has unlimited tries and no records. Family Challenge accepts codes. See [flight, scoring and saves](HANDHELD.md). Human acceptance of the three short routes, the second cartridge, exit and cold-boot progression remains open.

### Display and mechanics audit

The 640×480 DSI panel measured 55.131 Hz twice while RetroArch was running. Two 160-period DRM samples had median 18.139 ms, p95 18.153 and 18.168 ms, p99 18.167 and 18.244 ms, maximum 18.320 ms across both. RetroArch configuration listed 60 Hz, threaded GL, audio sync enabled and vsync disabled. These are scan intervals, not emulation throughput. Actual game frame delivery, audio underruns and end-to-end input latency remain unmeasured. No display driver, panel timing or global settings were changed.

To reproduce, export native content, then run `bash handheld/tekko/check-mechanics.sh` with the local Zig installation described in [the home build notes](../handheld/tekko/README.md). Verify the binaries on the device, run as player and remove only the transferred probes afterward. Give refresh the DRI card with the connected DSI connector after checking sysfs. It requests relative vertical blank waits only. The mechanics executable uses the same portable campaign source and exported stage objects without any save or graphics access.

The ARM test reproduced Up immediately grabbing a ladder after a jump. With the fix all six Barrel Bridge ladders passed ascent, descent, grip and jump-off checks. Seven pickup checks passed across the two stages. A tap rose 30.65 world units and a held jump 85.13, previously 28.31 and 78.60. Host ordinary-input routes cleared both stages. The campaign simulation ran headlessly on the console. At the time of that probe the cartridge had no ground campaign or ladders. Current Orchard Run includes ladders. Campaign powerups remain absent.

## Earlier ruleset 4 USB test

On 2026-12-11 the console accepted the 255,140-byte ruleset 4 build from 923c3cf over USB. Full SHA-256 is `9d5164dd2c787783a4fccce795ed5e9eb3e25b8151ff328df0e4ffe7a0b0d255`. The previous ROM, configuration, wrapper, launcher and SRAM were backed up privately. The supervisor stopped the old game, the home promoted the checked ROM, and a fresh mGBA session started. On-device hashes matched the ROM, new home, launcher script and volume.cfg. The 32 KiB save matched the private snapshot after launch.

MTP cached the lengths from before the on-device renames. GIO returned exactly the new bytes up to the old lengths. Use on-device sha256sum to verify live files after promotion. Refresh the MTP session before taking another backup and compare sizes and hashes before relying on the copies.

The launcher helper read 73% from the real mixer and matched amixer. A controlled single-step change emitted 62% then 63% after restoration. RetroArch and the helper had matching pipe endpoints with nonblocking input. The owner confirmed visible percentage text in play. The home meter awaits a separate visual check. Check that holding against a pillar costs no hearts, that climbing recovers and that landing on spikes costs one heart. Test exit and relaunch after a scored run.

## Earlier USB testing

Panel 2 booted into Puppy. The player launched Sky Sprint. Linux detected the USB serial ACM interface and an imaging interface. GIO mounted HOME through MTP and read the correct ROM. A 254,352-byte test file uploaded and read back in 58 ms. Rename and removal of that test file passed. This timing excludes builds, activation and reboot. Serial login and a graceful on-device reboot through USB passed. USB networking and direct two-console play remain untested.

The [single-game home](../handheld/tekko/README.md) and Sprint ruleset 3 were transferred over MTP. The launcher files passed read-back. The previous launcher, ROM, RetroArch settings and a 32 KiB SRAM were copied privately. After confirming RetroArch was closed, the laptop unmounted MTP and requested a synced reboot through the serial console. USB reappeared after 11 seconds. The new boot showed barrelwing-home running and Puppy inactive. Serial and MTP both confirmed the active ROM matched the 254,524-byte ruleset 3 build from 09f431b. Physical screen, input and collision acceptance remain pending.

## Wired development on goodluckOS 0.1.0

The stock boot configuration extracted privately from the factory image matched the [builder](https://codezombie.github.io/goodluckOS/download.html) entry for **GA36-MB A23 Esisla**. The stock Linux 3.4.39 configuration enables Sunxi OTG and the Android composite gadget. Board settings enable USB0, disable USB1 and set wifi_used to zero. The bundled MT7601U module targets a different kernel. These observations do not establish Wi-Fi hardware, Bluetooth, physical cable continuity or live peripheral mode.

The owner approved replacing the original card after imaging. Both A23 panel archives passed the [0.1.0 release](https://github.com/CodeZombie/goodluckOS/releases/tag/0.1.0) SHA-256 checks. Private images use the builder layout, base MBR, original sectors 1 through 172031 and the release from sector 172032. Keep these images outside Git. Both variants passed ext4 and FAT checks. Panel 1 is the default first attempt. A dark or distorted display may require Panel 2. Avoid blind input or reflashing before checking serial output.

The local launcher configuration retains system utilities and the Game Boy Advance archive. It omits the bundled Doom shortcut and unrelated game tabs. The 512 MiB HOME volume contains one ROM under `roms/gba` and its same-stem PNG under `roms/gba/icons`. The launcher invokes RetroArch with mGBA. No resize was requested. The old partitions are outside the new layout. This is not a secure erase of unallocated space.

Panel 1 was written on 2026-12-11. The 1 GiB write flushed in 92.6 seconds. Direct read-back matched the full staged image, both partition boundaries passed, and an independent FAT file read matched the tested 254,352-byte ROM. The reader powered off successfully. Both factory copies remain separate. The laptop copy passed a fresh SHA-256 check before installation. See the subsequent Panel 1 failure and Panel 2 results.

### First boot and wired checks

1. Disconnect the charger before boot. Use the speaker at low volume. Setup warns of headphone audio spikes. Complete goodluckOS Setup and check the display and buttons.
2. Run `python3 scripts/watch-tekko-usb.py --seconds 90` on the laptop and connect a known data cable from OTG to the laptop. The release requests GA36MB serial and MTP. It can fall back to serial alone. Check for a ttyACM device and HOME in the file manager independently. Do not publish logs or device identifiers.
3. Open Game Boy Advance in Puppy. Check Practice, a scored Classic run, Start + Select for normal application exit, then System → Power Off and a cold relaunch. FN + Up toggles the HUD. Record actual frame pacing and persistence. Never update an open game. Preserve SRAM, states and the previous ROM before copying a tested update. Reopen Puppy to refresh.
4. This release's USB startup script configures serial and MTP. The newer upstream network selector, SSH, wired peer play and native deployment are unverified. The serial login console is for a trusted laptop. It provides no game link protocol. Two consoles both advertising peripherals need a host or an intermediary. Test host role and transport before designing a multiplayer session. Keep offline BW1 codes available.

## Stock installation history

The installed game is **Barrelwing — The Great Sky Heist, Sky Sprint Edition**. Its GBA cartridge contains Deliveries, Classic, Gale, Practice and offline Family Challenge. The web campaign, Trials, Workshop and Brawl remain separate. The native desktop preview covers Acorn Trail and Barrel Bridge.

The first build launched on the console. The player reported unclear selection, fast onboarding, passage through solid obstacles and a restart while trying to exit after about two minutes. The captured log ends after SRAM sync messages. There was no clean exit record, diagnostic identifying the restart cause or matching SRAM file on the card.

Build `13deb6d` adds highlighted choices, five-frame tap buffering, a slower Classic opening, solid gates and unscored Practice. The 254,352-byte ROM and 20 updated lists passed read-back after a read-only remount. Filtering removed 24,855 entries pointing to missing files on affected systems. GBA now has three listed games including Barrelwing. The original lists and previous ROM are backed up privately. No further game files were removed. A malformed list was skipped. Confirm the actual launcher view after boot.

**Exit test** — Pause with Start and return to the title with B to abandon a run. To exit the emulator, hold Select and tap Start, then release both. Follow any confirmation prompt. Check for a normal return to EmulationStation. If it restarts, record the exact buttons, any message, audio behavior and whether the full boot logo appears. Avoid repeated forced resets. Test persistence separately by finishing a scored run, exiting normally and relaunching after a menu shutdown. Practice intentionally saves nothing.

## Live development

Run `python3 scripts/watch-tekko-usb.py` before connecting the booted console by a known data cable to OTG. It reports Linux USB class and driver changes for any attached peripheral. Compare with `lsusb -t`, `ip -brief link` and `lsblk`. An empty observation cannot establish charging-only behavior. Never mount active console storage concurrently.

The copied SYSTEM includes ConnMan, a CDC Ethernet driver and an MT7601U module. Kernel compatibility, hardware support and network services remain unverified. No adbd, sshd, dropbear or smbd executable was identified there. A network adapter alone cannot provide remote play or deployment. Keep local mGBA automation as the fast test path and use the [vendor card workflow](https://thetekko.com/pages/help-center) for confirmed transfers.

On 2026-12-11 the player reported booting with a USB-C to USB-A cable attached to OTG. Linux showed no new USB device, network adapter, serial device or disk during a 35-second watch. The earlier disconnect belonged to the ejected card reader. Repeat at the launcher with a cable verified for file transfer. Check whether Network Settings shows a connected interface.

The copied firmware includes a USB import script that expects external storage connected to the console. It can overwrite matching files without backup and change the ROM directory mapping. Do not run it for a routine update. Its presence does not establish that the console can present itself as a peripheral to the laptop.

## What the stock image tells us

The copied system identifies itself as EmuELEC 4.7. EmulationStation lists the GBA folder at `/storage/roms/gba` and accepts lowercase .gba. RetroArch with mGBA is the default. Other cores are listed. The first launch log confirms mGBA, 640×480 output and micro_gamepad. That profile maps Select to hotkey and Start to exit. The physical panel resolution and successful exit remain unverified. Multiple controller profiles are present. Preserve the stock bindings.

An OS partition label alone cannot identify the firmware. The ARM hard-float programs and libraries described in the [Linux notes](LINUX_SETUP.md) suggest a libretro or SDL2 diagnostic. A generic standalone launcher has not been verified. The presence of a ports folder or setup script does not establish PortMaster compatibility.

## Safeguards before installation

1. Identify the whole power-off OS card, laptop system disk and separate backup disk by independent observations. Never select a disk by capacity alone. Reject repair prompts. Confirm no mounted card partitions and read-only status.
2. Capture the whole device with GNU ddrescue and a new mapfile. Verify complete map coverage, exact byte length, matching image SHA-256 hashes, partition boundaries and read-only filesystem access. For this session the owner waived a second full read of the original. Matching backup files establish copy consistency but cannot detect silent errors in the initial card read. Inspect ext4 with journal replay disabled. Keep the original partition layout. Investigate any unexpected overlap before writing.
3. Prefer a separate, confirmed expendable card for restoration. Compare the restored region after reconnecting it and boot the unmodified clone first. Using the original requires explicit approval after verification. Keep factory and clone disconnected from one another.
4. Inventory and approve game removals independently. Protect files shared with other games, BIOS, themes, configurations, launcher scripts, state files and SRAM. The inspected GBA folder contains player saves alongside game archives. Preserve associated artwork and metadata until reviewed. Use the [private recovery tool](LINUX_SETUP.md#private-review-and-selective-recovery) for staging individual files from a verified image.
5. Confirm the working volume by matching its existing GBA library, launcher paths and identity. Back up existing game saves, states and gamelist before installation. Use the verified `barrelwing-sky-sprint.gba` basename. Stage the copy on the same filesystem, check its digest, flush, rename, flush again and recheck. Keep ELF files, development evidence and the XML fragment off the playable volume. Merge just one entry if needed. The original app icon belongs under downloaded_images when supported.
6. Unmount all partitions and safely eject. Boot through the normal GBA menu. Record any refresh step required. For updates keep the same basename and verify persistence after a full shutdown. To uninstall preserve SRAM and states and remove only this game's ROM and its own approved artwork and metadata.

## Physical acceptance card

| Screen | Logical GBA input | Expected result |
| --- | --- | --- |
| Title | D-pad, then A | Gold selection changes. Classic and Gale show a course code on Ready |
| Ready | B | Returns to Title without banking a score |
| Ready and flight | A, then repeated A taps | Launch and flap, release to fall |
| Flight | Start twice | Pause and resume the same run |
| Pause | B | Return to Title |
| Title | B | Open the code editor |
| Code | Left or Right, Up or Down, A | Move, edit, advance and submit. Try an invalid code, then BW1-000V8C |
| Results | A, then B | Same seed on Ready, no stale gates or acorns, then Title |
| Relaunch | Normal emulator exit and full shutdown | Both classes retain ordinary records. Challenge scores remain separate |

Check that the 240×160 image retains its 3:2 aspect ratio. Compare integer and fitted scaling only after measuring the panel. Check menu corners, hearts and course codes, music, effects, latency, volume, long-session pacing and safe exit. Record physical button labels separately from the logical inputs above. Avoid changing global emulator settings.

### Launcher filtering after the second boot

The player confirmed that other games still launch and Network Settings is absent. The reported reconnect produced no new Linux USB event. Do not infer firmware compatibility from upstream menu labels.

The private post-cleanup path list includes 2,743 paths matching system extension filters, including three GBA ZIPs (one nested) and one .gba. Counts can include dependencies and differ from the launcher. There are only three GBA XML entries. Refreshing lists alone cannot exclude installed games.

From the private backup directory run the following with TOOL pointing to scripts/preview-tekko-menu.py in this checkout. Use only copied metadata.

```bash
python3 "$TOOL" analysis/systems.xml retest/captured/settings.xml retest/before.json
```

The estimate hides 25 systems, filters GBA archives, starts in GBA and suppresses automatic collections. It predicts one visible GBA file. This is an offline model of system extension filters. Hardware behavior, custom sources and settings persistence remain unverified. The optional --print-private-config emits the entire private XML on stdout. Never commit it. Before applying a change, verify the active settings path, preserve fresh originals and compare just the six affected keys. Restore those keys from the private copy to undo filtering. Leave other settings intact.

### First Panel 1 attempt

The player reported a flashing terminal-like display. Setup completion is unconfirmed. No USB enumeration or kernel attach event was observed during the reported connection, including a 55-second watch. This leaves boot, display and cable causes open. The installed app supervisor retries a rapidly exiting launcher after one second. Its logs live in volatile storage.

Both local diagnostic variants passed offline filesystem checks, init script read-back and ROM comparison. These initial diagnostic builds were superseded by the USB backport. The optional `scripts/tekko/S00barrelwing-report` must be executable under /etc/init.d on a private diagnostic image. It creates /barrelwing-first-boot on the Linux partition once and records early mounts, then USB and application evidence around 5, 30 and 60 seconds. It requires a writable root and execution of rcS. Inspect privately with read-only filesystem tools. A missing report alone cannot diagnose the failure.


### Panel 2 and A23 USB backport

The failed first boot reached Linux and created a Mesa shader cache. The first-run setup marker remained. The boot region and ROM matched. The powered-off snapshot needed journal recovery. Journal replay was performed on a disposable laptop copy only. Its read-only check still reported free block and inode counter discrepancies. The new diagnostic uses a clean filesystem.

Run `python3 scripts/tekko/compare-panel.py PATH_TO_COPIED_LCD_KO PATH_TO_DRIVER_C` using the [0.1.0 driver](https://github.com/CodeZombie/goodluckOS/blob/0.1.0/kernel/drivers/jd9366-ga36mbv1-2.c). Panel 2 contains all 153 single-byte writes from this stock LCD table in one contiguous block. Panel 1 matches only 66 in the comparison. This is stronger evidence than the board name. Both panels use the same timings.

Both release DTBs omit the PMIC property required to register the regulator referenced by the USB PHY. The kernel includes the corresponding driver. [Upstream fix 75ce5cf](https://github.com/CodeZombie/goodluckOS/commit/75ce5cf0e430a886ed0543b222ad04f9eafbe5f0) adds that one boolean property. With Arch dtc installed, run `python3 scripts/tekko/fix-a23-usb.py PRIVATE_PANEL2_IMAGE NEW_PRIVATE_IMAGE`. This command accepts only regular 1 GiB files with the tested boot payload. It validates the original header, checks the tree diff and regenerates the Android boot size and ID. Preserve the active MBR when switching panels. No card is written by these tools.

The approved Panel 2 diagnostic with this backport was written in 107 changed 64 KiB blocks. The stock bootloader, active MBR and partition boundaries were preserved. A read-only automount interrupted the first verification script after write completion. After unmounting, direct read-back of all 1 GiB matched the installation image. Separate on-card comparisons of the device tree, init report script and ROM passed. Reader power-off confirmed. Pending physical checks include setup, stable display, USB serial and MTP. Leave the next boot running for at least 75 seconds for the report. Avoid a charger during boot.

### Independent pre-boot audit of the wired Panel 2 image

The reader was already ejected. Rehashing the saved installation image matched the earlier physical 1 GiB read-back. No further card writes were made. A fresh extraction of the release ZIP passed its recorded digest and CRC checks.

- The active MBR matched the previous card snapshot. Sectors 1 through 172031 matched the factory image. Partition verification and read-only ext4 and FAT checks passed.
- Android unpack_bootimg and mkbootimg reproduced the full aligned boot image exactly using header version 0, board sun8i, page size 2048, base 0x40000000, kernel offset 0x8000 and tags offset 0x100. The kernel before the appended DTB matched the release. Sorted DTB comparison showed only the intended PMIC property. The USB supply reference resolves to the enabled regulator. Panel ID is 2.
- The release comparison checked all paths, modes, owners, symlink targets and file digests. Only the report script, Puppy configuration, ROM and icon differed. Host sh syntax checks passed on 37 files. Static ELF inspection resolved 130 library dependencies across 30 ARM hard-float objects. Setup resources, launcher icons, diagnostics startup order, USB file transfer mapping and the absence of a resize request were checked. No firmware executable ran on the laptop.
- The extracted ROM matched the clean build manifest and passed the GBA header checksum. Host mGBA ran 9000 Practice frames, Classic and Gale through defeat, and persistence checks. The replay JSON matched the previous emulator run byte for byte. The console's bundled core, display, boot stability, controls and USB enumeration still require physical testing.

Connect the laptop data cable at OTG soon after boot so USB status is sampled before the final diagnostic snapshot. Keep the device running at least 75 seconds. The report is one-shot and stays on the Linux partition. The MTP HOME view cannot show it.
