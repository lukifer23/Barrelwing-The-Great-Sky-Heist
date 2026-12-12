#!/bin/sh
# Keep the bundled launcher available for tools and as a recovery path.
home=/home/player/.local/barrelwing-home
game=/home/player/roms/gba/barrelwing-sky-sprint.gba
# A verified upload is promoted on launcher entry, after the emulator exits.
# Keep the old ROM intact on incomplete transfers and if the original changed.
if [ -f "$game.next" ] && [ -f "$game.update" ] && ! pidof retroarch >/dev/null; then
    previous=$(sed -n '1p' "$game.update")
    replacement=$(sed -n '2p' "$game.update")
    digest() { sha256sum "$1" | cut -d ' ' -f 1; }
    if [ "${#previous}" = 64 ] && [ "${#replacement}" = 64 ] &&
       [ "$(digest "$game")" = "$previous" ] && [ "$(digest "$game.next")" = "$replacement" ]; then
        mv -f "$game.next" "$game" && sync
    fi
fi
if [ -x "$home" ] && [ -r "$game" ]; then
    "$home"
    case "$?" in
        10)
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
