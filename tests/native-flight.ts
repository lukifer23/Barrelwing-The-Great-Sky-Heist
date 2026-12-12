import assert from 'node:assert/strict';
import { MAIN_LEVELS, type Stage } from '../src/game/data/levels';
import { flightHeader } from '../scripts/native-flight';

const drift = MAIN_LEVELS.find(s => s.id === 3);
assert(drift);
assert.match(flightHeader(drift), /channelGates1/);
assert.throws(() => flightHeader(MAIN_LEVELS[0]), /Missing flight channels/);
for (const change of [{size: 1}, {at: 0}, {gap: 0}, {speed: NaN}, {amp: 2}]) {
  const level: Stage = structuredClone(drift);
  const zone = level.objects.find(o => o.t === 'flight');
  assert(zone && zone.t === 'flight');
  Object.assign(zone.gates[0], change);
  assert.throws(() => flightHeader(level), /Invalid flight gate/);
}
console.log('Cloudvine gate export and invalid channel checks passed');
