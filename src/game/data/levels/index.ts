import type { LevelDef } from './types';
import { LEVEL_1, LEVEL_2, LEVEL_3 } from './world1';
import { LEVEL_4, LEVEL_5, LEVEL_6 } from './world2';
import { LEVEL_7, LEVEL_8, LEVEL_9 } from './world3';
import { TRIAL_13, TRIAL_14, TRIAL_15, TRIAL_16, TRIAL_17, TRIAL_18 } from './extraTrials';
import { TRIAL_10, TRIAL_11, TRIAL_12 } from './trials';
import { CANOPY_MAIL, COPPER_SORT, STORM_RELAY } from './deliveries';

const campaign = [
  LEVEL_1, LEVEL_2, LEVEL_3, CANOPY_MAIL,
  LEVEL_4, LEVEL_5, LEVEL_6, COPPER_SORT,
  LEVEL_7, LEVEL_8, STORM_RELAY, LEVEL_9,
];
const trials = [
  TRIAL_10, TRIAL_11, TRIAL_12, TRIAL_13, TRIAL_14, TRIAL_15, TRIAL_16, TRIAL_17, TRIAL_18,
];

export interface Stage extends LevelDef {
  kind: 'campaign' | 'trial';
  order: number;
  prerequisites: readonly number[];
  finale: boolean;
  unlocksSprint: boolean;
}

export const MAIN_LEVELS: Stage[] = campaign.map((level, index) => ({
  ...level, kind: 'campaign', order: index + 1, prerequisites: index ? [campaign[index - 1].id] : [],
  finale: level === LEVEL_9, unlocksSprint: level === LEVEL_3,
}));
export const TRIALS: Stage[] = trials.map((level, index) => ({
  ...level, kind: 'trial', order: index + 1, prerequisites: [],
  finale: false, unlocksSprint: false,
}));
export const LEVELS: Stage[] = [...MAIN_LEVELS, ...TRIALS];
const byId = new Map(LEVELS.map(stage => [stage.id, stage]));

export function getLevel(id: number): Stage | undefined {
  return byId.get(id);
}

export function nextStage(stage: Stage): Stage | undefined {
  return (stage.kind === 'campaign' ? MAIN_LEVELS : TRIALS).find(next => next.order === stage.order + 1);
}

export const WORLD_NAMES: Record<number, string> = {
  1: 'VERDANT CANOPY',
  2: 'COPPERWORKS',
  3: 'THE STORM ABOVE',
};
