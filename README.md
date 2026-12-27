<p align="center"><img src="public/assets/ui/app-icon.png" width="160" alt="Pip, a squirrel courier with cheeks full of acorns, piloting a flying barrel"></p>

# Barrelwing: The Great Sky Heist

A squirrel. A stolen sky. An unreasonable number of barrels.

Barrelwing is a pixel-art action platformer about Pip, a forest courier chasing the Storm Baron and a stolen set of Sky Seeds. Run across the canopy, climb barrel-filled towers, and flap through wind channels before taking on the Baron above the clouds.

Play on [Tekko One](#tekko-one), in a WebGL browser or with the offline Android app. No account, server, ads, analytics, or network connection is required to play the installed app.

This is a playable development build. Route playtesting, balance, and device polish are ongoing; see the [quality priorities](docs/QUALITY.md) and [validation evidence](docs/VALIDATION.md).

The [project audit](docs/AUDIT.md) records corrected gameplay and performance issues, review coverage, and remaining acceptance work.

## Web and Android features

- Twelve campaign stages across Verdant Canopy, the Copperworks, and the Storm Above, including three chapter deliveries.
- Nine post-campaign Sky Trials, including a Baron rematch, the live deck at Lightning Exchange, and the ferries and falling planks at Reedbank Crossing.
- Sky Sprint unlocks after Cloudvine Drift. Classic gives you three hearts. Gale gives you one heart, higher speed and tighter gates. Family Challenge shares a course using a BW1 code and keeps local results by seed and class.
- Running, variable-height jumps, air flaps, buffered jumps, coyote time, ladders, drop-through platforms, and a barrel-smashing dash.
- Moving platforms, conveyors, springs, switches, gates, steam vents, lightning, updrafts, and falling platforms.
- Lane drakes lock onto your altitude before charging. Other hazards include four barrel variants and a three-phase boss with attack warnings and vulnerable windows.
- Storm Coat for lightning and steam, Shield, Speed Boost, Magnet, Extra Flap, healing, extra lives, and Acorn Nova: a blast that clears nearby enemies and wooden barrels.
- Barrel Brawl: solo-versus-CPU platform fighting with stock matches, a 90-second KO race, independent player and CPU roster picks, five signature attacks with visible CPU wind-ups, parry counters, aerial recovery, three distinct arenas, and three CPU difficulties. Each local player keeps their own match settings.
- Five playable couriers. Start with Pip, Fenn, Mallow, or Reed, a frog whose air dash recovers a spent flap once per landing. Recruit Clover at courier level two. Choose your courier before starting a stage.
- Hearts, lives, checkpoints, continues, score combos, three gems per stage, best times, and Bronze/Silver/Gold ratings.
- Three delivery stamps per stage: all gems, a deathless par clear, and a clear without damage or deaths. Each new stamp earns a permanent Sky Shard, with live eligibility and saved map/results feedback.
- Permanent upgrades: more hearts, more starting lives, shorter dash cooldowns, longer powerups, and longer acorn combos. Earn Sky Shards from new gems and better ratings, then spend them in the Windtail Workshop.
- Priority Pay doubles acorn points for a limited time. Hold jump on a stomp with Pip for a high rebound, break a wooden barrel with Fenn’s dash to recharge it, or use Mallow’s two-damage dash against a guard.
- Three local player profiles keep independent checkpoints, records, upgrades and courier levels. Each nine shards earned raises your level.
- Checkpoint recovery after closing the app, including collected items, defeated enemies, switches, lives, score, gems, elapsed time, and boss progress.

## Run in a browser

Use Node.js 22 or newer and npm. The Android toolchain requires Node.js 22 or newer; Vite requires at least Node.js 22.12 on the Node 22 line.

```sh
npm ci
npm run dev
```

Open `http://localhost:5173`.

```sh
npm run build           # TypeScript check and production web build
npm run preview         # Serve dist locally
npm test                # Validate all stages and runtime assets
npx playwright install chromium
npm run test:browser    # Browser integration and touch tests
npm run test:production # Build and run browser checks against production output
npm run test:routes -- --levels=1,2 --seconds=120 # Ordinary-input route probes
npm run test:soak -- --cycles=45 --dwell=20 # Longer lifecycle and heap sampling
npm run test:brawl     # Fifteen ordinary-input courier/difficulty matches
npm run check           # Content checks, build, and browser tests
```

## Install on Android over USB

Install JDK 21, Android SDK Platform 36, Build Tools 36, and Android platform-tools. Enable USB debugging on the device and accept its computer authorization prompt.

```sh
npm ci
adb devices
npm run android:install
```

This builds, installs, and launches the app. To build an APK without installing:

```sh
npm run android:apk
```

The APK is written to `artifacts/barrelwing-debug.apk`. It is signed with the local Android debug key for personal installation. Install updates with the same key and package ID to preserve app data. A Play Store account is unnecessary.

The app supports portrait, landscape, and changing foldable display sizes. Gameplay expands its camera viewport to fit the available screen instead of stretching the character or changing movement speed. On portrait touch screens the controls overlay the lower part of the full-height playfield. The campaign camera leaves room for thumbs near the ground. See [Android development](docs/ANDROID.md) for configuration, diagnostics, and limitations.

## Tekko One

The [Tekko campaign](docs/TEKKO_CAMPAIGN.md) has 240 deliveries across 20 chapters. Pip can hunt for 720 gems, collect postage stamps and challenge the Baron five times. Use X and Y to turn chapter pages and Start to find the next delivery. The [native game](docs/NATIVE_PORT.md) also includes Sky Sprint, offline Family Challenge and Barrel Brawl. Three local profiles share the scoreboard.

Run `npm run test:tekko` for offline Linux checks with the [host prerequisites](handheld/tekko/README.md). With the private SDK configured, run `bash handheld/tekko/build-campaign.sh` to build `bw-campaign`. See [hardware results](docs/TEKKO_ONE.md), [save compatibility](docs/SAVES.md#handheld-formats) and [feature coverage](docs/FEATURE_PARITY.md).

## GBA development

For Linux builds, see [workstation setup and validation](docs/LINUX_SETUP.md). For the stock launcher, controls, backup requirements and first-boot checklist, see [Tekko One testing](docs/TEKKO_ONE.md).

The same repository exports deterministic handheld data and builds the separate Butano Sky Sprint GBA edition. The exporter reads the committed runtime art.

```sh
npm run export:handheld
npm run export:handheld:verify
npm run test:handheld
npm run rom:gba
```

GBA builds use Butano 21.10.1 and devkitARM 16.1.0. Build, emulator replay, installation and stock Tekko identification are covered in the handheld guide. [Handheld build guide](docs/HANDHELD.md)

## Web and Android controls

| Keyboard | Action |
| --- | --- |
| A / D or Left / Right | Run |
| Space | Jump; hold for height |
| Space in the air | Windtail flap |
| Space in a wind channel | Unlimited rhythmic flight flaps |
| W / S or Up / Down | Climb ladders; Down drops through one-way platforms |
| J | Dash |
| R | Restart from checkpoint, spending one life |
| Escape / P | Pause |
| M | Mute |
| F | Browser fullscreen |
| Enter | Confirm |
| U on the map | Windtail Workshop |

A standard-mapped controller uses the D-pad or left stick to move. South confirms in menus, East goes back, and Start pauses. The default gameplay bindings are South for jump or flap, East for dash, and West for Brawl attacks. Settings → Gamepad remaps gameplay buttons and restores the defaults. Settings → Controls selects printed button labels.

On touch screens, use the analog movement joystick, JUMP, DASH, and PAUSE buttons. Move the stick gently to walk or fully to run. Push up or down to climb ladders. Hold JUMP for height; tap again in the air to flap. Movement and jumping can be held together. Buttons show remaining air flaps and action recharge; DASH is hidden during flight. In Brawl, hold HIT to repeat attacks as they recharge. The field guide explains touch, keyboard, and powerups. In Settings → Controls, One-Thumb Portrait groups actions on one side. Release the stick to keep moving, tap STOP to brake, and use Left Handed to mirror the controls. Menus support tapping. Android Back pauses gameplay or returns from a menu.

## Settings and saves

The always-visible Sound On / Muted button silences all audio in one tap. Settings include music and sound volume, mute, native haptics, touch button size and opacity, left-handed controls, screen shake, reduced motion, an FPS display, and browser fullscreen. Changes apply immediately and are saved.

Browser progress uses local storage. Android also writes to native SharedPreferences through Capacitor Preferences. Saves are local to the installation; clearing application data or uninstalling removes them. There is no cloud synchronization or online leaderboard. The title's Continue option restores the saved stage at its latest checkpoint.

See [Barrel Brawl](docs/BRAWL.md), [gameplay guide](docs/GAMEPLAY.md), [save format](docs/SAVES.md), [architecture](docs/ARCHITECTURE.md), and [validation](docs/VALIDATION.md).

## Project layout

```text
src/game/data/       Level definitions, asset metadata, powerups, upgrades
src/game/entities/   Enemies, barrels, boss, moving platforms
src/game/player/     Player movement and state
src/game/scenes/     Gameplay, menus, maps, results, settings, workshop
src/game/systems/    Input, audio, effects, saves, touch, viewport, Android lifecycle
src/game/ui/         HUD and shared menus
public/assets/      Bundled runtime art, fonts, music, and sounds
android/            Capacitor Android app and Gradle wrapper
branding/           Full-resolution launcher artwork
scripts/            Android build/install and asset tooling
tests/              Content validation and real-browser integration tests
docs/               Development and behavior documentation
licenses/           Third-party license notices
```

The runtime assets are committed. Playing, building, and installing do not require the original art archives. The optional `npm run assets` pipeline expects the separately obtained source packs listed in [CREDITS.md](CREDITS.md), under `_assets_src/`, plus Sharp and ffmpeg. Those upstream archives are excluded from Git. `npm run icons` rebuilds launcher icons from the committed branding image.

## Contributing and licensing

See [CONTRIBUTING.md](CONTRIBUTING.md) for development checks and changes to gameplay.

Original code and documentation are licensed under [MIT](LICENSE). Third-party art, audio, fonts, and the engine retain their own licenses; attribution and notices are in [CREDITS.md](CREDITS.md) and [licenses](licenses/). The original launcher illustration is included with the project's MIT-licensed material.
