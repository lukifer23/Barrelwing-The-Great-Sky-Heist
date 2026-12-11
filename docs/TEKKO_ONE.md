# Tekko One testing

## Installed game

The installed game is **Barrelwing — The Great Sky Heist, Sky Sprint Edition**. Its GBA cartridge contains Classic, Gale, Practice and offline Family Challenge. The web campaign, Trials, Workshop and Brawl remain separate. The native desktop preview covers Acorn Trail and Barrel Bridge.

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
