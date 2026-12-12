#!/usr/bin/env bash
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/../../.." && pwd)"
GBA_DIR="$ROOT/handheld/gba"
BUTANO_ROOT="${BUTANO_ROOT:-$HOME/.local/butano/butano-21.10.1}"
CONTAINER_IMAGE="${BARRELWING_GBA_IMAGE:-docker.io/devkitpro/devkitarm:20260610}"
OUT_DIR="$ROOT/artifacts/handheld"
ROM="$GBA_DIR/barrelwing-sky-sprint.gba"

if [[ ! -d "$BUTANO_ROOT/butano" ]]; then
  echo "Butano 21.10.1 not found at $BUTANO_ROOT" >&2
  echo "Set BUTANO_ROOT to a Butano 21.10.1 checkout; see docs/HANDHELD.md." >&2
  exit 1
fi

cd "$ROOT"
BUTANO_COMMIT=$(git -C "$BUTANO_ROOT" rev-parse HEAD)
[[ "$BUTANO_COMMIT" == 67afc034335e2aa873091c6da20d9568984b8d0b ]] || { echo "Unexpected Butano revision" >&2; exit 1; }
git -C "$BUTANO_ROOT" diff --quiet HEAD -- || { echo "Modified Butano sources" >&2; exit 1; }
npm run export:handheld

rm -rf "$GBA_DIR/graphics" "$GBA_DIR/audio"
mkdir -p "$GBA_DIR/graphics" "$GBA_DIR/audio" "$GBA_DIR/generated"
cp "$ROOT/build/handheld/v1/barrelwing_assets.hpp" "$GBA_DIR/generated/"
python3 "$GBA_DIR/tools/spikes.py" "$GBA_DIR/graphics"
node --import tsx "$GBA_DIR/tools/routes.ts" "$GBA_DIR/graphics"
cp "$ROOT"/build/handheld/v1/assets/sprites/pip.{bmp,json} "$GBA_DIR/graphics/"
cp "$ROOT"/build/handheld/v1/assets/sprites/acorn.{bmp,json} "$GBA_DIR/graphics/"
cp "$ROOT"/build/handheld/v1/assets/sprites/storm_fill.{bmp,json} "$GBA_DIR/graphics/"
cp "$ROOT"/build/handheld/v1/assets/sprites/ui_heart.{bmp,json} "$GBA_DIR/graphics/"
cp "$ROOT"/build/handheld/v1/assets/sprites/ui_wing.{bmp,json} "$GBA_DIR/graphics/"
cp "$ROOT"/build/handheld/v1/assets/bg/*.{bmp,json} "$GBA_DIR/graphics/"
cp "$ROOT"/build/handheld/v1/assets/audio/*.wav "$GBA_DIR/audio/"
cp "$ROOT"/build/handheld/v1/assets/audio/sprint_loop.mod "$GBA_DIR/audio/"

VERSION_FILE="$GBA_DIR/build-toolchain.json"
mkdir -p "$OUT_DIR"
DIGEST=""
if command -v arm-none-eabi-g++ >/dev/null && [[ -n "${DEVKITARM:-}" ]]; then
  TOOLCHAIN=$("$DEVKITARM/bin/arm-none-eabi-g++" --version | head -1)
  build() { make -C "$GBA_DIR" -j4 BUTANO_ROOT="$BUTANO_ROOT"; }
else
  runtime=podman
  if ! podman info >/dev/null 2>&1; then runtime=docker; fi
  if ! "$runtime" image inspect "$CONTAINER_IMAGE" >/dev/null 2>&1; then "$runtime" pull "$CONTAINER_IMAGE"; fi
  id=$("$runtime" image inspect "$CONTAINER_IMAGE" --format '{{.Id}}')
  DIGEST=$("$runtime" image inspect "$id" --format '{{json .RepoDigests}}')
  TOOLCHAIN=$("$runtime" run --rm "$id" bash -lc '$DEVKITARM/bin/arm-none-eabi-g++ --version | head -1')
  build() {
    "$runtime" run --rm -v "$ROOT":/work -v "$BUTANO_ROOT":/butano:ro -w /work/handheld/gba "$id" \
      bash -lc 'export PATH=$DEVKITARM/bin:$DEVKITPRO/tools/bin:$PATH; make -j4 BUTANO_ROOT=/butano'
  }
fi
[[ "$TOOLCHAIN" == *16.1.0* ]] || { echo "Unexpected compiler: $TOOLCHAIN" >&2; exit 1; }
# Force a new link and retain previous packaged builds outside the active output.
archive=$(mktemp -d "$OUT_DIR/previous-XXXXXXXX")
for file in "$OUT_DIR"/barrelwing-sky-sprint.* "$ROM" "${ROM%.gba}.elf"; do
  if [[ -f "$file" ]]; then
    if [[ "$file" == "$GBA_DIR/"* ]]; then mv "$file" "$archive/local-${file##*/}"; else mv "$file" "$archive/"; fi
  fi
done
build
test -s "$ROM" && test -s "${ROM%.gba}.elf" || exit 1
cp "$ROM" "${ROM%.gba}.elf" "$OUT_DIR/"
node --input-type=module - "$TOOLCHAIN" "$BUTANO_COMMIT" "$DIGEST" "${id:-}" "$VERSION_FILE" <<'JS'
import {readFileSync, writeFileSync} from 'node:fs';
import {createHash} from 'node:crypto';
import {execFileSync} from 'node:child_process';
const [toolchain, butanoCommit, digests, imageId, version] = process.argv.slice(2);
const git = (...args) => execFileSync('git', args, {encoding:'utf8'}).trim();
const base = 'artifacts/handheld/barrelwing-sky-sprint';
const hash = ext => createHash('sha256').update(readFileSync(base + ext)).digest('hex');
const {contentVersion, contentHash} = JSON.parse(readFileSync('build/handheld/v1/manifest.json'));
const data = {rom:'barrelwing-sky-sprint.gba', butano:'21.10.1', butanoCommit, toolchain,
  imageId, digests:JSON.parse(digests || '[]'), contentVersion, contentHash,
  commit:git('rev-parse','HEAD'), dirty:!!git('status','--porcelain'), sha256:hash('.gba'), elfSha256:hash('.elf')};
writeFileSync(base + '.gba.sha256', data.sha256 + '  ' + data.rom + '\n');
writeFileSync(version, JSON.stringify(data,null,2) + '\n');
JS
cp "$VERSION_FILE" "$OUT_DIR/barrelwing-sky-sprint.toolchain.json"
cat "$OUT_DIR/barrelwing-sky-sprint.gba.sha256"
