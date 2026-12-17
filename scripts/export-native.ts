import { flightHeader } from './native-flight';
import { execFileSync } from 'node:child_process';
import { mkdir, readFile, writeFile } from 'node:fs/promises';
import path from 'node:path';
import sharp from 'sharp';
import { ANIMS, IMAGES, MUSIC, SHEETS, SFX } from '../src/game/data/assets';
import { MAIN_LEVELS } from '../src/game/data/levels';
import type { LevelObject } from '../src/game/data/levels/types';
import { POWER_META } from '../src/game/data/powerups';
import { exportHandheld } from './export-handheld';

type ExportedObject = LevelObject & { persistentId: number; world: { x: number; y: number } };
const out = path.resolve('build/native/content');
const quoted = (s: string) => JSON.stringify(s);

const shared = await exportHandheld();
const { stages } = JSON.parse(await readFile(path.join(shared.outDir, 'data/stages.json'), 'utf8'));
const { physics } = JSON.parse(await readFile(path.join(shared.outDir, 'data/sprint.json'), 'utf8'));
const supported = [1, 2, 3].map(id => {
  const stage = stages.find((entry: { recordId: number }) => entry.recordId === id);
  if (!stage) throw new Error(`Missing native delivery ${id}`);
  for (const object of stage.objects as ExportedObject[]) {
    if ((object.t === 'enemy' && !['slug', 'bee', 'ant', 'hopper', 'plant', 'bird', 'wisp'].includes(object.kind)) ||
        (object.t === 'powerup' && !['shield', 'magnet', 'triple', 'nova', 'life', 'priority', 'swift'].includes(object.kind)) ||
        (object.t === 'barrelSpawner' && !['standard', 'fast', 'bouncing'].includes(object.variant ?? 'standard')) ||
        (object.t === 'decor' && object.kind !== 'tree')) {
      const variant = object.t === 'barrelSpawner' ? object.variant : object.kind;
      throw new Error(`Native delivery ${id} cannot run ${object.t} ${variant} (object ${object.persistentId})`);
    }
    objectRow(stage.tileSize, object);
  }
  return stage;
});
function objectRow(tile: number, object: ExportedObject) {
  const { x, y } = object.world;
  const prefix = `ObjectKind::${object.t}, ${object.persistentId}u, ${x + tile / 2}, ${y}`;
  switch (object.t) {
    case 'checkpoint': case 'exit': return `{${prefix}}`;
    case 'flight': return `{ObjectKind::flight, ${object.persistentId}u, ${x}, ${y}, ${object.w*tile}, ${object.h*tile}}`;
    case 'coin': case 'gem': case 'windCrystal': return `{ObjectKind::${object.t}, ${object.persistentId}u, ${x + tile / 2}, ${y + tile / 2}}`;
    case 'fallingPlatform': return `{${prefix}, ${object.w * tile}}`;
    case 'ladder': return `{${prefix}, ${object.h * tile}}`;
    case 'barrelSpawner': return `{${prefix}, ${object.interval}, ${object.dir}, ${quoted(object.variant ?? 'standard')}}`;
    case 'spring': return `{${prefix}, ${object.power ?? 470}}`;
    case 'enemy': return `{${prefix}, ${(object.patrol ?? 0) * tile}, ${object.amp ?? 0}, ${quoted(object.kind)}}`;
    case 'decor': return `{${prefix}, ${object.scale ?? 1}, 0, ${quoted(object.kind)}}`;
    case 'powerup': {
      const info = POWER_META[object.kind];
      return `{ObjectKind::powerup, ${object.persistentId}u, ${x + tile / 2}, ${y + tile / 2}, ${info.durationMs}, 0, ${quoted(object.kind)}, ${quoted(info.tex)}}`;
    }
    case 'tutorial': return `{${prefix}, 0, 0, ${quoted(object.text)}, ${quoted(object.touchText ?? object.text)}}`;
    default: throw new Error(`Native campaign has no support for ${object.t}`);
  }
}

await mkdir(out, { recursive: true });
const drift = MAIN_LEVELS.find(level => level.id === 3);
if (!drift) throw new Error('Missing Cloudvine Drift');
await writeFile(path.join(out, 'cloudvine.hpp'), flightHeader(drift));
const keyedSprites = ['pip', 'fenn', 'mallow', 'clover', 'reed', 'slug', 'bee', 'ant', 'hopper', 'plant', 'bird', 'wisp', 'acorn'];
const keyedImages = [
  'factory_top', 'storm_top', 'forest_top', 'forest_fill', 'plank', 'bg_forest_sky', 'bg_forest_clouds', 'bg_forest_mid', 'bg_forest_mountains', 'bg_forest_trees',
  'gem_red', 'power_swift', 'tree', 'spring', 'door', 'flag_a', 'flag_b', 'gem_blue', 'ui_heart', 'ui_heart_empty', 'ui_wing',
  'power_shield', 'power_nova', 'power_triple', 'power_magnet', 'ui_paw', 'ui_heart_gold',
  'barrel', 'barrel_fast', 'barrel_iron', 'vine',
];
const assets = [
  ...SHEETS.filter(sheet => keyedSprites.includes(sheet.key)).map(s => ({
    key: s.key, file: s.path, frameWidth: s.frameWidth, frameHeight: s.frameHeight, frames: s.frames,
  })),
  ...keyedImages.map(key => ({ key, file: IMAGES[key], frameWidth: 0, frameHeight: 0, frames: 1 })),
];
const textureEntries = await Promise.all(assets.map(async asset => {
  const { data, info } = await sharp(path.join('public', asset.file)).ensureAlpha().raw().toBuffer({ resolveWithObject: true });
  const size = Buffer.alloc(8);
  size.writeUInt32LE(info.width, 0);
  size.writeUInt32LE(info.height, 4);
  await writeFile(path.join(out, asset.key + '.rgba'), Buffer.concat([size, data]));
  return `{${quoted(asset.key)}, ${asset.frameWidth || info.width}, ${asset.frameHeight || info.height}, ${asset.frames}}`;
}));

// Package only declared assets. Old exports in the build tree must not ship.
const cueNames = ['jump', 'flap', 'throw', 'hurt', 'coin', 'gem', 'checkpoint', 'stomp', 'life', 'bump', 'magic', 'defeat'] as const;
for (const key of cueNames) {
  execFileSync('ffmpeg', ['-y', '-v', 'error', '-i', path.join('public', SFX[key]), '-ac', '1', '-ar', '22050',
    '-c:a', 'pcm_s16le', path.join(out, key + '.wav')], { stdio: 'inherit' });
}
for (const key of ['title', 'forest'] as const) {
  execFileSync('ffmpeg', ['-y', '-v', 'error', '-i', path.join('public', MUSIC[key]), '-ac', '1', '-ar', '22050',
    '-f', 's16le', path.join(out, key + '.pcm')], { stdio: 'inherit' });
}

await writeFile(path.join(out, 'acorn_trail.hpp'), [
  '#pragma once',
  '#include "campaign.hpp"',
  'namespace bw::content {',
  ...Object.entries(physics.ground).map(([key, value]) => `inline constexpr float ${key} = ${value}.0f;`),
  ...supported.flatMap(stage => [
    `inline constexpr Terrain terrain_${stage.recordId}[] = {`,
    ...stage.terrain.map((t: { world: { x: number; y: number }; dimensions: { width: number; height: number }; style?: string; decor?: boolean }) =>
      `    {${t.world.x}, ${t.world.y}, ${t.dimensions.width}, ${t.dimensions.height}, ${t.style === 'wood'}, ${!!t.decor}},`),
    // Native Barrel Bridge has a hanging second ladder. Extend the left
    // bank five tiles under its foot, keeping the three-tile barrel chute.
    ...(stage.recordId === 2 ? ['    {224, 704, 80, 32, false, false},'] : []),
    '};',
    `inline constexpr Object objects_${stage.recordId}[] = {`,
    ...(stage.objects as ExportedObject[]).map(object => `    ${objectRow(stage.tileSize, object)},`),
    '};',
  ]),
  'inline constexpr StageData stages[] = {',
  ...supported.map(stage => `    {${stage.recordId}, ${stage.tileSize}, ${stage.dimensions.width}, ${stage.dimensions.height}, ${stage.parTimeSeconds}, ${stage.spawn.world.x + stage.tileSize / 2}, ${stage.spawn.world.y}, ${quoted(stage.name)}, ${quoted(stage.intro)}, terrain_${stage.recordId}, objects_${stage.recordId}},`),
  '};',
  'struct TextureSpec { const char* key; int frameWidth, frameHeight, frames; };',
  `inline constexpr TextureSpec textures[] = { ${textureEntries.join(', ')} };`,
  'struct Animation { int first, last, rate; };',
  ...ANIMS.filter(a => a.sheet === 'pip').map(a => `inline constexpr Animation ${a.key.replace('-', '_')}{ ${a.start}, ${a.end}, ${a.frameRate} };`),
  `inline constexpr const char* cues[] = { ${cueNames.map(quoted).join(', ')} };`,
  '}',
  '',
].join('\n'));
console.log(`Native campaign stages ${supported.map(stage => stage.recordId).join(', ')} exported to build/native/content`);

await writeFile(path.join(out, 'runtime-files.txt'), [
  ...assets.map(asset => asset.key + '.rgba'),
  ...cueNames.map(name => name + '.wav'),
  'title.pcm', 'forest.pcm',
].sort().join('\n') + '\n');
