import { touchInput } from './TouchControls';
import { readGamepad } from './GamepadInput';

export type Action =
  | 'up' | 'down' | 'left' | 'right'
  | 'confirm' | 'back' | 'jump' | 'dash' | 'attack' | 'pause' | 'restart' | 'tab';

type ActionSources = { keyboard?: boolean; gamepad?: boolean; touch?: boolean; context?: 'menu' | 'gameplay' };

const KEY_ACTIONS: Record<string, Action[]> = {
  ArrowUp: ['up'], KeyW: ['up'],
  ArrowDown: ['down'], KeyS: ['down'],
  ArrowLeft: ['left'], KeyA: ['left'],
  ArrowRight: ['right'], KeyD: ['right'],
  Space: ['confirm', 'jump'],
  Enter: ['confirm'],
  Escape: ['back', 'pause'],
  Backspace: ['back'],
  KeyP: ['pause'],
  KeyJ: ['dash'],
  KeyK: ['attack'],
  KeyR: ['restart'],
};

const PREVENT_DEFAULT = new Set(['Space', 'ArrowUp', 'ArrowDown', 'ArrowLeft', 'ArrowRight']);

/**
 * Scene-local action state. Keyboard, touch and the first connected gamepad
 * feed the same held/pressed/released vocabulary. Edges are consumed once.
 */
export class ActionInput {
  private readonly sources: Required<ActionSources>;
  private readonly keys = new Set<string>();
  private readonly keyboardHeld = new Set<Action>();
  private readonly queuedPressed = new Map<Action, number>();
  private readonly queuedReleased = new Set<Action>();
  private previous = new Set<Action>();
  private pressedSet = new Set<Action>();
  private releasedSet = new Set<Action>();
  private readonly pressedAim = new Map<Action, number>();
  private suppressedPad = new Set<Action>();
  private padKey = '';
  private padX = 0;
  private padY = 0;

  private readonly onKeyDown = (e: KeyboardEvent) => {
    if (!this.sources.keyboard || e.metaKey || e.ctrlKey || e.altKey) return;
    if ((e.target as HTMLElement | null)?.tagName === 'INPUT') return;
    const actions = KEY_ACTIONS[e.code];
    if (!actions) return;
    if (PREVENT_DEFAULT.has(e.code)) e.preventDefault();
    if (e.repeat || this.keys.has(e.code)) return;
    this.keys.add(e.code);
    for (const action of actions) {
      if (!this.keyboardHeld.has(action)) this.queuedPressed.set(action, this.aim);
      this.keyboardHeld.add(action);
    }
  };

  private readonly onKeyUp = (e: KeyboardEvent) => {
    if (!this.sources.keyboard) return;
    if (!this.keys.delete(e.code)) return;
    this.keyboardHeld.clear();
    for (const key of this.keys) for (const action of KEY_ACTIONS[key]) this.keyboardHeld.add(action);
    for (const action of KEY_ACTIONS[e.code]) if (!this.keyboardHeld.has(action)) this.queuedReleased.add(action);
  };

  private readonly onBlur = () => this.flush();

  constructor(sources: ActionSources = {}) {
    this.sources = { keyboard: true, gamepad: true, touch: true, context: 'menu', ...sources };
    if (this.sources.keyboard) {
      window.addEventListener('keydown', this.onKeyDown, { passive: false });
      window.addEventListener('keyup', this.onKeyUp);
    }
    window.addEventListener('blur', this.onBlur);
    this.flush();
  }

  private samplePad(suppress = false): Set<Action> {
    if (!this.sources.gamepad) return new Set();
    const pad = readGamepad(this.sources.context);
    const key = pad.connected ? `${pad.generation}:${pad.index}:${pad.id}` : '';
    const held = pad.held;
    if (suppress || key !== this.padKey) this.suppressedPad = new Set(held);
    this.padKey = key;
    for (const action of this.suppressedPad) {
      if (!held.delete(action)) this.suppressedPad.delete(action);
    }
    const blockedX = this.suppressedPad.has('left') || this.suppressedPad.has('right');
    const blockedY = this.suppressedPad.has('up') || this.suppressedPad.has('down');
    this.padX = blockedX ? 0 : pad.axisX;
    this.padY = blockedY ? 0 : pad.axisY;
    return held;
  }

  update(): void {
    const current = new Set<Action>();
    if (this.sources.keyboard) for (const action of this.keyboardHeld) current.add(action);
    if (this.sources.touch) for (const action of touchInput.held) current.add(action);
    for (const action of this.samplePad()) current.add(action);

    this.pressedAim.clear();
    const pressed = new Set<Action>();
    const released = new Set<Action>();
    for (const action of current) if (!this.previous.has(action)) pressed.add(action);
    for (const action of this.previous) if (!current.has(action)) released.add(action);
    for (const action of this.queuedReleased) if (!current.has(action)) released.add(action);
    this.queuedReleased.clear();
    for (const [action, aim] of this.queuedPressed) {
      pressed.add(action);
      this.pressedAim.set(action, aim);
    }
    this.queuedPressed.clear();

    if (this.sources.touch) {
      for (const action of touchInput.pressed) {
        pressed.add(action);
        if (action === 'dash') this.pressedAim.set(action, touchInput.dashAim);
        if (action === 'attack') this.pressedAim.set(action, touchInput.attackAim);
      }
      touchInput.pressed.clear();
      for (const action of touchInput.released) if (!current.has(action)) released.add(action);
      touchInput.released.clear();
    }

    this.previous = current;
    this.pressedSet = pressed;
    this.releasedSet = released;
  }

  held(action: Action): boolean {
    return this.previous.has(action);
  }

  aimAtPress(action: 'dash' | 'attack'): number { return this.pressedAim.get(action) ?? this.aim; }
  pressed(action: Action): boolean { return this.pressedSet.has(action); }
  released(action: Action): boolean { return this.releasedSet.has(action); }
  consume(action: Action): boolean {
    if (!this.pressedSet.has(action)) return false;
    this.pressedSet.delete(action);
    return true;
  }

  private liveHorizontal(): number {
    const keyboard = Number(this.keyboardHeld.has('right')) - Number(this.keyboardHeld.has('left'));
    if (keyboard) return keyboard;
    if (this.padX) return this.padX;
    return this.sources.touch ? touchInput.axisX : 0;
  }

  private liveVertical(): number {
    const keyboard = Number(this.keyboardHeld.has('down')) - Number(this.keyboardHeld.has('up'));
    if (keyboard) return keyboard;
    if (this.padY) return this.padY;
    return this.sources.touch ? touchInput.axisY : 0;
  }

  get horizontal(): number { return this.liveHorizontal(); }
  get up(): boolean { return this.liveVertical() <= -0.4; }
  get down(): boolean { return this.liveVertical() >= 0.55; }
  get aim(): number { return this.up ? -1 : this.down ? 1 : 0; }

  /** Drop queued input and wait for held pad actions to be released. */
  flush(): void {
    this.keys.clear();
    this.keyboardHeld.clear();
    if (this.sources.touch) touchInput.reset();
    this.samplePad(true);
    this.previous.clear();
    this.endFrame();
    this.queuedPressed.clear();
    this.queuedReleased.clear();
  }

  endFrame(): void {
    this.pressedSet.clear();
    this.releasedSet.clear();
    this.pressedAim.clear();
  }

  destroy(): void {
    if (this.sources.keyboard) {
      window.removeEventListener('keydown', this.onKeyDown);
      window.removeEventListener('keyup', this.onKeyUp);
    }
    window.removeEventListener('blur', this.onBlur);
    this.keys.clear();
    this.keyboardHeld.clear();
    this.previous.clear();
    this.pressedSet.clear();
    this.releasedSet.clear();
    this.queuedPressed.clear();
    this.queuedReleased.clear();
  }
}
