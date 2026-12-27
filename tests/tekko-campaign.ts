import assert from 'node:assert/strict';
import { CHAPTERS, TEKKO_STAGES as stages, type NativeStage } from '../handheld/tekko/levels/routes';
import { resident, residentSheet } from '../handheld/tekko/levels/residents';
import { STAGES_PER_CHAPTER, validateStages } from '../handheld/tekko/levels/validate';

validateStages();
assert.equal(CHAPTERS.length, 20);
const stops = stages.filter(s => s.delivery);
assert.equal(stops.length, 23);
const cast = residentSheet();
const names = new Set(stops.map(s => s.delivery!.recipient));
assert.equal(names.size * 3, cast.frames);
assert(cast.frames * cast.size <= 2048);
assert.equal(cast.pixels.length, 8 + cast.frames * cast.size * cast.size * 4);
for (const name of names) {
  const { first } = resident(name);
  const poses = new Set<string>();
  for (let pose = 0; pose < 3; ++pose) {
    const rows = Array.from({ length: cast.size }, (_, y) => {
      const offset = 8 + (y * cast.frames + first + pose) * cast.size * 4;
      return cast.pixels.subarray(offset, offset + cast.size * 4);
    });
    const pixels = Buffer.concat(rows);
    assert(pixels.some(Boolean), name + ' has a blank frame');
    poses.add(pixels.toString('base64'));
  }
  assert.equal(poses.size, 3, name + ' is missing an animation');
}
assert.deepEqual(stages.slice(STAGES_PER_CHAPTER).map(s => s.id),
  Array.from({ length: 228 }, (_, i) => i + 22), 'Stage order and save IDs must remain stable');
assert.deepEqual(stages.filter(s => s.hasBoss).map(s => s.chapter), [1, 5, 10, 15, 20]);
assert.equal(stages.filter(s => s.route === 'post').length, 20);
for (let page = 0; page < CHAPTERS.length; ++page) {
  const routes = stages.slice(page * STAGES_PER_CHAPTER, (page + 1) * STAGES_PER_CHAPTER);
  assert.equal(new Set(routes.map(s => s.district)).size, 3);
  assert(new Set(routes.map(s => s.theme)).size >= 2);
  for (const district of new Set(routes.map(s => s.district))) assert.equal(routes.filter(s => s.district === district).length, 4);
  assert(routes.some(s => s.objects.some(o => o.t === 'flight')));
}

function reject(id: number, edit: (stage: NativeStage) => void, message: RegExp) {
  const sample = [...stages];
  const index = stages.findIndex(s => s.id === id);
  assert(index >= 0);
  const bad = structuredClone(stages[index]);
  edit(bad);
  sample[index] = bad;
  assert.throws(() => validateStages(sample), message);
}
reject(22, s => s.id = 1, /Duplicate save ID/);
reject(3, s => s.objects[0].persistentId = 119, /legacy save IDs/);
reject(5, s => s.terrain.find(t => t.x === 25 && t.y === 17)!.w++, /blocked rungs/);
reject(7, s => s.objects.find(o => o.t === 'lightning')!.x = 29, /lightning inside a pillar/);
reject(8, s => s.objects.find(o => o.t === 'mover' && o.axis === 'y')!.x = 30, /lift passes through a deck/);
reject(22, s => s.objects = s.objects.filter(o => o.t !== 'checkpoint'), /missing checkpoint/);
reject(22, s => s.spawn.y -= 1, /unsupported spawn/);
reject(22, s => s.objects.push({ t: 'coin', x: s.spawn.x, y: s.spawn.y }), /inside solid terrain/);
reject(22, s => s.objects.push({ ...s.objects.find(o => o.t === 'coin')! }), /overlaps another pickup/);
reject(29, s => s.objects = s.objects.filter(o => o.t !== 'switch'), /has no key/);
const post = stages.find(s => s.route === 'post')!;
reject(post.id, s => s.objects = s.objects.filter(o => o.t !== 'switch'), /needs three letters/);
reject(23, s => Object.assign(s, stages[12], { id: s.id, name: s.name }), /repeated course/);
console.log('Tekko chapter, save identity and invalid route checks passed');
