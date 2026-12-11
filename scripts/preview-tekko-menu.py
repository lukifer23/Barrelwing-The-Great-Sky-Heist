"""Preview a single-game EmulationStation view using copied metadata only."""
import argparse
import json
import re
import sys
from pathlib import Path, PurePosixPath
import xml.etree.ElementTree as ET

GAME = 'gba/barrelwing-sky-sprint.gba'
PREFIX = '/storage/roms/'


def preview(systems, settings, inventory):
    if not isinstance(inventory, list) or not all(isinstance(f, str) and
            not f.startswith('/') and '..' not in f.split('/') for f in inventory):
        raise ValueError('Expected a list of relative paths')
    root = ET.fromstring(settings)
    if root.tag != 'config':
        raise ValueError('Unrecognized settings')
    active = set()
    visible = set()
    matched = set()
    for system in ET.fromstring(systems).findall('system'):
        path = system.findtext('path', '').rstrip('/')
        if not path.startswith(PREFIX):
            continue
        name = system.findtext('name', '')
        extensions = set(system.findtext('extension', '').lower().split())
        files = {f for f in inventory if f.startswith(path[len(PREFIX):] + '/')
                 and PurePosixPath(f).suffix.lower() in extensions}
        if not files:
            continue
        matched.update(files)
        if name == 'gba' and path == PREFIX + 'gba':
            visible.update(f for f in files if PurePosixPath(f).suffix.lower() not in {'.zip', '.7z'})
        elif re.fullmatch(r'[A-Za-z0-9_.-]+', name) and name not in {
                'ports', 'tools', 'setup', 'options', 'scripts', 'settings', 'emuelec', 'bios', 'gba'}:
            active.add(name)
        else:
            raise ValueError('Ambiguous or utility system requires manual review')
    if visible != {GAME}:
        raise ValueError('Expected exactly the installed Barrelwing GBA file after filtering')

    def setting(tag, name, value, merge=False):
        items = [item for item in root if item.get('name') == name]
        if len(items) > 1 or items and items[0].tag != tag:
            raise ValueError('Unexpected setting structure')
        item = items[0] if items else ET.SubElement(root, tag, name=name)
        if merge:
            values = set(item.get('value', '').split(';')) | set(value.split(';'))
            value = ';'.join(sorted(values - {'', 'gba'}))
        item.set('value', value)

    setting('string', 'HiddenSystems', ';'.join(active), True)
    setting('bool', 'HiddenSystemsShowGames', 'false')
    setting('string', 'gba.HiddenExt', 'zip;7z', True)
    setting('string', 'StartupSystem', 'gba')
    setting('string', 'LastSystem', 'gba')
    setting('string', 'CollectionSystemsAuto', '')
    ET.indent(root, space='\t')
    return ET.tostring(root, encoding='utf-8', xml_declaration=True), len(active), len(matched)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    for arg in ('systems', 'settings', 'inventory'):
        parser.add_argument(arg, type=Path)
    parser.add_argument('--print-private-config', action='store_true',
                        help='Print the candidate XML to stdout. Keep outside Git.')
    args = parser.parse_args()
    candidate, count, matches = preview(args.systems.read_bytes(), args.settings.read_bytes(),
                                         json.loads(args.inventory.read_text()))
    print(f'Offline estimate: {matches} matching paths, {count} systems hidden, one GBA file visible.',
          file=sys.stderr)
    if args.print_private_config:
        sys.stdout.buffer.write(candidate + b'\n')
