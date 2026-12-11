"""Compare a copied stock ARM lcd.ko data table with goodluckOS 0.1.0 panel.c.

Reads static data only. No kernel modules are loaded or executed.
"""
import argparse
import difflib
from pathlib import Path
import re
import struct
import subprocess


def compare(module, driver):
    info = subprocess.check_output(['readelf', '-sW', '-SW', module], text=True)
    section = re.search(r'\[\s*(\d+)\]\s+\.data\s+PROGBITS\s+\w+\s+(\w+)\s+(\w+)', info)
    symbol = re.search(r'\d+:\s+(\w+)\s+(\d+)\s+OBJECT\s+LOCAL\s+DEFAULT\s+(\d+)\s+LCM_LT080B21BA94_setting\b', info)
    if not section or not symbol or section[1] != symbol[3]:
        raise ValueError('Unrecognized display table')
    offset, length = int(symbol[1], 16), int(symbol[2])
    if offset + length > int(section[3], 16) or length != 158 * 72:
        raise ValueError('Unexpected panel table layout')
    with module.open('rb') as source:
        source.seek(int(section[2], 16) + offset)
        entries = struct.iter_unpack('<IIB63x', source.read(length))
        pairs = [(reg, value) for reg, count, value in entries if reg < 256 and count == 1]
    if len(pairs) != 153:
        raise ValueError('Expected 153 single-byte writes')
    code = driver.read_text()
    for index in (1, 2):
        marker = f'static int jd9366_panel_{index}_init_sequence'
        if code.count(marker) != 1:
            raise ValueError('Unexpected panel source')
        body = code.split(marker)[1].split('\n}')[0]
        pattern = r'^\s*mipi_dsi_dcs_write_seq\(dsi,\s*0x(\w+),\s*0x(\w+)\);'
        seq = [(int(x, 16), int(y, 16)) for x, y in re.findall(pattern, body, re.M)]
        if not seq:
            raise ValueError('No reference writes found')
        blocks = difflib.SequenceMatcher(None, pairs, seq, autojunk=False).get_matching_blocks()
        print(f'Panel {index}: {sum(b.size for b in blocks)}/{len(pairs)} in matching blocks, '
              f'full contiguous match: {max(b.size for b in blocks) == len(pairs)}')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('module', type=Path)
    parser.add_argument('driver', type=Path)
    args = parser.parse_args()
    compare(args.module, args.driver)
