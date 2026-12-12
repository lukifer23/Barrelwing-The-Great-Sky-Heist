"""Assemble local Sky Sprint files and an XML fragment for review. Never touches a card."""
import hashlib
import json
import shutil
import subprocess
import sys
import tempfile
import xml.etree.ElementTree as ET
from pathlib import Path

root = Path(__file__).resolve().parents[1]
evidence = Path(sys.argv[1]).resolve(strict=True)
base = 'barrelwing-sky-sprint'
manifest = json.loads((evidence / (base + '.toolchain.json')).read_text())
report = json.loads((evidence / 'report.json').read_text())


def check(condition, reason):
    if not condition:
        raise ValueError(reason)


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


rom = evidence / (base + '.gba')
check(digest(rom) == manifest['sha256'] == report['romSha256'], 'Wrong ROM for this emulator run')
check(digest(evidence / (base + '.elf')) == manifest['elfSha256'] == report['elfSha256'], 'Wrong ELF')
check(report['code'] == 'BW1-000V8C' and report['nonSilentAudioFrames'] > 0, 'Incomplete acceptance')
subprocess.run(['node', '--import', 'tsx', 'scripts/verify-sprint-replay.ts', evidence / 'replay.json'],
               cwd=root, check=True)
out = Path(tempfile.mkdtemp(prefix='tekko-', dir=root / 'artifacts'))
images = out / 'gba' / 'downloaded_images'
images.mkdir(parents=True)
shutil.copyfile(rom, out / 'gba' / rom.name)
check(digest(out / 'gba' / rom.name) == manifest['sha256'], 'Staged ROM mismatch')
shutil.copyfile(root / 'public/assets/ui/app-icon.png', images / (base + '.png'))
game = ET.Element('game')
for tag, text in {
    'path': './' + rom.name,
    'name': 'BARRELWING - The Great Sky Heist - Sky Sprint Edition',
    'desc': 'Run, climb and dash through three postal routes. Fly endless Classic or Gale, practise the gates or share a Family Challenge code.',
    'players': '1',
    'image': './downloaded_images/' + base + '.png',
}.items():
    ET.SubElement(game, tag).text = text
ET.indent(game)
# A single entry for later merging. Never replace the existing gamelist.
ET.ElementTree(game).write(out / 'entry.xml', encoding='utf-8')
print(out)
