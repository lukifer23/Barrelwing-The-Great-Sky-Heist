# Project audit and improvement record

## December 17, 2026 · Native game

[Device acceptance](TEKKO_ONE.md) covers three campaign deliveries, Sprint, BW1 codes and CPU Brawl. The new renderer closes a reproducible one-column gap between background tiles. Human checks should distinguish any remaining panel lines from the wind chevrons and note the stage, movement direction and location. Track physical controls, cold resume and extended frame pacing in [quality priorities](QUALITY.md). Earlier entries describe historical builds.

## December 11, 2026 · Native update

The native game has advanced from the earlier headless test to [two playable stages on the Tekko](TEKKO_ONE.md). The cartridge findings still apply to Sky Sprint. Check human pacing and controls on the two separate builds independently.

## December 11, 2026 · Remaining gaps on d227889

* **Exit and recovery.** The reboot during an earlier exit remains unexplained. Separate a ROM hang, an emulator exit and a supervisor or kernel restart with timestamps and logs. Test normal exit immediately after a clear and reload after full shutdown. Include the final Results guard in physical acceptance.
* **Orchard credit.** Reproduced on the host using the cartridge simulation from a fresh Orchard start. Run right 54 ticks, idle 8, hold A 26 ticks with jump edges at ticks 0 and 21, then press Up for one tick. At x 119, feet move from y 73 to the ladder top at y 72. The climb count increases. The emulator pilot counts distinct grips. Decide whether reaching the top by flap is a valid shortcut before requiring a minimum climbing distance.
* **Controls and cues.** Ready consumes a direction edge before a simultaneous confirmation. Holding Right through Results blocks confirmation until neutral without explaining why. Check this with physical buttons. Review ladder, pickup, dash and hazard feedback separately. The current ladder animation uses the idle frame range and several unrelated events share sound effects.
* **Coverage.** Practice exercises flight. There is no safe platform drill, profile selection, mid-route resume or complete campaign in this cartridge. Validate route discovery without telling a new player which buttons to press. Record mistakes and recovery time, including backtracking across moving lifts.
* **Performance.** The reported peak CPU ticks and missed frames in the JSON summary are sampled in the Gale session. They are not a device-wide or whole-suite performance profile. Measure displayed frames, button-to-screen latency, audio underruns and memory during sustained physical play before changing panel or emulator settings.
* **Native work.** The on-device home and headless campaign checks do not establish a playable native campaign. Next integrate one complete stage with controller input, display, audio, save, relaunch and exit using the existing portable simulation.

## December 11, 2026 · Tekko cartridge review

Reviewed the three platform deliveries, Classic, Gale, Practice, code entry, score journals and transitions on the handheld branch. The separate desktop campaign is outside this review.

### Route design

The existing three blind-input checks missed broad repetition. For each route, run right for at most 1,500 ticks. Try jump periods 8 through 90 ticks and every hold length from one tick to one less than the period. Every pair starts from a fresh route. The resulting 3,984 patterns have equal weight and do not estimate player success rates.

| Route | Clears on a913754 | Revised clears | Revised full-health clears without falls |
| --- | ---: | ---: | ---: |
| Canopy Post | 2,523 | 883 | 557 |
| Orchard Run | 1,825 | 0 | 0 |
| Storm Express | 607 | 0 | 0 |

Canopy introduces a high gem and a low one with two approaches. Orchard tracks distinct completed climbs. Storm uses powered crystals. The last two require a different input by design. Zero blind clears says nothing about whether the player understands the prompt.

An additional host experiment on d5b35c1 varied one input segment duration at a time by one to four ticks in either direction, skipping nonpositive durations. Input after the change followed the original script without reacting to the screen. Canopy finished 96 of 104, Orchard 125 of 136, Storm 108 of 157. Only 65 Storm runs finished at full health without falls. The local experiment and output are in the ignored artifacts/linux directory. Test late Storm jumps with people before tuning further.

### Findings and regression coverage

* Dashing from the first crystal with no direction held slid into a spike. Removed that spike and brake at the end of a released dash. Test 36 starting positions. Buffer jumps across the dash.
* Falls used the injury sound and could hide Pip immediately after recovery. Recovery now uses separate sound and text. Only spikes and contact with a live barrel cost hearts.
* High and low routes needed a way back. Down+A drops through a ledge only over another landing. Players can walk back from the postbox for missed cargo.
* Fixed point distance had finite range. Flight scroll now advances in 16,384-unit windows. The emulator checks continuity and continued gate generation across a boundary. The previous sky factor rounded to zero in Butano multiplication. All four layers now use representable scroll ratios.
* Regular flights could evict seeded records. Sprint also wrote after an unchanged score without verifying the write. Test the full ring on a real challenge, replay an ordinary score and check newer-format preservation in both journals.
* Physical USB input advanced through Results before an observation could be made. Require a short Results interval and neutral inputs before accepting another selection. The emulator exercises rapid presses and held direction at the end of each delivery and both flights.

### Remaining experience gaps

The three successful scripted routes total about 42 seconds of simulation. They are short skill exercises. There is little story, one music loop, no delivery-specific powerups, no mid-route persistence and limited variation on replays. The flight modes still stop on solid pillars and use a single environment. Human priorities are finding the lower path unaided, understanding the ladder counter, finding enough time to react to barrels after a lift and noticing when a crystal has charged. Measure physical display pacing and input separately. No new result establishes why an earlier console reboot occurred.

## December 11, 2026 · Core review on main

| Area | Result | Next playtest observation |
| --- | --- | --- |
| Mechanics and controls | Pause now defaults to Cancel before spending a life at a checkpoint or discarding the delivery. Controller input can cancel and can deliberately spend exactly one life. The existing climb, flight, dash and Brawl recovery checks still exercise their normal action paths. | Record the first missed input or cue in Acorn Trail and Barrel Bridge on the handheld controls. |
| Visual feedback | The Baron uses one temporary glow at a time. Recovery clears it, and Reduced Motion keeps the stationary attack lanes and the warning text. Return to Sender and A Signal Above name the device the player just operated. | Compare warning and platform-crack readability at handheld size, with sound muted and motion reduced. |
| Audio | Continuing a live Baron encounter keeps the fight track. Defeat changes to the escape theme. FFmpeg decoded all 24 bundled tracks and cues. The seven web music tracks total 408.7 seconds, equivalent to about 50 MiB at source rates and channels in float32. | Measure cold-start memory on Android. On the Tekko, check small-speaker warnings and whether cues are distinguishable over music. |
| Saving and progression | Baron damage and the new sorter and relay switch activations enter the journal immediately. Tests confirmed reload restores the switched machinery and that a canceled checkpoint return preserves lives and attempt history. Unupgraded Pip cleared Postroot Crossing, Return to Sender and A Signal Above with all nine gems and zero deaths on this revision. | Exercise a process interruption during a native write and compare optional routes and pars with first-player clears. |
| Duplication and assets | Removed the redundant boss-music stop before crossfading and gave the warning glow one owner. The 111 bundled runtime asset files had no byte-identical pairs. Kept the checked-in originals and notices. | Measure runtime allocations and audio memory before changing asset loading. |
| Native blocker | GBA Sky Sprint has passed mGBA acceptance. The SDL preview runs the first two deliveries, and the remaining native stages and modes still need implementation. | Identify the Tekko stock firmware, ABI and loader before cross-compiling. Test both GBA classes, save recovery and output through the stock launcher. |

See the [validation log index](VALIDATION.md) and [device checks](QUALITY.md).

## November 23, 2026 · Gameplay and systems review

Barrelwing now has nine campaign stages, nine post-campaign trials, five couriers, two Sky Sprint classes and two Brawl rulesets. The two new routes sit behind the existing campaign completion unlock. Copper Mill introduces the Storm Coat in the main campaign. The review followed a fresh profile, a previously completed profile, the playable scenes, rendering and physics loops, input and save ownership, asset generation, Android packaging, and the acceptance scripts.

| Area | Finding and change | Evidence or remaining question |
| --- | --- | --- |
| Campaign onboarding | Nearby hints competed for one toast. The stage opening and a prior toast now finish before another hint displays. The first stages teach stick, jump, flap, ladder and dash with control-specific wording. The opening also uses the previously unread authored introduction. | A player can run past a hint. Observe a first-time touch player through Acorn Trail and Barrel Bridge. |
| Routes and environment | Lightning Exchange pairs a storm deck with an upper route. Reedbank Crossing pairs ferries with falling planks and airborne enemies. Both have three gems, a checkpoint, a par time and permanent records. Storm stages use their own foreground tree layer. | Unupgraded Pip collected all three gems and reached both exits using keyboard input. See the route outcomes in [VALIDATION.md](VALIDATION.md). |
| Powerups and combat | The Storm Coat absorbs weather exposure for six seconds before upgrades. Live lightning and steam use two-frame pixel art with a translucent band across the full contact area. Reduced Motion holds a steady pose during discharge. A shield survives weather contact while the coat is active. Lane drakes hold their wings for 550 ms, then commit to the warned horizontal lane. Damage interrupts a charge. | Browser checks exercise both hazard types, expiry, damage, respawn and the drake’s attack transition. |
| Couriers and animation | Reed has a frog sprite sheet aligned to the shared foot baseline. In campaign, an aerial dash can restore a spent flap once per landing. In Brawl, a connecting sideways aerial kick can restore a spent jump. Both roster pickers and the strike preview support the fifth fighter. | Reed cleared both new routes without a death. A Hard KO Race against Clover reached sudden death. Human matchup balance remains open. |
| Sky Sprint | A viewport change could spawn a gate inside the existing course. New gates follow the trailing gate. Acorns follow their gate when a resize changes the opening. Gale increases speed, tightens the gaps and ends on the first damaging hit. Classic and Gale have independent records in each profile. | A real no-flap loss, replay, class switching, shrink/expand cycle and reload exercise the competing rules and records. |
| UI and accessibility | The landscape map’s gem total sat under the global sound button. The map now groups it with rank. Sprint has a larger portrait selector and removes unused stick and brake controls. Reduced Motion suppresses decorative menu marker movement and the stage card arrival. | Browser captures cover desktop, narrow portrait, squarer portrait and phone landscape. Physical readability, thumb travel and glare remain device checks. |
| Frame work and collision bodies | Phaser copies group membership on every call to `getChildren()`. Campaign and Brawl update loops now iterate existing sets. Conveyors and power icons change textures only when their frame changes. The magnet computes its interpolation once per update. Weather bounds are cached and the HUD uses the active power deadline directly. Moving and falling planks keep their authored collision surface through recovery. | The scene lifecycle soak records handler counts and post-GC heap for every stage. Sustained Android frame intervals still require hardware. |
| Progression and evidence | The save slot count and trial IDs now come from the stage definitions. The old Bronze thresholds were unused because every clear earns Bronze. Silver and Gold keep their score thresholds. Route probes check the courier that actually spawned and can load a previously earned profile for Clover. | Old and new profiles, stamp eligibility, separate mode records and stable pickup IDs are exercised in the production suite. |

The flagship and Baron rematch accounted for 11 of 19 deaths in the 18-stage Pip sweep. They are the first two encounters to compare with human play. Other priorities are to observe first-session controls on the cover screen, compare player attack and recovery success across Brawl difficulties, and record an ordinary three-gem route through every older stage. Repeat the busiest encounters after the device warms up. Hardware testing was deferred for this revision.

## November 16, 2026 · Earlier audit

The November 16, 2026 review covers the game runtime, all fifteen authored stages, player and enemy behavior, boss combat, Sprint, Brawl, menus, assets, saves, Android host, build tools, tests, and project documentation. The game has substantial playable content and no identified runtime mock services or stub implementations. Its largest risks are route acceptance, combat balance, sustained device performance, and save behavior under process termination.

## Implemented corrections

| Area | Finding | Result |
| --- | --- | --- |
| HUD performance | Gameplay reapplied HUD wrapping every frame. Phaser's wrapping setter redraws the text canvas even when its width is unchanged. | HUD layout runs on viewport changes; a browser regression counts actual canvas updates and requires zero redraws during steady frames. |
| Assets | Three boss images loaded both as full images and as animation sheets. Five other image textures had no runtime consumers. | Eight unnecessary preload entries removed. Source art remains available to the asset pipeline. |
| Campaign boundaries | The world configured side collisions, but the player disabled world-bound collision. | Campaign players stop at the authored side boundaries; pits remain lethal. Sprint and Brawl retain their own boundary rules. |
| Flight collisions | Invulnerable players were repositioned repeatedly when touching gates. | A protected contact passes through without another teleport; lethal contact retains the death sequence. |
| Moving flight gates | Translating both complete columns left holes at the channel edges and could move openings beyond their intended envelope. | Column heights change around a bounded opening; columns remain anchored to the channel's top and bottom. |
| Flight transitions | Leaving a channel slightly before its right edge could immediately reenter it. Remaining air flaps could also be depleted on exit. | The exit edge cannot reactivate the same channel, and normal air flaps refill on exit. Flight faces the courier forward. |
| Controls | Dash and flight-flap requests were consumed before their cooldowns finished. | Requests remain buffered until the action is available or the buffer expires. |
| Ladders | Jumping from the ladder's top could have its velocity overwritten. Holding Up could immediately reattach after departure. | Ladder jumps return immediately. Summit exits refill flaps and grant ground-jump grace; a short regrab delay preserves departure input. |
| Enemy movement | Ground patrols had authored bounds and wall turns but no actual floor-edge check. | Ground enemies inspect nearby static support at a bounded interval and turn before walking off a ledge. |
| Enemy readability | Hoppers jumped immediately when their wait expired. | A visible, audible 240 ms preparation precedes the leap. Hopper and diver damping uses elapsed time. |
| Flying enemies | Ground terrain colliders also separated flyers from terrain, disrupting their movement. | Flying enemies follow their aerial patterns through terrain; ground enemies retain collisions. |
| Projectiles | Aimed shots replaced the horizontal vector with a left/right sign, making nearly vertical shots travel sideways. | Aim uses both normalized components at a constant speed. Projectiles use their Arcade velocity and a smaller collision body. |
| Boss attacks | The boss and scene both spawned the gust volley, producing six overlapping shots. | The boss owns one three-shot volley; the scene owns gust effects. Duplicate contact-damage ownership was removed too. |
| Boss recovery | Queued attack callbacks could survive encounter resets. Saving at a phase boundary could restore the wrong phase. | Encounter timers cancel on reset, defeat, and destruction; phase recovery reconciles remaining health and the rematch's starting phase. |
| Death interactions | Overlaps could still trigger springs, checkpoints, switches, or enemy attacks after player death. | Stage interactions require a live, interactive player. |
| Checkpoint machinery | Moving platforms retained arbitrary positions through a checkpoint reset. | Platforms reset their tween, visual position, physics body, and movement deltas together. |
| Level pickups | Three acorns were inside solid terrain; six storm acorns exceeded flight collection reach. Nine flight gems also failed an optimistic approach-speed envelope between gates, including the trial gem above its channel ceiling. | Eighteen pickups repositioned. Flight gems now have possible approaches within the speed envelope; complete collection routes remain acceptance work. Released collection IDs remain stable, including legacy index-save migration. |
| Native backgrounding | Android onStop notification could arrive late, advancing gameplay while leaving the app; death could not pause. | Handle onPause and retain the onStop fallback, flush saves, and allow death sequences to pause. Native Home/return and browser death-clock regressions passed. |
| Native recovery | Startup preferred native Preferences without comparing its age to the synchronous journal. | Saves carry increasing revisions. Loading chooses the newest valid copy, and native writes maintain a recovery copy. |
| Characters | The ending always named and displayed Pip. | The ending names and animates the courier who completed the stage. |
| Maintenance | Unused scene fields, obsolete menu helpers, duplicate bookkeeping, and loose event argument types obscured ownership. | Removed unused code and enabled TypeScript's unused-local and unused-parameter checks for subsequent builds. |
| Asset tooling | The main asset command omitted the later courier and icon generators. | The full command now includes characters and icons. Regeneration still requires the separately obtained upstream source packs. |
| Confirmation input | The New Game modal allowed pointer activation of menu items behind it. | The underlying menu suspends input until confirmation is dismissed. A real pointer regression checks both capture and restoration. |
| Ending navigation | Skip input was installed late, and the duplicate-menu guard lived on a destroyed credits container. | Skip works from the first frame, one scene-owned menu handles navigation, queued narrative events cancel, and replaying with another courier resets ownership. |

## Delivery progression

Each stage now offers three permanent delivery stamps. All Gems requires collecting all three gems during the stage run. Express requires a clear within par without a death or checkpoint restart. Untouched requires no health damage, deaths, or checkpoint restarts. A shield may absorb damage without losing Untouched.

Each newly earned stamp awards one Sky Shard. Stamps can be earned on different clears, merge with existing records, and cannot pay twice. They add up to 45 optional rewards across the fifteen existing stages. Gems, ratings, upgrade costs, and existing upgrade purchases retain their previous meaning.

The HUD shows current eligibility. The map shows saved stamps and par, results identify newly earned stamps and shards, and the Workshop and field guide explain the rewards. Damage and death history survive reload and Continue. Older snapshots without that history receive conservative defaults; existing completed stages do not receive unearned stamps.

## Review coverage

| Domain | Current evidence | Acceptance still required |
| --- | --- | --- |
| All authored stages | Geometry, checkpoints, exit presence, three gems, switches, asset frames, pickup reach, stable IDs, and real-engine construction checks | Complete every route from its spawn and checkpoints, including optional paths, with unupgraded couriers. |
| Campaign movement | Keyboard and touch movement, grounded feet, jumping, ladder departure, buffering, death, Continue, pause, boundaries, and flight collision checks | Physical thumb reach, teaching clarity, and repeated difficult transitions on the device. |
| Campaign playthrough | Acorn Trail completed from its ordinary spawn using keyboard movement/jump/flap input, without changing position, health, upgrades, or physics; two gems, no deaths | Further route records must identify the stage, start point, controls, and outcome. A constructor check is not a completed route. |
| Combat and boss | Actual damage, attacks, warnings, volley counts, reset cancellation, phase recovery, Nova, and Brawl stocks/persistence | Full boss fights, all courier/difficulty combinations, fairness during checkpoint recovery, and balance through fresh progression. |
| Sprint and Brawl | Existing mode integration, restart ownership, held attacks, pause timing, backgrounding, responsive results, and stock/damage preservation | Long sessions and real-device combat/flight feel. |
| Animation and presentation | Valid sprite frames, courier-specific animation keys and ending, warning poses, result/map screenshots, responsive field guide | Full animation-transition and audio-mix review on small screens. Mallow remains a recolored squirrel, as documented. |
| Persistence | Browser recovery/revision/migration checks; device update retention, Home/resume, and force-stop after native flush; original progress restored | Interruption during an unfinished native write and injected native-storage failures. |
| Performance | Removed a confirmed per-frame text redraw, duplicate texture preloads, and redundant group snapshot copies; existing culling and transient lifetimes retained | Sustained device frame intervals, memory growth, audio/touch load, and thermal behavior. Desktop or short menu results do not establish mobile frame pacing. |
| Build and distribution | Production build, Android debug APK, CI configuration, and dependency audit | Installed update retained existing progress; 13 native smoke checks and paused physical fold/portrait checks passed. Remaining device checks are tracked in VALIDATION.md. The APK is for personal debug installation. |

## Route acceptance tooling

`npm run test:routes -- --levels=1,2,3 --seconds=120 --character=pip` builds an isolated production snapshot and drives it with keyboard input. It records position, health, deaths, gems, continues, errors, screenshots, and source/build provenance under ignored `artifacts/routes/`. `--gems=true` pursues uncollected gems on horizontal routes and adjusts flight targets near gems. The controller never changes actor positions, health, powers, collisions, or completion state. It allows up to three normal Continue choices and reports them explicitly.

Initial route probes cleared stages 1 through 5 with unupgraded Pip. Barrel Bridge and Copper Mill cleared without deaths; a refined Acorn Trail run cleared without deaths, and Furnace Ladder cleared with one death. The initial Cloudvine Drift controller needed eight deaths and two continues. These outcomes establish ordinary-input completion for those attempts, not balanced difficulty or all-gem acceptance. Later gem-layout revisions and controller changes need their own reports. A failed controller run is a reproduction to inspect, not automatic proof that a human route is blocked.

`npm run check` now runs the browser regressions against the minified production build. `npm run test:browser` remains available for development-server checks. The approach envelope is deliberately optimistic: it uses maximum rise/fall speeds and full moving-gate ranges, without claiming a complete trajectory simulation.

The route, soak, and Brawl acceptance tools share an isolated production-build server. Each writes build provenance and reports into ignored artifacts. `npm run test:soak -- --cycles=45 --dwell=20` exercises ordinary keyboard movement through repeated stage lifecycles and samples heap after shutdown and garbage collection. `npm run test:brawl` runs a keyboard controller through the available couriers and three CPU difficulties, with arenas rotated across the matrix. Neither changes health, stocks, damage, actor positions, or the match timer.

All 45 soak cycles completed with no runtime errors or duplicated enemy/resume handlers. Post-GC JavaScript heap stayed within 8.04–9.81 MiB, including warmup; round means were 9.30, 9.52, and 9.67 MiB. Nine Brawl matches across all couriers/difficulties finished through real stock losses without runtime errors. The controller won all nine; human balance review remains necessary. These are desktop lifecycle and combat-completion results. Native acceptance, physical fold/portrait checks, and their limits are recorded in [VALIDATION.md](VALIDATION.md#device-evidence).

## Next work priorities

Session handoff and local evidence locations are recorded in [SESSION.md](SESSION.md). The November 20 pass below implements one-thumb portrait controls.

1. Record campaign and trial routes with ordinary controls, starting with the vertical ladder stages and moving flight gates. Treat failed automation as a reproduction to investigate, not automatic proof that a human route is impossible.
2. Validate the new reward pacing through a fresh campaign. Check whether Express and Untouched encourage useful routes and whether shard income makes upgrades trivial before their intended encounters.
3. Run the physical acceptance checklist in `ANDROID.md`, including folding/rotation, simultaneous touch actions, Back, backgrounding, force-stop, update retention, and sustained combat performance.
4. Deepen existing encounter and world presentation after route validation. Additional content should provide readable mechanics and distinct route choices rather than increase the number of nominal stages alone.

No new network services, accounts, monetization, fabricated scores, or placeholder content were introduced. Remaining acceptance work is tracked explicitly instead of being represented as completed validation.

## November 20 gameplay and cover-screen pass

The 1.2 pass covers profile isolation, atomic stage settlement, rank-based recruitment, courier-specific movement, an additional trial, an aimed enemy, Brawl rules and simultaneous hits, and touch and keyboard input. Old single-player saves open in slot one. Courier selection, workshop spending, campaign records and Brawl results were exercised through the production game.

The Phaser frame limiter accelerated gameplay deadlines on the browser test host. Movement now uses display-paced frames with fixed-step Arcade physics. A separate regression compares elapsed campaign time to wall time. The ordinary route probe also exposed a shared-landing error on vertically adjoining ladders. Climb direction now determines which segment accepts input at the junction.

The Fold7 cover review found small HUD type, excessive space between map objects and a persistent sound button covering menu space, and a blank lower control band. Portrait campaign framing now shows 352 world units across. The canvas reaches the bottom of the cover, including behind the thumb controls. The map groups each world on its own row. Supporting text, input targets, match readouts and the field guide use portrait sizing. One-thumb play keeps horizontal movement until the player taps STOP and clears held input on cancellation or pause.

Across the November 20 production route runs, keyboard input reached the exit from the ordinary spawn on all nine campaign stages and all seven trials. The controller climbed vertically adjoining ladders, opened the flagship gate and defeated the Baron. Above the Storm cleared with unupgraded Mallow, two gems, and no deaths after the controller started anticipating the moving openings. The moving gates’ illuminated centerlines now follow the same positions as their collision edges. The reports cover multiple builds during this pass. The subsequent fresh-profile run is recorded below. Collection of all optional gems remains open.

Brawl setup now presents both fighters and a separate roster for picking either side. The selection demonstrates each courier’s strike and keeps match preferences per profile. Reviewing live cover captures led to closer combat framing, side markers, Mallow’s frame-by-frame parcel, distinct startup/contact/recovery poses and directional swipes. Rapid navigation also exposed Phaser delivering the same keyboard event multiple times before a frame ended. Roster navigation now consumes each handled event.

The Fold7’s raw preferences file briefly lagged the plugin’s acknowledged save. The Android bridge now commits the existing primary and backup keys together before reporting success. A settings change, immediate force-stop, reload and restoration verified both copies on disk. The final capture matched the pre-install player state field-for-field, allowing for the revision counter and new schema fields.


## Unfolded Fold7, opponent behavior and campaign pacing

An instrumented match exposed two causes of missed CPU attacks. An attempted attack could start the AI wait interval while the fighter was still stunned, guarding or recovering. A successful guard also consumed much of the time available to counter. AI attack intervals now begin when a fighter actually commits to a swing. A connecting guard releases the defender immediately while spending the normal dash charge. The CPU can face a rival while backing up. Its reach, movement, anticipation and recovery decisions use the selected courier.

A fresh-profile run stalled at the second and third channel approaches in Above the Storm after twelve deaths and three Continues. Two lower wooden landings now give a low approach a way back onto the island. An additional checkpoint between those channels shortens the repeat after a fall. Arcade physics previously accepted a whole delayed frame while the scene clock and controls advanced by at most 40–50 ms. They now use the same elapsed interval and retain fixed-step collision handling. A regression feeds a 500 ms frame through the real campaign scene and compares actual physics steps with the active clock.

On the physical inner display the time readout faded against bright sky and Pause touched the CPU score panel. The clock and score gained dark backgrounds, the stage title and stamp text grew, and the landscape Brawl pause position now clears both readouts. The measured gap was 15.9 CSS pixels on the Fold7.
