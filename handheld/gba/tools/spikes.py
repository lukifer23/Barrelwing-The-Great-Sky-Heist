"""Write the 16px indexed spike sprite for Butano without an image dependency."""
import struct
import sys
from pathlib import Path

out = Path(sys.argv[1])
colors = [0xff00ff, 0x390d32, 0xff3400, 0xffffee, 0xffc400]
rows = ['0'*16]*3 + [
    '0010000100001000',
    '0131001310013100',
    '0131001310013100',
    '0121001210012100',
    '1322113221132210',
    '1322113221132210',
    '1322413224132241',
    '1222412224122241',
    '1444444444444441',
    '1111111111111111',
] + ['0'*16]*3
palette = b''.join(struct.pack('<I', c) for c in colors).ljust(64, b'\0')
pixels = bytes.fromhex(''.join(reversed(rows)))
header = struct.pack('<2sI4xIIiiHHIIiiII', b'BM', 118+len(pixels), 118, 40, 16, 16,
                     1, 4, 0, len(pixels), 0, 0, 16, 0)
(out/'spikes.bmp').write_bytes(header + palette + pixels)
(out/'spikes.json').write_text('{"type":"sprite","width":16,"height":16,"bpp_mode":"bpp_4"}\n')

# A red rural postbox, raised flag and gold post mark the end of the route.
mail = [
    '0000000000011110', '0000000000012210',
    '0000000000011110', '0001111111111000',
    '0013333322212100', '0132222222212210',
    '0121111222242210', '0124444222222210',
    '0122221222222210', '0111111111111110',
    '0000001441000000', '0000001431000000',
    '0000001431000000', '0000001431000000',
    '0000111441110000', '0000111111110000',
]
(out/'postbox.bmp').write_bytes(header + palette + bytes.fromhex(''.join(reversed(mail))))
(out/'postbox.json').write_bytes((out/'spikes.json').read_bytes())
