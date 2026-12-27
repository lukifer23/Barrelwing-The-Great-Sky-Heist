# Barrelwing on Tekko One

## The long way home

Pip starts on Acorn Trail. After the first showdown with the Baron, a burst mailbag sends him across another nineteen islands. There are 240 deliveries, 720 blue gems and 20 illustrated stamps. Four deliveries make a district and three districts make a chapter.

Each player has their own open delivery, chapter map, scores, best times and stamp collection. A profile that finished the three earlier Tekko stages can go straight to Postroot Crossing, delivery 4. See [save compatibility](SAVES.md#handheld-formats) before changing builds.

### Finding your place

| Screen | Controls |
| --- | --- |
| Chapter map | Use the D-pad to move, X and Y to turn pages and Start to jump to the next unlocked delivery. A plays and B returns. |
| Saved delivery | Resume from the last flag, restart, browse other stages or change profiles. Replacing a saved delivery takes a second confirmation. |
| Play | Move with the stick or D-pad. Hold A to jump higher. Tap again in the air for up to two flaps. Press B to dash. |
| Ladders and planks | Climb with Up or Down. Jump off with A. Press Down to drop through a wooden plank. |
| Pause | Press Start to see the time, par and a tip for the current situation. Resume, Save to Main Menu and Save and Exit are available here. |
| Report | Release A before choosing an option. Continue to the next delivery or chapter, replay, or go back to the map. |
| Scoreboard | A opens the stamp album. Up and Down compare players. Left and Right turn pages through records, family codes, stamps and the chapter scoreboards. |

### Getting past the tricky parts

* **Starting out** is safe. The clock, enemies and hazards wait for movement, jump or dash after a start, resume from disk or lost life. A held from the menu can be released safely.
* **Flags** refill hearts. Jumping over one still counts when it is on the same path. Get 40 acorns in one delivery for a life and full hearts. Every further set of 40 does the same.
* **Mail hunts** have three sealed gold letters. Follow MAIL toward a letter on this floor or the nearest ladder. Climb in the indicated direction, then follow DOOR back to the ground floor. A missing letter keeps the door closed.
* **Lanterns** open shutters. Check the ledges above and below. A cracked bridge returns after a few seconds. Cyan edges mark moving platforms.
* **Wind** carries Pip forward. Tap A to rise and wait to dip. The white chevrons mark the gaps. Gold edges move. If Pip stops at a post, follow the gold arrow beside him and the tip in the top bar. Red crystals give brief protection.
* **Weather** has a warning before steam or lightning strikes. A green coat protects Pip through both hazards. A blue shield blocks one hit.
* **Barrels** can be stomped or dashed through. Watch for fast blue barrels and bouncing red ones. Jump over riveted iron barrels.
* **Enemies** with armor need more than one hit. Dash past a guard, then turn around after its flash ends. A dotted line shows a charging flier's path. Wisps stop moving to aim. Step away from the marked line, take cover or dash through a spark.
* **The Baron** marks his attack before striking. Dodge the sweep, fire or sparks. When the gold arrow appears, dash into him or land on his head. Each successful hit saves progress toward opening the escape gate.

### Reasons to return

Finishing a delivery opens the next one. Gems are optional. Replays keep the best score, fastest finish and each distinct gem previously delivered. Earn **Clean** by finishing without damage or a lost life. Earn **Express** by finishing at or under par in one life. The two awards and gems can be earned on separate attempts.

Finish a chapter to put its stamp in the album. Deliver all 36 blue gems in that chapter to change its paper edge to gold. The album uses the same saved records as the map. A player can fill missing gems after the ending.

| Chapter | Deliveries | Stamp | Last stop |
| --- | --- | --- | --- |
| The Great Sky Heist | 1–12 | Sky acorn | The Baron's Flagship |
| The Missing Mail | 13–24 | Kite | The Kite Parade |
| The Honey Coast | 25–36 | Honey pot | Royal Jelly |
| The Lantern Line | 37–48 | Lantern | Lights on the Bay |
| Salt and Thunder | 49–60 | Sailboat | The Ghost Fleet |
| Orchard Express | 61–72 | Apple | Last Train Home |
| Frostbell Pass | 73–84 | Bell | High Note |
| Sunken Gardens | 85–96 | Water lily | Bloom at Midnight |
| Cloudberry Fair | 97–108 | Top hat | Big Top Show |
| The Clockwork Key | 109–120 | Key | Borrowed Time |
| Starfall Desert | 121–132 | Shooting star | Wish Delivery |
| Paper Islands | 133–144 | Paper plane | Signed and Sealed |
| The Moonlit Marsh | 145–156 | Music notes | The Moon Recital |
| Volcano Vacation | 157–168 | Volcano | Ready to Pop |
| The Frozen Fleet | 169–180 | Lighthouse | Ice and Fire |
| Giant Country | 181–192 | Music box | The Quiet Giant |
| The Glass City | 193–204 | Prism | The Secret Chart |
| The Lost Post | 205–216 | Letter | The First Postmark |
| Beyond the Rainbow | 217–228 | Rainbow | A Very Special Guest |
| Homeward Bound | 229–240 | Sky Seed | The Last Sky Seed |

## Linux verification

Use the [Tekko host prerequisites](../handheld/tekko/README.md). The default test works offline once those dependencies are present. It writes each run to a new directory under `artifacts`. Run native exports and builds one at a time because they share `build/native/content`.

```sh
npm run test:tekko
TEKKO_CAPTURE=1 npm run test:tekko
TEKKO_SANITIZE=1 npm run test:tekko
```

The second command also keeps the tour screenshots. Add `TEKKO_GLES=1` on a host with Mesa and SDL's offscreen driver to compare them with a 640×480 OpenGL ES 2 run. The third command builds with AddressSanitizer, UndefinedBehaviorSanitizer and standard library assertions. If a restricted Linux process cannot run LeakSanitizer, `ASAN_OPTIONS=detect_leaks=0` leaves address and undefined-behavior checks enabled.

* The exporter checks stage IDs, distinct playable layouts, pickup and door placement, flag landings, objectives, flight clearance and the original save identities. The negative tests deliberately break courses.
* `verify-routes` drives from every spawn and from each of 481 flags with empty inventory. It checks exits, wall collisions and Express runs through every flag. Extra runs interrupt the pilot with mistimed controls and check for clipping, including flying enemies and projectiles at moving posts. Run `TEKKO_STRESS=100 npm run test:tekko` for 72,100 such attempts.
* `verify-clean` retries with timed evasive inputs to check no-damage finishes. `verify-gems` takes all three gems to each door in one run.
* `verify-encounters` checks hints from each floor and each combination of letters in all 20 mail hunts. It also tests moving ground, attack warnings and damage, dismounts on all 653 ladders, wind landings, shots at all 732 openings, boss saves, replays and three full profiles. `mechanics` adds long barrel exposure, Cloudvine and Brawl checks. `verify-journal` exercises migration and fallback.
* `verify-audio` checks all 20 effects, six loops, muted and background playback, transitions and peak limiting in the game mixer.
* `verify-controls` uses a Linux virtual gamepad. It checks quick taps, held controls, disconnects, focus loss and restoring a paused frame after a renderer reset. `verify-seams` checks actual textures with the SDL2 software renderer. `verify-tour` traverses the menus, all deliveries, chapter reports, the ending and the album. It visits all 23 stops with residents, tests a failed save, cancel and retry, reopens profiles during the trip and checks text bounds while rendering.
* The Linux game executable runs its own SDL2 integration and pacing checks. Optional [ARM emulation](../handheld/tekko/README.md) uses an isolated save and a memory surface. Physical button feel, sound from the speakers, panel cadence and cold boot need a later hardware pass.

## Editing a route

The [Tekko atlas](../handheld/tekko/levels/atlas.ts) defines chapters 2 through 20. Each line has a permanent save ID, title, ordered course sections and a short introduction. `up`, `down` and `post` start vertical routes. A star places one of the three gem detours. The [route builder](../handheld/tekko/levels/routes.ts) assembles the authored sections at export time and adapts the first twelve deliveries. The executable contains fixed terrain, enemies and pickup IDs for every stage.

Map numbers count from 1 in story order. The first chapter uses IDs 1, 2, 3, 19, 4, 5, 6, 20, 7, 8, 21 and 9. The remaining chapters use IDs 22 through 249. Keep IDs stable across edits and retain an existing object's persistent ID when moving it in a released course. Use the save ID to trace a single course with `verify-routes ID` or `verify-gems ID` from the test output directory.
