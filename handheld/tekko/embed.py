"""Emit a read-only resource table for both the host probe and the ARM game."""
from pathlib import Path
import re
import sys

assets = Path(sys.argv[1])
offset = 0
print('extern "C" const char bw_assets[];')
print('asm(".pushsection .rodata\\n.global bw_assets\\nbw_assets:\\n"')
entries = []
for name in (assets / 'runtime-files.txt').read_text().splitlines():
    if not re.fullmatch(r'[a-z0-9_]+\.(pcm|wav|rgba)', name):
        raise ValueError(name)
    path = assets / name
    size = path.stat().st_size
    if not size:
        raise ValueError(name)
    print(f'    ".incbin \\"{path}\\"\\n"')
    entries.append(f'    if (name == "{name}") return {{bw_assets + {offset}, {size}}};')
    offset += size
print('    ".popsection\\n");')
print('static std::string_view resource(std::string_view name) {')
print(*entries, sep='\n')
print('    throw std::runtime_error("Unknown embedded resource");\n}')
