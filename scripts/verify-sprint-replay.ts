import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';
import { pathToFileURL } from 'node:url';
import { SprintRun, SPRINT_RULESET } from '../src/game/data/sprint/run';

const fields = ['tick', 'rawY', 'rawVelocity', 'rawDistance', 'score', 'acornScore', 'hearts', 'passes'] as const;

export function verify(recordings: unknown) {
  assert.ok(Array.isArray(recordings) && recordings.length === 2, 'Expected Classic and Gale');
  const missing = new Set(['classic', 'gale']);
  return recordings.map(({ ruleset, category, seed, trace }) => {
    assert.equal(ruleset, SPRINT_RULESET, 'Incompatible Sprint rules');
    assert.ok(missing.delete(category), 'Unknown or duplicate class');
    assert.ok(Number.isSafeInteger(seed) && seed >= 0 && seed < 2 ** 20, 'Invalid 20-bit seed');
    assert.ok(Array.isArray(trace) && trace.length, 'Empty trace');
    const run = new SprintRun(seed, category);
    for (const [index, frame] of trace.entries()) {
      assert.ok(run.hearts > 0, 'Extra input after defeat');
      assert.equal(typeof frame.flap, 'boolean');
      assert.equal(frame.tick, index + 1);
      assert.equal(Object.keys(frame).length, fields.length + 1);
      run.step(frame.flap);
      for (const key of fields) {
        assert.ok(Number.isSafeInteger(frame[key]), key);
        assert.equal(run[key], frame[key], `${category} seed ${seed}, frame ${frame.tick}, ${key}`);
      }
    }
    assert.equal(run.hearts, 0, 'Trace stopped before defeat');
    assert.ok(run.passes >= 30 && run.acornScore > 0, 'Insufficient gate or acorn coverage');
    return `${category} seed ${seed}: ${run.tick} exact frames, ${run.passes} gates, ${run.acornScore / 25} acorns, final score ${run.score}`;
  });
}

if (process.argv[1] && import.meta.url === pathToFileURL(process.argv[1]).href) {
  const file = process.argv[2] ?? 'artifacts/gba-emulator/replay.json';
  console.log(verify(JSON.parse(readFileSync(file, 'utf8'))).join('\n'));
}
