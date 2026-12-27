import { execFileSync } from 'node:child_process';
import { mkdtemp, readFile, rm, writeFile } from 'node:fs/promises';
import { join } from 'node:path';
import { MUSIC, SFX } from '../../../src/game/data/assets';

const rate = 22050;
const frames = (seconds: number) => Math.round(seconds * rate);

// The little celesta is shared by the postal cues. Keep the first two notes
// of a completed delivery in common with its smaller letter pickups.
type Note = [start: number, pitch: number, length: number, volume?: number];
const phrases = {
  mail: [[0, 76, .13], [.073, 81, .20]],
  latch: [[0, 49, .084], [.043, 69, .11], [.113, 76, .23]],
  block: [[0, 88, .11], [.025, 82, .135], [.06, 79, .15], [.099, 71, .18, .55]],
  delivery: [[0, 76, .14], [.085, 81, .15], [.17, 85, .18], [.265, 88, .34],
    [.265, 57, .38, .6], [.425, 81, .31, .65], [.425, 90, .28, .4]],
  warning: [[0, 55, .12], [.136, 50, .18]],
} satisfies Record<string, Note[]>;

function chime(notes: Note[]) {
  const out = new Float32Array(frames(Math.max(...notes.map(([at, , length]) => at + length))) + 1);
  for (const [start, pitch, length, volume = 1] of notes) {
    const hz = 440 * 2 ** ((pitch - 69) / 12);
    const first = frames(start);
    for (let i = 0; i < frames(length); ++i) {
      const t = i / rate;
      const phase = 2 * Math.PI * hz * t;
      const env = Math.min(1, t / .004, (length - t) / .028) * Math.exp(-3.1 * t / length);
      const tone = Math.sin(phase) + .25 * Math.sin(phase * 2.008) + .125 * Math.sin(phase * 3);
      out[first + i] += tone * volume * env;
    }
  }
  return out;
}

// Decode to float first. Several tracker songs exceed full scale before
// downmixing. Converting directly to signed 16-bit clipped those peaks.
async function decode(file: string, scratch: string) {
  execFileSync('ffmpeg', ['-nostdin', '-y', '-v', 'error', '-i', join('public', file),
    '-ac', '1', '-ar', String(rate), '-f', 'f32le', scratch], { stdio: 'inherit' });
  const bytes = await readFile(scratch);
  const result = new Float32Array(bytes.length / 4);
  for (let i = 0; i < result.length; ++i) result[i] = bytes.readFloatLE(i * 4);
  return result;
}

function encode(samples: Float32Array, target: number, wave: boolean) {
  let power = 0, peak = 0;
  for (const sample of samples) {
    power += sample * sample;
    peak = Math.max(peak, Math.abs(sample));
  }
  if (!Number.isFinite(power) || power <= 0) throw new Error('Silent or invalid Tekko sound');
  const gain = Math.min(target / Math.sqrt(power / samples.length), 30000 / peak);
  const header = wave ? 44 : 0;
  const bytes = samples.length * 2;
  const out = Buffer.alloc(header + bytes);
  if (wave) {
    out.write('RIFF', 0);
    out.writeUInt32LE(36 + bytes, 4);
    out.write('WAVEfmt ', 8);
    out.writeUInt32LE(16, 16);
    out.writeUInt16LE(1, 20);
    out.writeUInt16LE(1, 22);
    out.writeUInt32LE(rate, 24);
    out.writeUInt32LE(rate * 2, 28);
    out.writeUInt16LE(2, 32);
    out.writeUInt16LE(16, 34);
    out.write('data', 36);
    out.writeUInt32LE(bytes, 40);
  }
  const edge = frames(wave ? .002 : .008);
  for (let i = 0; i < samples.length; ++i) {
    const fade = Math.min(1, i / edge, (samples.length - 1 - i) / edge);
    out.writeInt16LE(Math.round(samples[i] * fade * gain), header + i * 2);
  }
  return out;
}

// Order follows Campaign::Cue. Frequent effects sit beneath rewards and warnings.
const clips = [
  ['jump', 5800], ['flap', 4100], ['throw', 5400], ['hurt', 6300], ['coin', 3450],
  ['gem', 5900], ['checkpoint', 4600], ['stomp', 6000], ['life', 5800], ['bump', 4300],
  ['magic', 5000], ['defeat', 5400], ['latch', 5400], ['mail', 5100], ['block', 5400],
  ['delivery', 5300], ['warning', 4200], ['ui_move', 3100], ['ui_confirm', 3700], ['land', 3200],
] as const;
export const cueNames = clips.map(([name]) => name);
export const tracks = ['title', 'forest', 'factory', 'storm', 'boss', 'ending'] as const;

export async function exportSounds(directory: string) {
  const work = await mkdtemp(join(directory, 'audio-'));
  const scratch = join(work, 'mix.f32le');
  try {
    for (const [key, level] of clips) {
      const sound = key in phrases ? chime(phrases[key as keyof typeof phrases])
        : await decode(SFX[key as keyof typeof SFX], scratch);
      await writeFile(join(directory, key + '.wav'), encode(sound, level, true));
    }
    for (const key of tracks)
      await writeFile(join(directory, key + '.pcm'), encode(await decode(MUSIC[key], scratch), 4550, false));
  } finally {
    await rm(work, { recursive: true });
  }
}
