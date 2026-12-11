import { SaveManager, type PadButton } from '../systems/SaveManager';
import { readGamepad } from '../systems/GamepadInput';

export type InputFamily = 'keyboard' | 'touch' | 'gamepad';
export type ControllerLabels = 'standard' | 'handheld';

export function activeInputFamily(): InputFamily {
  if (readGamepad().connected) return 'gamepad';
  if (window.matchMedia('(pointer: coarse)').matches) return 'touch';
  return 'keyboard';
}

export function controllerLabels(): ControllerLabels {
  const preset = SaveManager.get().settings.controllerPreset;
  if (preset !== 'auto') return preset;
  const id = readGamepad().id;
  return /nintendo|switch|joy-con|pro controller|8bitdo|retro|anbernic|miyoo|tekko|rg\d/i.test(id) ? 'handheld' : 'standard';
}

export function padGlyph(button: PadButton): string {
  return (controllerLabels() === 'handheld' ? ['B', 'A', 'Y', 'X', 'L', 'R'] : ['A', 'B', 'X', 'Y', 'LB', 'RB'])[button];
}

export function actionGlyph(
  action: 'confirm' | 'back' | 'attack' | 'pause' | 'jump' | 'dash',
  family = activeInputFamily(),
): string {
  if (family === 'touch') return { confirm: 'JUMP', back: 'BACK', attack: 'HIT', pause: 'PAUSE', jump: 'JUMP', dash: 'DASH' }[action];
  if (family === 'keyboard') return { confirm: 'SPACE', back: 'ESC', attack: 'K', pause: 'ESC', jump: 'SPACE', dash: 'J' }[action];
  if (action === 'pause') return 'START';
  if (action === 'confirm') return padGlyph(0);
  if (action === 'back') return padGlyph(1);
  return padGlyph(SaveManager.get().settings.padBindings[action]);
}

export function controlsLine(): string {
  const family = activeInputFamily();
  if (family === 'keyboard') return 'ARROWS MOVE  ·  SPACE JUMP  ·  J DASH  ·  K HIT  ·  ESC PAUSE';
  if (family === 'touch') return 'STICK MOVE  ·  JUMP  ·  DASH  ·  HIT IN BRAWL  ·  PAUSE';
  const c = actionGlyph('jump', family), b = actionGlyph('dash', family);
  const x = actionGlyph('attack', family);
  return `STICK MOVE  ·  ${c} JUMP/FLAP  ·  ${b} DASH  ·  ${x} HIT  ·  START PAUSE`;
}
