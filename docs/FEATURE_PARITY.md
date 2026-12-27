# Tekko feature coverage

Campaign, Sky Sprint, Family Challenge and Barrel Brawl share one native executable with embedded graphics and audio. The [expanded campaign](TEKKO_CAMPAIGN.md) is a Linux development build. [Earlier hardware results](TEKKO_ONE.md) apply to the versions named in that log.

| Area | Current native build | Remaining checks or features |
| --- | --- | --- |
| Campaign | 240 deliveries in 20 chapters. The original Tekko stages lead to Postroot Crossing and the other eight first-chapter routes, then 228 further deliveries. | Play through the chapter transition with physical buttons. |
| Movement | Buffered jumping, variable height, flaps, dash, ladder dismounts, springs, updrafts, lifts and conveyors. | Judge timing on the panel and confirm analog feel. |
| Flight | 160 wind channels with 732 gates, safe bank transitions and moving openings. | Check timing and legibility in long flights on hardware. |
| World | 168 trails, 34 climbs, 18 descents and 20 three-letter hunts. Cracked planks return. Lantern gates, steam, spikes and lightning have dedicated cues. | Try optional detours and backtracking with younger players. |
| Enemies | Twelve enemy kinds, four rolling barrel types, five Baron fights and an ending. | Review real-world difficulty, warning visibility and late boss pacing. |
| Rewards | Nine powers, 720 blue gems, personal bests, Clean and Express awards and 20 illustrated stamps with gold variants. | Workshop and the separate Sky Trials remain outside the Tekko game. |
| Progress | Three profiles, two BWN7 revisions with active powers, older journal migration, a chapter map, 481 checkpoints, replays and Continue. | Cold boot, out-of-lives restart and recovery on the actual card. |
| Audio | Six level-matched music loops, 20 effects, crossfades and a peak limiter. | Check levels and volume controls on the speakers. |
| Interface | Contextual pause help, chapter reports, comparative scoreboards, stamp album, saved attack mapping and FPS toggle. | Check small text, glare and handheld input latency. |
| Characters | Pip in Campaign, 19 animated residents across 23 delivery stops and five couriers in Brawl. | Additional campaign couriers and their abilities. |
| Other modes | Classic, Gale, Practice, BW1 Family Challenge, Stock and KO Race against the CPU. | Brawl match resume, barrel deliveries and optional cartridge record import. |

The [Linux suite](TEKKO_CAMPAIGN.md#linux-verification) tests route completion, restarted routes, full gem collections and both awards. It uses separate attempts for different objectives. The number of successful scripted paths does not establish human difficulty or cover every input sequence.
