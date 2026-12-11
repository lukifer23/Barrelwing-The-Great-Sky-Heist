import type { SprintClass } from '../sprint';

export const CODE_ALPHABET = '0123456789ABCDEFGHJKMNPQRSTVWXYZ';
export const MAX_CHALLENGE_SEED = (1 << 20) - 1;
export type Challenge = { seed: number; category: SprintClass };

function crc8(seed: number, flag: number): number {
  let crc = 255;
  for (const byte of [1, flag, seed >>> 16, seed >>> 8 & 255, seed & 255]) {
    crc ^= byte;
    for (let i = 0; i < 8; i++) crc = ((crc << 1) ^ (crc & 128 ? 7 : 0)) & 255;
  }
  return crc;
}

export function newSprintSeed(): number {
  return crypto.getRandomValues(new Uint32Array(1))[0] & MAX_CHALLENGE_SEED || 1;
}

export function encodeChallenge({ seed, category }: Challenge): string {
  if (!Number.isInteger(seed) || seed < 0 || seed > MAX_CHALLENGE_SEED) throw new RangeError('Invalid BW1 seed');
  const flag = Number(category === 'gale');
  const bits = (seed << 10) | (flag << 8) | crc8(seed, flag);
  return 'BW1-' + [25, 20, 15, 10, 5, 0].map(shift => CODE_ALPHABET[bits >>> shift & 31]).join('');
}

export function decodeChallenge(code: string): Challenge | null {
  const match = /^BW1-([0-9A-Z]{6})$/.exec(code.trim().toUpperCase());
  if (!match) return null;
  let bits = 0;
  for (const letter of match[1]) {
    const value = CODE_ALPHABET.indexOf(letter);
    if (value < 0) return null;
    bits = (bits << 5) | value;
  }
  const seed = bits >>> 10;
  const flag = bits >>> 8 & 3;
  if (flag > 1 || (bits & 255) !== crc8(seed, flag)) return null;
  return { seed, category: flag ? 'gale' : 'classic' };
}
