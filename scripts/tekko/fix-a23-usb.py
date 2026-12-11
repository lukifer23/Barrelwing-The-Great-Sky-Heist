"""Backport goodluckOS 75ce5cf to a private A23 Panel 2 v0.1.0 image.

Only regular offline images are accepted. The input and any existing output
are never modified. Keep all device-specific images outside the repository.
"""
import argparse
import hashlib
import os
from pathlib import Path
import shutil
import struct
import subprocess
import tempfile

BOOT = 172032 * 512
PAGE = 2048
PAYLOAD = 6281216
BOOT_HASH = '547a446a5bcadd513a8febb9103e7701ba20c4df318986f07afdfb191acde3e7'
PMIC = '/soc/rsb@1f03400/pmic@3a3'
PROP = 'x-powers,drive-vbus-en'


def require(ok, message):
    if not ok:
        raise ValueError(message)


def boot_id(kernel):
    # Legacy Android v0 format with empty ramdisk and second stage.
    return hashlib.sha1(kernel + struct.pack('<III', len(kernel), 0, 0)).digest()


def canonical(path):
    return subprocess.check_output(['dtc', '-s', '-I', 'dtb', '-O', 'dts', path])


def patch(blob):
    require(hashlib.sha256(blob).hexdigest() == BOOT_HASH, 'Expected unpatched A23 Panel 2 v0.1.0')
    header = bytearray(blob[:PAGE])
    size = struct.unpack_from('<I', header, 8)[0]
    payload = blob[PAGE:PAGE + size]
    require(header[:8] == b'ANDROID!' and header[576:596] == boot_id(payload), 'Bad boot header')
    pos = payload.rindex(bytes.fromhex('d00dfeed'))
    require(pos + struct.unpack_from('>I', payload, pos + 4)[0] == size, 'Unexpected DTB boundary')
    with tempfile.TemporaryDirectory() as directory:
        dtb = Path(directory) / 'board.dtb'
        dtb.write_bytes(payload[pos:])
        before = canonical(dtb)
        subprocess.run(['fdtput', dtb, PMIC, PROP], check=True)
        after = canonical(dtb)
        added = [line for line in after.splitlines(True) if line.strip() == PROP.encode() + b';']
        require(len(added) == 1 and after.replace(added[0], b'') == before, 'Unexpected DTB change')
        fixed = payload[:pos] + dtb.read_bytes()
    require(size < len(fixed) <= PAYLOAD, 'Outside original aligned boot allocation')
    struct.pack_into('<I', header, 8, len(fixed))
    header[576:596] = boot_id(fixed)
    return bytes(header) + fixed.ljust(PAYLOAD, b'\0')


def build(source, destination):
    require(source.is_file() and not source.is_symlink() and source.stat().st_size == 2**30,
            'Expected a 1 GiB regular image file')
    with source.open('rb') as src:
        src.seek(BOOT)
        fixed = patch(src.read(PAGE + PAYLOAD))
        src.seek(0)
        with tempfile.NamedTemporaryFile(dir=destination.parent) as dst:
            shutil.copyfileobj(src, dst, 1024 * 1024)
            dst.seek(BOOT)
            dst.write(fixed)
            dst.flush()
            os.fsync(dst.fileno())
            dst.seek(0)
            src.seek(0)
            for offset in range(0, 2**30, 1024 * 1024):
                expected = bytearray(src.read(1024 * 1024))
                lo, hi = max(offset, BOOT), min(offset + len(expected), BOOT + len(fixed))
                if hi > lo:
                    expected[lo-offset:hi-offset] = fixed[lo-BOOT:hi-BOOT]
                require(dst.read(len(expected)) == expected, 'Image copy mismatch')
            require(dst.tell() == 2**30 and not dst.read(1), 'Unexpected image length')
            os.link(dst.name, destination)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('source', type=Path)
    parser.add_argument('destination', type=Path)
    args = parser.parse_args()
    build(args.source, args.destination)
