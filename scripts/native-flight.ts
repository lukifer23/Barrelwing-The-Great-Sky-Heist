import { FLIGHT } from '../src/game/config';
import type { LevelDef } from '../src/game/data/levels/types';

export function flightHeader(level: LevelDef) {
  const tile = level.tile;
  const lines = ['#pragma once', '#include "flight.hpp"', 'namespace bw::content {',
    `inline constexpr FlightMotion motion{${FLIGHT.forwardSpeed},${FLIGHT.gravity},${FLIGHT.flapImpulse},${FLIGHT.maxRise},${FLIGHT.minFlapGapMs}};`];
  const channels: string[] = [];
  for (const zone of level.objects) {
    if (zone.t !== 'flight') continue;
    const name = 'channelGates' + channels.length;
    const left = zone.x * tile, top = zone.y * tile;
    const right = left + zone.w * tile, bottom = top + zone.h * tile;
    lines.push(`inline constexpr FlightGate ${name}[] = {`);
    let last = left;
    if (!zone.gates.length) throw new Error('Missing flight gates');
    for (const [index, gate] of zone.gates.entries()) {
      const x = left + gate.at * tile, y = top + gate.gap * tile;
      const size = gate.size * tile, amp = (gate.amp ?? 0) * tile;
      const speed = gate.speed ?? 1;
      if (![x,y,size,amp,speed].every(Number.isFinite) || x <= last || x >= right ||
          size <= 24 || size + 8 > bottom - top || y - size/2 < top || y + size/2 > bottom ||
          (gate.moving ? gate.moving !== 'y' || amp <= 0 || speed <= 0 : amp !== 0)) {
        throw new Error(`Invalid flight gate at ${x} in ${level.name}`);
      }
      lines.push(`    {${x},${y},${size},${amp},${speed},${index*1.7}},`);
      last = x;
    }
    lines.push('};');
    channels.push(`    {${left},${top},${right},${bottom},${name}},`);
  }
  if (!channels.length) throw new Error('Missing flight channels');
  return [...lines, 'inline constexpr Channel channels[] = {', ...channels, '};', '}', ''].join('\n');
}
