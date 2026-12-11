# Tekko One testing

## Installed game

The installed game is **Barrelwing — The Great Sky Heist, Sky Sprint Edition**. Its GBA cartridge contains Classic, Gale and offline Family Challenge. The web campaign, Trials, Workshop and Brawl remain separate. The native desktop preview covers Acorn Trail and Barrel Bridge.

The emulator-tested ROM is 253,020 bytes. A clean build and an incremental build produced identical bytes. See [Linux evidence](LINUX_SETUP.md) for the digest and commands. The approved stock-card installation passed read-back verification after a read-only remount. The packaged ROM, icon and appended GBA launcher entry matched, and all expected remaining file paths were present. The USB reader was safely powered off. A console boot, physical controls, sound, display and SRAM persistence still require hands-on testing. Legacy list entries may remain visible until the launcher refreshes.

## What the stock image tells us

The copied system identifies itself as EmuELEC 4.7. EmulationStation lists the GBA folder at `/storage/roms/gba` and accepts lowercase .gba. RetroArch with mGBA is the default. Other cores are listed. The active selection, emulator hotkeys and physical controls require a boot test. Multiple controller profiles are present. Preserve the stock bindings.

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
| Title | Left or Right, then A | Class changes and Ready shows a course code |
| Ready | B | Returns to Title without banking a score |
| Ready and flight | A, then repeated A taps | Launch and flap, release to fall |
| Flight | Start twice | Pause and resume the same run |
| Pause | B | Return to Title |
| Title | B | Open the code editor |
| Code | Left or Right, Up or Down, A | Move, edit, advance and submit. Try an invalid code, then BW1-000V8C |
| Results | A, then B | Same seed on Ready, no stale gates or acorns, then Title |
| Relaunch | Normal emulator exit and full shutdown | Both classes retain ordinary records. Challenge scores remain separate |

Check that the 240×160 image retains its 3:2 aspect ratio. Compare integer and fitted scaling only after measuring the panel. Check menu corners, hearts and course codes, music, effects, latency, volume, long-session pacing and safe exit. Record physical button labels separately from the logical inputs above. Avoid changing global emulator settings.
