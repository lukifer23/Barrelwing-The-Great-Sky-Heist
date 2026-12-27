// Compare paired SDL2 tour captures. The software path draws directly to
// logical pixels. The Tekko presentation path scales that image to 640x480.
import assert from 'node:assert/strict';
import { readFileSync, readdirSync } from 'node:fs';
import { join } from 'node:path';

const [, , software, gles] = process.argv;
const names = (dir: string) => readdirSync(dir).filter(name => name.endsWith('.bmp')).sort();
const frames = names(software);
assert(frames.includes('album.bmp') && frames.includes('ending.bmp') && frames.includes('map-240.bmp'), 'Incomplete Tekko tour');
assert.deepEqual(names(gles), frames, 'Renderers captured different screens');

// verify-tour saves bottom-up, 32-bit SDL ARGB8888 screenshots.
function pixels(path: string, width: number, height: number) {
  const data = readFileSync(path);
  assert.equal(data.toString('ascii', 0, 2), 'BM', path);
  assert.equal(data.readInt32LE(18), width, path);
  assert.equal(data.readInt32LE(22), height, path);
  assert.equal(data.readUInt16LE(28), 32, path);
  const image = data.subarray(data.readUInt32LE(10));
  assert.equal(image.length, width * height * 4, path);
  return image;
}

let total = 0;
for (const name of frames) {
  const a = pixels(join(software, name), 480, 360);
  const b = pixels(join(gles, name), 640, 480);
  let delta = 0, count = 0, mismatches = 0;
  for (let y = 0; y < 480; ++y) {
    const sy = Math.floor((y + 0.5) * 360 / 480);
    for (let x = 0; x < 640; ++x) {
      const sx = Math.floor((x + 0.5) * 480 / 640);
      // The save worker finishes asynchronously. Ignore only its status text.
      if (sx > 390 && sy < 16) continue;
      const i = (sy * 480 + sx) * 4, j = (y * 640 + x) * 4;
      const diff = Math.abs(a[i] - b[j]) + Math.abs(a[i + 1] - b[j + 1]) + Math.abs(a[i + 2] - b[j + 2]);
      delta += diff;
      ++count;
      if (diff > 3 * 20) ++mismatches;
    }
  }
  // Allow alpha blending round-off. Flag large color shifts or displaced art
  // in a single frame even if the rest of the campaign matches exactly.
  const mean = delta / (count * 3);
  const percent = 100 * mismatches / count;
  assert(mean < 8 && percent < 3,
    `${name} differs on GLES, mean channel error ${mean.toFixed(2)}, ${percent.toFixed(2)}% above 20`);
  total += mean;
}
console.log(`${frames.length} Tekko renderer pairs passed, mean channel error ${(total / frames.length).toFixed(2)} / 255`);
