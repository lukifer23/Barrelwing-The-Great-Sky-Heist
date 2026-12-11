"""Review a private image inventory or recover exact files to a new staging directory.

Never modifies the card, the backup, or launcher metadata. Run from an unrelated
private directory outside the checkout. Review companions before restoring sets.
"""
import argparse
import hashlib
import json
import os
from pathlib import Path
import stat
import subprocess
import tempfile

REPO = Path(__file__).resolve().parents[1]
CARTRIDGES = {
    'gba': '.gba', 'gb': '.gb', 'gbc': '.gbc', 'nes': '.nes', 'snes': '.sfc',
    'sfc': '.sfc', 'famicom': '.nes', 'mastersystem': '.sms', 'gamegear': '.gg',
    'megadrive': '.md', 'genesis': '.md', 'n64': '.z64', 'nds': '.nds',
}


def require(condition, reason):
    if not condition:
        raise ValueError(reason)


def private(path):
    path = Path(path).resolve(strict=True)
    require(not path.is_relative_to(REPO) and path.is_dir(), 'Use a private directory outside Git')
    return path


def load(folder):
    records = {}
    with (folder / 'inventory.jsonl').open() as source:
        for line in source:
            item = json.loads(line)
            key = item['path']
            require(key and all(part not in ('', '.', '..') for part in key.split('/'))
                    and not any(ch in key for ch in '\\:\x00\r\n'), 'Unsafe inventory path')
            require(key not in records, 'Duplicate path')
            records[key] = item
    return records


def disposition(key, item):
    platform = key.split('/')[0]
    if Path(key).name.casefold() == 'barrelwing-sky-sprint.gba':
        return 'retain'
    if platform not in CARTRIDGES or key.count('/') != 1 or item['status'] == 'protected':
        return 'protect'
    if item['extension'] not in (CARTRIDGES[platform], '.zip', '.7z'):
        return 'protect'
    if any(term in key.casefold() for term in ('bios', 'firmware', 'bootrom', 'system', 'save')):
        return 'protect'
    if item['extension'] in ('.zip', '.7z') or item.get('references'):
        return 'inspect-dependencies'
    return 'review-removal'


def plan(records, dest):
    summary = {}
    with (dest / 'review.jsonl').open('x') as output:
        for key, item in records.items():
            action = disposition(key, item)
            row = summary.setdefault(item['system'], {})
            count = row.setdefault(action, dict(files=0, bytes=0))
            count['files'] += 1
            count['bytes'] += item['size']
            print(json.dumps(dict(item, proposed=action)), file=output)
    (dest / 'by-system.json').write_text(json.dumps(summary, indent=2) + '\n')


def recover(folder, records, keys, dest):
    image = folder / 'factory.img'
    require(stat.S_ISREG(image.lstat().st_mode), 'Need a regular raw image')
    require(image.stat().st_size == int((folder / 'bytes').read_text()), 'Incomplete image')
    expected = (folder / 'SHA256SUMS').read_text().split()[0]
    # A second source-card pass may be waived by the owner. The independent
    # comparison then covers the two backup files only.
    proofs = [folder / name for name in ('source.sha256', 'images-match') if (folder / name).is_file()]
    require(proofs and all(p.read_text().split()[0] == expected for p in proofs), 'Missing or conflicting verification')
    with image.open('rb') as source:
        require(hashlib.file_digest(source, 'sha256').hexdigest() == expected, 'Image hash mismatch')
    table = json.loads(subprocess.check_output(['sfdisk', '--json', image]))['partitiontable']
    require(table['label'] == 'dos', 'Unexpected partition table')
    part, = [p for p in table['partitions'] if p['node'] == str(image) + '1']
    require(part['type'].lower() in ('b', 'c'), 'Expected FAT32 partition one')
    offset = part['start'] * table['sectorsize']
    with (dest / 'recovered.sha256').open('x') as checksums:
        for key in keys:
            require(key in records and not any(c in key for c in '*?[]'), 'Need exact unambiguous paths')
            target = dest / key
            target.parent.mkdir(parents=True, exist_ok=True)
            with target.open('xb') as out:
                subprocess.run(['mtype', '-i', f'{image}@@{offset}', '::/' + key], stdout=out, check=True)
                os.fsync(out.fileno())
            require(target.stat().st_size == records[key]['size'], 'Size mismatch')
            with target.open('rb') as source:
                print(hashlib.file_digest(source, 'sha256').hexdigest(), ' ', key, sep='', file=checksums)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('backup', type=private)
    parser.add_argument('--extract', nargs='+', help='Exact paths from the inventory. Include all dependencies.')
    args = parser.parse_args()
    os.umask(0o077)
    records = load(args.backup)
    dest = Path(tempfile.mkdtemp(prefix='tekko-review-', dir=private(Path.cwd())))
    if args.extract:
        recover(args.backup, records, args.extract, dest)
    else:
        plan(records, dest)
    print(dest)


if __name__ == '__main__':
    main()
