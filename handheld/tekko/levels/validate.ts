import assert from 'node:assert/strict';
import { resident } from './residents';
import { objectIds } from '../../../src/game/data/objectIds';
import { MAIN_LEVELS } from '../../../src/game/data/levels';
import { CHAPTERS, TEKKO_STAGES, type NativeStage } from './routes';

export const STAGES_PER_CHAPTER = 12;

export function validateStages(stages: readonly NativeStage[] = TEKKO_STAGES) {
  assert.equal(stages.length, CHAPTERS.length * STAGES_PER_CHAPTER);
  assert(stages.length >= 240, 'Incomplete campaign');
  assert.deepEqual(stages.slice(0, 12).map(s => s.id), [1, 2, 3, 19, 4, 5, 6, 20, 7, 8, 21, 9]);
  assert.equal(new Set(stages.map(s => s.id)).size, stages.length, 'Duplicate save ID');
  assert.equal(new Set(stages.map(s => s.name)).size, stages.length, 'Duplicate title');
  const designs = new Set<string>();
  for (const [index, level] of stages.entries()) {
    const { name, terrain, objects, width, height, spawn } = level;
    const check = (value: boolean, message: string) => assert(value, name + ' / ' + message);
    const ids = objectIds(level);
    check(new Set(ids).size === ids.length && !ids.includes(0), 'invalid object IDs');
    if (index < 3) assert.deepEqual(ids, objectIds(MAIN_LEVELS[index]), name + ' / legacy save IDs changed');
    check(level.chapter === Math.floor(index / STAGES_PER_CHAPTER) + 1, 'wrong chapter');
    check(width > 0 && height > 0 && level.parTime > 0, 'invalid bounds or par');
    check(name.length <= 24 && level.district.length <= 18 && level.intro.length <= 96, 'menu label too long');
    if ((index + 1) % STAGES_PER_CHAPTER === 0) check(!!level.delivery, 'missing chapter delivery');
    if (level.delivery) {
      const { parcel, recipient, arrival } = level.delivery;
      check(parcel.length + recipient.length <= 42 && arrival.length <= 51, 'delivery label too long');
    }
    check(objects.filter(o => o.t === 'gem').length === 3, 'needs three gems');
    check(objects.filter(o => o.t === 'exit').length === 1, 'needs one door');
    check(objects.filter(o => o.t === 'boss').length === Number(!!level.hasBoss), 'boss mismatch');
    check(objects.some(o => o.t === 'checkpoint'), 'missing checkpoint');
    if (level.route === 'post') check(objects.filter(o => o.t === 'switch').length === 3, 'needs three letters');
    const solid = terrain.filter(t => !t.decor);
    const support = (x: number, y: number) => solid.some(t => t.y === y && x + .5 >= t.x && x + .5 < t.x + t.w);
    const buried = (x: number, y: number) => solid.some(t => t.style !== 'wood' && x + .5 > t.x && x + .5 < t.x + t.w && y > t.y && y < t.y + t.h);
    check(support(spawn.x, spawn.y), 'unsupported spawn');
    if (level.delivery) {
      const { greeting } = resident(level.delivery.recipient);
      check(greeting.length <= 14, 'greeting too long');
      const door = objects.find(o => o.t === 'exit')!;
      const side = door.x < width/2 ? -1 : 1;
      check(support(door.x + 2*side, door.y), 'unsupported recipient');
    }
    for (const t of terrain) check(t.x >= 0 && t.y >= 0 && t.w > 0 && t.h > 0 && t.x + t.w <= width && t.y + t.h <= height, 'terrain outside level');
    const occupied = new Set<string>();
    for (const o of objects) {
      const location = o.t + ' at ' + o.x + ', ' + o.y;
      check(o.x >= 0 && o.x < width && o.y >= 0 && o.y <= height, location + ' outside level');
      if (o.t === 'exit' || o.t === 'checkpoint' || o.t === 'ladder') {
        check(support(o.x, o.y) && !buried(o.x, o.y - 1), location + ' needs a clear landing');
        if (o.t === 'ladder') {
          check(support(o.x, o.y + o.h), location + ' has no footing');
          const radius = 7 / level.tile;
          check(!solid.some(t => t.style !== 'wood' && t.y > o.y && t.y < o.y + o.h &&
            t.x < o.x + .5 + radius && t.x + t.w > o.x + .5 - radius), location + ' has blocked rungs');
        }
        if (o.t === 'exit') check(!objects.some(z => z.t === 'flight' && z.x + z.w > o.x), 'wind blows past door');
        if (o.t === 'checkpoint') check(!objects.some(h => ['enemy', 'spikes', 'steam', 'lightning', 'barrelSpawner'].includes(h.t) &&
          Math.abs(h.x-o.x) < 2 && Math.abs(h.y-o.y) < 2), location + ' unsafe respawn');
      }
      if (['barrelSpawner', 'steam', 'spring', 'spikes', 'switch'].includes(o.t) ||
          o.t === 'enemy' && ['gator','ant','slug','hopper','crawler','plant'].includes(o.kind))
        check(support(o.x, o.y), location + ' has no support');
      if (o.t === 'steam' || o.t === 'lightning') check(o.period > 1500, location + ' needs a safe interval');
      if (o.t === 'mover') {
        check(Math.abs(o.dist) > 0 && o.speed > 0 && o.w > 0, location + ' invalid travel');
        if (o.axis === 'y') {
          const top = o.y + Math.min(0, o.dist) - 24 / level.tile;
          const bottom = o.y + Math.max(0, o.dist);
          check(!solid.some(t => t.style !== 'wood' && t.x < o.x + .5 + o.w / 2 && t.x + t.w > o.x + .5 - o.w / 2 &&
            t.y < bottom && t.y + t.h > top), location + ' lift passes through a deck');
        }
      }
      if (o.t === 'gate') {
        check(o.id === 'escape' && !!level.hasBoss || objects.some(s => s.t === 'switch' && s.id === o.id), location + ' has no key');
        const key = objects.find(s => s.t === 'switch' && s.id === o.id);
        if (key) check(!objects.some(z => z.t === 'flight' && key.x < z.x + z.w && z.x + z.w < o.x),
          location + ' strands its key behind one-way wind');
      }
      if (o.t === 'flight') {
        const right = o.x + o.w, bottom = o.y + o.h;
        check(right <= width && bottom <= height, location + ' outside level');
        check(!solid.some(t => t.x < right && t.x + t.w > o.x && t.y < bottom && t.y + t.h > o.y),
          location + ' passes through terrain');
        check(solid.some(t => t.x <= right && t.x + t.w > right && t.y >= o.y && t.y <= bottom + 2),
          location + ' has no landing');
        check(!objects.some(g => g.t === 'gate' && g.x + .5 - g.w/2 < right && g.x + .5 + g.w/2 > o.x &&
          g.y < bottom && g.y + g.h > o.y), location + ' passes through a locked gate');
        check(!objects.some(h => h.t === 'lightning' && h.y > o.y && h.y - 96 / level.tile < bottom &&
          o.gates.some(g => Math.abs(h.x + h.w/2 - o.x - g.at) < h.w/2 + 13 / level.tile)),
        location + ' has lightning inside a pillar');
        for (const p of objects) {
          if (!['coin', 'gem', 'powerup', 'windCrystal'].includes(p.t) ||
              p.x < o.x || p.x >= right || p.y < o.y || p.y >= bottom) continue;
          check(!o.gates.some(g => Math.abs(p.x + .5 - o.x - g.at) < 1.4 &&
            Math.abs(p.y + .5 - o.y - g.gap) + .5 + (g.amp ?? 0) > g.size / 2 + .001),
          location + ' has a pickup inside a pillar');
        }
      }
      if (['gem', 'coin', 'windCrystal', 'powerup'].includes(o.t)) {
        check(!buried(o.x, o.y + .5), location + ' inside solid terrain');
        const key = o.x + ',' + o.y;
        check(!occupied.has(key), location + ' overlaps another pickup');
        check(!objects.some(g => g.t === 'gate' && Math.abs(g.x-o.x) < g.w/2+.4 && o.y+.5 > g.y && o.y < g.y+g.h),
          location + ' inside closed gate');
        occupied.add(key);
      }
    }
    // Changing pickups, enemy type or timeline alone should not count
    // as an extra level. Require a distinct playable platform layout.
    const geometry = JSON.stringify(solid.map(t => [t.x,t.y,t.w,t.h,t.style === 'wood']).sort());
    check(!designs.has(geometry), 'repeated course');
    designs.add(geometry);
  }
}
