import Phaser from 'phaser';
import type { SprintClass } from '../data/sprint';
import type { Challenge } from '../data/sprint/challenge';
import { getLevel } from '../data/levels';
import { FONT_SMALL, GAME_HEIGHT, GAME_WIDTH } from '../config';
import { AudioManager } from '../systems/AudioManager';
import { Menu, addPanel } from '../ui/Menu';
import { bindGamepadActions } from '../ui/MenuInput';

export class PauseScene extends Phaser.Scene {
  private levelId = 1;
  private menu!: Menu;
  private subtitle!: Phaser.GameObjects.Text;
  private confirmingRestart = false;
  private sprintClass: SprintClass = 'classic';
  private challenge?: Challenge;
  private target: 'Game' | 'SkySprint' = 'Game';

  constructor() { super('Pause'); }

  init(data: { levelId?: number; target?: 'Game' | 'SkySprint'; sprintClass?: SprintClass; challenge?: Challenge }): void {
    this.levelId = data.levelId ?? 1;
    this.sprintClass = data.sprintClass ?? 'classic';
    this.challenge = data.challenge;
    this.target = data.target ?? 'Game';
    this.confirmingRestart = false;
  }

  create(): void {
    this.add.rectangle(0, 0, GAME_WIDTH, GAME_HEIGHT, 0x05070d, 0.72).setOrigin(0);
    addPanel(this, 240, 136, 296, 200, 0x141a2e, 0.98, 0xc8b48a);
    this.add.text(240, 58, 'PAUSED', {
      fontFamily: '"Press Start 2P"', fontSize: '15px', color: '#f4e6c8',
    }).setOrigin(0.5).setShadow(2, 2, '#000000', 0, true, true);
    this.subtitle = this.add.text(240, 76, 'CATCH YOUR BREATH, COURIER', {
      fontFamily: FONT_SMALL, fontSize: '7px', color: '#9fb0d0',
    }).setOrigin(0.5);

    this.showPauseMenu();
    bindGamepadActions(this, action => {
      if (action === 'back') this.back();
      else if (action === 'up' || action === 'down' || action === 'confirm') this.menu.handleAction(action);
    });
    const onKey = (e: KeyboardEvent) => {
      if (e.repeat) return;
      if (e.key === 'Escape' || e.key === 'p' || e.key === 'P') { this.back(); return; }
      this.menu.handleKey(e);
    };
    this.input.keyboard?.on('keydown', onKey);
    this.events.once(Phaser.Scenes.Events.SHUTDOWN, () => this.input.keyboard?.off('keydown', onKey));
  }

  private showPauseMenu(): void {
    this.confirmingRestart = false;
    this.subtitle.setText('CATCH YOUR BREATH, COURIER');
    const items = this.target === 'SkySprint' ? [
      { label: 'RESUME FLIGHT', action: () => this.resumeGame() },
      { label: 'CONTROLS', action: () => this.openOverlay('Controls') },
      { label: 'SETTINGS', action: () => this.openOverlay('Settings') },
      { label: 'RESTART SPRINT', action: () => { this.scene.stop(this.target); this.scene.start(this.target, { sprintClass: this.sprintClass, challenge: this.challenge }); } },
      { label: 'RETURN TO TITLE', action: () => this.returnTo('Title') },
    ] : [
      { label: 'RESUME', action: () => this.resumeGame() },
      { label: 'CHECKPOINT (-1 LIFE)', action: () => this.confirmRestart('RETURN TO CHECKPOINT? THIS SPENDS ONE LIFE.', 'SPEND ONE LIFE', () => this.restartCheckpoint()) },
      { label: 'RESTART LEVEL', action: () => this.confirmRestart('START THIS DELIVERY OVER? CURRENT ATTEMPT WILL BE LOST.', 'START OVER', () => this.restartLevel()) },
      { label: 'CONTROLS', action: () => this.openOverlay('Controls') },
      { label: 'SETTINGS', action: () => this.openOverlay('Settings') },
      { label: 'RETURN TO MAP', action: () => this.returnTo('WorldMap') },
      { label: 'RETURN TO TITLE', action: () => this.returnTo('Title') },
    ];
    this.menu = new Menu(this, items, { x: 240, y: 102, spacing: 17, align: 'center', fontSize: '8px', showHints: false });
  }

  private confirmRestart(question: string, label: string, action: () => void): void {
    this.confirmingRestart = true;
    this.subtitle.setText(question).setWordWrapWidth(266);
    this.menu.destroy();
    this.menu = new Menu(this, [
      { label: 'CANCEL', action: () => this.back() },
      { label, action },
    ], { x: 240, y: 122, spacing: 27, align: 'center', showHints: false });
  }

  private back(): void {
    if (!this.confirmingRestart) { this.resumeGame(); return; }
    this.menu.destroy();
    this.showPauseMenu();
  }

  private resumeGame(): void {
    AudioManager.sfx('ui_confirm', { volume: 0.4 });
    this.scene.resume(this.target);
    this.scene.stop();
  }

  private restartCheckpoint(): void {
    const game = this.scene.get('Game') as Phaser.Scene & { restartFromCheckpoint: () => void };
    this.scene.resume('Game');
    this.scene.stop();
    game.restartFromCheckpoint();
  }

  private restartLevel(): void {
    this.scene.stop('Game');
    this.scene.stop();
    this.scene.start('Game', { levelId: this.levelId });
  }

  private returnTo(key: 'WorldMap' | 'Title'): void {
    this.scene.stop(this.target);
    this.scene.stop();
    this.scene.start(key, key === 'WorldMap' ? { trials: getLevel(this.levelId)?.kind === 'trial' } : undefined);
  }

  private openOverlay(key: 'Controls' | 'Settings'): void {
    this.scene.pause();
    this.scene.launch(key, { from: 'Pause' });
  }
}
