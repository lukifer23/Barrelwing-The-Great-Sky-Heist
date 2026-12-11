import Phaser from 'phaser';
import { FONT_SMALL, GAME_HEIGHT, GAME_WIDTH } from '../config';
import { MAIN_LEVELS, TRIALS, WORLD_NAMES, type Stage } from '../data/levels';
import { RATING_COLORS, RATING_LABELS } from '../data/levels/types';
import { AudioManager } from '../systems/AudioManager';
import { courierLevel, SaveManager } from '../systems/SaveManager';
import { STAMPS, STAMP_LABELS } from '../data/mastery';
import { bindGamepadActions } from '../ui/MenuInput';
import { Menu } from '../ui/Menu';

interface NodeView {
  id: number;
  x: number;
  y: number;
  ring: Phaser.GameObjects.Arc;
  disc: Phaser.GameObjects.Arc;
  label: Phaser.GameObjects.Text;
  gems: Phaser.GameObjects.Image[];
  stars: Phaser.GameObjects.Text;
  lock: Phaser.GameObjects.Text;
}

const WORLDS = [...new Set(MAIN_LEVELS.map(stage => stage.world))];
const chapter = (world: Stage['world']) => MAIN_LEVELS.filter(stage => stage.world === world);

export class WorldMapScene extends Phaser.Scene {
  private nodes: NodeView[] = [];
  private selected = 0;
  private cover = false;
  private isCover(): boolean { return this.scale.height > this.scale.width * 1.35; }
  private adapt = () => {
    if (this.scene.isActive() && this.cover !== this.isCover()) this.scene.restart({ trials: this.trialMode, selected: this.selected });
  };
  private trialMode = false;
  private list: Stage[] = [];
  private footer: { text: Phaser.GameObjects.Text; action: () => void }[] = [];
  private footerIndex = -1;
  private infoTitle!: Phaser.GameObjects.Text;
  private infoMeta!: Phaser.GameObjects.Text;
  private infoGems!: Phaser.GameObjects.Text;
  private infoHint!: Phaser.GameObjects.Text;
  private bgClouds: Phaser.GameObjects.TileSprite[] = [];
  private keyHandler!: (e: KeyboardEvent) => void;
  private entryMenu: Menu | null = null;
  private entryOverlay: Phaser.GameObjects.Container | null = null;

  constructor() { super('WorldMap'); }

  init(data: { trials?: boolean; selected?: number }): void {
    this.trialMode = !!data?.trials;
    this.nodes = [];
    this.bgClouds = [];
    this.entryMenu = null;
    this.entryOverlay = null;
    this.footer = [];
    this.footerIndex = -1;
    this.list = this.trialMode ? [...TRIALS] : [...MAIN_LEVELS];
    const frontier = this.list.findIndex(stage => stage.id === SaveManager.get().unlocked);
    this.selected = Phaser.Math.Clamp(data?.selected ?? Math.max(0, frontier), 0, this.list.length - 1);
  }

  create(): void {
    this.cameras.main.fadeIn(240, 0, 0, 0);
    this.cover = this.isCover();
    this.buildBackdrop();
    this.buildHeader();
    this.buildNodes();
    if (!this.trialMode && !this.cover) this.buildPaths();
    this.buildInfoPanel();
    this.buildFooter();

    AudioManager.playMusic('title', { fade: 400 });
    this.keyHandler = (e) => this.handleKey(e);
    this.input.keyboard?.on('keydown', this.keyHandler);
    bindGamepadActions(this, action => {
      if (this.entryMenu) {
        if (action === 'back') this.closeEntryMenu();
        else if (action === 'up') this.entryMenu.move(-1);
        else if (action === 'down') this.entryMenu.move(1);
        else if (action === 'confirm') this.entryMenu.confirm();
        return;
      }
      if (action === 'tab' || this.footerIndex >= 0) {
        if (action === 'tab' || action === 'back') this.focusFooter(this.footerIndex < 0 ? 0 : -1);
        else if (action === 'left' || action === 'right') this.moveFooter(action === 'left' ? -1 : 1);
        else if (action === 'confirm') this.footer[this.footerIndex].action();
        return;
      }
      if (action === 'back') { this.scene.start(this.trialMode ? 'WorldMap' : 'Title'); return; }
      if (action === 'confirm') { this.enterSelected(); return; }
      if (action === 'attack') { this.openWorkshop(); return; }
      if (action === 'pause') { if (SaveManager.get().bonusUnlocked) this.scene.start('SkySprint'); return; }
      if (action === 'up' || action === 'down' || action === 'left' || action === 'right') this.moveDirection(action);
    });
    this.scale.on(Phaser.Scale.Events.RESIZE, this.adapt);
    this.events.on(Phaser.Scenes.Events.RESUME, this.adapt);
    this.events.once(Phaser.Scenes.Events.SHUTDOWN, () => {
      this.scale.off(Phaser.Scale.Events.RESIZE, this.adapt);
      this.events.off(Phaser.Scenes.Events.RESUME, this.adapt);
      this.input.keyboard?.off('keydown', this.keyHandler);
    });
    this.refreshSelection();
  }

  private buildBackdrop(): void {
    this.add.rectangle(0, 0, GAME_WIDTH, GAME_HEIGHT, 0x0b1020).setOrigin(0);
    this.add.tileSprite(0, 0, GAME_WIDTH, 190, 'bg_forest_sky').setOrigin(0).setAlpha(0.55);
    this.add.tileSprite(0, 0, GAME_WIDTH, GAME_HEIGHT, 'bg_storm_sky').setOrigin(0).setAlpha(0.45);
    this.bgClouds.push(
      this.add.tileSprite(0, 30, GAME_WIDTH, 200, 'bg_forest_clouds').setOrigin(0).setAlpha(0.14),
      this.add.tileSprite(0, 80, GAME_WIDTH, 190, 'bg_storm_mid').setOrigin(0).setAlpha(0.4),
    );
    // floating islands
    for (const [x, y, s] of [[70, 224, 0.9], [210, 236, 0.7], [350, 228, 0.8], [450, 240, 0.6]] as const) {
      this.add.image(x, y, 'branch3').setScale(s).setAlpha(0.35).setTint(0x5b6a9a);
    }
    this.add.rectangle(0, 0, GAME_WIDTH, GAME_HEIGHT, 0x0b1020, 0.35).setOrigin(0);
  }

  private buildHeader(): void {
    this.add.text(240, this.cover ? 13 : 22, this.trialMode ? 'SKY TRIALS' : 'SKY MAP', {
      fontFamily: '"Press Start 2P"', fontSize: '15px', color: this.trialMode ? '#9ff5ff' : '#f4e6c8',
    }).setOrigin(0.5).setShadow(2, 2, '#000000', 0, true, true);
    this.add.rectangle(240, this.cover ? 21 : 36, 180, 1, 0x6b5a3a, 0.8);
    const rank = courierLevel(SaveManager.get());
    this.add.text(this.cover ? 20 : 10, this.cover ? 25 : 12, `COURIER LV ${rank.level}\n${rank.toNext ? `${rank.toNext} SHARDS TO NEXT` : 'MASTER COURIER'}`, { fontFamily: FONT_SMALL, fontSize: '7px', color: '#9ff5ff' });
    if (this.trialMode) {
      this.add.text(240, this.cover ? 70 : 46, 'POST-CAMPAIGN REMIXES  ·  THE SKY REMEMBERS', {
        fontFamily: FONT_SMALL, fontSize: '7px', color: '#9fb0d0',
      }).setOrigin(0.5);
      this.add.text(this.cover ? GAME_WIDTH - 20 : 10, this.cover ? 25 : 32, `TRIAL GEMS ${SaveManager.trialGems}/${TRIALS.length * 3}`, {
        fontFamily: FONT_SMALL, fontSize: '7px', color: '#9ff5ff',
      }).setOrigin(this.cover ? 1 : 0, 0);
      return;
    }

    WORLDS.forEach((w, i) => {
      const x = GAME_WIDTH * (i + 0.5) / WORLDS.length;
      const unlocked = chapter(w).some(stage => SaveManager.isLevelAvailable(stage.id));
      this.add.text(this.cover ? 240 : x, this.cover ? 70 + 46 * i : 52, WORLD_NAMES[w], {
        fontFamily: FONT_SMALL, fontSize: '8px',
        color: unlocked ? '#f0c060' : '#5a6480',
      }).setOrigin(0.5);
    });

    const d = SaveManager.get();
    const total = MAIN_LEVELS.reduce((n, l) => n + (d.levels[l.id]?.completed ? 1 : 0), 0);
    const gems = MAIN_LEVELS.reduce((n, l) => n + (d.levels[l.id]?.gems.filter(Boolean).length ?? 0), 0);
    this.add.text(this.cover ? GAME_WIDTH - 20 : 10, this.cover ? 25 : 32, `${total}/${MAIN_LEVELS.length} STAGES   ·   ${gems}/${MAIN_LEVELS.length * 3} GEMS`, {
      fontFamily: FONT_SMALL, fontSize: '7px', color: '#9fb0d0',
    }).setOrigin(this.cover ? 1 : 0, 0);
  }

  private buildPaths(): void {
    const g = this.add.graphics().setDepth(-1);
    g.lineStyle(2, 0x6b5a3a, 0.55);
    this.children.moveBelow(g, this.nodes[0].ring);
    g.setDepth(0);
    for (let i = 1; i < this.nodes.length; i++) {
      const a = this.nodes[i - 1], b = this.nodes[i];
      g.strokeLineShape(new Phaser.Geom.Line(a.x, a.y, b.x, b.y));
    }
  }

  private buildNodes(): void {
    const save = SaveManager.get();
    const columns = Math.ceil(this.list.length / 2);
    this.list.forEach((level, i) => {
      const group = chapter(level.world);
      const row = group.indexOf(level);
      const world = WORLDS.indexOf(level.world);
      const pos = this.cover && !this.trialMode
        ? { x: GAME_WIDTH * (row + 0.5) / group.length, y: 90 + world * 46 }
        : this.trialMode && this.cover ? { x: 80 + (i % 3) * 160, y: 90 + Math.floor(i / 3) * 46 }
        : this.trialMode ? { x: GAME_WIDTH * ((i % columns) + 0.5) / columns, y: 116 + Math.floor(i / columns) * 64 }
        : { x: GAME_WIDTH * (world + 0.5) / WORLDS.length + (row % 2 ? 28 : -14), y: 192 - row * (98 / Math.max(1, group.length - 1)) };
      const unlocked = SaveManager.isLevelAvailable(level.id);
      const rec = save.levels[level.id];

      const ring = this.add.circle(pos.x, pos.y, 20, 0x0b1020, 0.9).setStrokeStyle(2, unlocked ? 0xc8b48a : 0x3a4460);
      const disc = this.add.circle(pos.x, pos.y, 16, unlocked ? 0x1d2540 : 0x141a2e, 1).setStrokeStyle(1, unlocked ? 0x6b5a3a : 0x2a3350);
      const label = this.add.text(pos.x, pos.y - 1, String(level.order), {
        fontFamily: '"Press Start 2P"', fontSize: '10px',
        color: unlocked ? '#f4e6c8' : '#5a6480',
      }).setOrigin(0.5);
      const lock = this.add.text(pos.x, pos.y + (this.cover ? 9 : 20), unlocked ? '' : 'LOCKED', {
        fontFamily: FONT_SMALL, fontSize: '5px', color: '#5a6480',
      }).setOrigin(0.5);
      const stars = this.add.text(pos.x, pos.y + (this.cover ? 9 : 23), unlocked && rec.completed ? RATING_LABELS[rec.rating] : '', {
        fontFamily: FONT_SMALL, fontSize: '5px', color: RATING_COLORS[rec.rating],
      }).setOrigin(0.5);

      const gems: Phaser.GameObjects.Image[] = [];
      for (let gi = 0; gi < 3; gi++) {
        gems.push(this.add.image(pos.x - 8 + gi * 8, pos.y - (this.cover ? 9 : 24), 'ui_gem').setScale(0.45)
          .setAlpha(rec.gems[gi] ? 1 : 0.2));
      }

      if (this.trialMode && !this.cover) {
        this.add.text(pos.x, pos.y - 34, `TRIAL ${i + 1}`, {
          fontFamily: FONT_SMALL, fontSize: '7px', color: '#9ff5ff',
        }).setOrigin(0.5);
      }
      const hit = this.add.circle(pos.x, pos.y, 24, 0xffffff, 0.001).setInteractive({ useHandCursor: unlocked });
      hit.on('pointerover', () => { if (!this.entryMenu) { this.selected = i; this.refreshSelection(); } });
      hit.on('pointerdown', () => { this.selected = i; this.refreshSelection(); this.enterSelected(); });

      this.nodes.push({ id: level.id, x: pos.x, y: pos.y, ring, disc, label, gems, stars, lock });
    });
  }

  private buildInfoPanel(): void {
    const panel = this.add.rectangle(240, 232, 448, 54, 0x101528, 0.88).setStrokeStyle(1, 0x6b5a3a, 0.9);
    this.infoTitle = this.add.text(24, 212, '', {
      fontFamily: FONT_SMALL, fontSize: '10px', color: '#f4e6c8',
    });
    this.infoMeta = this.add.text(24, 228, '', {
      fontFamily: FONT_SMALL, fontSize: '7px', color: '#9fb0d0',
    });
    this.infoGems = this.add.text(24, 241, '', {
      fontFamily: FONT_SMALL, fontSize: '6px', color: '#9fb0d0',
    });
    this.infoHint = this.add.text(GAME_WIDTH - 20, 244, this.trialMode ? 'ENTER — ENTER TRIAL' : 'ENTER — PLAY', {
      fontFamily: FONT_SMALL, fontSize: '7px', color: '#f0c060',
    }).setOrigin(1, 0);
    panel.setDepth(0);
  }

  private openWorkshop(): void { this.scene.pause(); this.scene.launch('Workshop'); }

  private buildFooter(): void {
    const touch = window.matchMedia('(pointer: coarse)').matches;
    const button = (x: number, label: string, action: () => void) => {
      const text = this.add.text(
        this.cover ? ({ 40: 58, 150: 230, 270: 401, 370: 150, 440: 326 }[x] ?? x) : x,
        this.cover ? x >= 370 ? 58 : 44 : 68, label, { fontFamily: FONT_SMALL, fontSize: '7px', color: '#f0c060', padding: { x: 4, y: 4 } }).setOrigin(0.5).setInteractive({ useHandCursor: true }).on('pointerdown', action);
      this.footer.push({ text, action });
      return text;
    };
    button(40, 'BACK', () => this.scene.start(this.trialMode ? 'WorldMap' : 'Title'));
    const workshop = button(150, `${touch ? '' : 'U · '}UPGRADES (${SaveManager.shards})`, () => this.openWorkshop());
    const refreshBalance = () => workshop.setText(`${touch ? '' : 'U · '}UPGRADES (${SaveManager.shards})`);
    this.events.on(Phaser.Scenes.Events.RESUME, refreshBalance);
    this.events.once(Phaser.Scenes.Events.SHUTDOWN, () => this.events.off(Phaser.Scenes.Events.RESUME, refreshBalance));
    button(270, 'COURIERS', () => { this.scene.pause(); this.scene.launch('Characters', { from: 'WorldMap' }); });
    if (SaveManager.get().completedGame) button(370, this.trialMode ? 'CAMPAIGN' : 'TRIALS', () => this.scene.restart({ trials: !this.trialMode }));
    if (SaveManager.get().bonusUnlocked) button(440, 'SPRINT', () => this.scene.start('SkySprint'));
    if (touch) return;
    this.add.text(12, GAME_HEIGHT - 6, 'TAB / SHOULDER — MAP MENU', {
      fontFamily: FONT_SMALL, fontSize: '6px', color: '#9fb0d0',
    }).setOrigin(0, 1).setAlpha(0.8);
    if (this.trialMode) return;
    if (SaveManager.get().bonusUnlocked) {
      this.add.text(GAME_WIDTH - 12, GAME_HEIGHT - 6, 'K — SKY SPRINT', {
        fontFamily: FONT_SMALL, fontSize: '6px', color: '#67e8f9',
      }).setOrigin(1, 1).setAlpha(0.9);
    }
  }

  private focusFooter(index: number): void {
    this.footerIndex = index;
    this.footer.forEach(({ text }, i) => text.setBackgroundColor(i === index ? '#523d22' : ''));
  }

  private moveFooter(delta: number): void {
    this.focusFooter(Phaser.Math.Wrap(this.footerIndex + delta, 0, this.footer.length));
    AudioManager.sfx('ui_move', { volume: 0.4 });
  }

  private refreshSelection(): void {
    const save = SaveManager.get();
    this.nodes.forEach((n, i) => {
      const active = i === this.selected;
      const unlocked = SaveManager.isLevelAvailable(n.id);
      n.ring.setStrokeStyle(2, active ? 0xf0c060 : unlocked ? 0xc8b48a : 0x3a4460);
      n.ring.setScale(active ? 1.12 : 1);
      n.disc.setFillStyle(active ? 0x2a3350 : unlocked ? 0x1d2540 : 0x141a2e, 1);
      n.label.setColor(unlocked ? (active ? '#f0c060' : '#f4e6c8') : '#5a6480');
    });
    const level = this.list[this.selected];
    const rec = save.levels[level.id];
    const unlocked = SaveManager.isLevelAvailable(level.id);
    this.infoTitle.setText(`${this.trialMode ? 'TRIAL' : String(level.order).padStart(2, '0')}  ${level.name.toUpperCase()}`);
    if (!unlocked) {
      this.infoMeta.setText(this.trialMode ? 'FINISH THE CAMPAIGN TO UNLOCK SKY TRIALS' : 'CLEAR THE PREVIOUS STAGE TO UNLOCK');
      this.infoGems.setText('');
      this.infoHint.setText('');
      return;
    }
    const time = rec.bestTimeMs ? this.formatTime(rec.bestTimeMs) : '—';
    const legacy = rec.legacyTimeMs || rec.legacyScore
      ? `   ·   LEGACY ${rec.legacyScore.toLocaleString('en-US')} / ${rec.legacyTimeMs ? this.formatTime(rec.legacyTimeMs) : '—'}` : '';
    const score = rec.bestScore ? rec.bestScore.toLocaleString('en-US') : '—';
    this.infoMeta.setText(`BEST ${score}   ·   TIME ${time}${legacy}`);
    const gems = rec.gems.filter(Boolean).length;
    this.infoGems.setText(`GEMS ${gems}/3 · ${RATING_LABELS[rec.rating]} · PAR ${this.formatTime(level.parTime * 1000)}\nSTAMPS: ${STAMPS.map(key => `${rec.mastery[key] ? '+' : '-'}${STAMP_LABELS[key]}`).join(' / ')}`);
    const suspended = save.run?.levelId === level.id;
    this.infoHint.setText(suspended ? 'CHECKPOINT SAVED' : window.matchMedia('(pointer: coarse)').matches ? '' : rec.completed ? 'ENTER — REPLAY' : 'ENTER — PLAY');
  }

  private formatTime(ms: number): string {
    const s = Math.floor(ms / 1000);
    return `${Math.floor(s / 60)}:${String(s % 60).padStart(2, '0')}`;
  }

  private moveDirection(action: 'up' | 'down' | 'left' | 'right'): void {
    if (this.cover && this.trialMode) {
      const delta = action === 'up' ? -3 : action === 'down' ? 3 : action === 'left' ? -1 : 1;
      this.selected = Phaser.Math.Clamp(this.selected + delta, 0, this.list.length - 1);
      AudioManager.sfx('ui_move', { volume: 0.4 }); this.refreshSelection(); return;
    }
    if (this.trialMode) {
      const columns = Math.ceil(this.list.length / 2);
      const step = action === 'left' ? -1 : action === 'right' ? 1 : action === 'up' ? -columns : columns;
      this.selected = Math.abs(step) === 1 ? Phaser.Math.Wrap(this.selected + step, 0, this.list.length)
        : Phaser.Math.Clamp(this.selected + step, 0, this.list.length - 1);
      AudioManager.sfx('ui_move', { volume: 0.4 }); this.refreshSelection(); return;
    }
    const level = this.list[this.selected];
    const world = WORLDS.indexOf(level.world);
    const row = chapter(level.world).indexOf(level);
    const along = this.cover ? action === 'right' || action === 'left' : action === 'up' || action === 'down';
    const delta = action === 'right' || (this.cover ? action === 'down' : action === 'up') ? 1 : -1;
    const targetWorld = WORLDS[Phaser.Math.Clamp(world + (along ? 0 : delta), 0, WORLDS.length - 1)];
    const targetChapter = chapter(targetWorld);
    const target = targetChapter[Phaser.Math.Clamp(row + (along ? delta : 0), 0, targetChapter.length - 1)];
    this.selected = this.list.indexOf(target);
    AudioManager.sfx('ui_move', { volume: 0.4 }); this.refreshSelection();
  }

  private handleKey(e: KeyboardEvent): void {
    if (this.entryMenu) {
      if (e.key === 'Escape') this.closeEntryMenu();
      else this.entryMenu.handleKey(e);
      return;
    }
    if (e.repeat) return;
    const key = e.key.toLowerCase();
    const directions = { arrowleft: 'left', a: 'left', arrowright: 'right', d: 'right', arrowup: 'up', w: 'up', arrowdown: 'down', s: 'down' } as const;
    const direction = directions[key as keyof typeof directions];
    if (key === 'tab') {
      e.preventDefault();
      this.focusFooter(this.footerIndex < 0 ? 0 : -1);
    } else if (this.footerIndex >= 0) {
      if (key === 'escape') this.focusFooter(-1);
      else if (direction === 'left' || direction === 'right') this.moveFooter(direction === 'left' ? -1 : 1);
      else if (key === 'enter' || key === ' ') this.footer[this.footerIndex].action();
    } else if (direction) this.moveDirection(direction);
    else if (key === 'enter' || key === ' ') this.enterSelected();
    else if (key === 'escape') this.scene.start(this.trialMode ? 'WorldMap' : 'Title');
    else if (key === 'u') this.openWorkshop();
    else if (key === 'k' && SaveManager.get().bonusUnlocked) {
      this.scene.start('SkySprint');
    }
  }

  private enterSelected(): void {
    const level = this.list[this.selected];
    if (!SaveManager.isLevelAvailable(level.id)) {
      AudioManager.sfx('bump', { volume: 0.4, rate: 0.8 });
      return;
    }
    if (this.entryMenu) return;
    const start = (id: number, resume?: boolean) => {
      AudioManager.sfx('ui_confirm', { volume: 0.5 });
      AudioManager.stopMusic(250);
      this.scene.start('Game', { levelId: id, resume });
    };
    const run = SaveManager.get().run;
    if (!run) { start(level.id); return; }
    const sameStage = run.levelId === level.id;
    const shade = this.add.rectangle(0, 0, GAME_WIDTH, GAME_HEIGHT, 0x05070d, 0.82).setOrigin(0).setInteractive();
    const panel = this.add.rectangle(240, 135, 352, 140, 0x141a2e).setStrokeStyle(2, 0xc8b48a);
    const heading = this.add.text(240, 96, 'SUSPENDED DELIVERY', { fontFamily: FONT_SMALL, fontSize: '12px', color: '#f4e6c8' }).setOrigin(0.5);
    this.entryOverlay = this.add.container(0, 0, [shade, panel, heading]).setDepth(300);
    this.entryMenu = new Menu(this, [
      { label: 'RESUME SAVED DELIVERY', action: () => start(run.levelId, true) },
      { label: sameStage ? 'RESTART FROM BEGINNING' : 'REPLACE SAVE AND START STAGE', action: () => start(level.id) },
      { label: 'BACK', action: () => this.closeEntryMenu() },
    ], { x: 240, y: 122, spacing: 23, fontSize: '8px', showHints: false, depth: 301 });
  }

  private closeEntryMenu(): void {
    this.entryMenu?.destroy();
    this.entryOverlay?.destroy();
    this.entryMenu = null;
    this.entryOverlay = null;
  }

  override update(_t: number, delta: number): void {
    if (SaveManager.get().settings.reducedMotion) return;
    for (const c of this.bgClouds) c.tilePositionX += delta * 0.004;
    this.nodes.forEach((n, i) => {
      if (i === this.selected) n.ring.setScale(1.1 + Math.sin(this.time.now / 260) * 0.05);
    });
  }
}
