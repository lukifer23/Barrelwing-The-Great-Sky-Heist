#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
core=${MGBA_CORE:-$HOME/.local/build/mgba-0.10.5/mgba_libretro.so}
nm=${ARM_NM:-nm}
npm run export:handheld:verify
npm run rom:gba
(cd artifacts/handheld && sha256sum -c barrelwing-sky-sprint.gba.sha256)
out=$(mktemp -d artifacts/gba-emulator-XXXXXXXX)
echo "$out"
"${CXX:-c++}" -std=c++20 -O2 -Ihandheld/gba/include tests/tekko-deliveries.cpp -o "$out/check-deliveries"
"$out/check-deliveries"
cp artifacts/handheld/barrelwing-sky-sprint.* "$out/"
python3 -O scripts/validate-gba.py --core "$core" --nm "$nm" --rom "$out/barrelwing-sky-sprint.gba" --elf "$out/barrelwing-sky-sprint.elf" --out "$out"
node --import tsx scripts/verify-sprint-replay.ts "$out/replay.json"
node --import tsx tests/check-replay.ts "$out/replay.json"
python3 scripts/stage-tekko.py "$out"
