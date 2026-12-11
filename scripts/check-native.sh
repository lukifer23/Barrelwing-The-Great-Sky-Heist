#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
build=${1:-build/native/desktop}
mkdir -p artifacts/linux
out=$(mktemp -d artifacts/linux/native-XXXXXXXX)
echo "$out"
npm run export:native
cmake -S handheld/native -B "$build" -DCMAKE_BUILD_TYPE=Release
cmake --build "$build" --parallel 4
verify="$build/barrelwing_verify"
mkdir "$out/existing"
echo sentinel > "$out/existing/delivery-1.save"
ln -s existing "$out/link"
for path in existing link link/child existing/../child; do
    if "$verify" "$out/$path"; then echo "Accepted unsafe path $path"; exit 1; fi
done
test "$(cat "$out/existing/delivery-1.save")" = sentinel
test "$(ls -A "$out/existing")" = delivery-1.save
"$verify" "$out/fresh"
"$build/barrelwing_verify_frontend" "$build/content" "$out/screens"
