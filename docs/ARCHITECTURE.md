# Architecture

## Tekko One and desktop

The [native game](NATIVE_PORT.md) uses a fixed 60 Hz C++ simulation. The Tekko SDL2 entry point in `handheld/tekko/campaign.cpp` shares the game state machine in `handheld/native/desktop.cpp` with SDL3 desktop. The menu, Sprint and Brawl views are included in that state machine. Campaign, Sprint and Brawl own separate simulation state. Family Challenge selects a seeded Sprint course. A shared journal persists three profiles and the device preferences.

`scripts/export-native.ts` exports stage data and selected media from the tracked game sources and assets. The Tekko build embeds the declared runtime files in the executable through `handheld/tekko/embed.py`. The desktop build loads its content directory. The GBA cartridge shares course and challenge logic and uses its own SRAM.

## Web and Android

Barrelwing uses TypeScript, Phaser 4 Arcade Physics, and Vite. Capacitor provides the Android host and native preferences, lifecycle, and haptics. The same gameplay source runs in browser and Android builds.

## Scene lifecycle

Boot waits for save initialization and fonts. Preload loads bundled images, sprite sheets, music, and sounds, then registers animation metadata. Title routes to a saved run, a new game, the world map, settings, controls, or credits. Profiles switches local players. Brawl Setup selects stock or timed rules, fighters, arena and difficulty. Game owns stage entities, collisions, hazards, collectibles, progression, and checkpoint state. Pause is an overlay. Results and Ending lead back to the maps. Sky Sprint has its own endless flight loop. Workshop spends earned shards on persistent upgrades.

Scenes are reused by Phaser, so transient arrays and flags must reset on each create or init. Custom event subscriptions must be removed on shutdown. Input buffers and held touch states reset at pause, respawn, and scene transitions.

Rendering follows the display refresh rate. Campaign and Brawl use a fixed 60 Hz Arcade physics step. Gameplay deadlines use `playTime(scene)` from `PlayClock`, which advances on active scene steps with the same delta cap used by that scene. Use it for powers, invulnerability, attacks, AI deadlines, and despawn times. Phaser delayed calls and tweens retain their own scene-managed pause behavior.

Sky Sprint advances its own 60 Hz seeded simulation in a fixed course coordinate system. Phaser draws that course scaled to the viewport. The GBA port runs equivalent fixed-point rules. The emulator replay checks both implementations through defeat, including pickups, hits and scoring.

## Authored content

`src/game/data/levels` contains 12 campaign deliveries and nine Trials. The catalog defines stage kind, display order, prerequisites and finale independently of persistent IDs. The map, save manager and exporter use that catalog. Coordinates use a per-stage tile size. Each collectible and enemy has a stable save identifier, and each gem occupies one of three stage slots.

Plain Phaser groups organize entities that already have configured Arcade bodies. Physics groups apply defaults when adding objects and can overwrite gravity, velocity, and body flags. Use a physics group only when that behavior is intended.

## Movement and hazards

Player handles ground movement, ladders, flight, jumps, flaps, dash, damage, and animations. Scene logic resolves enemy and barrel interactions, flight gates, timed hazards, switches, and boss contact. Enemy updates receive delta time in seconds. Scene timers use milliseconds. Forces and magnet interpolation use elapsed time so refresh rates do not change their strength.

The boss moves between dormant, entry, hover, warning, attack, vulnerability, transition, and defeated states. Sweep attacks have both positional completion and a timeout. Resetting a live encounter clears movement tweens and transient effects while retaining earned boss damage.

## Presentation and performance

The viewport service adapts logical rendering dimensions to the parent aspect ratio while keeping world units stable. Gameplay cameras expand; menus reflow to the current viewport, with a dedicated anchored title layout. The HUD anchors score and timer to the right edge and banners to the center. Touch controls are DOM buttons so their physical sizes do not shrink with the canvas.

A camera filter skips offscreen draw submissions while preserving simulation and logical visibility. It uses a guard band and checks at 100 ms intervals. Effects reuse particle emitters. Barrel and projectile lifetimes bound transient physics objects. Sprite and sound manifests supply both the web loader and handheld export. The web loader decodes music at startup. The SDL preview streams music from disk and uses the portable core with a background save journal.

## Validation boundaries

Content tests validate authored geometry invariants, asset existence, sprite frame bounds, checkpoints, exits, gates, and gem counts. Browser tests run the real Phaser engine and real storage. They test state transitions through both public input and direct scene inspection. They are not a complete playthrough of every possible route; physical Android testing remains necessary for display handoffs, audio behavior, touch feel, and sustained GPU performance.
