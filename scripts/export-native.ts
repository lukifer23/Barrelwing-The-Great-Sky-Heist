import { mkdir, writeFile } from 'node:fs/promises';
import path from 'node:path';
import sharp from 'sharp';
import { ANIMS, BOSS_SHEETS, IMAGES, SHEETS } from '../src/game/data/assets';
import type { LevelObject } from '../src/game/data/levels/types';
import { objectIds } from '../src/game/data/objectIds';
import { POWER_META } from '../src/game/data/powerups';
import { FLIGHT, PHYSICS } from '../src/game/config';
import { CHAPTERS, TEKKO_STAGES, type NativeStage } from '../handheld/tekko/levels/routes';
import { STAGES_PER_CHAPTER, validateStages } from '../handheld/tekko/levels/validate';
import { postageAtlas, stampSize } from '../handheld/tekko/levels/postage';
import { machinery } from '../handheld/tekko/levels/machinery';
import { cueNames, tracks, exportSounds } from '../handheld/tekko/levels/sound';
import { resident, residentSheet } from '../handheld/tekko/levels/residents';
import { climbingSheet } from '../handheld/tekko/levels/courier';
import { flightHeader } from './native-flight';

const out = path.resolve('build/native/content');
// The Tekko glyph atlas is printable ASCII. Keep string lengths in pixels
// predictable for both menu layout and wrapping of the original tutorials.
const quoted = (s: string) => JSON.stringify(s.replace(/[’‘]/g, "'").replace(/[—–]/g, '-'));
const sprites: Record<string, string> = {
  slug: 'slug', bee: 'bee', ant: 'ant', hopper: 'hopper', plant: 'plant', bird: 'bird', wisp: 'wisp',
  crawler: 'slug', gator: 'gator', stormbee: 'bee', diver: 'bird', drake: 'drake',
};
const props: Record<string, string> = { tree: 'tree', pipe: 'factory_plate', cloud: 'bg_clouds', crate: 'crate' };
const padHelp: Record<string, string> = {
  'PUSH THE STICK RIGHT TO RUN.': 'RIGHT TO RUN   A JUMP   B DASH   START PAUSE',
  'PUSH THE STICK UP OR DOWN TO CLIMB.': 'UP / DOWN TO CLIMB   A TO JUMP OFF',
  'HOLD JUMP FOR HEIGHT.': 'HOLD A FOR A HIGH JUMP',
  'RELEASE JUMP, THEN TAP FLAP IN THE AIR.': 'TAP A AGAIN IN THE AIR FOR A FLAP',
  'TAP DASH THROUGH ENEMIES. LAND TO REFILL FLAPS.': 'B DASH THROUGH ENEMIES   LAND TO REFILL FLAPS',
  'TAP FLAP TO RISE. AIM BETWEEN THE GATES.': 'TAP A TO RISE   GLIDE DOWN BETWEEN TAPS',
  'DROP THROUGH THE PLANKS TO IONA’S INTAKE LEVER.': 'PRESS DOWN ON THE PLANKS TO REACH THE LANTERN',
};

function objectRow(stage: NativeStage, o: LevelObject, id: number) {
  const tile = stage.tile;
  const x = o.x * tile, y = o.y * tile;
  const row = (params = '', kind: string = o.t, px = x + tile / 2, py = y) =>
    `{ObjectKind::${kind}, ${id}u, ${px}, ${py}${params && ', ' + params}}`;
  const pickup = (params = '') => row(params, o.t, x + tile / 2, y + tile / 2);
  const unsupported = () => new Error(`Unsupported object in ${stage.name}: ${JSON.stringify(o)}`);
  switch (o.t) {
    case 'checkpoint': case 'exit': case 'boss': return row();
    case 'flight': return row(`${o.w * tile}, ${o.h * tile}`, o.t, x);
    case 'coin': case 'gem': case 'windCrystal': return pickup();
    case 'fallingPlatform': case 'spikes': return row(String(o.w * tile));
    case 'ladder': return row(String(o.h * tile));
    case 'barrelSpawner':
      if (!['standard', 'fast', 'bouncing', 'armored'].includes(o.variant ?? 'standard')) throw unsupported();
      return row(`${o.interval}, ${o.dir}, ${quoted(o.variant ?? 'standard')}, {}, ${o.phase ?? 0}`);
    case 'spring': return row(String(o.power ?? 470));
    case 'enemy':
      if (!sprites[o.kind]) throw unsupported();
      return row(`${(o.patrol ?? 0) * tile}, ${o.amp ?? 0}, ${quoted(o.kind)}, ${quoted(sprites[o.kind])}`);
    case 'decor':
      if (!props[o.kind]) throw unsupported();
      return row(`${o.scale ?? 1}, 0, ${quoted(o.kind)}, ${quoted(props[o.kind])}`);
    case 'powerup': {
      const info = POWER_META[o.kind];
      if (!info) throw unsupported();
      const tex = o.kind === 'stormcoat' ? 'power_shield' : info.tex;
      return pickup(`${info.durationMs}, 0, ${quoted(o.kind)}, ${quoted(tex)}`);
    }
    case 'tutorial': {
      const hint = o.touchText ?? o.text;
      return row(`0, 0, ${quoted(o.text)}, ${quoted(padHelp[hint] ?? hint)}`);
    }
    case 'mover': return row(`${o.w * tile}, ${o.dist * tile}, ${quoted(o.axis)}, {}, ${o.speed}`);
    case 'conveyor': {
      // Two older decks put the belt one tile above the floor.
      const above = stage.terrain.some(t => t.y === o.y + 1 && t.x <= o.x && o.x < t.x + t.w);
      return row(`${o.w * tile}, ${o.dir * (o.speed ?? 80)}`, o.t, x + tile / 2, y + (above ? tile : 0));
    }
    case 'switch': return row(`0, 0, ${quoted(o.id)}`, stage.route === 'post' ? 'letter' : 'lever');
    case 'gate': return row(`${o.w * tile}, ${o.h * tile}, ${quoted(o.id)}`);
    case 'steam': case 'lightning':
      return row(`${o.period}, ${Math.round((o.phase ?? 0) * 1000)}, {}, {}, ${o.t === 'steam' ? 12 : o.w * tile}`,
        o.t, x + (o.t === 'steam' ? 1 : o.w) * tile / 2);
    case 'updraft': return row(`${o.w * tile}, ${o.h * tile}, {}, {}, ${o.power ?? 1}`, o.t, x);
    default: throw unsupported();
  }
}

validateStages();
const hasFlight = (s: NativeStage) => s.objects.some(o => o.t === 'flight');
const stageRows = TEKKO_STAGES.flatMap(stage => {
  const ids = objectIds(stage);
  return [
    hasFlight(stage) ? flightHeader(stage) : '',
    `constexpr Terrain terrain_${stage.id}[] = {`,
    ...stage.terrain.map(t => `    {${t.x * stage.tile}, ${t.y * stage.tile}, ${t.w * stage.tile}, ${t.h * stage.tile}, ${t.style === 'wood'}, ${!!t.decor}, ${t.style === 'metal'}},`),
    '};',
    `constexpr Object objects_${stage.id}[] = {`,
    ...stage.objects.map((o, i) => `    ${objectRow(stage, o, ids[i])},`),
    '};',
  ];
});

await mkdir(out, { recursive: true });
// Only campaign.cpp needs to compile the level arrays. Other units see
// the small catalog declaration and the animation/texture specifications.
await writeFile(path.join(out, 'stages.inc'), [
  'namespace bw::content {',
  ...stageRows,
  'const StageData stages[] = {',
  ...TEKKO_STAGES.map(s => '    {' + [
    s.id, s.tile, s.width * s.tile, s.height * s.tile, s.parTime, (s.spawn.x + .5) * s.tile, s.spawn.y * s.tile,
    quoted(s.name), quoted(s.intro), 'terrain_' + s.id, 'objects_' + s.id, hasFlight(s) ? 'channels_' + s.id : '{}',
    s.chapter, 'Route::' + s.route, quoted(s.district), quoted(s.theme), quoted(s.delivery?.arrival ?? ''), s.hasBoss ? s.bossPhase ?? 1 : 0,
    quoted(s.delivery ? s.delivery.parcel + '  >  ' + s.delivery.recipient : ''),
    s.delivery ? resident(s.delivery.recipient).first : -1,
    quoted(s.delivery ? resident(s.delivery.recipient).greeting : ''),
  ].join(', ') + '},'),
  '};', '}', '',
].join('\n'));

const keyedSprites = new Set(['pip', 'fenn', 'mallow', 'clover', 'reed', 'acorn', 'fireball', 'shield_aura', 'energy_smack', ...Object.values(sprites)]);
const keyedImages = [
  'factory_top', 'factory_fill', 'storm_top', 'storm_fill', 'forest_top', 'forest_fill', 'plank',
  'bg_forest_sky', 'bg_forest_clouds', 'bg_forest_mid', 'bg_forest_mountains', 'bg_forest_trees',
  'bg_factory_sky', 'bg_factory_mid', 'bg_storm_sky', 'bg_storm_mid', 'bg_storm_trees',
  'gem_red', 'power_swift', 'spring', 'spring_out', 'door', 'flag_a', 'flag_b', 'gem_blue', 'ui_heart', 'ui_heart_empty', 'ui_wing',
  'power_shield', 'power_nova', 'power_triple', 'power_magnet', 'ui_paw', 'ui_heart_gold',
  'vine', 'switch_on', 'switch_off', 'spikes', 'conveyor_0', 'conveyor_1',
  'mushroom_brown', 'mushroom_red', 'rock', 'leaves', ...Object.values(props),
];
const assets = [
  ...[...SHEETS.filter(sheet => keyedSprites.has(sheet.key)), ...BOSS_SHEETS].map(s => ({
    key: s.key, file: s.path, frameWidth: s.frameWidth, frameHeight: s.frameHeight, frames: s.frames,
  })),
  ...keyedImages.map(key => ({ key, file: IMAGES[key], frameWidth: 0, frameHeight: 0, frames: 1 })),
];
const textureEntries = await Promise.all(assets.map(async asset => {
  const { data, info } = await sharp(path.join('public', asset.file)).ensureAlpha().raw().toBuffer({ resolveWithObject: true });
  if (info.width < asset.frameWidth * asset.frames || info.height < asset.frameHeight) throw new Error('Bad texture ' + asset.key);
  const size = Buffer.alloc(8);
  size.writeUInt32LE(info.width, 0);
  size.writeUInt32LE(info.height, 4);
  await writeFile(path.join(out, asset.key + '.rgba'), Buffer.concat([size, data]));
  return `{${quoted(asset.key)}, ${asset.frameWidth || info.width}, ${asset.frameHeight || info.height}, ${asset.frames}}`;
}));
await writeFile(path.join(out, 'stamps.rgba'), postageAtlas(CHAPTERS));
textureEntries.push(`{"stamps", ${stampSize}, ${stampSize}, ${CHAPTERS.length * 2}}`);
const animated = [...machinery, climbingSheet(), residentSheet()];
for (const { key, pixels, size, frames } of animated) {
  await writeFile(path.join(out, key + '.rgba'), pixels);
  textureEntries.push(`{${quoted(key)}, ${size}, ${size}, ${frames}}`);
}

await exportSounds(out);

await writeFile(path.join(out, 'acorn_trail.hpp'), [
  '#pragma once',
  '#include "flight.hpp"',
  'namespace bw::content {',
  ...Object.entries(PHYSICS).map(([key, value]) => `inline constexpr float ${key} = ${value}.0f;`),
  `inline constexpr FlightMotion motion{${FLIGHT.forwardSpeed},${FLIGHT.gravity},${FLIGHT.flapImpulse},${FLIGHT.maxRise},${FLIGHT.minFlapGapMs}};`,
  `extern const StageData stages[${TEKKO_STAGES.length}];`,
  `inline constexpr int perChapter = ${STAGES_PER_CHAPTER};`,
  'inline constexpr Chapter chapters[] = {',
  ...CHAPTERS.map(c => `    {${quoted(c.name)}, ${c.sky.tint}, ${c.sky.light}, ${quoted(c.sky.weather)}, ${!!c.sky.grove}},`),
  '};',
  'struct TextureSpec { const char* key; int frameWidth, frameHeight, frames; };',
  `inline constexpr TextureSpec textures[] = { ${textureEntries.join(', ')} };`,
  'struct Animation { int first, last, rate; };',
  ...ANIMS.filter(a => a.sheet === 'pip').map(a => `inline constexpr Animation ${a.key.replace('-', '_')}{ ${a.start}, ${a.end}, ${a.frameRate} };`),
  `inline constexpr const char* cues[] = { ${cueNames.map(quoted).join(', ')} };`,
  `inline constexpr const char* tracks[] = { ${tracks.map(quoted).join(', ')} };`,
  '}', '',
].join('\n'));

// Only ship declared resources, even when an older export is still present.
await writeFile(path.join(out, 'runtime-files.txt'), [
  'stamps.rgba', ...[...assets, ...animated].map(asset => asset.key + '.rgba'),
  ...cueNames.map(name => name + '.wav'), ...tracks.map(name => name + '.pcm'),
].sort().join('\n') + '\n');
console.log(`Exported ${TEKKO_STAGES.length} Tekko deliveries in ${CHAPTERS.length} chapters to build/native/content`);
