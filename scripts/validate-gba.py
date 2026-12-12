"""Exercise a ROM in the mGBA libretro core with real emulated button input."""

import argparse
import hashlib
import ctypes as ct
import json
import re
import struct
import subprocess
import zlib
from pathlib import Path


def require(condition, message="GBA acceptance check failed"):
    if not condition:
        raise AssertionError(message)


class GameInfo(ct.Structure):
    _fields_ = [('path', ct.c_char_p), ('data', ct.c_void_p), ('size', ct.c_size_t), ('meta', ct.c_char_p)]


class Memory(ct.Structure):
    _fields_ = [('flags', ct.c_uint64), ('ptr', ct.c_void_p)] + [
        (field, ct.c_size_t) for field in ('offset', 'start', 'select', 'disconnect', 'length')
    ] + [('address_space', ct.c_char_p)]


class MemoryMap(ct.Structure):
    _fields_ = [('descriptors', ct.POINTER(Memory)), ('count', ct.c_uint)]


def symbols(nm, elf):
    lines = subprocess.check_output([nm, '-nC', elf], text=True)
    return {name: int(address, 16) for address, name in
            re.findall(r'^([0-9a-f]+) [bBdD] \(anonymous namespace\)::(\w+)$', lines, re.M)}


class Emulator:
    def __init__(self, core, rom, labels):
        self.core = ct.CDLL(core)
        self.labels = labels
        self.keys = set()
        self.video = None
        self.samples = 0
        self.maps = {}
        self.pixel_format = 0
        self.callbacks = []

        def register(name, result, *params):
            def connect(fn):
                wrapped = ct.CFUNCTYPE(result, *params)(fn)
                self.callbacks.append(wrapped)
                setter = getattr(self.core, 'retro_set_' + name)
                setter.argtypes = [type(wrapped)]
                setter(wrapped)
                return fn
            return connect

        @register('environment', ct.c_bool, ct.c_uint, ct.c_void_p)
        def environment(command, ptr):
            code = command & 0xffff
            if code == 10:
                self.pixel_format = ct.c_int.from_address(ptr).value
                return self.pixel_format in (0, 1, 2)
            if code == 36:
                memory = MemoryMap.from_address(ptr)
                for i in range(memory.count):
                    region = memory.descriptors[i]
                    if region.ptr and region.length:
                        self.maps[region.start] = (region.ptr + region.offset, region.length)
                return True
            return code in (18, 16, 37)

        @register('video_refresh', None, ct.c_void_p, ct.c_uint, ct.c_uint, ct.c_size_t)
        def video(ptr, width, height, stride):
            if ptr:
                self.video = (ct.string_at(ptr, height * stride), width, height, stride)

        @register('audio_sample', None, ct.c_int16, ct.c_int16)
        def audio(left, right):
            self.samples += int(left != 0 or right != 0)

        @register('audio_sample_batch', ct.c_size_t, ct.POINTER(ct.c_int16), ct.c_size_t)
        def audio_batch(ptr, frames):
            if any(ct.string_at(ptr, frames * 4)):
                self.samples += frames
            return frames

        @register('input_poll', None)
        def poll():
            pass

        @register('input_state', ct.c_int16, ct.c_uint, ct.c_uint, ct.c_uint, ct.c_uint)
        def input_state(port, device, index, button):
            return int(button in self.keys)

        self.core.retro_init()
        self.rom = Path(rom).read_bytes()
        self.buffer = ct.create_string_buffer(self.rom)
        self.game = GameInfo(str(rom).encode(), ct.cast(self.buffer, ct.c_void_p), len(self.rom), None)
        self.core.retro_load_game.argtypes = [ct.POINTER(GameInfo)]
        self.core.retro_load_game.restype = ct.c_bool
        require(self.core.retro_load_game(ct.byref(self.game)))
        self.core.retro_get_memory_data.restype = ct.c_void_p
        self.core.retro_get_memory_size.restype = ct.c_size_t

    def run(self, frames=1, *keys):
        self.keys = set(keys)
        for _ in range(frames):
            self.core.retro_run()

    def tap(self, *keys):
        self.run(2, *keys)
        self.run(2)

    def address(self, address, size):
        for start, (ptr, length) in self.maps.items():
            if start <= address and address + size <= start + length:
                return ptr + address - start
        raise ValueError(f'{address:x} outside memory map {list(self.maps)}')

    def number(self, label):
        return ct.c_int32.from_address(self.address(self.labels[label], 4)).value

    def save(self):
        return ct.string_at(self.core.retro_get_memory_data(0), self.core.retro_get_memory_size(0))

    def power_cycle(self, save):
        self.core.retro_unload_game()
        require(self.core.retro_load_game(ct.byref(self.game)))
        ct.memmove(self.core.retro_get_memory_data(0), save, len(save))
        self.run(100)

    def screenshot(self, path):
        source, width, height, stride = self.video
        require((width, height) == (240, 160), path)
        output = bytearray()
        for y in range(height):
            row = source[y * stride:(y + 1) * stride]
            for x in range(width):
                if self.pixel_format == 1:
                    blue, green, red, _ = row[x * 4:x * 4 + 4]
                else:
                    value, = struct.unpack_from('<H', row, x * 2)
                    green_bits = 6 if self.pixel_format == 2 else 5
                    red = ((value >> (5 + green_bits)) & 31) * 255 // 31
                    green = ((value >> 5) & ((1 << green_bits) - 1)) * 255 // ((1 << green_bits) - 1)
                    blue = (value & 31) * 255 // 31
                output.extend((red, green, blue))
        path.write_bytes(f'P6\n{width} {height}\n255\n'.encode() + output)
        colors = len(set(zip(output[0::3], output[1::3], output[2::3])))
        if path.stem.startswith('route-') and path.stem.endswith('-ready'):
            for center in (37, 54, 72, 90, 108):
                band = output[(center-5)*720:(center+6)*720]
                require(sum(r>240 and g>180 for r,g in zip(band[::3],band[1::3])) >= 20, (path,center))
        if path.stem == 'spikes':
            # The pilot captures the approaching bed near screen x=105.
            patch = b''.join(output[(y*240+88)*3:(y*240+120)*3] for y in range(131,146))
            pixels = list(zip(patch[::3], patch[1::3], patch[2::3]))
            require(sum(r > 245 and 40 <= g <= 60 and b < 10 for r,g,b in pixels) >= 24, 'Missing spike teeth')
            require(sum(r > 245 and g > 240 and b > 225 for r,g,b in pixels) >= 12, 'Missing spike tips')
        # Verify white instructions and the gold selection in their own bands.
        require(colors >= 16, path)
        bands = {"results": [14, 32, 54, 70, 88, 105, 125, 142],
                 "ready": [38, 55, 72, 92, 110], "title": [13,28,46,61,76,91,106,124,140,152], "invalid": [150], "pause": [40, 80, 98]}
        for center in bands.get(path.stem, []):
            band = output[(center - 5)*720:(center + 6)*720]
            gold = (path.stem, center) in {("results", 32), ("ready", 38), ("ready", 110), ("pause", 40), ("title", 46), ("title", 140)}
            pixels = zip(band[::3], band[1::3], band[2::3])
            count = sum(r >= 245 and g >= 190 and b < 80 if gold else min(r, g, b) >= 245 for r, g, b in pixels)
            require(count >= 20, (path, center, count))
        return colors

    def gate_list(self):
        count = self.number('gate_count')
        require(0 <= count <= 8)
        start = self.labels['gates']
        data = ct.string_at(self.address(start, count * 32), count * 32)
        return [(x / 4096, gap, size, bool(coins), bool(spikes)) for x, gap, size, coins, spikes in
                struct.iter_unpack('<iiiB5xB13x', data)]

    def capture(self, trace):
        tick = self.number('frame_counter')
        if not tick or (trace and trace[-1]['tick'] == tick):
            return
        require(tick == len(trace) + 1, (tick, len(trace)))
        elapsed = self.number('elapsed_ms')
        trace.append({'rawDistance': self.number('distance') + 4096*self.number('distance_base'),
                      'tick': tick, 'flap': elapsed == self.number('last_flap_ms'),
                      **{key: self.number(label) for key, label in (
                          ('rawY', 'player_y'), ('rawVelocity', 'player_velocity'),
                          ('score', 'score'), ('acornScore', 'acorn_score'), ('hearts', 'hearts'), ('passes', 'passed_count'))}})

    def advance(self, trace, *keys):
        self.run(1, *keys)
        self.capture(trace)


A, B, START, UP, DOWN, LEFT, RIGHT = 8, 0, 3, 4, 5, 6, 7
TITLE, CODE, READY, PLAY, PAUSE, OVER = range(6)


def course_code(seed, category):
    alphabet = '0123456789ABCDEFGHJKMNPQRSTVWXYZ'
    crc = 255
    for byte in [1, category, seed >> 16, seed >> 8 & 255, seed & 255]:
        crc ^= byte
        for _ in range(8):
            crc = ((crc << 1) ^ (7 if crc & 128 else 0)) & 255
    bits = (seed << 10) | (category << 8) | crc
    return ''.join(alphabet[(bits >> shift) & 31] for shift in (25, 20, 15, 10, 5, 0))


def land_on_spikes(game, trace, out=None):
    # Only tap when a lower pillar prevents progress. Coast onto each hazard.
    hearts = game.number('hearts')
    for _ in range(10000):
        gates = game.gate_list()
        y = game.number('player_y') / 4096
        stuck = any(x == 136 and y > gap + size // 2 + 3 for x, gap, size, *_ in gates)
        tap = stuck and game.number('elapsed_ms') - game.number('last_flap_ms') >= 150
        if out and any(g[4] and 112 < g[0] < 118 for g in gates):
            game.screenshot(out / 'spikes.ppm')
        game.run(1, *([A] if tap and A not in game.keys else []))
        if trace is not None:
            game.capture(trace)
        if hearts != game.number('hearts'):
            require(game.number('hearts') == hearts - 1 and game.number('player_y') > 219 * 4096
                    and any(g[4] and -8 < g[0] < 44 for g in gates), 'Damage outside spike bed')
            hearts -= 1
            if not hearts:
                return
    raise AssertionError(('Did not reach spikes', hearts, gates, y))


def pilot(game, trace, limit):
    for frame in range(limit):
        if game.number('current_state') != PLAY:
            break
        y = game.number('player_y') / 4096
        speed_y = game.number('player_velocity') / 4096
        elapsed = game.number('elapsed_ms')
        gates = game.gate_list()
        prediction = next((gate for gate in gates if gate[0] > 88), None)
        target = 143 if prediction is None else prediction[1] + 9
        if any(g[4] and -10 < g[0] < 110 for g in gates):
            target = min(target, 160)
        remaining = elapsed - game.number('last_flap_ms')
        tap = remaining >= 150 and y + max(0, speed_y) * 0.04 > target + 4
        game.run(1, *([A] if tap and A not in game.keys else []))
        if trace is not None:
            game.capture(trace)
        if game.number('passed_count') >= 33:
            break
    return {'passed': game.number('passed_count'), 'frames': frame + 1, 'acornPoints': game.number('acorn_score'),
            'heartsRemaining': game.number('hearts'), 'state': game.number('current_state')}


def trail_stats(game):
    names = 'x y vx vy cam face floor grip grace buffer flap dash cooldown safe_x safe_y shield frame falls nuts gems crushed lives taken'
    data = ct.string_at(game.address(game.labels['runner'], 92), 92)
    stats = dict(zip(names.split(), struct.unpack('<23i', data)))
    require(stats['frame'] == game.number('frame_counter'), 'Stale delivery symbols')
    return stats


# Button recordings. Each tuple gives duration, jump hold and optional second press.
# Left/right movement, ladder grips, lift contacts and cargo must happen in the ROM.
ROUTE_INPUTS = (
    [(82,), (62, 32), (33, 30), (52, 32), (65, 32), (82,), (75, 32, 41),
     (74, 32), (26, 24), (10, 0, 0, None), (25, 1, 0, DOWN), (66, 32), (116, 32)],
    [(54,), (8, 0, 0, None), (51, 0, 0, UP), (93,), (47, 32), (51, 0, 0, UP),
     (48,), (55, 32), (53,), (73, 32, 34), (34,), (65, 32), (19,), (88, 32, 36),
     (67, 32), (54,), (98,)],
    [(23,), (90, 15, 43), (28,), (2,), (51, 15), (59, 15), (9, 0, 0, RIGHT, 0), (71, 15),
     (8,), (57, 35), (47, 15), (76,), (61, 0, 0, RIGHT, 0), (11,), (53, 35), (10,), (44, 35),
     (53, 15), (51, 0, 0, RIGHT, 0), (72, 15)]
)


def play_delivery(game, index, out):
    ladders, floors = set(), set()
    maximum = 0
    dashes = 0
    start = game.number('missed_frames')
    prefix = f'route-{index+1}'
    last = trail_stats(game)
    for duration, *options in ROUTE_INPUTS[index]:
        hold, second, direction, dash = options + [0, 0, RIGHT, -1][len(options):]
        for i in range(duration):
            if game.number('current_state') != PLAY:
                break
            keys = [] if direction is None else [direction]
            if i == dash:
                keys.append(B)
            if i < hold or second and second <= i < second+20:
                keys.append(A)
            game.run(1, *keys)
            p = trail_stats(game)
            if p['grip'] >= 0:
                ladders.add(p['grip'])
            floors.add(p['floor'])
            if p['dash'] and not last['dash']:
                dashes += 1
            maximum = max(maximum, abs(p['cam'] - last['cam']))
            if p['frame'] in (55, 151, 254, 420, 562, 754):
                game.screenshot(out / f"{prefix}-{p['frame']}.ppm")
            if last['x'] < (1180, 1310, 1500)[index]*256 <= p['x']:
                game.screenshot(out / f'{prefix}-finish.ppm')
            last = p
    game.run(6)
    require(game.number('current_state') == OVER and last['lives'] == 3 and not last['falls'], (index, last))
    require(last['x'] // 256 >= (1233, 1361, 1553)[index], 'Ended before mailbox')
    require(0 < maximum <= (4 if index==2 else 2) and game.number('missed_frames') == start, (maximum, start, game.number('missed_frames')))
    if index == 1:
        require(last['nuts'] >= 12 and {0, 1} <= ladders, ('Orchard circuit', last, ladders))
    else:
        require(last['gems'] == (3 if index == 0 else 7), 'Missing gem')
    if index == 2:
        require(dashes == 3, 'Charge dashes missing')
        require({2, 5, 8} <= floors, ('Moving lifts missed', floors))
    return dict(frames=last['frame'], acorns=last['nuts'], gems=last['gems'].bit_count(),
                hearts=last['lives'], falls=last['falls'], peakCameraStep=maximum, ladders=len(ladders), dashes=dashes)


def check_results_input(game):
    snapshot = game.save()
    for _ in range(4):
        game.tap(A)
    game.run(32, RIGHT)
    game.run(2, RIGHT, A)
    game.run(3)
    require(game.number('current_state') == OVER and game.save() == snapshot,
            'Gameplay buttons skipped Results or changed a record')


def deliveries(game, out, original):
    # A previous flight score may unlock a route but cannot outrank a new run.
    legacy = bytearray(original)
    data = struct.pack('<IHHIII', 0x42575331, 3, 1, 9000, 8000, 7000)
    legacy[384:408] = data + struct.pack('<I', zlib.crc32(data))
    game.power_cycle(bytes(legacy))
    game.tap(A)
    require(game.number('route_index') == 0)
    game.tap(LEFT)
    require(game.number('route_index') == 2 and game.number('deliveries') == 0)
    game.tap(A)
    game.run(55, RIGHT)
    require(game.number('hearts') == 2, 'Spikes did not hurt exactly once')
    game.tap(START)
    game.tap(B)
    require(game.number('current_state') == TITLE and game.save() == bytes(legacy))

    game.power_cycle(original)
    game.tap(A)
    game.tap(A)
    game.run(200, A)
    require(trail_stats(game)['x'] == 32*256, 'Holding A advanced the route')
    game.run(130, RIGHT)
    require(trail_stats(game)['falls'] and game.number('hearts') == 3, 'Fall recovery failed')
    game.run(24, LEFT)
    before = trail_stats(game)['x']
    game.run(7, LEFT, B)
    require(trail_stats(game)['dash'] and before - trail_stats(game)['x'] > 14*256)
    game.tap(START)
    frozen = trail_stats(game)
    game.run(30, RIGHT)
    require(game.number('current_state') == PAUSE and frozen == trail_stats(game))
    game.tap(B)
    require(game.number('current_state') == TITLE and game.save() == original)

    game.power_cycle(original)
    game.tap(A)
    evidence = []
    for index in range(3):
        require(game.number('current_state') == READY and game.number('route_index') == index)
        game.run(5)
        game.screenshot(out / f'route-{index+1}-ready.ppm')
        game.tap(A)
        game.run(1)
        require(game.number('current_state') == PLAY and game.number('missed_frames') == 0)
        evidence.append(play_delivery(game, index, out))
        game.screenshot(out / f'route-{index+1}-end.ppm')
        require((out / f'route-{index+1}-finish.ppm').is_file(), 'No finish approach')
        previous = game.save()
        require(previous[:448] == original[:448], 'Sprint or legacy records changed')
        offset = 448 + 32 * (index % 2)
        record = previous[offset:offset + 24]
        require(zlib.crc32(record[:-4]) == struct.unpack_from('<I',record,20)[0])
        require(struct.unpack_from('<I',record,8 + 4 * index)[0] == game.number('score') > 0)
        check_results_input(game)
        if index < 2:
            game.tap(A)
    game.power_cycle(previous)
    game.tap(A)
    require(game.number('route_index') == 2, 'Last route locked after cold boot')
    game.tap(LEFT)
    require(game.number('route_index') == 1)
    game.tap(LEFT)
    require(game.number('route_index') == 0)
    damaged = bytearray(previous)
    damaged[448] ^= 1
    game.power_cycle(bytes(damaged))
    require(struct.unpack('<III',ct.string_at(game.address(game.labels['deliveries'],12),12))[2] == 0)
    game.tap(A)
    require(game.number('route_index') == 2, 'Prior valid journal lost')
    damaged[480] ^= 1
    game.power_cycle(bytes(damaged))
    game.tap(A)
    require(game.number('route_index') == 0)
    future = bytearray(original)
    struct.pack_into('<IHH', future, 480, 0x42575331, 99, 100)
    game.power_cycle(bytes(future))
    game.tap(A)
    game.tap(A)
    game.run(1)
    future_out = out / 'newer-version'
    future_out.mkdir()
    play_delivery(game, 0, future_out)
    require(game.number('last_save') == 1 and game.save() == future, "Future route slot overwritten")
    game.screenshot(future_out / 'protected.ppm')
    return evidence


def main():
    args = argparse.ArgumentParser()
    for name in ('core', 'rom', 'elf', 'nm', 'out'):
        args.add_argument(f'--{name}', required=True)
    config = args.parse_args()
    out = Path(config.out)
    out.mkdir(parents=True, exist_ok=True)
    game = Emulator(config.core, config.rom, symbols(config.nm, config.elf))
    state = lambda: game.number('current_state')
    game.run(156)
    require(state() == TITLE)
    pixels = game.screenshot(out / 'title.ppm')
    require(pixels > 20, f'Title had only {pixels} colors')
    game.tap(DOWN)
    game.tap(A)
    require(state() == READY)
    seed = game.number('run_seed')
    require(0 < seed < 1 << 20)
    game.run(5)
    game.screenshot(out / 'ready.ppm')
    classic_trace = []
    for keys in [(A,), (A,), (), ()]:
        game.advance(classic_trace, *keys)
    require(state() == PLAY)
    for _ in range(180):
        game.advance(classic_trace)
    game.screenshot(out / 'classic.ppm')
    for keys in [(START,), (START,), (), ()]:
        game.advance(classic_trace, *keys)
    require(state() == PAUSE)
    ticks = game.number('elapsed_ms')
    game.run(60)
    game.screenshot(out / "pause.ppm")
    require(game.number('elapsed_ms') == ticks)
    for keys in [(START,), (START,), (), ()]:
        game.advance(classic_trace, *keys)
    require(state() == PLAY)
    for _ in range(400):
        game.advance(classic_trace)
    stopped = game.number('distance')
    require(game.gate_list()[0][0] == 136 and game.number('hearts') == 3)
    for _ in range(200):
        game.advance(classic_trace)
    require(game.number('distance') == stopped and game.number('hearts') == 3)
    game.screenshot(out / 'safe-pillar.ppm')
    # Recover from rest using one continuous button hold.
    for _ in range(55):
        game.advance(classic_trace, A)
        if game.number('passed_count'):
            break
    require(game.number('passed_count') == 1 and game.number('hearts') == 3, 'Hold failed to clear pillar')
    game.screenshot(out / 'hold.ppm')
    classic = pilot(game, classic_trace, 4100)
    require(classic['passed'] >= 33 and classic['acornPoints'] > 0 and classic['heartsRemaining'] == 3, classic)
    land_on_spikes(game, classic_trace, out)
    require(state() == OVER)
    require(game.samples > 0)
    # Freeze the trace at defeat. Only advance presentation from here.
    game.run(6)
    require(state() == OVER)
    game.screenshot(out / 'results.ppm')
    score = game.number('score')
    sram = game.save()
    require(struct.unpack_from('<IHHI', sram, 128)[3] == score and score > 0)
    check_results_input(game)
    game.tap(A)
    require(state() == READY and game.number('run_seed') == seed)
    game.run(5)
    require(game.number("gate_count") == 0)
    game.screenshot(out / "retry.ppm")
    require((out / "retry.ppm").read_bytes() == (out / "ready.ppm").read_bytes())
    game.tap(B)
    require(state() == TITLE and game.save() == sram, "Retry cancellation changed SRAM")
    game.tap(RIGHT)
    game.tap(START)
    require(state() == READY and game.number("class_index") == 1)
    game.tap(B)
    require(state() == TITLE and game.save() == sram, "Gale cancellation changed SRAM")
    game.tap(LEFT)
    game.tap(A)
    require(state() == READY and game.number("class_index") == 0)
    game.tap(B)
    require(state() == TITLE and game.save() == sram, "Classic cancellation changed SRAM")
    game.power_cycle(sram)
    require(state() == TITLE and game.save() == sram)
    require(game.number('saved') == score)
    wrap = bytearray(sram)
    record_size = 120
    template = sram[128:128 + record_size]
    for offset, sequence, best in [(128, 0xffff, score), (256, 0, score + 50)]:
        record = bytearray(template)
        struct.pack_into('<HI', record, 6, sequence, best)
        struct.pack_into('<I', record, record_size - 4, zlib.crc32(record[:-4]))
        wrap[offset:offset + record_size] = record
    game.power_cycle(bytes(wrap))
    require(state() == TITLE and game.number('saved') == score + 50)
    wrap[256] ^= 1
    game.power_cycle(bytes(wrap))
    require(game.number("saved") == score)
    wrap[128] ^= 1
    game.power_cycle(bytes(wrap))
    require(game.number("saved") == 0)
    legacy = struct.pack("<IHH6I", 0x42575331, 1, 4, 123, 456, 0, 0, 0, 0)
    wrap[:36] = legacy + struct.pack("<I", zlib.crc32(legacy))
    game.power_cycle(bytes(wrap))
    require(struct.unpack("<II", ct.string_at(game.address(game.labels["saved"], 8), 8)) == (123, 456))
    game.power_cycle(sram)
    game.tap(DOWN)
    game.tap(DOWN)
    game.screenshot(out / 'gale-menu.ppm')
    game.tap(DOWN)
    game.screenshot(out / 'practice-menu.ppm')
    game.tap(A)
    require(state() == READY)
    game.tap(A)
    game.run(600)
    game.screenshot(out / "practice-play.ppm")
    require(state() == PLAY and game.number('passed_count') == 0 and game.save() == sram)
    stopped = game.number('distance')
    game.run(100)
    require(state() == PLAY and game.number('distance') == stopped, 'Practice crossed a solid gate')
    game.screenshot(out / 'blocked.ppm')
    # Recover with input and run beyond the reported two-minute session.
    practice_start = game.number('frame_counter')
    previous_distance = stopped
    wrapped_at = None
    for _ in range(22000):
        gates = game.gate_list()
        target = next((g[1] for g in gates if g[0] > 88), 132) + 13
        y = game.number('player_y') / 4096
        v = game.number('player_velocity') / 4096
        ready = game.number('elapsed_ms') - game.number('last_flap_ms') >= 150
        tap = ready and y + max(0, v) * 0.04 > target and A not in game.keys
        game.run(1, *([A] if tap else []))
        base = game.number('distance_base')
        current_distance = base*4096 + game.number('distance')
        require(0 <= current_distance-previous_distance <= 4096, "Practice distance discontinuity")
        previous_distance = current_distance
        if base and wrapped_at is None:
            wrapped_at = game.number('passed_count')
    practice_gates = game.number('passed_count')
    require(wrapped_at and practice_gates > wrapped_at + 5, "Gates stopped after scrolling window")
    require(game.number('missed_frames') == 0, 'Practice dropped refreshes')
    practice_frames = game.number('frame_counter') - practice_start
    require(practice_frames == 22000 and practice_gates > 90 and game.save() == sram,
            (practice_frames, practice_gates, 'Practice progression or persistence failed'))
    game.screenshot(out / 'practice-end.ppm')
    game.tap(START)
    require(state() == PAUSE)
    game.tap(B)
    require(state() == TITLE and game.save() == sram)
    # Populate the actual active slot, leaving one eviction at the wrap boundary.
    require(sram[144:244] == bytes(100), "Classic touched Family Challenge records")
    full = bytearray(sram)
    for slot in range(12):
        struct.pack_into("<II", full, 144 + slot * 8, 2 * slot + 1, 200 + slot)
    struct.pack_into("<I", full, 240, 11)
    struct.pack_into("<I", full, 244, zlib.crc32(full[128:244]))
    game.power_cycle(bytes(full))
    game.tap(UP)
    game.screenshot(out / 'family-menu.ppm')
    game.tap(A)
    require(state() == CODE)
    for _ in range(6):
        game.tap(A)
    require(state() == CODE)
    game.screenshot(out / "invalid.ppm")
    game.tap(B)
    game.tap(B)
    require(state() == CODE)
    challenge_seed = 27
    code = course_code(challenge_seed, 1)
    alphabet = '0123456789ABCDEFGHJKMNPQRSTVWXYZ'
    for char in code:
        offset = alphabet.index(char)
        for _ in range(min(offset, 32 - offset)):
            game.tap(UP if offset <= 16 else DOWN)
        game.tap(A)
    if state() != READY:
        game.screenshot(out / 'code-failure.ppm')
        entered = ct.string_at(game.address(game.labels['code_chars'], 6), 6)
        raise AssertionError(f'Code {code} entered as {entered!r}, at character {game.number("code_cursor")}')
    require(game.number('class_index') == 1 and game.number('run_seed') == challenge_seed)
    gale_trace = []
    for keys in [(A,), (A,), (), ()]:
        game.advance(gale_trace, *keys)
    gale = pilot(game, gale_trace, 4100)
    require(gale['passed'] >= 30 and gale['acornPoints'] > 0)
    game.screenshot(out / 'gale.ppm')
    land_on_spikes(game, gale_trace)
    require(state() == OVER and game.number('hearts') == 0)
    game.run(6)
    missed = game.number('missed_frames')
    require(missed == 0, f'Missed {missed} gameplay refreshes')
    peak_ticks = game.number('peak_play_ticks')
    family = game.save()
    require(struct.unpack_from("<II", family, 264) == (score, 0))
    check_results_input(game)
    game.tap(A)
    require(state() == READY and game.number("run_seed") == challenge_seed)
    game.tap(B)
    require(state() == TITLE and game.save() == family, "Challenge cancellation changed SRAM")
    game.power_cycle(family)
    require(game.save() == family and game.number("saved") == score)
    # The seeded Gale run may set a course record but must leave ordinary Gale untouched.
    require(family[272:360] == full[144:232], 'Family overwrote unrelated courses')
    require(struct.unpack_from("<III", family, 360) ==
            (0x20000000 | ((challenge_seed << 1) + 2), gale_trace[-1]["score"], 0),
            "Family must evict slot 11 and wrap the cursor")

    # Ordinary runs must preserve all twelve courses and the cursor.
    game.tap(RIGHT)
    game.tap(RIGHT)
    game.tap(A)
    require(state() == READY and game.number("class_index") == 1)
    game.tap(A)
    land_on_spikes(game, None)
    require(state() == OVER and game.number('passed_count') >= 2, 'Gale must reach spikes')
    game.run(6)
    ordinary = game.save()
    ordinary_score = game.number("score")
    require(ordinary_score > 0 and struct.unpack_from("<II", ordinary, 136) == (score, ordinary_score))
    require(ordinary[144:244] == family[272:372], "Ordinary run evicted a family record")
    for _ in range(2):
        game.power_cycle(ordinary)
        require(struct.unpack("<II", ct.string_at(game.address(game.labels["saved"], 8), 8)) ==
                (score, ordinary_score), "Ordinary bests changed on cold boot")
    future = bytearray(sram)
    struct.pack_into('<IHH', future, 256, 0x42575331, 99, 12)
    game.power_cycle(bytes(future))
    game.tap(RIGHT)
    game.tap(RIGHT)
    game.tap(A)
    game.tap(A)
    land_on_spikes(game, None)
    game.run(6)
    require(state()==OVER and game.number('last_save')==1 and game.save()==future, "Future Sprint slot was overwritten")
    game.screenshot(out / 'future-save.ppm')
    game.power_cycle(ordinary)
    game.tap(RIGHT)
    game.tap(RIGHT)
    game.tap(A)
    game.tap(A)
    land_on_spikes(game, None)
    require(state()==OVER and 0<game.number('score')<=ordinary_score and game.save()==ordinary,
            "Replaying an ordinary score rewrote SRAM")
    route_report = deliveries(game, out, ordinary)
    (out / 'replay.json').write_text(json.dumps([
        {'ruleset': 5, 'category': 'classic', 'seed': seed, 'trace': classic_trace},
        {'ruleset': 5, 'category': 'gale', 'seed': challenge_seed, 'trace': gale_trace},
    ]) + '\n')
    rom_hash = hashlib.sha256(Path(config.rom).read_bytes()).hexdigest()
    elf_hash = hashlib.sha256(Path(config.elf).read_bytes()).hexdigest()
    result = {'deliveries': route_report, 'romSha256': rom_hash, 'elfSha256': elf_hash, 'classic': classic, 'gale': gale, 'titleColors': pixels, 'nonSilentAudioFrames': game.samples,
              'finalClassicScore': score, 'code': 'BW1-' + code, 'powerCycleSaveBytes': len(sram),
              'practiceFrames': practice_frames, 'practiceGates': practice_gates,
              'missedFramesSinceBoot': missed, 'peakPlayTicksSinceBoot': peak_ticks, 'wrappedSlotSelected': True, 'courseRingWrapped': True, 'ordinaryGaleScore': ordinary_score}
    (out / 'report.json').write_text(json.dumps(result, indent=2) + '\n')
    print(json.dumps(result, indent=2))


if __name__ == '__main__':
    main()
