"""Observe Linux USB enumeration without opening a device or recording serials."""
import argparse
from pathlib import Path
import time

USB = Path('/sys/bus/usb/devices')


def read(path):
    try:
        return path.read_text().strip()
    except OSError:
        return ''


def snapshot():
    rows = {}
    for path in USB.iterdir():
        if not (path / 'idVendor').exists() or path.name.startswith('usb'):
            continue
        interfaces = []
        for interface in sorted(USB.glob(path.name + ':*')):
            kind = read(interface / 'bInterfaceClass')
            driver = (interface / 'driver').resolve().name
            interfaces.append((kind, driver if driver != 'driver' else 'unbound'))
        rows[(path.name, read(path / 'devnum'))] = tuple(interfaces)
    return rows


def describe_tekko():
    """Check the expected 0.1.0 composite device, even if attached at startup."""
    for device in USB.iterdir():
        if read(device / 'product') != 'GA36MB' or read(device / 'manufacturer') != 'goodluckOS':
            continue
        print('goodluckOS GA36MB detected on port', device.name, flush=True)
        for interface in sorted(USB.glob(device.name + ':*')):
            kind = read(interface / 'bInterfaceClass')
            if kind == '06':
                print('Still-image interface advertised. Check MTP in the file manager.', flush=True)
            for tty in interface.glob('tty/ttyACM*'):
                print('Serial interface', '/dev/' + tty.name, flush=True)
            for net in interface.glob('net/*'):
                print('Network interface', net.name, flush=True)


def watch(seconds):
    previous = snapshot()
    describe_tekko()
    start = time.monotonic()
    seen = False
    print('Watching for USB changes. Connect the running console via OTG.', flush=True)
    while time.monotonic() - start < seconds:
        time.sleep(0.25)
        now = snapshot()
        for key in previous.keys() - now.keys():
            print('Disconnected port', key[0], flush=True)
        for key, interfaces in now.items():
            if key in previous and interfaces == previous[key]:
                continue
            seen = True
            print('Changed' if key in previous else 'Connected', 'port', key[0],
                  'USB classes and drivers', interfaces, flush=True)
        if now != previous:
            describe_tekko()
        previous = now
    if not seen:
        print('No new USB interface observed. Cable and port role remain unverified.')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--seconds', type=int, default=60)
    args = parser.parse_args()
    if not USB.is_dir() or not 1 <= args.seconds <= 3600:
        parser.error('Requires Linux USB sysfs and a duration of 1–3600 seconds')
    watch(args.seconds)
