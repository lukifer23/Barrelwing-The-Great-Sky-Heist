import { test, expect, type Page } from '@playwright/test';
import { boot } from './helpers';

const BUTTON = { confirm: 0, back: 1, attack: 2, start: 9, up: 12, down: 13, left: 14, right: 15 };

async function installPad(page: Page): Promise<void> {
  await page.addInitScript(() => {
    const buttons = Array.from({ length: 17 }, () => ({ pressed: false, touched: false, value: 0 }));
    const pad = {
      id: 'Test Pad (STANDARD GAMEPAD)', index: 0, connected: true, mapping: 'standard',
      buttons, axes: [0, 0, 0, 0], timestamp: 0, vibrationActuator: null,
    };
    (window as any).__pad = pad;
    Object.defineProperty(navigator, 'getGamepads', { configurable: true, value: () => [pad, null, null, null] });
  });
}

async function press(page: Page, index: number, holdMs = 90): Promise<void> {
  await page.evaluate(index => { (window as any).__pad.buttons[index].pressed = true; (window as any).__pad.buttons[index].value = 1; }, index);
  await page.waitForTimeout(holdMs);
  await page.evaluate(index => { (window as any).__pad.buttons[index].pressed = false; (window as any).__pad.buttons[index].value = 0; }, index);
  await page.waitForTimeout(90);
}

test('controller navigates the title, profiles, stage, pause and Sprint and controls the courier', async ({ page }) => {
  await installPad(page);
  const errors = await boot(page);
  await page.waitForFunction(() => (window as any).__game.scene.isActive('Title'));

  // Title -> Profiles from the ordinary menu, then back to Title.
  for (let i = 0; i < 6; i++) await press(page, BUTTON.down, 50);
  await press(page, BUTTON.confirm);
  await page.waitForFunction(() => (window as any).__game.scene.isActive('Profiles'));
  await press(page, BUTTON.back);
  await page.waitForFunction(() => (window as any).__game.scene.isActive('Title'));

  // New Game -> Game. Keep confirm held long enough to prove the next scene ignores it.
  await page.evaluate(() => { (window as any).__pad.buttons[0].pressed = true; (window as any).__pad.buttons[0].value = 1; });
  await page.waitForFunction(() => (window as any).__game.scene.isActive('Game'));
  await page.waitForTimeout(350);
  expect(await page.evaluate(() => (window as any).__game.scene.getScene('Game').inputMgr.jumpBufferMs)).toBe(0);
  await page.evaluate(() => { (window as any).__pad.buttons[0].pressed = false; (window as any).__pad.buttons[0].value = 0; });

  const playerState = () => page.evaluate(() => {
    const g = (window as any).__game.scene.getScene('Game');
    return { x: g.player.x, velocityX: g.player.body.velocity.x, velocityY: g.player.body.velocity.y,
      flaps: g.player.flapCharges, dashReady: g.player.dashReady };
  });
  await page.waitForFunction(() => (window as any).__game.scene.getScene('Game').player.grounded);
  const startX = await page.evaluate(() => (window as any).__game.scene.getScene('Game').player.x);
  await page.evaluate(() => { (window as any).__pad.axes[0] = 0.5; });
  await expect.poll(async () => (await playerState()).velocityX).toBeGreaterThan(30);
  const slow = (await playerState()).velocityX;
  await page.evaluate(() => { (window as any).__pad.axes[0] = 1; });
  await expect.poll(async () => (await playerState()).velocityX).toBeGreaterThan(slow + 45);
  expect((await playerState()).x).toBeGreaterThan(startX);
  await page.evaluate(() => { (window as any).__pad.axes[0] = 0; });

  await page.evaluate(() => { (window as any).__pad.buttons[0].pressed = true; });
  await page.waitForFunction(() => (window as any).__game.scene.getScene('Game').player.body.velocity.y < -100);
  await page.evaluate(() => { (window as any).__pad.buttons[0].pressed = false; });
  await page.waitForFunction(() => !(window as any).__game.scene.getScene('Game').inputMgr.jumpHeld);
  const charges = (await playerState()).flaps;
  await page.evaluate(() => { (window as any).__pad.buttons[0].pressed = true; });
  await page.waitForFunction(charges => (window as any).__game.scene.getScene('Game').player.flapCharges < charges, charges);
  await page.evaluate(() => { (window as any).__pad.buttons[0].pressed = false; (window as any).__pad.buttons[1].pressed = true; });
  await expect.poll(async () => (await playerState()).dashReady).toBe(false);
  await page.evaluate(() => { (window as any).__pad.buttons[1].pressed = false; });

  await press(page, BUTTON.start);
  await page.waitForFunction(() => (window as any).__game.scene.isActive('Pause'));
  await page.evaluate(() => { (window as any).__pad.buttons[0].pressed = true; });
  await page.waitForFunction(() => (window as any).__game.scene.isActive('Game'));
  await page.evaluate(() => { (window as any).__pad.buttons[0].pressed = false; });

  // Launch Sprint directly, then use only the controller for launch, pause and resume.
  await page.evaluate(() => {
    const g = (window as any).__game;
    for (const scene of g.scene.getScenes(true)) g.scene.stop(scene.scene.key);
    g.scene.start('SkySprint');
  });
  await page.waitForFunction(() => (window as any).__game.scene.isActive('SkySprint'));
  await press(page, BUTTON.left);
  expect(await page.evaluate(() => (window as any).__game.scene.getScene('SkySprint').sprintClass)).toBe('gale');
  await press(page, BUTTON.confirm);
  await page.waitForFunction(() => (window as any).__game.scene.getScene('SkySprint').state === 'playing');
  await press(page, BUTTON.start);
  await page.waitForFunction(() => (window as any).__game.scene.isActive('Pause'));
  await press(page, BUTTON.confirm);
  await page.waitForFunction(() => (window as any).__game.scene.isActive('SkySprint'));
  expect(errors).toEqual([]);
});

test('controller reaches workshop, settings labels, Brawl roster and a rematch path', async ({ page }) => {
  await installPad(page);
  const errors = await boot(page);

  await page.evaluate(() => {
    const g = (window as any).__game;
    for (const scene of g.scene.getScenes(true)) g.scene.stop(scene.scene.key);
    g.scene.start('WorldMap');
  });
  await page.waitForFunction(() => (window as any).__game.scene.isActive('WorldMap'));
  await press(page, BUTTON.attack);
  await page.waitForFunction(() => (window as any).__game.scene.isActive('Workshop'));
  await press(page, BUTTON.back);
  await page.waitForFunction(() => (window as any).__game.scene.isActive('WorldMap'));

  await page.evaluate(() => {
    const g = (window as any).__game;
    for (const scene of g.scene.getScenes(true)) g.scene.stop(scene.scene.key);
    g.scene.start('Settings', { from: 'Title' });
  });
  await page.waitForFunction(() => (window as any).__game.scene.isActive('Settings'));
  await press(page, BUTTON.start); // next settings page: CONTROLS
  expect(await page.evaluate(() => (window as any).__game.scene.getScene('Settings').page)).toBe(1);
  for (let i = 0; i < 4; i++) await press(page, BUTTON.down, 50);
  await press(page, BUTTON.right);
  expect(await page.evaluate(() => (window as any).__game.registry.get('saves').get().settings.controllerPreset)).not.toBe('auto');
  await press(page, BUTTON.back);
  await page.waitForFunction(() => (window as any).__game.scene.isActive('Title'));

  await page.evaluate(() => {
    const g = (window as any).__game;
    for (const scene of g.scene.getScenes(true)) g.scene.stop(scene.scene.key);
    g.scene.start('BrawlSetup');
  });
  await page.waitForFunction(() => (window as any).__game.scene.isActive('BrawlSetup'));
  await press(page, BUTTON.left);
  await page.waitForFunction(() => (window as any).__game.scene.isActive('BrawlRoster'));
  await press(page, BUTTON.right, 50);
  await press(page, BUTTON.confirm);
  await page.waitForFunction(() => (window as any).__game.scene.isActive('BrawlSetup'));
  expect(['fenn', 'mallow', 'clover', 'reed']).toContain(await page.evaluate(() => (window as any).__game.scene.getScene('BrawlSetup').player));
  await press(page, BUTTON.confirm);
  await page.waitForFunction(() => (window as any).__game.scene.isActive('Brawl'));
  await press(page, BUTTON.start);
  await page.waitForFunction(() => (window as any).__game.scene.isActive('BrawlPause'));
  await press(page, BUTTON.back);
  await page.waitForFunction(() => (window as any).__game.scene.isActive('Brawl'));
  expect(errors).toEqual([]);
});

test('Family Challenge saves separate real runs when two local players pass the controller', async ({ page }) => {
  // Both players now have to escape the first two gates to lose three hearts.
  test.setTimeout(60000);
  await installPad(page);
  async function finishClassic() {
    for (const hearts of [2, 1]) {
      await page.waitForFunction(remaining => {
        const run = (window as any).__game.scene.getScene('SkySprint').run;
        return run?.hearts === remaining && run.blocked === 'rise';
      }, hearts);
      const before = await page.evaluate(() => (window as any).__game.scene.getScene('SkySprint').run.passes);
      for (let attempt = 0; attempt < 8; attempt++) {
        await press(page, BUTTON.confirm, 80);
        if (!await page.evaluate(() => (window as any).__game.scene.getScene('SkySprint').run.blocked)) break;
      }
      await page.waitForFunction(previous => (window as any).__game.scene.getScene('SkySprint').run.passes > previous, before);
    }
    await page.waitForFunction(() => !!(window as any).__game.scene.getScene('SkySprint').overMenu);
    expect(await page.evaluate(() => (window as any).__game.scene.getScene('SkySprint').run.hearts)).toBe(0);
  }
  const errors = await boot(page);
  await page.evaluate(() => {
    const g = (window as any).__game;
    g.registry.get('saves').recordLevel(3, { score: 0, timeMs: 0, completed: true, gems: [false, false, false] });
    g.scene.stop('Title'); g.scene.start('Title');
  });
  await page.waitForFunction(() => (window as any).__game.scene.getScene('Title').menu.items.some((item: any) => item.label === 'SKY SPRINT'));
  const index = await page.evaluate(() => (window as any).__game.scene.getScene('Title').menu.items.findIndex((item: any) => item.label === 'SKY SPRINT'));
  for (let i = 0; i < index; i++) await press(page, BUTTON.down, 50);
  await press(page, BUTTON.confirm);
  await page.waitForFunction(() => (window as any).__game.scene.isActive('SkySprint'));
  await press(page, BUTTON.attack);
  await page.waitForFunction(() => !!(window as any).__game.scene.getScene('SkySprint').familyMenu);
  await press(page, BUTTON.confirm);
  await page.waitForFunction(() => !!(window as any).__game.scene.getScene('SkySprint').challenge);
  const challenge = await page.evaluate(() => (window as any).__game.scene.getScene('SkySprint').challenge);
  const code = await page.evaluate(() => (window as any).__game.scene.getScene('SkySprint').familyButton.text);
  expect(code).toMatch(/^BW1-[0-9A-Z]{6}$/);
  await press(page, BUTTON.confirm);
  await finishClassic();
  await press(page, BUTTON.down);
  await press(page, BUTTON.confirm);
  await page.waitForFunction(() => (window as any).__game.registry.get('saves').get().slot === 2);
  expect(await page.evaluate(() => (window as any).__game.scene.getScene('SkySprint').familyButton.text)).toBe(code);
  await press(page, BUTTON.confirm);
  await finishClassic();
  const entries = await page.evaluate(challenge => (window as any).__game.registry.get('saves').challengeLeaderboard(challenge), challenge);
  expect(entries.map((entry: any) => entry.player).sort()).toEqual(['PLAYER 1', 'PLAYER 2']);
  expect(entries.every((entry: any) => entry.score > 0 && entry.ticks > 0)).toBe(true);
  expect(errors).toEqual([]);
});

test('gamepad remapping changes the jump button used by the actual stage and restores defaults', async ({ page }) => {
  await installPad(page);
  const errors = await boot(page);
  const choose = async (scene: 'Title' | 'Pause', label: string) => {
    for (let attempt = 0; attempt < 12; attempt++) {
      const selected = await page.evaluate(key => {
        const menu = (window as any).__game.scene.getScene(key).menu;
        return menu.items[menu.index].label;
      }, scene);
      if (selected === label) { await press(page, BUTTON.confirm); return; }
      await press(page, BUTTON.down, 50);
    }
    throw new Error('Controller could not select ' + label);
  };
  await choose('Title', 'SETTINGS');
  await page.waitForFunction(() => (window as any).__game.scene.isActive('Settings'));
  await press(page, BUTTON.attack);
  await press(page, BUTTON.right);
  expect(await page.evaluate(() => (window as any).__game.registry.get('saves').get().settings.padBindings)).toEqual({ jump: 1, dash: 0, attack: 2 });
  await press(page, BUTTON.back);
  await choose('Title', 'NEW GAME');
  await page.waitForFunction(() => (window as any).__game.scene.getScene('Game').player?.grounded);
  await page.evaluate(() => { (window as any).__pad.buttons[1].pressed = true; });
  await page.waitForFunction(() => (window as any).__game.scene.getScene('Game').player.body.velocity.y < -100);
  await page.evaluate(() => { (window as any).__pad.buttons[1].pressed = false; });
  await press(page, BUTTON.start);
  await page.waitForFunction(() => (window as any).__game.scene.isActive('Pause'));
  await choose('Pause', 'SETTINGS');
  await page.waitForFunction(() => (window as any).__game.scene.isActive('Settings'));
  await press(page, BUTTON.attack);
  await press(page, BUTTON.up);
  await press(page, BUTTON.confirm);
  expect(await page.evaluate(() => (window as any).__game.registry.get('saves').get().settings.padBindings)).toEqual({ jump: 0, dash: 1, attack: 2 });
  expect(errors).toEqual([]);
});

test('Family Challenge accepts a Gale code entered entirely by controller', async ({ page }) => {
  await installPad(page);
  const errors = await boot(page);
  await page.evaluate(() => {
    const game = (window as any).__game;
    for (const scene of game.scene.getScenes(true)) game.scene.stop(scene.scene.key);
    game.scene.start('SkySprint');
  });
  await page.waitForFunction(() => (window as any).__game.scene.isActive('SkySprint'));
  await press(page, BUTTON.attack);
  await page.waitForFunction(() => !!(window as any).__game.scene.getScene('SkySprint').familyMenu);
  await press(page, BUTTON.down);
  await press(page, BUTTON.confirm);
  const codeText = () => page.evaluate(() => (window as any).__game.scene.getScene('SkySprint').codeText?.text);
  expect(await codeText()).toContain('BW1-000000');
  for (let i = 0; i < 6; i++) await press(page, BUTTON.confirm);
  expect(await codeText()).toContain('INVALID CODE');
  for (let i = 0; i < 5; i++) await press(page, BUTTON.left);
  // BW1-000V8C uses indices 0, 0, 0, 27, 8 and 12 in the BW1 alphabet.
  for (const steps of [0, 0, 0, -5, 8, 12]) {
    for (let i = 0; i < Math.abs(steps); i++) await press(page, steps > 0 ? BUTTON.up : BUTTON.down);
    await press(page, BUTTON.confirm);
  }
  await page.waitForFunction(() => !!(window as any).__game.scene.getScene('SkySprint').challenge);
  const challenge = await page.evaluate(() => (window as any).__game.scene.getScene('SkySprint').challenge);
  expect(challenge).toEqual({ seed: 27, category: 'gale' });
  expect(errors).toEqual([]);
});

test('checkpoint restart requires a separate life-spending confirmation', async ({ page }) => {
  await installPad(page);
  const errors = await boot(page);
  await press(page, BUTTON.confirm);
  await page.waitForFunction(() => (window as any).__game.scene.isActive('Game'));
  const journal = () => page.evaluate(() => {
    const run = (window as any).__game.registry.get('saves').get().run;
    return { lives: run.lives, returns: run.attempt.checkpointReturns };
  });
  const before = await journal();
  await press(page, BUTTON.start);
  await page.waitForFunction(() => (window as any).__game.scene.isActive('Pause'));
  const openCheckpoint = async () => {
    await press(page, BUTTON.down);
    await press(page, BUTTON.confirm);
    expect(await page.evaluate(() => (window as any).__game.scene.getScene('Pause').menu.items[0].label)).toBe('CANCEL');
  };
  await openCheckpoint();
  await press(page, BUTTON.confirm);
  expect(await journal()).toEqual(before);
  await openCheckpoint();
  await press(page, BUTTON.down);
  await press(page, BUTTON.confirm);
  await page.waitForFunction(() => (window as any).__game.scene.isActive('Game'));
  expect(await journal()).toEqual({ lives: before.lives - 1, returns: before.returns + 1 });
  expect(errors).toEqual([]);
});
