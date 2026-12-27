// The A7 only has to blit these little animation sheets. Rotate the
// staves and spokes in texture coordinates, leaving the light fixed.
type Pixel = (x: number, y: number, frame: number) => number | undefined;

function sheet(key: string, size: number, frames: number, sample: Pixel) {
  const width = frames * size;
  const pixels = Buffer.alloc(8 + width * size * 4);
  pixels.writeUInt32LE(width);
  pixels.writeUInt32LE(size, 4);
  for (let f = 0; f < frames; ++f) for (let y = 0; y < size; ++y) for (let x = 0; x < size; ++x) {
    const color = sample(x - size/2 + .5, y - size/2 + .5, f);
    if (color !== undefined) pixels.writeUInt32BE(256 * color + 255, 8 + 4 * (f*size + x + y*width));
  }
  return { key, pixels, frames, size };
}

// Rim shine, lit rim, dark rim, inside planks, lower planks and seams.
const barrels = [
  [0xffed9a, 0xef9a3e, 0x9a4029, 0xca6928, 0x964026, 0x5d2d2e], // oak
  [0xecffff, 0x63f7f3, 0x2b81b3, 0x39bad6, 0x326fa4, 0x243962], // fast
  [0xffffea, 0xe2e7fd, 0x636b97, 0x939fb8, 0x585577, 0x262544], // armored
  [0xffed80, 0xff9853, 0xb62a46, 0xf85c47, 0xb73633, 0x762332], // bouncing
];

const rollers = sheet('rollers', 20, 16 * barrels.length, (x, y, frame) => {
  const r = Math.hypot(x,y);
  if (r > 9.45) return;
  if (r > 8.35) return 0x231829;
  const type = frame >> 4;
  const palette = barrels[type];
  const angle = Math.PI * (frame % 16) / 8;
  const u = x*Math.cos(angle) + y*Math.sin(angle);
  const v = y*Math.cos(angle) - x*Math.sin(angle);
  const light = y + .44*x;
  if (r > 6.2) {
    if (Math.min(Math.abs(u), Math.abs(v)) < .85 && r < 7.75) return palette[0];
    return palette[light < -3.5 ? 0 : light < 3 ? 1 : 2];
  }
  if (r > 5.4) return palette[5];
  if (type === 2) {
    if (Math.abs(u) < 1 || Math.abs(v) < 1) return palette[5];
    if (Math.abs(Math.abs(u)-2.7) < .8 && Math.abs(Math.abs(v)-2.7) < .8) return palette[0];
  }
  if (Math.abs(Math.abs(v)-2) < .51) return palette[5];
  if (Math.abs(Math.abs(v)-3) < .45 && light < 0) return palette[1];
  return palette[light < 2 ? 3 : 4];
});

const gear = sheet('flywheel', 48, 12, (x, y, frame) => {
  const r = Math.hypot(x,y);
  const angle = Math.atan2(y,x) - Math.PI * frame / 36;
  const tooth = Math.cos(12 * angle) > -.08;
  const spoke = Math.cos(6 * angle) > .63;
  const radius = tooth ? 24 : 20;
  if (r > radius || (r < 15 && r > 6 && !spoke)) return;
  if (r < 2.4 || (r > 4.4 && r < 5.5) || (r > 16 && r < 17)) return 0x21162d;
  if (r > radius-1.4 || (r > 5.4 && r < 6.1)) return y + .5*x < 0 ? 0xc87962 : 0x1a162e;
  return y + .4*x < -4 ? 0x723e44 : 0x42263a;
});

export const machinery = [rollers, gear];
