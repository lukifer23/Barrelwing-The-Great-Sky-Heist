# Playing Barrelwing

On Tekko One, open [the native guide](NATIVE_PORT.md#play) for the four modes, checkpoint behavior, scoreboard and controls. The [GBA cartridge](HANDHELD.md) has separate routes and records. The guide below covers the full web and Android campaign.

The goal of each campaign stage is to reach its exit. Collecting gems, taking high routes, defeating enemies, and finishing quickly improve the score. The last campaign stage requires defeating the Storm Baron before escaping to the exit.

## Movement

The joystick is analog: small horizontal movements walk, larger movements run. The stick also climbs ladders when pushed up or down. A small central dead zone prevents accidental movement. Keyboard movement uses full running speed.

Hold JUMP for a higher ground jump. Release and tap JUMP again while airborne to spend one of the two air flaps. Landing refills flaps. Wind channels switch to continuous forward flight with unlimited rhythmic flaps. DASH bursts horizontally, breaks wooden barrels, and damages enemies, including armored guards. Metal barrels must be avoided.

The touch buttons show remaining air charges and dash recharge. FLAP replaces JUMP in the air, and flight hides DASH because wind channels use flaps only. The field guide has separate touch, keyboard, and powerup tabs.

Down drops through one-way platforms. Springs launch higher than a normal jump. Conveyors move the ground beneath the courier; moving platforms carry them.

At a ladder summit, air flaps refill and a short grace period permits a full jump. Briefly preventing regrab after departure lets you keep holding Up while jumping away.

In portrait, Settings → Controls → One-Thumb Portrait places the stick, STOP and actions together. Release the stick to maintain horizontal movement while tapping JUMP or DASH. Releasing on a ladder stops vertical travel. In Brawl, releasing keeps the aim for the next attack or dash. STOP clears both movement and aim. Pause, rotation out of portrait and touch cancellation release the controls.

## Controllers

Connect a standard-mapped controller before or during play. D-pad or left stick moves and climbs. South confirms and jumps or flaps, East goes back in menus and dashes in play, West attacks in Brawl, and Start pauses. Settings → Gamepad remaps jump, dash and attack and restores the defaults. Settings → Controls → Controller Labels switches between Auto, Standard and Handheld labels. Scene changes consume held confirmation and the game retries audio unlock on controller input.

## Couriers

Choose a courier from the title or map. The selection applies to a new stage; Continue retains the courier used by that saved run.

| Courier | Trait | Personality |
| --- | --- | --- |
| Pip | Balanced speed and health. Hold jump when stomping an enemy for a high rebound. | A professional courier with an unprofessional tail |
| Fenn | 10% faster running. Dashing through a wooden barrel recharges dash. | Express service, questionable brakes |
| Clover | Recruit at courier level 2. Ground jumps have 12% more takeoff speed and dash recharges 15% slower. | Rooftop scout |
| Mallow | One extra heart, 8% slower running. Dashes deal two damage to ordinary enemies. | Delivers eventually, survives enthusiastically |
| Reed | An airborne dash restores one spent flap once per landing. Available from the start. | Marsh runner |

Every courier starts with two air flaps and can use permanent upgrades.

## Sky Sprint

Clear Cloudvine Drift to unlock endless flight. On the ready screen, tap the class name or press Left or Right to choose. Classic starts at 110 world units per second with three hearts. Gale starts at 145 with one heart and narrower gates. Press Space, Enter or FLAP to launch. Each local player has a best score for each class.

Open Family Challenge by tapping its button, pressing C or using West on the controller at the ready screen. Generate or enter a BW1 code to fly a fixed course. After defeat, retry, pass the same course to the next local player, or view scores for that code.

## Pickups

| Pickup | Effect |
| --- | --- |
| Acorn | Score; consecutive pickups build a combo; collecting 40 acorns in the same delivery grants one extra life |
| Sky Gem | 500 points; three distinct gems per stage |
| Shield | Blocks one damaging hit |
| Speed Boost | 35% faster running for 12 seconds before upgrades |
| Magnet | Pulls nearby acorns toward the courier for 12 seconds before upgrades |
| Extra Flap | Three air flaps instead of two for 15 seconds before upgrades |
| Storm Coat | Protects against active steam and lightning for six seconds before upgrades. Contact with enemies and barrels can still cause damage. |
| Heart | Restores one missing heart |
| Extra Life | Adds one life and restores health |
| Acorn Nova | Immediately blasts enemies and wooden barrels within 150 world units |
| Priority Pay | Doubles acorn points, including combo bonuses, for 10 seconds before upgrades |
| Wind Crystal | Refills air flap charges and gives 0.9 seconds of protection in a wind channel |

Timed powers appear in the HUD with names and remaining seconds. Shield remains until it blocks a hit. Acorn Nova is an immediate burst, not an ability button. It does not bypass the boss's vulnerability rules or destroy armored barrels.

## Permanent upgrades

A clear earns Bronze. Each stage has its own score requirements for Silver and Gold. Clear stages to bank newly found gems and improved rating stars. Each unique gem and each rating star earns one Sky Shard. The Windtail Workshop spends these on More Hearts, More Lives, Faster Dash, Longer Powers, and Acorn Rhythm. Acorn Rhythm adds 0.4 seconds per tier to the 1.5-second combo window. Each has two tiers, costing 3 and 6 shards. The workshop shows the current and next numerical benefit before purchase.

Replaying a stage without improving its saved gems or rating does not create more shards. Temporary pickups and permanent upgrades are separate systems.

Delivery stamps add three optional goals to every campaign stage and trial. All Gems requires all three gems in the run. Express requires beating par without losing a life, including checkpoint restarts. Untouched requires no health damage or lost lives. Shields may absorb hits. Each stamp earns one shard once and remains earned across replays. The HUD tracks current eligibility, while the map and results show saved stamps. Damage, lost lives and active time survive reload and Continue.

Each nine shards earned raises your courier level. The map shows distance to the next level. Buying upgrades spends the balance while preserving the level. Completing the campaign opens nine Sky Trials. Lightning Exchange offers a coated run across the live deck and a high route over the wires. Reedbank Crossing pairs low ferries with falling planks on the high route. The Sorting Office trial offers a lower conveyor-yard route and an overhead gem and acorn line.

## Checkpoints and lives

Flags heal the courier and save a checkpoint. Losing all hearts or falling spends a life and returns to the checkpoint. Pause asks for confirmation before spending a life at the checkpoint or restarting the delivery. At game over, Continue grants a new set of lives and resets the attempt score. Active time is retained and the attempt becomes ineligible for ranked score, ranked time and the time bonus.

Closing the app saves run progress, but restoration starts at the latest checkpoint rather than at the exact airborne position. Temporary powers and transient hazards reset. See [SAVES.md](SAVES.md) for the stored fields.

## Enemies and fairness

Slugs patrol. Ants warn before rushing. Hoppers wind up and leap. Armored guards need repeated dashes or a Nova. Wisps launch projectiles. Birds pursue, while divers warn before a downward charge. Copper crawlers move in bursts. Storm bees fly faster and flash before firing. Mint-green lookouts stop patrolling, turn amber and aim at your current position. Move after the warning or interrupt the shot with a hit. Wisps also warn before firing. Lane drakes pause their wings and flash amber for 550 ms before committing to a horizontal charge. Change altitude during the warning, stomp from above or interrupt the charge with a hit. Plants guard their position with snapping movement.

The Baron announces attacks and becomes vulnerable between attack sequences. Stomp or dash during those windows. A regular enemy can be stomped only when its anatomy allows it; a snapping plant or armored guard is not a safe landing pad.

Humor is part of the courier world, but warning colors, pickup names, timers, and control labels communicate the actual mechanics.

## Pausing

PAUSE or Escape/P suspends the action in the campaign and Sky Sprint. Android Back and leaving the foreground also pause active gameplay. Settings can be opened without spending powerup duration, dash recharge, protection time, or enemy pattern time. Resume returns to the same session. Sky Sprint banks its current personal best when paused; closing the app ends that Sprint attempt rather than restoring its exact flight position.
