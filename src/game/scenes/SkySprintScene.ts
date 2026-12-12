import { installPlayClock, playTime } from '../systems/PlayClock';
import Phaser from 'phaser';
import { SPRINT_CLASSES, type SprintClass } from '../data/sprint';
import { FONT_SMALL } from '../config';
import { actionGlyph } from '../data/inputLabels';
import { SPRINT_CANONICAL } from '../data/sprint/course';
import { SPIKE_OFFSET, SprintRun, SPRINT_COURIER_X, type RunGate } from '../data/sprint/run';
import { CODE_ALPHABET, decodeChallenge, encodeChallenge, newSprintSeed, type Challenge } from '../data/sprint/challenge';
import { Player } from '../player/Player';
import { InputManager } from '../systems/InputManager';
import { AudioManager } from '../systems/AudioManager';
import { SaveManager } from '../systems/SaveManager';
import { Effects } from '../systems/Effects';
import { addPanel, Menu } from '../ui/Menu';
import { bindGamepadActions } from '../ui/MenuInput';

interface Gate {
  spikes?: Phaser.GameObjects.Graphics;
  x: number;
  index: number;
  gapY: number;
  gapH: number;
  top: Phaser.GameObjects.TileSprite;
  bottom: Phaser.GameObjects.TileSprite;
  trimTop: Phaser.GameObjects.Rectangle;
  trimBottom: Phaser.GameObjects.Rectangle;
}

interface Coin {
  sprite: Phaser.GameObjects.Image;
  x: number;
  y: number;
}

export class SkySprintScene extends Phaser.Scene {
  private player!: Player;
  private inputMgr!: InputManager;
  private fx!: Effects;
  private gates: Gate[] = [];
  private coins: Coin[] = [];
  private bg: Phaser.GameObjects.TileSprite[] = [];
  private clouds: Phaser.GameObjects.TileSprite[] = [];
  private state: 'ready' | 'playing' | 'over' = 'ready';
  private run?: SprintRun;
  private challenge?: Challenge;
  private frameCarry = 0;
  private queuedFlap = false;
  private familyButton!: Phaser.GameObjects.Text;
  private familyPanel?: Phaser.GameObjects.Container;
  private familyMenu?: Menu;
  private codeText?: Phaser.GameObjects.Text;
  private codeCursor = 0;
  private codeChars = [0, 0, 0, 0, 0, 0];
  private score = 0;
  private distance = 0;
  private sprintClass: SprintClass = 'classic';
  private get rules() { return SPRINT_CLASSES[this.sprintClass]; }
  private get best(): number { return SaveManager.get()[this.rules.best]; }
  private hudPanel!: Phaser.GameObjects.Rectangle;
  private hudScore!: Phaser.GameObjects.Text;
  private hudCaption!: Phaser.GameObjects.Text;
  private hudBest!: Phaser.GameObjects.Text;
  private hearts: Phaser.GameObjects.Image[] = [];
  private startPrompt!: Phaser.GameObjects.Text;
  private readySub!: Phaser.GameObjects.Text;
  private flashTimer = 0;
  private overMenu?: Menu;
  private overLayer?: Phaser.GameObjects.Container;
  private overDim?: Phaser.GameObjects.Rectangle;
  private readonly appPause = () => this.pauseForApp();
  private readonly onResume = () => { this.inputMgr.reset(); this.frameCarry = 0; this.queuedFlap = false; };

  get controlsActive(): boolean { return this.state !== 'over' && !this.familyPanel; }

  private get viewWidth(): number { return this.scale.gameSize.width; }
  private get viewHeight(): number { return this.scale.gameSize.height; }

  constructor() { super('SkySprint'); }

  init(data?: { sprintClass?: SprintClass; challenge?: Challenge }): void {
    this.challenge = data?.challenge;
    this.sprintClass = this.challenge?.category ?? (data?.sprintClass === 'gale' ? 'gale' : 'classic');
  }

  create(): void {
    installPlayClock(this, 50);
    this.state = 'ready';
    this.hearts = []; this.overMenu = undefined; this.overLayer = undefined; this.overDim = undefined;
    this.flashTimer = 0;
    this.gates = [];
    this.coins = [];
    this.bg = [];
    this.clouds = [];
    this.score = 0;
    this.distance = 0;
    this.run = undefined;
    this.frameCarry = 0;
    this.queuedFlap = false;
    this.familyPanel = undefined;
    this.familyMenu = undefined;
    this.codeText = undefined;

    this.buildBg();
    this.player = new Player(this, 112, 132);
    this.player.setFlightBounds(new Phaser.Geom.Rectangle(0, 56, this.viewWidth, this.viewHeight - 86));
    this.player.body.velocity.x = 0;
    this.player.body.setAllowGravity(false);
    this.player.body.enable = false;
    this.inputMgr = new InputManager(this);
    this.fx = new Effects(this);
    this.events.on(Phaser.Scenes.Events.RESUME, this.onResume);
    this.game.events.on(Phaser.Core.Events.BLUR, this.appPause);
    this.game.events.on(Phaser.Core.Events.HIDDEN, this.appPause);
    window.addEventListener('pagehide', this.appPause);

    this.buildHud();
    this.refreshClass();
    this.resizeViewport();
    this.scale.on(Phaser.Scale.Events.RESIZE, this.resizeViewport, this);
    AudioManager.playMusic('sprint', { fade: 500 });
    this.events.on('sfx', (key: Parameters<typeof AudioManager.sfx>[0], opts: Parameters<typeof AudioManager.sfx>[1]) => AudioManager.sfx(key, opts), this);
    this.events.on('fx-gust', (x: number, y: number, d: number, s: boolean) => this.fx.gust(x, y, d, s), this);
    this.events.on('fx-dust', (x: number, y: number, n: number) => this.fx.dust(x, y, n), this);
    this.events.on('fx-step', (x: number, y: number, d: number) => this.fx.step(x, y, d), this);
    this.events.on('fx-dash', (x: number, y: number, d: number) => this.fx.dash(x, y, d), this);
    this.events.once(Phaser.Scenes.Events.SHUTDOWN, () => {
      this.events.off(Phaser.Scenes.Events.RESUME, this.onResume);
      this.game.events.off(Phaser.Core.Events.BLUR, this.appPause);
      this.game.events.off(Phaser.Core.Events.HIDDEN, this.appPause);
      window.removeEventListener('pagehide', this.appPause);
      this.scale.off(Phaser.Scale.Events.RESIZE, this.resizeViewport, this);
      this.inputMgr.destroy();
      this.fx.destroy();
      for (const e of ['sfx', 'fx-gust', 'fx-dust', 'fx-step', 'fx-dash']) this.events.removeAllListeners(e);
    });
    this.input.on('pointerdown', (_pointer: Phaser.Input.Pointer, over: Phaser.GameObjects.GameObject[]) => {
      if (this.state === 'ready' && !this.familyPanel && !over.includes(this.readySub) && !over.includes(this.familyButton)) this.startSprint();
    });
    const onKey = (e: KeyboardEvent) => this.handleKey(e);
    this.input.keyboard?.on('keydown', onKey);
    bindGamepadActions(this, action => {
      if (this.familyPanel) { this.handleFamilyAction(action); return; }
      if (this.state === 'over') {
        if (action === 'up') this.overMenu?.move(-1);
        else if (action === 'down') this.overMenu?.move(1);
        else if (action === 'confirm') this.overMenu?.confirm();
        else if (action === 'back' || action === 'pause') this.scene.start('Title');
      } else if (this.state === 'ready') {
        if (action === 'left' || action === 'right') this.changeClass();
        else if (action === 'attack' || action === 'tab') this.openFamily();
        else if (action === 'back') this.scene.start('Title');
      }
    }, { repeat: false });
    this.events.once(Phaser.Scenes.Events.SHUTDOWN, () => this.input.keyboard?.off('keydown', onKey));
  }

  private resizeViewport(): void {
    this.cameras.main.setSize(this.viewWidth, this.viewHeight);
    const scale = this.courseScale;
    this.player.setScale(scale);
    this.player.setFlightBounds(new Phaser.Geom.Rectangle(this.courseLeft, this.courseTop,
      SPRINT_CANONICAL.width * scale, SPRINT_CANONICAL.height * scale));
    this.player.body.enable = false;
    this.player.body.setAllowGravity(false);
    this.hudPanel.setPosition(this.viewWidth / 2, 18).setSize(this.viewWidth - 12, 30);
    const portrait = this.viewHeight > this.viewWidth;
    this.hudBest.setPosition(this.viewWidth - 12, 9).setFontSize(portrait ? 12 : 9);
    this.hudScore.setPosition(78, 5).setFontSize(portrait ? 14 : 11);
    this.hudCaption.setPosition(78, 21).setFontSize(portrait ? 9 : 7);
    this.hearts.forEach((heart, i) => heart.setX(16 + i * 17));
    this.overDim?.setSize(this.viewWidth, this.viewHeight);
    this.overLayer?.setPosition(this.viewWidth / 2, this.viewHeight / 2).setScale(Math.min(1.6, Math.max(1, this.viewHeight / 360)));
    for (const image of [...this.bg, ...this.clouds]) {
      const source = image.texture.getSourceImage() as HTMLImageElement;
      image.setSize(this.viewWidth, this.viewHeight).setTileScale(Math.max(1, this.viewHeight / source.height));
    }
    for (const child of this.children.list) if (child instanceof Phaser.GameObjects.Rectangle && child.depth < 0) child.setSize(this.viewWidth, this.viewHeight);
    this.drawCourse();
    this.familyPanel?.setPosition(this.viewWidth / 2, this.viewHeight / 2);
    if (this.state === 'ready') {
      this.startPrompt.setPosition(this.viewWidth / 2, this.viewHeight * 0.46).setFontSize(portrait ? 14 : 10);
      this.readySub.setPosition(this.viewWidth / 2, this.viewHeight * 0.46 + (portrait ? 55 : 40)).setFontSize(portrait ? 15 : 11);
      this.familyButton.setPosition(this.viewWidth / 2, this.viewHeight * 0.46 + (portrait ? 115 : 82));
    }
  }

  private buildBg(): void {
    this.add.rectangle(0, 0, this.viewWidth, this.viewHeight, 0x0e1730).setOrigin(0).setDepth(-10);
    this.bg.push(this.add.tileSprite(0, 0, this.viewWidth, this.viewHeight, 'bg_storm_sky').setOrigin(0).setAlpha(0.8).setDepth(-9));
    this.clouds.push(
      this.add.tileSprite(0, 0, this.viewWidth, this.viewHeight, 'bg_clouds').setOrigin(0).setAlpha(0.35).setDepth(-8),
      this.add.tileSprite(0, 0, this.viewWidth, this.viewHeight, 'bg_storm_trees').setOrigin(0).setAlpha(0.2).setDepth(-8),
    );
    this.add.rectangle(0, 0, this.viewWidth, this.viewHeight, 0x0b1020, 0.25).setOrigin(0).setDepth(-7);
    this.add.particles(0, 0, 'fx_streak', {
      x: { min: this.viewWidth, max: this.viewWidth + 40 },
      y: { min: 10, max: this.viewHeight - 10 },
      lifespan: 900, speedX: { min: -220, max: -120 }, scaleX: { start: 1, end: 0.2 },
      alpha: { start: 0.35, end: 0 }, frequency: 70, tint: 0x9fd8ff,
    }).setDepth(2);
  }

  private buildHud(): void {
    this.hudPanel = addPanel(this, this.viewWidth / 2, 18, 460, 26, 0x101528, 0.55, 0x3a4460);
    for (let i = 0; i < 3; i++) {
      this.hearts.push(this.add.image(42 + i * 14, 18, 'ui_heart').setScale(0.9));
    }
    this.hudScore = this.add.text(120, 12, '0', {
      fontFamily: FONT_SMALL, fontSize: '9px', color: '#f4e6c8',
    });
    this.hudBest = this.add.text(this.viewWidth - 12, 12, '', {
      fontFamily: FONT_SMALL, fontSize: '7px', color: '#f0c060',
    }).setOrigin(1, 0);
    this.hudCaption = this.add.text(120, 24, 'DISTANCE + ACORNS', {
      fontFamily: FONT_SMALL, fontSize: '5px', color: '#8a93b2',
    });

    this.startPrompt = this.add.text(this.viewWidth / 2, 130, actionGlyph('jump') + ' TO START', {
      fontFamily: '"Press Start 2P"', fontSize: '10px', color: '#f0c060',
    }).setOrigin(0.5).setDepth(30).setShadow(2, 2, '#000000', 0, true, true);
    if (!SaveManager.get().settings.reducedMotion) this.tweens.add({ targets: this.startPrompt, alpha: 0.45, duration: 650, yoyo: true, repeat: -1 });
    this.readySub = this.add.text(this.viewWidth / 2, 170, '', {
      fontFamily: FONT_SMALL, fontSize: '10px', color: '#9ff5ff',
      align: 'center', backgroundColor: '#141a2e', padding: { x: 12, y: 7 },
    }).setOrigin(0.5).setDepth(30).setInteractive({ useHandCursor: true })
      .on('pointerdown', () => this.changeClass());
    this.familyButton = this.add.text(this.viewWidth / 2, 214, 'FAMILY CHALLENGE', {
      fontFamily: FONT_SMALL, fontSize: '10px', color: '#f0c060', padding: { x: 16, y: 9 }, backgroundColor: '#141a2e',
    }).setOrigin(0.5).setDepth(30).setInteractive({ useHandCursor: true }).on('pointerdown', () => this.openFamily());
  }

  private refreshClass(): void {
    const rules = this.rules;
    this.player.maxHearts = this.player.hearts = rules.hearts;
    this.updateHearts();
    this.readySub.setText(`◀  ${rules.label}  ▶\n${rules.hearts} ${rules.hearts === 1 ? 'HEART' : 'HEARTS'}${this.sprintClass === 'gale' ? '  /  FAST, NARROW GATES' : ''}`);
    if (this.challenge) this.familyButton.setText(encodeChallenge(this.challenge));
    this.hudBest.setText(this.challenge ? encodeChallenge(this.challenge) : `${rules.label} BEST ${this.best.toLocaleString('en-US')}`);
  }

  private openFamily(): void {
    if (this.familyPanel) return;
    this.buildFamilyPanel('FAMILY CHALLENGE', () => {
      const items = [
        { label: `NEW ${this.rules.label} CODE`, action: () => this.scene.restart({ challenge: { seed: newSprintSeed(), category: this.sprintClass } }) },
        { label: 'ENTER BW1 CODE', action: () => this.openCodeEntry() },
        ...(this.challenge ? [{ label: 'LEADERBOARD', action: () => this.showLeaderboard(this.challenge!) }] : []),
        { label: 'BACK', action: () => this.closeFamily() },
      ];
      this.familyMenu = new Menu(this, items, { x: 0, y: -34, spacing: 29, fontSize: '9px', showHints: false });
    });
  }

  private buildFamilyPanel(title: string, build: () => void): void {
    this.closeFamily();
    this.overMenu?.setActive(false);
    const before = new Set(this.children.list);
    this.add.rectangle(0, 0, this.viewWidth * 2, this.viewHeight * 2, 0x090d19, 0.8).setInteractive();
    addPanel(this, 0, 0, 324, 208, 0x141a2e, 1, 0xc8b48a);
    this.add.text(0, -73, title, { fontFamily: FONT_SMALL, fontSize: '13px', color: '#f4e6c8' }).setOrigin(0.5);
    build();
    const objects = this.children.list.filter(object => !before.has(object));
    this.familyPanel = this.add.container(this.viewWidth / 2, this.viewHeight / 2, objects).setDepth(70);
  }

  private closeFamily(): void {
    this.familyMenu?.destroy();
    this.familyMenu = undefined;
    this.familyPanel?.destroy();
    this.familyPanel = undefined;
    this.codeText = undefined;
    this.overMenu?.setActive(true);
    this.inputMgr.reset();
  }

  private openCodeEntry(): void {
    this.codeCursor = 0;
    this.codeChars.fill(0);
    this.buildFamilyPanel('ENTER BW1 CODE', () => {
      const text = (x: number, y: number, value: string, size: number, color: string) => this.add.text(x, y, value, {
        fontFamily: FONT_SMALL, fontSize: `${size}px`, color, align: 'center', padding: { x: 9, y: 5 },
      }).setOrigin(0.5);
      this.codeText = text(0, -25, '', 13, '#9ff5ff');
      this.refreshCode();
      text(0, 20, 'LEFT / RIGHT: CURSOR    UP / DOWN: LETTER', 7, '#b3c9e8');
      const controls = [
        [-106, '◀', 'left'], [-70, '▼', 'down'], [-34, '▲', 'up'], [2, '▶', 'right'],
        [63, 'OK', 'confirm'], [117, 'BACK', 'back'],
      ] as const;
      for (const [x, label, action] of controls) {
        text(x, 55, label, 10, '#f0c060').setInteractive({ useHandCursor: true }).on('pointerdown', () => this.handleFamilyAction(action));
      }
    });
  }

  private refreshCode(invalid = false): void {
    const letters = this.codeChars.map(n => CODE_ALPHABET[n]);
    this.codeText?.setText(`BW1-${letters.join('')}\n${' '.repeat(4 + this.codeCursor)}↑${' '.repeat(5 - this.codeCursor)}${invalid ? '\nINVALID CODE' : ''}`);
  }

  private handleFamilyAction(action: string): void {
    if (action === 'back') { this.closeFamily(); return; }
    if (this.familyMenu) {
      if (action === 'up') this.familyMenu.move(-1);
      else if (action === 'down') this.familyMenu.move(1);
      else if (action === 'confirm') this.familyMenu.confirm();
      return;
    }
    if (!this.codeText) return;
    if (action === 'left' || action === 'right') this.codeCursor = Phaser.Math.Wrap(this.codeCursor + (action === 'left' ? -1 : 1), 0, 6);
    else if (action === 'up' || action === 'down') {
      const index = this.codeCursor;
      this.codeChars[index] = Phaser.Math.Wrap(this.codeChars[index] + (action === 'up' ? 1 : -1), 0, CODE_ALPHABET.length);
    } else if (action === 'confirm') {
      if (this.codeCursor < 5) this.codeCursor++;
      else {
        const challenge = decodeChallenge('BW1-' + this.codeChars.map(n => CODE_ALPHABET[n]).join(''));
        if (challenge) this.scene.restart({ challenge });
        else this.refreshCode(true);
        return;
      }
    }
    this.refreshCode();
  }

  private showLeaderboard(challenge: Challenge): void {
    this.buildFamilyPanel(encodeChallenge(challenge) + '  ' + SPRINT_CLASSES[challenge.category].label, () => {
      const ranked = SaveManager.challengeLeaderboard(challenge);
      const lines = ranked.length ? ranked.map((run, index) => `${index + 1}. ${run.player}    ${run.score} PTS    ${run.distance}m`) : ['NO COMPLETED RUNS'];
      this.add.text(0, -47, lines.join('\n'), { fontFamily: FONT_SMALL, fontSize: '9px', lineSpacing: 9, color: '#9ff5ff', align: 'center' }).setOrigin(0.5, 0);
      this.familyMenu = new Menu(this, [{ label: 'BACK', action: () => this.closeFamily() }], { x: 0, y: 63, fontSize: '10px', showHints: false });
    });
  }

  private changeClass(): void {
    if (this.challenge) return;
    this.sprintClass = this.sprintClass === 'classic' ? 'gale' : 'classic';
    this.refreshClass();
    AudioManager.sfx('ui_move', { volume: 0.4 });
  }

  private handleKey(e: KeyboardEvent): void {
    if (e.repeat) return;
    if (this.familyPanel) {
      const keys = { ArrowLeft: 'left', ArrowRight: 'right', ArrowUp: 'up', ArrowDown: 'down', Enter: 'confirm', ' ': 'confirm', Escape: 'back' } as const;
      const action = keys[e.key as keyof typeof keys];
      if (action) this.handleFamilyAction(action);
      return;
    }
    if (this.state === 'ready' && (e.key === 'c' || e.key === 'C')) { this.openFamily(); return; }
    if (this.state === 'ready' && (e.key === 'ArrowLeft' || e.key === 'ArrowRight')) {
      e.stopPropagation(); this.changeClass(); return;
    }
    if (this.state === 'ready' && e.key === 'Enter') {
      this.startSprint();
      return;
    }
    if (this.state === 'over') {
      this.overMenu?.handleKey(e);
      return;
    }
  }

  private startSprint(flap = false): void {
    if (this.state !== 'ready' || this.familyPanel) return;
    this.state = 'playing';
    this.run = new SprintRun(this.challenge?.seed ?? newSprintSeed(), this.sprintClass);
    this.queuedFlap = flap;
    this.startPrompt.destroy(); this.readySub.destroy(); this.familyButton.destroy();
    AudioManager.sfx('ui_confirm', { volume: 0.5 });
    this.drawCourse();
  }

  pauseForApp(): void {
    if (!this.scene.isActive() || this.state === 'over') return;
    if (!this.challenge) SaveManager.setBonusBest(this.score, this.sprintClass);
    this.inputMgr.reset();
    this.scene.launch('Pause', { target: 'SkySprint', sprintClass: this.sprintClass, challenge: this.challenge });
    this.scene.pause();
  }

  override update(_time: number, delta: number): void {
    const time = playTime(this);
    const dt = Math.min(delta, 50);
    this.inputMgr.update(dt);
    if (this.inputMgr.pressedPause && this.state !== 'over') { this.pauseForApp(); return; }
    if (this.familyPanel) { this.inputMgr.clearFrameFlags(); return; }
    const jump = this.inputMgr.consumeJump();
    if (this.state === 'ready' && jump) this.startSprint(true);

    this.bg.forEach((b, i) => { b.tilePositionX += dt * (0.004 + i * 0.002); });
    this.clouds.forEach((c, i) => { c.tilePositionX += dt * (0.02 + i * 0.03) * (this.run ? 2 : 0.4); });

    if (this.state !== 'playing' || !this.run) {
      if (this.state === 'ready') this.player.setY(this.courseTop + (132 + Math.sin(time / 700) * 4) * this.courseScale);
      this.inputMgr.clearFrameFlags();
      return;
    }

    this.queuedFlap ||= jump;
    this.frameCarry += dt * 60;
    while (this.frameCarry >= 1000 && this.run.hearts > 0) {
      this.frameCarry -= 1000;
      const event = this.run.step(this.queuedFlap, this.inputMgr.jumpHeld);
      this.queuedFlap = false;
      if (event.flapped) {
        this.player.play(this.player.animation('jump'), true);
        AudioManager.sfx('flap', { volume: 0.45 });
      }
      if (event.hit) {
        this.fx.shake(0.007, 160);
        this.fx.hit(this.player.x, this.player.y - 12, 0xff9a9a);
        AudioManager.sfx('hurt', { volume: 0.45 });
      }
      if (event.acorns) {
        this.fx.pickup(this.player.x, this.player.y - 10, 0xffd76a);
        AudioManager.sfx('coin', { volume: 0.35 });
      }
    }
    this.score = this.run.score;
    this.distance = this.run.distance;
    this.player.hearts = this.run.hearts;
    this.player.setAlpha(this.run.protectionMs && Math.floor(this.run.tick / 4) % 2 === 0 ? 0.38 : 1);
    this.drawCourse();
    this.updateHearts();
    this.hudScore.setText(this.run.blocked ? (this.run.blocked === 'rise' ? 'HOLD TO RISE' : 'LET GO TO DROP')
      : this.score.toLocaleString('en-US') + '   ·   ' + Math.floor(this.distance) + 'm');
    if (!this.run.hearts) { this.gameOver(); return; }

    this.flashTimer -= dt;
    if (this.flashTimer <= 0 && !SaveManager.get().settings.reducedMotion) {
      this.flashTimer = 4200 + Math.random() * 3000;
      const bolt = this.add.rectangle(Phaser.Math.Between(60, 420), 0, 2, this.viewHeight, 0xffffff, 0.0).setOrigin(0.5, 0);
      this.tweens.add({ targets: bolt, alpha: 0.5, duration: 60, yoyo: true, onComplete: () => bolt.destroy() });
      AudioManager.sfx('bump', { volume: 0.08, rate: 0.5 });
    }

    this.inputMgr.clearFrameFlags();
  }

  private get courseScale(): number {
    return Math.min(this.viewWidth / SPRINT_CANONICAL.width, (this.viewHeight - 36) / SPRINT_CANONICAL.height);
  }
  private get courseLeft(): number { return (this.viewWidth - SPRINT_CANONICAL.width * this.courseScale) / 2; }
  private get courseTop(): number { return 36 + (this.viewHeight - 36 - SPRINT_CANONICAL.height * this.courseScale) / 2; }

  private drawCourse(): void {
    const scale = this.courseScale;
    const left = this.courseLeft;
    const top = this.courseTop;
    this.player.setPosition(left + SPRINT_COURIER_X * scale, top + (this.run?.y ?? 132) * scale);
    if (!this.run) return;
    const active = this.run.gates;
    for (let i = this.gates.length - 1; i >= 0; i--) {
      const gate = this.gates[i];
      if (active.some(spec => spec.index === gate.index)) continue;
      gate.spikes?.destroy(); gate.top.destroy(); gate.bottom.destroy(); gate.trimTop.destroy(); gate.trimBottom.destroy();
      this.gates.splice(i, 1);
    }
    for (const spec of active) {
      const gate = this.gates.find(view => view.index === spec.index) ?? this.drawGate(spec);
      gate.x = spec.x - this.run.distance;
      const x = left + gate.x * scale;
      const w = SPRINT_CANONICAL.gateWidth * scale;
      const gapTop = (spec.gapY - Math.floor(spec.gapH / 2)) * scale;
      const gapBottom = (spec.gapY + Math.floor(spec.gapH / 2)) * scale;
      gate.spikes?.setPosition(x + SPIKE_OFFSET * scale, top + 236 * scale).setScale(scale);
      gate.top.setPosition(x, top).setSize(w, gapTop);
      gate.bottom.setPosition(x, top + gapBottom).setSize(w, SPRINT_CANONICAL.height * scale - gapBottom);
      gate.trimTop.setPosition(x, top + gapTop).setSize(w, 3 * scale);
      gate.trimBottom.setPosition(x, top + gapBottom).setSize(w, 3 * scale);
    }
    const live = active.flatMap(gate => gate.acorns);
    for (let i = this.coins.length - 1; i >= 0; i--) {
      const coin = this.coins[i];
      if (live.some(acorn => acorn.x === coin.x && acorn.y === coin.y)) continue;
      coin.sprite.destroy();
      this.coins.splice(i, 1);
    }
    for (const acorn of live) {
      let coin = this.coins.find(view => view.x === acorn.x && view.y === acorn.y);
      if (!coin) {
        const sprite = this.add.sprite(0, 0, 'acorn').setDepth(8);
        sprite.play('acorn-spin');
        coin = { sprite, ...acorn };
        this.coins.push(coin);
      }
      coin.sprite.setPosition(left + (coin.x - this.run.distance) * scale, top + coin.y * scale).setScale(scale);
    }
  }

  private drawGate(spec: RunGate): Gate {
    const top = this.add.tileSprite(0, 0, 34, 1, 'storm_fill').setOrigin(0.5, 0).setDepth(6);
    const bottom = this.add.tileSprite(0, 0, 34, 1, 'storm_fill').setOrigin(0.5, 0).setDepth(6);
    const trimTop = this.add.rectangle(0, 0, 34, 3, 0x4edac5, 0.85).setDepth(7);
    const trimBottom = this.add.rectangle(0, 0, 34, 3, 0x4edac5, 0.85).setDepth(7);
    const spikes = spec.spikes ? this.add.graphics().setDepth(7) : undefined;
    if (spikes) {
      spikes.fillStyle(0x461336).fillRect(-16, -5, 32, 6);
      for (const x of [-10, 0, 10]) {
        spikes.lineStyle(2, 0x461336).strokeTriangle(x - 5, -3, x, -20, x + 5, -3);
        spikes.fillStyle(0xff3048).fillTriangle(x - 5, -3, x, -20, x + 5, -3);
        spikes.fillStyle(0xfff4bf).fillTriangle(x - 2, -13, x, -20, x + 2, -13);
      }
    }
    const gate = { spikes, x: spec.x, index: spec.index, gapY: spec.gapY, gapH: spec.gapH, top, bottom, trimTop, trimBottom };
    this.gates.push(gate);
    return gate;
  }

  private updateHearts(): void {
    this.hearts.forEach((h, i) => h.setVisible(i < this.player.hearts));
  }

  private gameOver(): void {
    if (this.state === 'over') return;
    this.state = 'over';
    if (this.startPrompt.active) this.startPrompt.destroy();
    if (this.readySub.active) this.readySub.destroy();
    if (this.familyButton.active) this.familyButton.destroy();
    this.player.controlLocked = true;
    this.player.kill();
    this.inputMgr.reset();
    this.player.body.velocity.set(0, -90);
    AudioManager.stopMusic(500);
    AudioManager.sfx('defeat', { volume: 0.5, rate: 0.7 });
    const challenge = this.challenge;
    if (challenge && this.run) SaveManager.recordChallenge(challenge, this.score, this.distance, this.run.tick);
    else if (!challenge) SaveManager.setBonusBest(this.score, this.sprintClass);
    this.hudBest.setText(challenge ? encodeChallenge(challenge) : `${this.rules.label} BEST ${this.best.toLocaleString('en-US')}`);

    this.time.delayedCall(500, () => {
      this.player.body.setVelocity(0);
      this.overDim = this.add.rectangle(0, 0, this.viewWidth, this.viewHeight, 0x05070d, 0.78).setOrigin(0).setDepth(50);
      const before = new Set(this.children.list);
      addPanel(this, this.viewWidth / 2, 132, 280, 190, 0x141a2e, 0.98, 0xc8b48a).setDepth(51);
      this.add.text(this.viewWidth / 2, 78, `${this.rules.label} SPRINT OVER`, {
        fontFamily: '"Press Start 2P"', fontSize: '14px', color: '#e4546a',
      }).setOrigin(0.5).setDepth(52).setShadow(2, 2, '#000000', 0, true, true);
      this.add.text(this.viewWidth / 2, 104, `SCORE ${this.score.toLocaleString('en-US')}   ·   ${Math.floor(this.distance)}m`, {
        fontFamily: FONT_SMALL, fontSize: '8px', color: '#f4e6c8',
      }).setOrigin(0.5).setDepth(52);
      this.add.text(this.viewWidth / 2, 118, challenge ? encodeChallenge(challenge) : `BEST ${this.best.toLocaleString('en-US')}`, {
        fontFamily: FONT_SMALL, fontSize: '7px', color: '#f0c060',
      }).setOrigin(0.5).setDepth(52);
      const items = [
        { label: 'FLY AGAIN', action: () => this.scene.restart({ sprintClass: this.sprintClass, challenge }) },
        ...(challenge ? [
          { label: 'PASS TO NEXT PLAYER', action: () => {
            const slots = [1, 2, 3] as const;
            SaveManager.switchProfile(slots[SaveManager.get().slot % slots.length]);
            this.scene.restart({ challenge });
          } },
          { label: 'LEADERBOARD', action: () => this.showLeaderboard(challenge) },
        ] : []),
        { label: 'WORLD MAP', action: () => this.scene.start('WorldMap') },
        { label: 'TITLE', action: () => this.scene.start('Title') },
      ];
      this.overMenu = new Menu(this, items, { x: this.viewWidth / 2, y: challenge ? 142 : 152, spacing: challenge ? 17 : 24, align: 'center', fontSize: challenge ? '8px' : '10px', showHints: false });
      const objects = this.children.list.filter(o => !before.has(o)) as (Phaser.GameObjects.GameObject & { x: number; y: number })[];
      for (const object of objects) { object.x -= this.viewWidth / 2; object.y -= 132; }
      this.overLayer = this.add.container(this.viewWidth / 2, this.viewHeight / 2, objects).setDepth(51);
      this.resizeViewport();
    });
  }
}
