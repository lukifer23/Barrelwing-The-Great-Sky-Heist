#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
wrapper=handheld/tekko/launcher.sh
sh -n "$wrapper"
temp=$(mktemp -d)
trap 'rm -f "$temp"/{promote,game,game.next,game.update,fake-home,launch,command,second}; rmdir "$temp"' EXIT
# Extract just the update guard. Never start the device's system commands here.
sed -n '/^promote() {$/,/^}$/p' "$wrapper" >"$temp/promote"
test -s "$temp/promote"
cd "$temp"
printf 'original' >game
printf 'tested' >game.next
sha256sum game game.next | cut -d ' ' -f1 >game.update
game=$PWD/game
pidof() { test "$1" = retroarch && test "$running" = yes; }
. ./promote
running=yes
promote
test "$(cat game)" = original
running=no
printf 'partial' >game.next
promote
test "$(cat game)" = original
printf 'tested' >game.next
printf 'different' >game
promote
test "$(cat game)" = different
printf 'original' >game
promote
test "$(cat game)" = tested
test ! -e game.next
echo 'Busy, partial, stale and verified ROM cases passed'

# Simulate an upload while the menu is already open. Never invoke a real emulator.
cat > fake-home <<'SH'
#!/bin/sh
printf 'original' >game
printf 'tested' >game.next
exit "$selection"
SH
chmod +x fake-home
sed -e 's|^native=.*|native=./native|' -e 's|^home=.*|home=./fake-home|' -e 's|^game=.*|game=game|' -e 's|^    second=.*|    second=second|' -e 's|^            overlay=.*|            overlay=absent|' -e '/^    sleep 1/,$d' "$OLDPWD/$wrapper" >launch
echo fi >>launch
doas() { printf '%s' "$3" >command; }
export selection=10
(set +e; . ./launch)
test "$(cat game)" = tested
grep -q 'mgba_libretro.so game$' command
printf 'local' >second
export selection=14
(set +e; . ./launch)
grep -q 'mgba_libretro.so second$' command
test "$(cat game)" = original
mkdir -p native/content
cp fake-home native/menu
cp fake-home native/bw-campaign
printf 'asset' >native/content/pip.rgba
export selection=15
(set +e; . ./launch)
grep -Fxq './native/bw-campaign ./native/content /home/player/.local/bw-saves' command
test "$(cat game)" = original
rm game command
(set +e; . ./launch)
grep -Fxq './native/bw-campaign ./native/content /home/player/.local/bw-saves' command
echo 'Native game starts without a GBA cartridge'
rm native/content/pip.rgba native/menu native/bw-campaign
rmdir native/content native
rm fake-home launch command second
echo 'Launch-time promotion and second cartridge isolation passed'
