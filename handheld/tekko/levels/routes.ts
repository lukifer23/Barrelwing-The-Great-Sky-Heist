import { MAIN_LEVELS, WORLD_NAMES } from '../../../src/game/data/levels';
import { objectIds } from '../../../src/game/data/objectIds';
import type { EnemyKind, FlightGate, LevelDef, PowerKind, ThemeId } from '../../../src/game/data/levels/types';
import { T, coin, coinArc, coinLine, gem } from '../../../src/game/data/levels/helpers';
import { ATLAS, type Chapter, type Route } from './atlas';

export type RouteKind = 'trail' | 'climb' | 'descent' | 'post';
export interface NativeStage extends LevelDef {
  chapter: number;
  district: string;
  route: RouteKind;
}

export const CHAPTERS: Pick<Chapter, 'name' | 'sky'>[] = [
  { name: 'The Great Sky Heist', sky: { tint: 0xffffff, light: 0xffd382, weather: 'petals' } },
  ...ATLAS,
];

// The stage is assembled once at export. The game never shuffles chunks,
// rolls enemies, or remaps object IDs when a checkpoint is loaded.
function stageFor([id, name, course, intro]: Route, chapter: number, district: string, theme: ThemeId): NativeStage {
  const parts = course.split(' ');
  const route = parts[0] === 'post' ? 'post' : parts[0] === 'up' ? 'climb' : parts[0] === 'down' ? 'descent' : 'trail';
  const level: NativeStage = {
    id, name, intro, chapter, district, route, theme, music: theme,
    world: theme === 'forest' ? 1 : theme === 'factory' ? 2 : 3,
    tile: 16, width: 0, height: 0, terrain: [], objects: [], spawn: { x: 3, y: 0 },
    subtitle: district, parTime: 0, thresholds: { silver: 0, gold: 0 },
  };
  if (route === 'trail') trail(level, parts);
  else tower(level, parts.slice(1));
  return level;
}

// A gate's gap is its centre, measured down from the top of the current.
// Alternate long sweeps and close turns. The middle gate of a gem line
// stays still so the collectible and the passage always coincide.
const courses: Record<string, number[]> = {
  breeze: [10, 8, 6],
  wave:   [9, 5, 10, 6],
  sail:   [10, 7, 4, 5, 9],
  dive:   [6, 4, 7, 11, 8],
  squall: [9, 5, 10, 4, 8, 6],
  gale:   [6, 10, 5, 9, 4, 10, 7],
};

function channel(level: NativeStage, x: number, floor: number, word: string, prize: boolean, variant: number) {
  const objects = level.objects;
  const top = floor - 14;
  const spacing = (word === 'gale' ? 7 : word === 'breeze' ? 10 : 8) + variant;
  const heights = courses[word];
  const gates: FlightGate[] = [];
  for (const [i, center] of heights.entries()) {
    const at = 8 + spacing * i;
    const gap = center + (variant === 1 ? -1 : variant === 2 && center < 10 ? 1 : 0);
    const reward = prize && i === Math.floor(heights.length / 2);
    const size = word === 'breeze' ? 6 : level.chapter < 8 || i === 0 ? 5 : 4.5;
    const moving = i % 2 === 1 && !reward && word !== 'breeze';
    gates.push({ at, gap, size, ...(moving ? { moving: 'y', amp: 0.85 + variant / 5, speed: 0.9 + i / 12 } as const : {}) });
    const gx = x + at;
    const gy = top + gap - 0.5;
    objects.push(coin(gx - 2, gy), reward ? gem(gx - 0.5, gy) : coin(gx, gy), coin(gx + 2, gy));
    if (i + 1 < heights.length) {
      const between = gx + Math.floor(spacing / 2);
      if (i === 0 || i === 3) objects.push({ t: 'windCrystal', x: between, y: gy });
      else if (i === 1 && word !== 'breeze') objects.push({
        t: 'enemy', kind: word === 'squall' ? 'stormbee' : 'bird',
        x: between, y: top + (gap < 7 ? 10 : 5), patrol: 1, amp: 12,
      });
    }
  }
  const w = gates[gates.length - 1].at + 8;
  objects.push({ t: 'flight', x, y: top, w, h: 14, gates });
  return w;
}

function trail(level: NativeStage, parts: string[]) {
  const { objects, terrain, id, chapter } = level;
  const words = parts.map(part => part.replace('*', ''));
  const slopes = words.map(w => w === 'rise' ? -5 : w === 'slide' ? 6 : 0);
  const heights = [0];
  for (const slope of slopes) heights.push(heights[heights.length - 1] + slope);
  level.spawn.y = 18 - Math.min(...heights);
  level.height = level.spawn.y + Math.max(...heights) + 5;
  const floor = (x: number, y: number, w: number) => terrain.push(T(x, y, w, level.height - y));
  const plank = (x: number, y: number, w: number) => terrain.push(T(x, y, w, 1, 'wood'));
  const power = (x: number, y: number, kind: PowerKind) => objects.push({ t: 'powerup', kind, x, y });
  const enemy = (x: number, y: number, kind: EnemyKind, patrol = 2) =>
    objects.push({ t: 'enemy', kind, x, y, patrol, amp: 13 });
  const spring = (x: number, y: number) => objects.push({ t: 'spring', x, y, power: 500 });
  const crack = (x: number, y: number, w: number) => objects.push({ t: 'fallingPlatform', x, y, w });
  const start = level.spawn.y;
  floor(0, start, 12);
  objects.push(...coinLine(5, start - 1, 4), { t: 'decor', kind: level.theme === 'forest' ? 'tree' : 'crate', x: 1, y: start });
  power(10, start - 1, chapter <= 4 || words.includes('baron') ? 'shield' : (['shield', 'triple', 'priority', 'magnet'] as const)[id % 4]);

  let x = 12;
  let lastFlag = 0;
  for (const [i, word] of words.entries()) {
    const y = start + heights[i];
    const nextY = start + heights[i + 1];
    const prize = parts[i].endsWith('*');
    const v = (id * 7 + i * 5 + Math.floor(id / 7)) % 3;
    const span = 24 + v * 2;
    const mid = x + span / 2;
    const end = x + span;
    const reward = (at: number, above: number) => {
      if (prize) objects.push(gem(at, above));
      else if (v === 0) power(at, above, i % 2 ? 'heart' : 'magnet');
      else objects.push(...coinLine(at - 1, above, 3));
    };
    const arc = (at: number, above: number) => objects.push(...coinArc(at - 3, above, 7, 2));
    if (word in courses) {
      const distance = channel(level, x + 5, y, word, prize, v);
      floor(x, y, 5);
      floor(x + 5 + distance, y, 8);
      objects.push(...coinLine(x + 6 + distance, y - 1, 5));
      x += distance + 13;
    } else if (word === 'baron') {
      level.hasBoss = true;
      level.bossPhase = chapter < 10 ? 1 : chapter < 20 ? 2 : 3;
      floor(x, y, 49);
      objects.push({ t: 'checkpoint', x: x + 3, y }, { t: 'boss', x: x + 25, y: y - 3 },
        { t: 'gate', id: 'escape', x: x + 39, y: 0, w: 2, h: y });
      plank(x + 15, y - 4, 5);
      plank(x + 30, y - 4, 5);
      power(x + 8, y - 1, 'shield');
      power(x + 32, y - 5, 'heart');
      objects.push(...coinLine(x + 41, y - 1, 6));
      x += 49;
    } else {
      // Most sections have one uninterrupted low road. Broken banks and
      // elevation changes own their floor instead of covering a hidden pit.
      if (!['brook', 'isles', 'rise', 'slide', 'crest', 'raft', 'ferry'].includes(word)) floor(x, y, span);
      switch (word) {
        case 'brook': {
          const gap = 3 + v;
          floor(x, y, 10);
          floor(x + 10 + gap, y, span - 10 - gap);
          plank(x + 5, y - 4, 4);
          plank(mid, y - 7, 5);
          reward(mid + 2, y - 8);
          arc(mid, y - 2);
          enemy(end - 5, y, 'slug');
          break;
        }
        case 'isles':
          floor(x, y, 6);
          floor(x + 9, y - v, 5);
          floor(end - 7, y, 7);
          plank(mid - 3, y - 5 - v, 5);
          reward(mid, y - 6 - v);
          arc(x + 7, y - 2 - v);
          arc(end - 9, y - 2);
          if (chapter >= 7) enemy(end - 4, y, 'hopper', 1);
          break;
        case 'rise':
          floor(x, y, 7 + v);
          floor(x + 7 + v, y - 2, 8);
          floor(x + 15 + v, nextY, span - 15 - v);
          plank(x + 8, y - 6, 5);
          reward(x + 10, y - 8);
          arc(x + 7, y - 3);
          arc(end - 9, nextY - 1);
          enemy(end - 4, nextY, 'ant', 1);
          break;
        case 'slide':
          floor(x, y, 6);
          floor(x + 6, y + 3, 9 + v);
          floor(x + 15 + v, nextY, span - 15 - v);
          plank(mid, y - 1, 5);
          reward(mid + 2, y - 3);
          objects.push(...coinLine(x + 7, y + 2, 6), ...coinLine(end - 8, nextY - 1, 6));
          enemy(end - 5, nextY, 'hopper');
          break;
        case 'crest':
          floor(x, y, 6);
          floor(x + 6, y - 3, 4);
          floor(x + 10, y - 6, span - 18);
          floor(end - 8, y, 8);
          spring(x + 4, y);
          arc(mid, y - 7);
          reward(mid + 1, y - 11);
          enemy(end - 5, y, 'plant', 0);
          break;
        case 'bough':
          plank(x + 3, y - 3, 5);
          plank(x + 9, y - 6, 5);
          plank(end - 10, y - 4, 6);
          enemy(x + 9, y, 'plant', 0);
          enemy(end - 6, y, 'ant');
          reward(x + 11, y - 8);
          objects.push(...coinLine(x + 2, y - 4, 6), ...coinLine(end - 10, y - 5, 6));
          break;
        case 'spring':
          spring(x + 6, y);
          plank(x + 9, y - 8 - v, 6);
          plank(end - 7, y - 5, 4);
          objects.push(...coinLine(x + 2, y - 1, 3), ...coinArc(x + 6, y - 8, 5, 3));
          reward(x + 12, y - 10 - v);
          enemy(mid + 3, y, 'hopper');
          break;
        case 'raft':
          floor(x, y, 5);
          floor(end - 5, y, 5);
          crack(x + 7, y - 1, 4);
          crack(mid, y - 3, 5);
          crack(end - 8, y - 1, 4);
          reward(mid, y - 6);
          arc(x + 6, y - 2);
          arc(end - 6, y - 2);
          break;
        case 'ferry':
          floor(x, y, 6);
          floor(end - 6, y, 6);
          objects.push({ t: 'mover', x: x + 6, y, w: 6, axis: 'x', dist: span - 13, speed: 54 + 6 * v });
          plank(x + 2, y - 4, 5);
          crack(mid - 3, y - 6, 5);
          crack(mid + 3, y - 6, 5);
          plank(end - 7, y - 4, 5);
          objects.push(...coinLine(x + 6, y - 1, span - 12, 1));
          reward(mid, y - 8);
          break;
        case 'mine':
        case 'cave': {
          const long = word === 'cave';
          const roof = y - (long ? 5 : 6 + v);
          terrain.push(T(x + 6, roof, span - 12, 2, 'stone'));
          plank(x + 2, y - 3, 4);
          reward(mid, long ? y - 1 : roof - 2);
          objects.push(...coinLine(x + 7, roof - 1, 5), ...coinLine(end - 11, roof - 1, 4));
          enemy(mid - 3, y, long ? 'crawler' : 'slug', 2);
          if (long) enemy(end - 9, roof, 'gator', 1);
          else enemy(end - 8, roof - 2, 'bee', 2);
          break;
        }
        case 'lift':
          objects.push({ t: 'mover', x: x + 7, y: y - 1, w: 5, axis: 'y', dist: -6 - v, speed: 44 + v * 5 });
          plank(mid, y - 9, 6);
          plank(end - 6, y - 5, 4);
          enemy(mid + 2, y, 'crawler');
          reward(mid + 2, y - 10);
          objects.push(...coinLine(mid, y - 6, 5), ...coinLine(end - 7, y - 1, 6));
          break;
        case 'draft':
          objects.push({ t: 'updraft', x: x + 5, y: y - 11, w: 4, h: 11 },
            { t: 'windCrystal', x: x + 7, y: y - 7 });
          plank(mid, y - 9 - v, 5);
          enemy(end - 5, y - 6, 'bee', 2);
          reward(mid + 2, y - 11 - v);
          objects.push(...coinArc(x + 7, y - 9, 5, 3), ...coinLine(end - 9, y - 1, 7));
          break;
        case 'steam':
        case 'bolt': {
          const steam = word === 'steam';
          if (i === 0 || i % 3 === 1) power(x + 2, y - 1, 'stormcoat');
          for (const at of [x + 8, end - 7]) {
            objects.push(steam ? { t: 'steam', x: at, y, period: 2600 + 200 * v, phase: at % 3 }
              : { t: 'lightning', x: at, y, w: 2, period: 3300 - v * 130, phase: at % 4 });
          }
          plank(x + 5, y - 4, 5);
          plank(mid - 1, y - 7, 4);
          plank(end - 9, y - 4, 5);
          reward(mid, y - 8);
          objects.push(...coinLine(x + 5, y - 5, 5), ...coinLine(end - 9, y - 5, 5));
          break;
        }
        case 'drums':
          objects.push({ t: 'barrelSpawner', x: end - 4, y, dir: -1, interval: 3000 - 150 * v,
            variant: (['standard', 'fast', 'bouncing'] as const)[v] });
          plank(x + 5, y - 4, 5);
          plank(mid + 2, y - 5 - v, 5);
          reward(mid + 4, y - 7 - v);
          objects.push(...coinLine(x + 1, y - 1, 6), ...coinLine(mid - 2, y - 2, 7));
          break;
        case 'belt':
          objects.push({ t: 'conveyor', x: mid, y, w: span - 6, dir: v === 0 ? -1 : 1, speed: 58 + v * 12 });
          plank(mid - 2, y - 4, 5);
          reward(mid, y - 6);
          objects.push(...coinLine(x + 3, y - 1, 7), ...coinLine(end - 9, y - 1, 6));
          enemy(mid, y, 'ant', 3);
          break;
        case 'thorns':
          for (const at of [x + 6, mid + 1, end - 5]) objects.push({ t: 'spikes', x: at, y, w: 2 });
          plank(x + 5, y - 4, 4);
          plank(mid - 1, y - 5 - v, 5);
          crack(end - 6, y - 3, 4);
          reward(mid + 1, y - 7 - v);
          arc(x + 6, y - 2);
          arc(end - 5, y - 2);
          break;
        case 'lock':
        case 'cellar': {
          const high = word === 'lock';
          const link = 'lantern-' + i;
          const lamp = end - 10;
          plank(x + 4, y - 3, 5);
          plank(lamp - 4, y - 6, 8);
          objects.push({ t: 'switch', x: lamp, y: high ? y - 6 : y, id: link },
            { t: 'gate', x: end - 5, y: 0, w: 2, h: y, id: link });
          if (high) objects.push({ t: 'ladder', x: lamp - 2, y: y - 6, h: 6 });
          else enemy(x + 7, y, 'slug');
          reward(lamp + 2, high ? y - 9 : y - 7);
          objects.push(...coinLine(x + 3, high ? y - 4 : y - 1, 6), ...coinLine(lamp - 3, high ? y - 7 : y - 1, 3));
          break;
        }
        case 'guard':
          power(x + 5, y - 1, 'nova');
          enemy(x + 10, y, 'gator');
          enemy(mid + 3, y, 'crawler');
          plank(x + 7, y - 4, 6);
          plank(mid + 3, y - 7, 5);
          reward(mid + 5, y - 9);
          objects.push(...coinLine(x + 6, y - 5, 7), ...coinLine(end - 6, y - 1, 5));
          break;
        case 'talon':
          enemy(mid, y - 7, v === 0 ? 'drake' : v === 1 ? 'diver' : 'bird', 3);
          enemy(end - 5, y, 'hopper');
          plank(x + 4, y - 4, 5);
          plank(mid - 1, y - 6, 6);
          reward(mid + 2, y - 8);
          objects.push(...coinLine(x + 3, y - 1, 7), ...coinLine(end - 8, y - 2, 5));
          break;
        default: throw new Error(`Unknown trail section "${word}" in ${level.name}`);
      }
      x = end;
    }
    // A protected bank between sets also gives a safe place to put down
    // the handheld. Never put the flag on a moving or temporary surface.
    if (i + 1 < parts.length && words[i + 1] !== 'baron' && (x - lastFlag >= 65 || i + 2 === parts.length && !lastFlag)) {
      floor(x, nextY, 10);
      objects.push({ t: 'checkpoint', x: x + 4, y: nextY }, ...coinLine(x + 6, nextY - 1, 3));
      lastFlag = x;
      x += 10;
    }
  }
  const y = start + heights[parts.length];
  level.width = x + 12;
  floor(x, y, 12);
  objects.push(...coinLine(x + 1, y - 1, 4), { t: 'exit', x: x + 8, y });
  const gates = objects.filter(o => o.t === 'switch').length;
  level.parTime = Math.ceil(level.width * 0.16 + gates * 4 + (level.hasBoss ? 70 : 0) + 5);
}

// Ascents use staggered ladders, descents have alternating open ends.
// Post offices have two stairwells and open galleries. Collect the letters
// in any order and take the shortcuts down to the ground-floor door.
function tower(level: NativeStage, rows: string[]) {
  const { objects, terrain, route, id } = level;
  const post = route === 'post';
  const down = route === 'descent';
  const width = (post ? 48 : 33) + (id % 6) * 2;
  const pitch = 8 + (Math.floor(id / 4) % 3);
  const floors = rows.length;
  const bottom = 8 + floors * pitch;
  const start = down ? 8 : bottom;
  level.width = width;
  level.height = bottom + 4;
  level.spawn.y = start;
  for (let index = 0; index <= floors; ++index) {
    const y = start + (down ? index : -index) * pitch;
    const row = rows[index] ?? '';
    const name = row.replace('*', '');
    const right = index % 2 === 0;
    const starred = row.endsWith('*');
    const v = (id + index * 7) % 5;
    const side = 5 + v;
    const far = right ? width - 1 - side : side;
    const near = right ? 5 : width - 6;
    const middle = Math.floor(width / 2) + v - 2;
    const last = index === floors;
    const gap = name === 'gap' || post && index > 0 && !last;
    const left = down && !last && !right ? 4 : 0;
    const end = down && !last && right ? width - 4 : width;
    if (gap && !down) {
      terrain.push(T(0, y, middle - 2, 1), T(middle + 2, y, width - middle - 2, 1));
      if (!post) objects.push({ t: 'fallingPlatform', x: middle, y, w: 4 });
    } else {
      terrain.push(T(left, y, end - left, y === bottom ? 4 : 1));
    }
    if (last) {
      if (!post) {
        objects.push({ t: 'exit', x: far, y }, ...coinLine(middle - 4, y - 1, 9));
      } else {
        objects.push({ t: 'powerup', kind: 'life', x: middle, y: y - 1 });
      }
      break;
    }
    if (!down) {
      objects.push({ t: 'ladder', x: far, y: y - pitch, h: pitch });
      if (post) objects.push({ t: 'ladder', x: right ? 6 + v : width - 7 - v, y: y - pitch, h: pitch });
    }
    if (post && index === 0) objects.push({ t: 'exit', x: width - 4, y });
    if (index === Math.floor(floors / 2) || !post && index === floors - 2) {
      // The previous ladder can emerge up to four tiles from the end
      // of the deck. Place flags ahead of a climbing player, on the
      // way to the next ladder. Keep descent flags at the drop itself.
      objects.push({ t: 'checkpoint', x: down ? near : right ? 10 : width - 11, y });
    }
    const ledge = right ? middle - 8 : middle + 4;
    terrain.push(T(ledge, y - 3 - v % 2, 5, 1, 'wood'));
    if (starred) {
      objects.push(gem(ledge + 2, y - 5 - v % 2));
      // These are native pickups, with a normal persistent switch key.
      if (post) objects.push({ t: 'switch', id: 'letter-' + index, x: far + (right ? -3 : 3), y });
    }
    const line = [...coinLine(middle - 9, y - 1, 4), ...coinLine(middle + 5, y - 1, 4)];
    objects.push(...line.filter(p => !objects.some(f => f.t === 'checkpoint' && f.y === y && Math.abs(f.x - p.x) <= 1)));
    if (gap) objects.push(...coinArc(middle - 2, y - 2, 5, 2));
    if (index === 0 || index === floors - 3) objects.push({ t: 'powerup', kind: 'shield', x: near + (right ? 3 : -3), y: y - 2 });
    const at = post && gap ? middle + (right ? 7 : -7) : middle;
    switch (name) {
      case 'ant': case 'bird': case 'hopper': case 'wisp': case 'bee': case 'plant':
      case 'drake': case 'guard': case 'hive': case 'slug': {
        const kind = name === 'hive' ? 'stormbee' : name === 'guard' ? 'gator' : name;
        const air = ['bee', 'bird', 'wisp', 'drake', 'stormbee'].includes(kind);
        objects.push({ t: 'enemy', kind, x: at, y: y - (air ? 4 : 0), patrol: 3, amp: 14 });
        break;
      }
      case 'roll': case 'rush': case 'iron': case 'bounce':
        objects.push({ t: 'barrelSpawner', x: far + (right ? -4 : 4), y, dir: right ? -1 : 1,
          variant: name === 'rush' ? 'fast' : name === 'iron' ? 'armored' : name === 'bounce' ? 'bouncing' : 'standard',
          interval: 2950 + 125 * v, phase: 350 * v });
        break;
      case 'belt':
        objects.push({ t: 'conveyor', x: at, y, w: post ? 8 : 12, dir: v % 2 ? -1 : 1, speed: 64 });
        break;
      case 'steam':
        objects.push({ t: 'steam', x: at, y, period: 2700, phase: v / 2 });
        break;
      case 'bolt':
        objects.push({ t: 'lightning', x: at, y, w: 2, period: 3200, phase: v / 2 });
        break;
      case 'thorn':
        objects.push({ t: 'spikes', x: at, y, w: 3 });
        break;
      case 'calm': case 'gap':
        objects.push({ t: 'powerup', kind: 'heart', x: far + (right ? -1 : 1), y: y - 3 });
        break;
      default: throw new Error(`Unknown floor "${name}" in ${level.name}`);
    }
  }
  level.parTime = Math.ceil(rows.length * (post ? 11 : down ? 4.6 : 6.5));
}

// Route the original acorn lines through the gaps. Several old arcs crossed
// a pillar. Space the dots along a curve which is level at each gate, leaving
// one tile clear around gems, boosts and the edges of each current.
function flightPickups(stage: NativeStage) {
  for (const z of stage.objects) {
    if (z.t !== 'flight') continue;
    const picks = stage.objects.filter(o => o.x >= z.x && o.x < z.x + z.w && o.y >= z.y && o.y < z.y + z.h);
    const path = z.gates.map(g => ({ x: z.x + g.at, y: z.y + g.gap }));
    const heightAt = (x: number) => {
      const right = path.findIndex(p => p.x >= x);
      if (right < 0) return path[path.length - 1].y;
      if (right === 0) return path[0].y;
      const a = path[right - 1], b = path[right];
      const ratio = Math.max(0, Math.min(1, (x - a.x - 1.5) / (b.x - a.x - 3)));
      return Math.round((a.y + (b.y - a.y) * ratio * ratio * (3 - 2 * ratio)) * 4) / 4;
    };
    const reserved = picks.filter(o => o.t === 'gem' || o.t === 'powerup');
    for (const o of reserved)
      if (path.some(g => Math.abs(o.x + .5 - g.x) < 1.4)) o.y = heightAt(o.x + .5) - .5;
    const line = picks.filter(o => o.t === 'coin' || o.t === 'windCrystal').sort((a, b) => a.x - b.x);
    const slots = Array.from({ length: z.w - 2 }, (_, i) => z.x + i + 1)
      .filter(x => reserved.every(o => Math.abs(o.x - x) >= 1.2) &&
        z.gates.every(g => Math.abs(z.x + g.at - x - .5) >= 1.4 || (g.amp ?? 0) <= g.size / 2 - .5));
    if (slots.length < line.length) throw new Error('Crowded flight path in ' + stage.name);
    for (const [i, o] of line.entries()) {
      const x = slots[Math.floor((i + .5) * slots.length / line.length)];
      o.x = x;
      o.y = heightAt(x + .5) - .5;
    }
  }
}

function firstChapter(): NativeStage[] {
  return MAIN_LEVELS.map(level => {
    const ids = objectIds(level);
    const stage: NativeStage = {
      ...level, chapter: 1, district: WORLD_NAMES[level.world],
      route: [2, 5, 8].includes(level.id) ? 'climb' : 'trail',
      terrain: [...level.terrain],
      // Pin the three already-shipped sets of pickup, flag and enemy IDs
      // to the same objects, including ones moved for readability below.
      objects: level.objects.map((o, i) => level.id <= 3 ? { ...o, persistentId: ids[i] } : { ...o }),
    };
    // Preserve the shipped Bridge landing and add footing under the
    // otherwise suspended ladder ends in the two taller towers.
    if (level.id === 2) stage.terrain.push(T(14, 44, 5, 2));
    if (level.id === 2 || level.id === 5 || level.id === 8) {
      for (const f of stage.objects) if (f.t === 'checkpoint') {
        if (level.id === 2) f.x = 24;
        if (level.id === 5 && f.y === 28) f.x = 7;
        if (level.id === 8) f.x = f.y === 12 ? 11 : 7;
      }
    }
    if (level.id === 3) stage.objects = stage.objects.map(o => o.t === 'checkpoint' ? { ...o, x: 88 } : o);
    if (level.id === 5) {
      // Leave room to jump off the upper ladder beside the narrow shelf.
      stage.terrain = stage.terrain.map(t => t.x === 25 && t.y === 17 ? { ...t, w: 5 } : t);
      stage.terrain.push(T(16, 28, 4, 2), T(16, 52, 2, 2), T(34, 52, 2, 2));
      // Run the lift between the decks, clear of the overhead metal.
      stage.objects = stage.objects.map(o => o.t === 'mover' ? { ...o, x: 18.5, y: 58, w: 2, dist: -6 } : o);
    }
    if (level.id === 6) {
      // Old arcade platforms crossed the automatic wind lanes. Keep both
      // banks flush with the current, including at the lowest approach.
      stage.terrain = stage.terrain.filter(t => t.x !== 44 && t.x !== 120).map(t => {
        if (t.x === 72 && t.y === 17) return { ...t, x: 74, w: 18 };
        if (t.x === 96 && t.y === 20) return { ...t, w: 12 };
        return t;
      });
      stage.terrain.push(T(138, 18, 2, 8, 'metal'));
      stage.objects = stage.objects.map(o => {
        if (o.t === 'enemy' && o.kind === 'ant') return { ...o, x: 35, y: 17, patrol: 2 };
        if (o.t === 'enemy' && o.kind === 'gator') return { ...o, x: 89, patrol: 2 };
        if (o.t === 'powerup' && o.kind === 'heart') return { ...o, x: 146 };
        if (o.t === 'powerup' && o.kind === 'shield') return { ...o, x: 148 };
        if (o.t === 'enemy' && o.kind === 'plant') return { ...o, x: 106 };
        if (o.t === 'barrelSpawner' && o.x === 60) return { ...o, x: 76, y: 17 };
        if (o.t === 'mover' && o.axis === 'y') return { ...o, x: 94, y: 19, dist: -4 };
        if (o.t === 'mover' && o.axis === 'x') return { ...o, x: 157, y: 15 };
        if (o.t === 'switch') return { ...o, x: 140, y: 18 };
        if (o.t === 'gate') return { ...o, x: 144, y: 0, h: 18 };
        return o;
      });
    }
    if (level.id === 7) {
      stage.terrain = stage.terrain.filter(t => t.style !== 'wood' || ![30, 105, 146].includes(t.x));
      // Keep warning columns between the posts, where they can be seen
      // and avoided. Start the first wisp clear of the second opening.
      const strikes = new Map([[30, 31], [66, 62], [100, 96], [158, 153]]);
      stage.objects = stage.objects.map(o => {
        if (o.t === 'lightning') return { ...o, x: strikes.get(o.x) ?? o.x };
        if (o.t === 'enemy' && o.kind === 'wisp' && o.x === 34) return { ...o, x: 32 };
        return o;
      });
    }
    if (level.id === 8) {
      stage.terrain.push(T(18, 60, 2, 2), T(16, 28, 2, 2), T(38, 60, 6, 2), T(40, 44, 4, 2), T(40, 20, 4, 2));
      // Leave a landing *before* the door. A high exit from the last gate
      // used to carry Pip past it, with no way to walk back into the wind.
      stage.objects = stage.objects.map(o => {
        if (o.t === 'mover' && o.axis === 'y') return { ...o, x: 19.5, y: 34, w: 3, dist: -6 };
        if (o.t === 'flight') return { ...o, w: 28 };
        return o;
      });
    }
    if (level.id === 21) {
      // Close the head-high slit beneath the flying shortcut. The lower
      // path still has its original ceiling and the full acorn line.
      stage.terrain = stage.terrain.map(t => t.x === 41 && t.y === 14 ? { ...t, y: 13, h: 2 } : t);
    }
    if (level.id === 9) {
      stage.bossPhase = 1;
      stage.delivery = { parcel: 'Rescued Sky Seeds', recipient: 'The canopy', arrival: 'The mailbag burst! Help Pip find the mail.' };
      stage.terrain = stage.terrain.filter(t => ![26, 36, 176].includes(t.x)).map(t =>
        t.x === 160 && t.y === 14 ? T(160, 14, 4, 1, 'wood') : t);
      stage.terrain.push(T(60, 20, 2, 10, 'metal'));
      stage.objects.push({ t: 'powerup', x: 145, y: 19, kind: 'heart' });
      // The final tunnel is one way. Keep it closed until Pip wins the fight.
      stage.objects = stage.objects.map(o => {
        if (o.t === 'gate' && o.id === 'escape') return { ...o, y: 0, h: 20 };
        if (o.t === 'flight' && o.x === 168) return { ...o, h: 11 };
        if (o.t === 'gem' && o.x === 58) return { ...o, y: 17 };
        if (o.t === 'powerup' && o.kind === 'magnet') return { ...o, x: 146, y: 16 };
        if (o.t === 'powerup' && o.kind === 'nova') return { ...o, x: 122 };
        return o;
      });
    }
    flightPickups(stage);
    const taken = new Set<string>();
    const fixed = stage.objects.filter(o => o.t === 'gem' || o.t === 'powerup' || o.t === 'windCrystal');
    stage.objects = stage.objects.filter(o => {
      if (o.t !== 'coin') return true;
      if (stage.objects.some(p => (p.t === 'checkpoint' || p.t === 'exit') &&
        Math.abs(p.x - o.x) < 1.5 && p.y > o.y && p.y - o.y < 3)) o.y -= 1.5;
      const key = o.x + ',' + o.y;
      if (taken.has(key) || fixed.some(p => p.x === o.x && p.y === o.y)) return false;
      if (stage.objects.some(g => g.t === 'gate' && Math.abs(g.x - o.x) < g.w / 2 + .4 &&
        o.y + .5 > g.y && o.y < g.y + g.h)) return false;
      taken.add(key);
      return true;
    });
    return stage;
  });
}

export const TEKKO_STAGES: NativeStage[] = [
  ...firstChapter(),
  ...ATLAS.flatMap((entry, page) => entry.districts.flatMap(([district, theme, ...routes], region) =>
    routes.map((route, slot) => {
      const stage = stageFor(route, page + 2, district, theme);
      if (region === 2 && slot === 3) stage.delivery = entry.delivery;
      return stage;
    }))),
];
