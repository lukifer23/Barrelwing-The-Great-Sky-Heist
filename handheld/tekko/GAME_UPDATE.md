# Barrelwing  •  Tekko One game update

This package updates an existing native Barrelwing installation on a goodluckOS 0.1.0 A23 Tekko One. It contains the ARM game, its checksum and these instructions. The game includes all 240 deliveries, graphics, music and effects. The shared launcher, other games and player saves stay in place.

## Before installing

1. Extract the archive into an empty staging folder on Linux. Run `sha256sum -c bw-campaign.sha256` there. Confirm `bw-campaign` has executable permissions.
2. On each unit, identify the current launcher, game and save locations. The standard game path is `HOME/.local/bw-native/bw-campaign`. If the console uses another layout or a different firmware, check compatibility first.
3. With the game closed, keep a **separate backup for each player’s console**. Include the original executable, its manifest, the launcher and the entire `HOME/.local/bw-saves` folder. Keep both `delivery-0.save` and `delivery-1.save` when present. Each revision contains all three profiles.
4. Stage a copy of the game away from the live installation. Verify its checksum after the transfer. Test it with a **new, empty save directory** using the two arguments `CONTENT_PATH SAVE_DIRECTORY`. The content path is accepted for launcher compatibility. Launching without arguments uses the real saves.

## Updating an existing game

With the launcher idle and Barrelwing closed, replace only `bw-campaign` using the verified staged copy. Preserve executable permissions. If the installation has a `SHA256SUMS` manifest, refresh only the entry for `bw-campaign`. Leave other entries intact and verify them. Keep the existing launcher, menu, volume settings and any old content files. Some launchers still check for `content/pip.rgba`.

Read back the installed game and compare its checksum with `bw-campaign.sha256`. Check that it opens from the normal menu. Test buttons, sound, scrolling, a checkpoint, Save and Exit, and resume after a cold start. Verify the expected profile before continuing a family save.

## Save compatibility and rollback

The game reads BWN1 through BWN7. Its next successful save uses **BWN7**, including shields and remaining timed powers. Players who cleared the original three stages can start at Postroot Crossing. Earlier builds cannot load BWN7.

To roll back, close the game, preserve the new saves separately, then restore the matching executable, manifest and original save folder from the same console. Keep revisions from different releases and different consoles separate.
