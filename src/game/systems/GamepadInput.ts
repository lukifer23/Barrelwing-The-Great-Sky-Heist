import { AudioManager } from './AudioManager';
import { SaveManager } from './SaveManager';
import type { Action } from './ActionInput';

export interface GamepadState {
  connected: boolean;
  id: string;
  index: number;
  generation: number;
  mapping: string;
  held: Set<Action>;
  axisX: number;
  axisY: number;
}

const ENTER_DEAD_ZONE = 0.25;
const EXIT_DEAD_ZONE = 0.18;
let installed = false;
let lastPad = '';
let activeX = false;
let activeY = false;
let nextAudioAttempt = 0;
let generation = 0;

export function installGamepadInput(): void {
  if (installed) return;
  installed = true;
  window.addEventListener('gamepadconnected', () => { nextAudioAttempt = 0; });
  window.addEventListener('gamepaddisconnected', () => { generation++; lastPad = ''; nextAudioAttempt = 0; });
}

function axis(raw: number, active: boolean): number {
  const magnitude = Math.min(Math.abs(raw), 1);
  if (magnitude < (active ? EXIT_DEAD_ZONE : ENTER_DEAD_ZONE)) return 0;
  return Math.sign(raw) * (magnitude - EXIT_DEAD_ZONE) / (1 - EXIT_DEAD_ZONE);
}

/** Read the first connected controller without depending on Phaser input plugins. */
export function readGamepad(context: 'menu' | 'gameplay' = 'menu'): GamepadState {
  const pads = typeof navigator.getGamepads === 'function' ? navigator.getGamepads() : [];
  const pad = Array.from(pads).find((candidate): candidate is Gamepad => !!candidate?.connected) ?? null;
  const held = new Set<Action>();
  const key = pad ? `${pad.index}:${pad.id}` : '';
  if (key !== lastPad) { activeX = false; activeY = false; lastPad = key; }
  if (!pad) return { connected: false, id: '', index: -1, generation, mapping: '', held, axisX: 0, axisY: 0 };

  const pressed = (index: number) => !!pad.buttons[index]?.pressed;
  if (context === 'gameplay') {
    const { jump, dash, attack } = SaveManager.get().settings.padBindings;
    if (pressed(jump)) held.add('jump');
    if (pressed(dash)) held.add('dash');
    if (pressed(attack)) held.add('attack');
  } else {
    if (pressed(0)) held.add('confirm');
    if (pressed(1) || pressed(8)) held.add('back');
    if (pressed(2) || pressed(3)) held.add('attack');
    if (pressed(4) || pressed(5)) held.add('tab');
  }
  if (pressed(9)) held.add('pause');

  const stickX = axis(pad.axes[0] ?? 0, activeX);
  const stickY = axis(pad.axes[1] ?? 0, activeY);
  activeX = stickX !== 0; activeY = stickY !== 0;
  const axisX = pressed(14) || pressed(15) ? Number(pressed(15)) - Number(pressed(14)) : stickX;
  const axisY = pressed(12) || pressed(13) ? Number(pressed(13)) - Number(pressed(12)) : stickY;
  if (Math.abs(axisX) >= 0.4) held.add(axisX < 0 ? 'left' : 'right');
  if (Math.abs(axisY) >= 0.4) held.add(axisY < 0 ? 'up' : 'down');

  const now = performance.now();
  if (now >= nextAudioAttempt && (held.size > 0 || axisX !== 0 || axisY !== 0)) {
    nextAudioAttempt = now + 750;
    AudioManager.unlock();
  }
  return { connected: true, id: pad.id, index: pad.index, generation, mapping: pad.mapping, held, axisX, axisY };
}

export function gamepadConnected(): boolean {
  return readGamepad().connected;
}
