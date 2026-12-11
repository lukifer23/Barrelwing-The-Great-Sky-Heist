import { test } from 'node:test';
import assert from 'node:assert/strict';
import fs from 'node:fs';
import os from 'node:os';
import path from 'node:path';
import { exportHandheld } from '../scripts/export-handheld';
import { LEVELS } from '../src/game/data/levels';
import { objectIds } from '../src/game/data/objectIds';

const ROOT = process.cwd();

test('handheld export is deterministic and covers every authored stage', async () => {
  const a = await exportHandheld({ outDir: 'build/handheld/test-a' });
  const b = await exportHandheld({ outDir: 'build/handheld/test-b' });
  const am = JSON.parse(fs.readFileSync(a.manifestFile, 'utf8'));
  const bm = JSON.parse(fs.readFileSync(b.manifestFile, 'utf8'));
  assert.equal(am.contentHash, bm.contentHash);
  assert.deepEqual(a.files.map(f => [f.path, f.sha256]), b.files.map(f => [f.path, f.sha256]));
  assert.equal(am.stageCount, LEVELS.length);
  assert.deepEqual(am.playableStages, []);
  const stages = JSON.parse(fs.readFileSync(path.join(a.outDir, 'data/stages.json'), 'utf8')).stages;
  assert.equal(stages.length, LEVELS.length);
  for (const [i, level] of LEVELS.entries()) {
    const stage = stages[i];
    assert.equal(stage.recordId, level.id);
    assert.equal(stage.playable, false);
    assert.deepEqual(stage.objects.map((o: { persistentId: number }) => o.persistentId), objectIds(level));
    assert.equal(new Set(stage.objects.map((o: { persistentId: number }) => o.persistentId)).size, stage.objects.length);
    assert.deepEqual(stage.spawn.tile, level.spawn);
    assert.equal(stage.dimensions.width, level.width * level.tile);
    for (const [index, object] of level.objects.entries()) {
      if (object.t !== 'switch') continue;
      assert.equal(stage.objects[index].linkId, object.id);
      assert.ok(stage.objects.some((o: { t: string; linkId?: string; persistentId: number }) =>
        o.t === 'gate' && o.linkId === object.id && o.persistentId !== stage.objects[index].persistentId));
    }
  }
  const { sprites, backgrounds } = JSON.parse(fs.readFileSync(path.join(a.outDir, am.assetIndex), 'utf8'));
  for (const [key, width, height, cellWidth, cellHeight] of [['pip', 57, 45, 32, 32], ['acorn', 20, 20, 16, 16],
    ['ui_heart', 12, 10, 16, 16], ['ui_wing', 10, 8, 16, 16], ['storm_fill', 128, 128, 32, 64]] as const) {
    const sprite = sprites[key];
    assert.deepEqual(sprite.sourceFrameSize, { width, height });
    const bmp = fs.readFileSync(path.join(a.outDir, sprite.file));
    assert.equal(bmp.readInt32LE(18), cellWidth * sprite.frames);
    assert.equal(bmp.readInt32LE(22), cellHeight);
    assert.equal(bmp.readUInt16LE(28), 4);
    assert.ok(sprite.paletteColors <= 16);
  }
  for (const background of Object.values(backgrounds) as { paletteColors: number }[]) assert.ok(background.paletteColors <= 16);
});

test('export fails clearly when a committed asset is missing', async () => {
  const temp = fs.mkdtempSync(path.join(os.tmpdir(), 'barrelwing-export-'));
  try {
    await assert.rejects(
      () => exportHandheld({ outDir: path.join(temp, 'out'), assetRoot: path.join(temp, 'public') }),
      /missing committed asset/,
    );
  } finally {
    fs.rmSync(temp, { recursive: true, force: true });
  }
});

test('a playable stage with unsupported required objects is rejected', async () => {
  await assert.rejects(
    () => exportHandheld({ outDir: 'build/handheld/test-unsupported', playableStages: [1] }),
    /selected as playable but requires unsupported objects/,
  );
});

test('export does not read the optional upstream asset archives', async () => {
  const archive = path.join(ROOT, '_assets_src');
  const hidden = path.join(ROOT, '_assets_src_export_test_hidden');
  if (!fs.existsSync(archive)) return;
  fs.renameSync(archive, hidden);
  try {
    const result = await exportHandheld({ outDir: 'build/handheld/test-clean-clone' });
    assert.ok(fs.existsSync(result.manifestFile));
  } finally {
    fs.renameSync(hidden, archive);
  }
});
