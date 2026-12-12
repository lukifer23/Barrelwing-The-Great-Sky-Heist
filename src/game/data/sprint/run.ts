import { PHYSICS } from '../../config';
import { SPRINT_CLASSES, SPRINT_FLIGHT, type SprintClass } from '../sprint';
import { SprintCourse, type CourseGate } from './course';

export const SPRINT_RULESET = 5;
export const SPIKE_OFFSET = 96;
const FIXED = 4096;
const TICK = Math.floor(FIXED / 60);
const round = (raw: number) => Math.floor((raw + FIXED / 2) / FIXED);
const clamp = (n: number, min: number, max: number) => Math.max(min, Math.min(max, n));
const RUNWAY = 580;
export const SPRINT_COURIER_X = 112;

export interface RunGate extends CourseGate {
  passed: boolean;
  spikes: boolean;
  spikeHit: boolean;
}

/** BW1 seed format, solid gate simulation. Positions are in 1/4096 world units and inputs are sampled at 60 Hz. */
export class SprintRun {
  tick = 0;
  rawY = 132 * FIXED;
  rawVelocity = 0;
  rawDistance = 0;
  score = 0;
  acornScore = 0;
  passes = 0;
  blocked: "rise" | "drop" | undefined;
  hearts: number;
  protectionMs = 0;
  lastFlapMs = -1000;
  readonly gates: RunGate[] = [];
  private readonly course: SprintCourse;

  constructor(readonly seed: number, readonly category: SprintClass) {
    this.course = new SprintCourse(seed, category);
    this.hearts = SPRINT_CLASSES[category].hearts;
    this.spawn();
  }

  get elapsedMs(): number { return Math.floor(this.tick * 1000 / 60); }
  get distance(): number { return this.rawDistance / FIXED; }
  get y(): number { return this.rawY / FIXED; }
  get velocity(): number { return this.rawVelocity / FIXED; }

  private get speed(): number {
    const rules = SPRINT_CLASSES[this.category];
    return Math.min(rules.topSpeed, rules.speed + Math.floor(this.elapsedMs / 900));
  }

  private spawn(): void {
    while (this.course.nextGateX * FIXED - this.rawDistance <= RUNWAY * FIXED) {
      const gate = this.course.next(this.speed, this.elapsedMs);
      this.gates.push({ ...gate, passed: false, spikes: gate.index % 3 === 1, spikeHit: false });
    }
  }

  step(flap: boolean, held = false): { flapped: boolean; hit: boolean; acorns: number } {
    const event = { flapped: false, hit: false, acorns: 0 };
    if (this.hearts === 0) return event;
    const speed = this.category === 'classic'
      ? Math.min(this.speed, 62 + Math.floor(this.elapsedMs / 150)) : this.speed;
    const previousMs = this.elapsedMs;
    this.tick++;
    const elapsed = this.elapsedMs;
    let travel = Math.floor(speed * FIXED / 60);
    this.rawVelocity = Math.min(SPRINT_FLIGHT.maxFall * FIXED, this.rawVelocity + SPRINT_FLIGHT.gravity * TICK);
    const sinceFlap = elapsed - this.lastFlapMs;
    if ((flap && sinceFlap >= SPRINT_FLIGHT.minFlapGapMs) || (held && sinceFlap >= SPRINT_FLIGHT.repeatMs)) {
      this.rawVelocity = SPRINT_FLIGHT.flapVelocity * FIXED;
      this.lastFlapMs = elapsed;
      event.flapped = true;
    }
    // Butano's fixed multiplication rounds negative products toward zero.
    this.rawY += Math.trunc(this.rawVelocity * TICK / FIXED);
    const clamped = clamp(this.rawY, 80 * FIXED, 236 * FIXED);
    if (this.rawY !== clamped) { this.rawY = clamped; this.rawVelocity = 0; }
    this.protectionMs = Math.max(0, this.protectionMs - (elapsed - previousMs));
    this.blocked = undefined;
    // Solid terrain stops travel but never deals damage.
    for (const gate of this.gates) {
      const x = gate.x * FIXED - this.rawDistance;
      if (x <= 88 * FIXED || x - travel >= 136 * FIXED) continue;
      const half = Math.floor(gate.gapH / 2);
      const top = (gate.gapY - half + 21) * FIXED;
      const bottom = (gate.gapY + half + 3) * FIXED;
      if (this.rawY < top || this.rawY > bottom) {
        if (x >= 136 * FIXED) {
          travel = x - 136 * FIXED;
          this.blocked = this.rawY > bottom ? "rise" : "drop";
        } else {
          this.rawY = clamp(this.rawY, top, bottom);
          this.rawVelocity = 0;
        }
      }
      break;
    }
    this.rawDistance += travel;
    // A separate 32 x 20 spike bed in open space. Pip is 14 units wide.
    for (const gate of this.gates) {
      if (!gate.spikes || gate.spikeHit || this.rawY <= 219 * FIXED) continue;
      const dx = (gate.x + SPIKE_OFFSET - SPRINT_COURIER_X) * FIXED - this.rawDistance;
      if (Math.abs(dx) >= 23 * FIXED) continue;
      gate.spikeHit = true;
      if (!this.protectionMs) {
        this.hearts--;
        this.protectionMs = PHYSICS.hurtIFramesMs;
        event.hit = true;
      }
    }
    const y = round(this.rawY);
    for (const gate of this.gates) {
      if (!this.hearts) break;
      const x = gate.x * FIXED - this.rawDistance;
      if (!gate.passed && x <= 88 * FIXED) { gate.passed = true; this.passes++; }
      for (let i = gate.acorns.length - 1; i >= 0; i--) {
        const acorn = gate.acorns[i];
        const acornX = round(acorn.x * FIXED - this.rawDistance);
        if (acornX > 100 && acornX < 124 && acorn.y > y - 26 && acorn.y < y + 2) {
          gate.acorns.splice(i, 1);
          this.acornScore += 25;
          event.acorns++;
        }
      }
    }
    this.score = Math.floor(round(this.rawDistance) / 6) + this.acornScore;
    while (this.gates.length && this.gates[0].x - this.distance <= -120) this.gates.shift();
    if (this.hearts > 0) this.spawn();
    return event;
  }
}
