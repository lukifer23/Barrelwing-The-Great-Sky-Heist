import { T, coinArc, coinLine, gem } from './helpers';
import type { LevelDef } from './types';

export const CANOPY_MAIL: LevelDef = {
  id: 19, world: 1, name: 'Postroot Crossing', subtitle: 'Two ways across. One very dry envelope.',
  theme: 'forest', tile: 16, width: 82, height: 22, spawn: { x: 3, y: 17 },
  parTime: 19, thresholds: { silver: 2200, gold: 3100 }, music: 'forest',
  intro: 'Bring Fern the repair order. The ferry is still taking passengers.',
  delivery: { parcel: 'Bridge repair order', recipient: 'Fern', arrival: 'Fern opens the ferry to the village.' },
  terrain: [
    T(0, 17, 27, 5), T(41, 17, 41, 5),
    T(13, 14, 6, 1, 'wood'), T(21, 12, 7, 1, 'wood'), T(38, 12, 9, 1, 'wood'),
    T(52, 13, 5, 1, 'wood'), T(63, 11, 5, 1, 'wood'), T(60, 14, 5, 1, 'wood'),
  ],
  objects: [
    { t: 'decor', kind: 'tree', x: 19, y: 17, scale: 1.8 },
    { t: 'tutorial', x: 7, y: 15, text: 'TRY THE FERRY HERE. LET IT CARRY YOU BEFORE YOU HOP.' },
    { t: 'mover', x: 7, y: 15, w: 5, axis: 'x', dist: 8, speed: 46 },
    { t: 'tutorial', x: 23, y: 15, text: 'LOW FERRY OR HIGH PLANKS? THE PLANKS CRACK UNDERFOOT.' },
    { t: 'mover', x: 28, y: 17, w: 7, axis: 'x', dist: 12, speed: 62 },
    { t: 'fallingPlatform', x: 31, y: 12, w: 5 }, { t: 'fallingPlatform', x: 36, y: 12, w: 5 },
    { t: 'checkpoint', x: 45, y: 17 },
    { t: 'enemy', kind: 'bee', x: 53, y: 11, patrol: 3, amp: 16 },
    { t: 'enemy', kind: 'slug', x: 63, y: 17, patrol: 3 },
    { t: 'spring', x: 59, y: 17, power: 470 },
    ...coinLine(5, 16, 20), ...coinLine(43, 16, 25), ...coinArc(28, 10, 8, 1),
    gem(16, 12), gem(35, 10), gem(65, 10),
    { t: 'tutorial', x: 74, y: 15, text: 'FERN: WE CAN REOPEN THE CROSSING. LETTERS FIRST, BARRELS LAST.' },
    { t: 'exit', x: 78, y: 17 },
  ],
};

export const COPPER_SORT: LevelDef = {
  id: 20, world: 2, name: 'Return to Sender', subtitle: 'A sorter with strong opinions about addresses.',
  theme: 'factory', tile: 16, width: 86, height: 23, spawn: { x: 3, y: 18 },
  parTime: 22, thresholds: { silver: 2200, gold: 3250 }, music: 'factory',
  intro: 'Divert the misrouted parcel to Iona. Even the stamp says THIS SIDE UP.',
  delivery: {
    parcel: 'Misrouted parcel', recipient: 'Iona', arrival: 'Iona restores the village sorting line.',
    switchObjective: { id: 'iona-sorter', opened: 'SORTER REDIRECTED. IONA’S ROUTE IS OPEN!' },
  },
  terrain: [
    T(0, 18, 86, 5, 'metal'), T(13, 14, 7, 1, 'wood'), T(22, 12, 8, 1, 'wood'),
    T(43, 14, 7, 1, 'wood'), T(53, 12, 6, 1, 'wood'), T(65, 12, 5, 1, 'wood'),
  ],
  objects: [
    { t: 'tutorial', x: 7, y: 15, text: 'THE FIRST BELT IS A TEST RUN. WITH THE ARROWS IS FASTER.' },
    { t: 'conveyor', x: 13, y: 17, w: 12, dir: 1, speed: 53 },
    { t: 'switch', x: 27, y: 18, id: 'iona-sorter' },
    { t: 'gate', x: 31, y: 9, w: 2, h: 9, id: 'iona-sorter' },
    { t: 'tutorial', x: 25, y: 15, text: 'DROP THROUGH THE PLANKS TO IONA’S INTAKE LEVER.' },
    { t: 'checkpoint', x: 36, y: 18 },
    { t: 'conveyor', x: 48, y: 17, w: 17, dir: -1, speed: 56 },
    { t: 'steam', x: 49, y: 18, period: 2400, phase: 0.7 },
    { t: 'steam', x: 57, y: 18, period: 2600, phase: 1.4 },
    { t: 'spring', x: 43, y: 18, power: 460 },
    { t: 'enemy', kind: 'ant', x: 69, y: 18, patrol: 3 },
    { t: 'decor', kind: 'pipe', x: 59, y: 17, scale: 2.1 },
    { t: 'powerup', kind: 'stormcoat', x: 41, y: 17 },
    ...coinLine(5, 17, 19), ...coinLine(33, 17, 10), ...coinLine(61, 17, 20),
    gem(24, 11), gem(55, 11), gem(67, 11),
    { t: 'tutorial', x: 77, y: 16, text: 'IONA: INCOMING MAIL TO THE LEFT. INCOMING STEAM TO THE CEILING.' },
    { t: 'exit', x: 82, y: 18 },
  ],
};

export const STORM_RELAY: LevelDef = {
  id: 21, world: 3, name: 'A Signal Above', subtitle: 'Make the flagship approach visible again.',
  theme: 'storm', tile: 16, width: 88, height: 24, spawn: { x: 3, y: 19 },
  parTime: 24, thresholds: { silver: 2200, gold: 3300 }, music: 'storm',
  intro: 'Restore Finch’s relay and deliver the wind chart to the deck ahead.',
  delivery: {
    parcel: 'Wind chart', recipient: 'Finch', arrival: 'Finch lights the lane to the flagship.',
    switchObjective: { id: 'finch-relay', opened: 'RELAY RESTORED. THE APPROACH IS LIT!' },
  },
  terrain: [
    T(0, 19, 88, 5, 'stone'), T(11, 15, 6, 1, 'wood'), T(18, 12, 8, 1, 'wood'),
    T(31, 10, 6, 1, 'wood'), T(59, 12, 6, 1, 'wood'), T(67, 14, 7, 1, 'wood'),
    T(41, 14, 19, 1, 'stone'), T(72, 15, 4, 1, 'wood'),
  ],
  objects: [
    { t: 'tutorial', x: 6, y: 17, text: 'THE WINDSOCK SHOWS LIFT. STEP IN, THEN TRY A SHORT FLAP.' },
    { t: 'updraft', x: 11, y: 11, w: 5, h: 8, power: 0.95 },
    { t: 'windCrystal', x: 20, y: 11 },
    { t: 'switch', x: 24, y: 19, id: 'finch-relay' },
    { t: 'gate', x: 27, y: 10, w: 2, h: 9, id: 'finch-relay' },
    { t: 'tutorial', x: 21, y: 17, text: 'THE RELAY LEVER IS ON THE LOWER DECK. TOUCH IT TO OPEN THE SHUTTER.' },
    { t: 'checkpoint', x: 34, y: 19 },
    { t: 'updraft', x: 37, y: 9, w: 4, h: 10, power: 1.12 },
    { t: 'flight', x: 41, y: 4, w: 18, h: 9, gates: [
      { at: 6, gap: 5, size: 5 }, { at: 13, gap: 5, size: 4, moving: 'y', amp: 0.8, speed: 1 },
    ] },
    { t: 'lightning', x: 62, y: 19, w: 2, period: 2800, phase: 2.0 },
    { t: 'enemy', kind: 'drake', x: 68, y: 12, patrol: 3, amp: 10 },
    { t: 'decor', kind: 'cloud', x: 25, y: 5, scale: 2.0 },
    ...coinLine(4, 18, 18), ...coinLine(29, 18, 22), ...coinLine(68, 18, 15),
    gem(22, 10), gem(50, 8.5), gem(70, 12),
    { t: 'tutorial', x: 79, y: 17, text: 'FINCH: APPROACH LIT. IF YOU SEE THE BARON, HE SEES YOU TOO.' },
    { t: 'exit', x: 84, y: 19 },
  ],
};
