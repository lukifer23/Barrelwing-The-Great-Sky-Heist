import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';
import { verify } from '../scripts/verify-sprint-replay';

const runs = JSON.parse(readFileSync(process.argv[2], 'utf8'));
assert.equal(verify(runs).length, 2);
const [first, second] = runs;
for (const invalid of [[], [first], [first, first], [first, second, first]]) {
  assert.throws(() => verify(invalid));
}
for (const changes of [{ ruleset: 0 }, { category: 'wind' }, { seed: -1 }, { seed: 2 ** 20 },
  { seed: 2.1 }, { trace: [] }, { trace: first.trace.slice(0, -1) }, { trace: [...first.trace, first.trace.at(-1)] }]) {
  assert.throws(() => verify([{ ...first, ...changes }, second]));
}
for (const field of Object.keys(first.trace[0])) {
  for (const value of [undefined, NaN, '1', 1.5]) {
    const frame = { ...first.trace[0], [field]: value };
    if (value === undefined) delete frame[field];
    assert.throws(() => verify([{ ...first, trace: [frame, ...first.trace.slice(1)] }, second]));
  }
}
console.log('Replay acceptance and invalid recording checks passed');
