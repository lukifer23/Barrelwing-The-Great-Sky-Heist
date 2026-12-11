#!/usr/bin/env bash
set -euo pipefail
repo=$(cd "$(dirname "$0")/.." && pwd)
tool=$repo/scripts/tekko-library.py
work=$(mktemp -d)
cd "$work"
trap 'rm -f "$work/factory.img" "$work/fat"' EXIT
# No physical device or proprietary files. Only use files created for this test.
truncate -s 70M factory.img
printf 'label: dos\nstart=2048, size=131072, type=b\n' | sfdisk factory.img >/dev/null
truncate -s 64M fat
mkfs.fat -F32 fat >/dev/null
mmd -i fat ::gba
printf '\0\377\r\nBinary fixture' > sample
mcopy -i fat sample '::gba/Sample One.gba'
dd if=fat of=factory.img bs=1M seek=1 conv=notrunc status=none
stat -c%s factory.img > bytes
sha256sum factory.img >SHA256SUMS
cp SHA256SUMS source.sha256
printf '{"path":"gba/Sample One.gba","size":%s,"system":"gba","status":"review","extension":".gba"}\n' "$(stat -c%s sample)" >inventory.jsonl
echo '{"path":"bios/sample.gba","size":1,"system":"bios","status":"protected","extension":".gba"}' >>inventory.jsonl
plan=$(python3 "$tool" .)
grep -q 'review-removal' "$plan/review.jsonl"
grep -q '"proposed": "protect"' "$plan/review.jsonl"
dest=$(python3 "$tool" . --extract 'gba/Sample One.gba')
cmp sample "$dest/gba/Sample One.gba"
(cd "$dest" && sha256sum -c recovered.sha256)
sha256sum -c SHA256SUMS
mv source.sha256 images-match
dest=$(python3 "$tool" . --extract 'gba/Sample One.gba')
cmp sample "$dest/gba/Sample One.gba"
echo 'invalid' > images-match
if python3 "$tool" . --extract 'gba/Sample One.gba' >mismatch.log 2>&1; then exit 1; fi
grep -q 'Missing or conflicting verification' mismatch.log
echo '{"path":"../escape"}' >>inventory.jsonl
if python3 "$tool" . >invalid.log 2>&1; then exit 1; fi
grep -q 'Unsafe inventory path' invalid.log
