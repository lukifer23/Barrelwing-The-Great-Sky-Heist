"""Bake the supplied pixel font into an 8x8 ASCII atlas at build time."""
from io import BytesIO
from pathlib import Path
from PIL import Image, ImageDraw, ImageFont
from fontTools.ttLib import TTFont

face = TTFont(Path(__file__).resolve().parents[2] / 'public/assets/fonts/PressStart2P.woff2')
face.flavor = None
stream = BytesIO()
face.save(stream)
font = ImageFont.truetype(BytesIO(stream.getvalue()), 8)
atlas = Image.new('1', (96 * 8, 8))
draw = ImageDraw.Draw(atlas)
for i in range(95):
    draw.text((i * 8, 0), chr(32 + i), font=font, fill=1)
print('constexpr unsigned char glyphs[] = {', ','.join(map(str, atlas.tobytes())), '};')
