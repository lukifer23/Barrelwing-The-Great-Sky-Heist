import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';
import type { SprintClass } from '../src/game/data/sprint';
import { SprintRun } from '../src/game/data/sprint/run';

interface Replay {
  seed: number;
  category: SprintClass;
  trace: ({ flap: boolean } & Pick<SprintRun, 'tick' | 'rawY' | 'rawVelocity' | 'rawDistance' | 'score' | 'acornScore' | 'hearts' | 'passes'>)[];
}

const file = process.argv[2] ?? 'artifacts/gba-emulator/replay.json';
const recordings = JSON.parse(readFileSync(file, 'utf8')) as Replay[];
for (const { seed, category, trace } of recordings) {
  const run = new SprintRun(seed, category);
  assert.ok(trace.length > 0);
  for (const { flap, ...frame } of trace) {
    run.step(flap);
    for (const key of Object.keys(frame) as (keyof typeof frame)[]) {
      assert.equal(run[key], frame[key], `${category} seed ${seed}, frame ${frame.tick}, ${key}`);
    }
  }
  assert.equal(run.hearts, 0);
  assert.ok(run.passes >= 30);
  console.log(`${category} seed ${seed}: ${run.tick} exact frames, ${run.passes} gates, ${run.acornScore / 25} acorns, final score ${run.score}`);
}
