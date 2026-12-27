# Saves and progression

For Tekko One, SDL desktop and GBA, see [handheld formats](#handheld-formats). The following sections describe web and Android saves.

The save key is `barrelwing.save.v1`; the companion browser recovery key adds `.backup`. The format remains version 1 so the original game's level records can migrate without losing progress. Missing newly introduced fields receive defaults. Invalid settings and numeric fields are bounded during loading.

A save contains stage records, campaign and bonus unlocks, Classic and Gale Sprint records, aggregate score, settings, permanent upgrade tiers, and an optional active run.

## Local players

The title’s Profiles menu selects one of three local players. Each keeps a campaign, workshop, courier, Sprint records, Brawl record and active match. Sound, accessibility and control settings apply across the installation. The active player remains at the top level of the version 1 journal. `slot` identifies that player and `otherProfiles` holds the inactive records. Opening a legacy save assigns it to Player 1. Switching players or starting a new campaign retains the other players.

## Stage records

Classic keeps its existing score in `bonusBest`. Older profiles start with zero in `galeBest` and empty records for newly added stages.

The catalog contains 12 campaign deliveries and nine Trials. Each stage record tracks completion, best eligible score and time, three distinct gem flags, and best rating. A replay merges gems and ratings without discarding earlier achievements. Stage prerequisites govern campaign advancement. Clearing Cloudvine Drift unlocks Sky Sprint, and clearing the flagship unlocks the Sky Trials.

Records also store `mastery`, with boolean `collector`, `express`, and `untouched` delivery stamps. Missing fields default to false. Earned stamps merge across clears, each awarding one shard once. Active snapshots store `deaths` and `damageTaken`; legacy runs without that history cannot establish Express or Untouched eligibility. New campaign progress resets stamps along with stage records.

## Upgrades

Every unique saved gem and rating star earns one Sky Shard. Available shards are calculated from saved achievements minus the costs of purchased tiers. Each upgrade has two tiers costing 3 and 6 shards. Replaying without improving achievements does not create extra currency.

Courier level starts at one and increases for each nine shards earned from the profile’s current campaign records. Spending shards leaves the level intact. Starting a new campaign resets its records and level, and retains the recruited Clover.

Each earned delivery stamp contributes one additional shard. Upgrade sanitation includes stamp income when retaining purchases after reload.

| Upgrade | Effect per tier |
| --- | --- |
| More Hearts | One additional maximum heart |
| More Lives | One additional starting life |
| Faster Dash | Dash cooldown reduced by 15% of its base duration |
| Acorn Rhythm | Add 400 ms to the acorn combo window |
| Longer Powers | Timed powers last 25% longer than base duration |

Upgrades apply when a new stage instance begins. Sky Sprint uses the selected class’s heart count and speed for every courier.

## Active run

Continue restores the most recent checkpoint, lives, health, score, acorns, elapsed time, gem flags, collected object IDs, defeated enemy IDs, activated switches, and boss progress. Object IDs are stable hashes of type, coordinates, kind, and duplicate occurrence. Inserting unrelated objects does not renumber existing collectibles or enemies. The original index-based snapshots migrate through a retained ID map. Moving or changing the kind of a persistent object requires an explicit migration.

Temporary power effects and transient hazards reset on restoration. Falling platforms recover when returning to a checkpoint. Pause asks for confirmation before spending a life or restarting the delivery. Baron hits and the sorter and relay switches save when they happen. A game over clears the active run. Choosing Continue grants a new set of lives and resets the attempt score while retaining active time, the checkpoint and consumed stage objects.

An object's optional `persistentId` preserves its released hash when a placement is corrected. The flight coin-arc helper retains original IDs for ceiling corrections. Existing legacy maps continue to reference these same IDs.

Completing a stage banks the result, rating, aggregate score, unlock and run clearance in one journal revision before its celebration finishes. The active run is cleared so reopening the app cannot accidentally resume a finished attempt.

## Storage behavior

On Android, initialization reads Capacitor Preferences before gameplay starts. The SaveJournal plugin commits the primary and backup keys together in the same preferences file on the Capacitor handler thread. Writes are serialized, and a successful native response confirms the disk commit. Local storage holds a synchronous journal. In browsers, progress uses local storage only. A corrupt primary browser save can recover from its companion copy. If storage is unavailable, gameplay remains usable in memory and checkpoint feedback reports the failure.

Each save increments `revision`, including campaign resets. Loading compares valid primary and recovery copies and selects the greatest revision, including the local journal and both native copies on Android. Saves without a revision migrate as revision zero. Revision ordering prevents an older native write from superseding newer journal progress after a process interruption; it does not guarantee that the operating system allows a pending native write to finish before termination.

`SaveManager.flush()` awaits queued native writes so lifecycle handlers and device validation can distinguish a queued save from a completed write. The background handler awaits it; the synchronous journal remains available if native persistence fails or the process terminates first.

The game has no account, backend, cloud backup, telemetry, or shared leaderboard. Removing application data removes local progress. Android operating-system backup behavior depends on device configuration and is not a game-managed synchronization service.

## Independent modes

Each profile stores its Brawl preset (player, CPU, arena, rules and difficulty), records and active match independently from its campaign courier and checkpoint. Legacy suspended matches supply the initial preset. Starting a new campaign retains Brawl records, its active match, both Sprint personal bests, settings, and the chosen courier. Clover joins the active profile at nine earned shards. The recruit carries over into a new campaign. Campaign stage records and upgrades reset. See [BRAWL.md](BRAWL.md) for match restoration details.

## Campaign record eligibility

Campaign snapshots carry cumulative playable time, deaths, checkpoint visits and returns, Continues, and the ruleset. Resuming a current checkpoint preserves elapsed time and objects already collected. A Continue retains elapsed time and checkpoint state. It resets the attempt score and disables the time bonus and ranked score and time.

The map labels existing records as legacy when their original eligibility cannot be established. A full restart starts a new attempt. Destroying an authored wooden barrel awards 50 points once. Barrels from dispensers or the boss earn no points. Collecting 40 distinct acorns in a delivery grants one extra life. Checkpoint saves preserve the acorn count and collected IDs.

Web and Android Family Challenge records carry the player slot, BW1 seed, class, ruleset, assistance category, score, distance, ticks and completion order. Ordinary Sprint bests stay in their original fields.

## Handheld formats

The Tekko native game and Linux preview each keep three profiles in two alternating journal files, `delivery-0.save` and `delivery-1.save`. Each file holds all three profiles. The latest valid revision wins. The expanded build reads BWN1 through BWN7 and writes BWN7. It validates object identities and refuses to overwrite unknown BWN versions. A failed write offers retry, return to the session or explicit exit without saving.

**Before an upgrade, keep a private backup of both revisions.** Earlier builds cannot read BWN7. To roll back, set the newer pair aside and restore the backup matching the old executable. Keep any damaged copies separately during recovery.

On Linux the writer locks the save directory, rechecks both slots and verifies a new revision from disk before replacing a slot. A second session with stale progress cannot overwrite a newer revision. If the game reports a newer save, close the older session and reopen the game to use the latest progress. For temporary storage errors, keep the game open while restoring access and then choose Retry Save.

BWN6 introduced campaign records and kept all previously recorded scores and preferences. The first two scores retain their older fields and the others use stable ID and score pairs. A positive Barrel Bridge best unlocks Cloudvine, and clearing Cloudvine opens Postroot Crossing. The chapter map uses [story order](TEKKO_CAMPAIGN.md#editing-a-route) to find the next unlocked stage. It never sorts the IDs numerically.

Each finished delivery can store a best time in 60 Hz ticks, a three-bit gem mask and the Clean and Express awards. Replays merge gems and awards and keep the fastest finish separately from the high score. Older completions open the next delivery without inventing earlier gem or time records. A resumed pre-BWN6 run has no damage history and must be replayed for Clean. Stamps are derived from chapter completion and the saved gem masks.

Resume restores the checkpoint, remaining hearts and lives, time, score, damage, acorns, collected items, defeated enemies, lanterns, letters and hits on the Baron. BWN7 also restores an unused shield and the remaining time on Swift, storm coat, priority, extra flap and magnet. A lost life clears these powers. Flight position and partially damaged regular enemies reset. Leaving the out-of-lives screen preserves a Continue at the flag with three lives, full hearts and zero score. The two journal slots each accept up to 64 KiB.

BWN5 adds two device preferences after the selected profile, the X/Y attack choice and FPS display. Each profile stores its fighter, CPU, arena, difficulty, rule, wins, losses, knockouts, current streak and best streak after the course records. Starting a match saves setup. Only a completed match updates results. Brawl leaves the campaign run intact. Earlier journals use defaults until the next save. Scoreboard browsing never changes the selected profile.

BWN4 adds per-profile Classic and Gale bests after the stage records, then a count and up to twelve seed/class score pairs. The key is twice the 20-bit seed plus the class index. New courses evict the oldest recorded course when full. Improving an existing record keeps its position. Practice and runs with zero gates earn no record. Defeat or Finish Run can set a record. Quit to Title discards the run. Neither Sprint nor Family Challenge replaces a saved delivery. The native version does not read emulator SRAM.

GBA SRAM contains two CRC-protected records with wrapping sequence numbers. Ordinary bests are per class. A course best uses both the seed and class. Twelve distinct courses fit in the ring. Replaying an existing course improves its record without rotating the ring. A Family Challenge cannot increase ordinary scores. Ordinary flights no longer evict Family Challenge entries. Old ordinary entries in the ring are preserved because there is no reliable marker distinguishing them. Only improvements and pending retries write. Both journals verify the committed slot and refuse writes on seeing a newer record format. Keep the emulator save and state files outside version control. See [physical update checks](TEKKO_ONE.md).

### GBA Sprint ruleset 2

BW1 codes still select the same seed and class. Solid-gate challenge records set the high bit of the SRAM course key to keep the previous rules separate. The existing ring still evicts older entries as it fills. Ordinary class bests carry forward. Practice skips score writes.

### GBA platform deliveries

A clear earns 500 plus 25 per acorn, 100 per cargo item and 100 per remaining heart. Orchard acorns count as cargo too. The best clear for each route lives in version 4 alternating 24-byte CRC records at SRAM offsets 448 and 480. Existing version 3 flight clears still unlock route selection on Ready. Their scores stay separate. Ready defaults to the first unfinished platform delivery. Preserve the full SRAM when updating.

### Historical flight deliveries

Successful runs bank the distance score plus 25 per acorn and 100 per remaining heart. Only an improved result writes. Each nonzero best unlocks the following route. A separate pair of CRC-protected 24-byte records starts at SRAM offsets 384 and 416. Each has a magic, version 3, wrapping 16-bit sequence, three scores and a CRC32. The game writes the inactive slot and reads it back. Failed runs leave previous records intact. A failed write shows SAVE FAILED and keeps progress in memory for a retry on the next completion. Preserve the entire SRAM on updates.

### GBA Sprint ruleset 5

The wider gates and repeat flap use course key prefix 0x20000000. Existing class bests and BW1 code syntax are preserved. Compare seeded results on the same ruleset only.

### Historical GBA Sprint ruleset 4

Only spike beds damage the courier. The course key uses 0x40000000 to isolate these scores from past rules. BW1 codes still select the same seed and class. The two-slot SRAM layout and ordinary class records are unchanged. Do not import emulator save states from an older executable.

### Historical GBA Sprint ruleset 3

Each pair of pillars can cost at most one heart. The course key uses the two high bits (0xc0000000) to separate challenge bests from ruleset 2 (0x80000000). The seed code format, journal layout and ordinary class records remain unchanged. The web leaderboard filters by ruleset. Existing challenge records remain in their slots until normal eviction.
