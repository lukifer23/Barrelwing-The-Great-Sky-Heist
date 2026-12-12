#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
wrapper=handheld/tekko/launcher.sh
sh -n "$wrapper"
temp=$(mktemp -d)
trap 'rm -f "$temp"/{promote,game,game.next,game.update}; rmdir "$temp"' EXIT
# Extract just the update guard. Never start the device's system commands here.
sed -n '/^if .*game.next/,/^fi$/p' "$wrapper" >"$temp/promote"
test -s "$temp/promote"
cd "$temp"
printf 'original' >game
printf 'tested' >game.next
sha256sum game game.next | cut -d ' ' -f1 >game.update
promote() {
    game=$PWD/game
    pidof() { test "$1" = retroarch && test "$running" = yes; }
    . ./promote
}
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
