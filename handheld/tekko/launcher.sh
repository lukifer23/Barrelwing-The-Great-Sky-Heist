#!/bin/sh
# Keep the bundled launcher available for tools and as a recovery path.
home=/home/player/.local/barrelwing-home
game=/home/player/roms/gba/barrelwing-sky-sprint.gba
# A verified upload is promoted on launcher entry, after the emulator exits.
# Keep the old ROM intact on incomplete transfers and if the original changed.
promote() {
    if [ -f "$game.next" ] && [ -f "$game.update" ] && ! pidof retroarch >/dev/null; then
        previous=$(sed -n '1p' "$game.update")
        replacement=$(sed -n '2p' "$game.update")
        digest() { sha256sum "$1" | cut -d ' ' -f 1; }
        if [ "${#previous}" = 64 ] && [ "${#replacement}" = 64 ] &&
           [ "$(digest "$game")" = "$previous" ] && [ "$(digest "$game.next")" = "$replacement" ]; then
            mv -f "$game.next" "$game" && sync
        fi
    fi
}
promote
if [ -x "$home" ] && [ -r "$game" ]; then
    second=/home/player/roms/gba/library-2.gba
    if [ -s "$second" ]; then "$home" --pair; else "$home"; fi
    selection=$?
    case "$selection" in
        10|14)
            if [ "$selection" = 14 ]; then
                [ -s "$second" ] || exec /usr/bin/puppy
                game=$second
            else
                # The previous emulator can still be exiting on launcher entry.
                # Retry here, including uploads made while the menu was open.
                promote
            fi
            emulator="retroarch -L /usr/lib/libretro/mgba_libretro.so"
            overlay=/home/player/.local/volume.cfg
            if [ -r "$overlay" ] && "$home" --level >/dev/null; then
                doas /usr/local/bin/appctl launch-application "$home --volume | $emulator --appendconfig $overlay $game"
            else
                doas /usr/local/bin/appctl launch-application "$emulator $game"
            fi ;;
        11) doas /usr/local/bin/appctl launch-application system-settings ;;
        13) doas /sbin/poweroff ;;
        *) exec /usr/bin/puppy ;;
    esac
    # Allow the supervisor to stop this launcher before handing over display ownership.
    sleep 1
fi
exec /usr/bin/puppy
