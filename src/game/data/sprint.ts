export const SPRINT_CLASSES = {
  classic: { label: 'CLASSIC', hearts: 3, speed: 110, topSpeed: 195, gap: [96, 112], best: 'bonusBest' },
  gale: { label: 'GALE', hearts: 1, speed: 145, topSpeed: 215, gap: [72, 86], best: 'galeBest' },
} as const;

export type SprintClass = keyof typeof SPRINT_CLASSES;


// Unlike campaign flight, each Sprint flap reverses a fall immediately.
export const SPRINT_FLIGHT = {
  gravity: 620, maxFall: 280, flapVelocity: -250, minFlapGapMs: 150, repeatMs: 250,
} as const;
