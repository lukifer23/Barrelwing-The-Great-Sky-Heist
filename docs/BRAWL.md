# Barrel Brawl

## Tekko One

Choose **Barrel Brawl** on the shared title screen, choose a profile, then select fighters, rules, arena and difficulty. Press Start to play. Use A to jump, B to dash and X to attack. Controls can switch attack to Y. Scoreboard shows wins, losses, knockouts and best streak. Leaving an unfinished match discards it. See [native controls and limitations](NATIVE_PORT.md#barrel-brawl).

## Browser and Android

Barrel Brawl is an original solo-versus-CPU platform-fighting mode. It uses Barrelwing's couriers, art, music, and courier-world humor. It is a separate activity from the campaign and does not replace campaign progression.

## Rules

In Stock, each fighter starts with three stocks. Attacks increase damage percentage; higher percentages produce stronger knockback. Leaving the arena's outer bounds loses a stock. The last fighter with stocks remaining wins.

Stock matches have a three-minute limit. If time expires, the fighter with more stocks wins; equal stocks are resolved by lower damage. An exact tie enters Sudden Delivery: one stock each and amplified knockback.

In KO Race, each fighter respawns throughout a 90-second round. Each ring-out scores one point for the opponent. The higher score wins. A tied race enters Sudden Delivery at 300% damage. Simultaneous final ring-outs restart the tiebreak, preserving both knockouts.

Respawning resets damage and grants brief invulnerability. The translucency indicates that protection. A completed match records wins, losses, knockouts, and the best winning streak.

## Controls

| Touch | Keyboard | Action |
| --- | --- | --- |
| Joystick | A / D or Left / Right | Move |
| JUMP | Space | Ground jump and two air recovery jumps |
| DASH | J | Short directional burst |
| Up + DASH | Up + J | Rising recovery, available again after landing |
| Down + DASH | Down + J | Parry an incoming fighter attack during a 220 ms guard and briefly stun the attacker |
| Hold HIT | Hold K | Repeat attacks as they recharge |
| Joystick up + HIT | Up + K | Upward launch |
| Joystick down + HIT | Down + K | Downward strike |
| PAUSE | Escape / P | Pause, settings, restart, or save and leave |

Release and press JUMP again for each air recovery jump. The campaign's touch controls gain the HIT button only in Brawl. A standard gamepad uses the D-pad or stick for direction, South for jump, East for dash, West for attack and Start for pause. Settings → Gamepad remaps the three action buttons. Rising recovery and directional strikes use the direction held when the action begins.

## Fighters and arenas

Tap the player or CPU card to open the five-courier roster. Select a courier to inspect the move, damage and recharge, then confirm the pick. On a keyboard use Left for the player roster and Right for the CPU roster. Arrow keys change the highlighted courier, Enter confirms and Escape cancels. Each local profile keeps its exhibition choices separately from the campaign courier and any suspended match.

| Courier | Signature | Contact damage |
| --- | --- | --- |
| Pip | Tail Sweep covers a broad arc. | 10% |
| Fenn | Express Lunge steps forward during a neutral strike. | 8% |
| Mallow | Parcel Slam has the longest recovery and adds launch force. | 13% |
| Reed | Skipping Kick restores one spent air jump on a connecting sideways aerial strike, once per landing. | 8% |
| Clover | Vault Kick rebounds on a successful airborne downward strike. | 9% |

The selected roster card demonstrates its signature strike. Reduced Motion keeps the idle preview and a fixed arena view. The portrait combat camera otherwise follows both fighters, closing in during exchanges and widening on launch. Player and CPU markers follow their fighters. A mirror match also gives the CPU a contrasting palette. The anticipation pose shows where a swing will land. During the active frames, the fighter follows through and a directional swipe tracks the strike.

Pip is balanced. Fenn moves faster and attacks more frequently, but is lighter and easier to launch. Mallow moves more slowly and attacks less frequently, with stronger hits and greater weight. Clover jumps higher from the ground and has a 1.15-second dash recharge. All five fighters are available in exhibition matches. Campaign health upgrades do not affect match stocks.

Canopy Court has three upper platforms over a wide base. The factory has low side ledges and a central belt platform. The storm arena has staggered side platforms. Unsafe Workplace has changing conveyor drift. Return to Thunder has periodic air currents. All arenas receive announced barrel deliveries; the warning gives time to react before a barrel enters.

Opponents approach from the stage side and can back away while facing the player. Pip holds sweep distance. Mallow holds slam distance near the ledge. Fenn closes in after a missed swing or stun. Clover vaults a nearby grounded rival and aims down on the descent. The marker above the CPU names its incoming strike. Airborne opponents stop chasing near the upper boundary and can spend a recovery lift below the ledge.

A successful parry opens the defender’s counterattack immediately and stuns the attacker for 320 ms. An empty guard lasts 220 ms. Both spend the usual dash recharge. Hard opponents can guard or retreat when they see an unspent strike. Difficulty changes how quickly they react and how long they wait after a committed swing. CPU attacks have a 200 ms preparation ring before their active hit window. Player attacks prepare in 65 ms. Both use the same character damage, cooldowns, jump charges, and ring-out rules. Damage interrupts a pending attack. Short jump, dash, and attack requests are buffered during recovery; touch buttons show remaining air jumps and action recharge.

Pausing suspends the match clock, initial countdown, protection, and cooldowns. Opening settings or backgrounding the app does not consume that time.

## Saving

The setup menu can resume a saved match. The rules, both KO totals, sudden death, stocks, damage, courier choices, arena, difficulty, and elapsed time persist. A legacy stock match reconstructs KO counts from spent stocks. Counts before a legacy sudden-death stock reset cannot be recovered exactly. Fighters return to safe starting positions when a saved match resumes. Match records and active Brawl saves are separate from the campaign run. Starting a new campaign keeps Brawl records.

The first version is solo versus CPU. Local controller multiplayer and online play are not implemented.
