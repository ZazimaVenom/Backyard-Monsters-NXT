# Original tribe quests in the shared native world

This update connects the four original ordinary-overworld tribe missions to the existing Map Room 3 camps. It uses the already shipped original eight tribe layouts: Legionnaire, Kozu, Abunakki and Dreadnaut, each at source levels 45 and 50. It does not replace them with generated beginner yards or introduce a second world map.

| ID | Original title | Original objective | Twigs | Pebbles | Putty | Goo | XP |
|---|---|---|---:|---:|---:|---:|---:|
| WM1 | Junior Destroyer | Take down a Legionnaire Tribe's Town Hall. | 6,500 | 6,500 | 500 | 1,500 | 300 |
| WM2 | Novice Destroyer | Take down a Kozu Tribe's Town Hall | 10,000 | 10,000 | 10,000 | 10,000 | 800 |
| WM3 | Savage Destroyer | Take down an Abunakki Tribe's Town Hall. | 20,000 | 20,000 | 20,000 | 20,000 | 1,600 |
| WM4 | Dread Destroyer | Take down a Dreadnaut Tribe's Town Hall. | 40,000 | 40,000 | 40,000 | 40,000 | 3,200 |

All four have source group 2, no prerequisite mission, no Shiny reward and no monster reward. XP uses the original normal-mission formula, the ceiling of the nominal resource reward divided by 50. Quest rewards retain the existing original storage-cap bypass and host numeric-wallet limit.

## Town Hall objectives and territory destruction are separate

The host records the matching `destroy_tribe1` through `destroy_tribe4` stat once when a contested attack on a genuine wild tribe camp began with a living Town Hall and ends with its Town Hall destroyed. This can complete a quest even when the raid falls short of the Map Room territory threshold. The native mission claim flow grants its reward once, after combat.

An MR3 camp is destroyed for three days only when its attacker reaches the existing 90% non-wall building-damage objective. Reaching 90% while its Town Hall survives does not complete a Town Hall quest. Resource Outposts, Strongholds, Outpost Defenders, player backyards and ordinary rival-bot backyards do not count as these four tribal camps.

The start evidence belongs to the active host battle save. It is not accepted from client commands or included in public battle presentation. Older saves with no evidence default to unknown/false: they retain all existing missions and never infer historical tribe kills from ranks, battle logs or ruined camps. Merely scouting, cancelling an undeployed attack or revisiting another attacker's destroyed Town Hall does not award credit.

## Native navigation and bots

`mapFindTribe` accepts an integer `tribeIndex` from 0 through 3, corresponding to the table above. It examines at most the 65 by 65 coordinate window around the player's home, chooses the nearest eligible camp, and returns the existing Map Room response centered on that selected camp. The result includes `map.tribeSearch` with `tribeIndex`, `searchRadius: 32` and `found: true`.

Finding a camp does not spend resources, start an invasion or instantiate all searched yards. Current Map Room progression, army/Flinger availability, host battle limits, regeneration, distance costs and other attack admission checks still apply. Ruined Town Halls are skipped until the camp regenerates. The existing scout, current-cost confirmation and invasion controls perform the actual attack. When none qualifies nearby, the host returns an explicit reason and the player may browse the map normally.

Ordinary rival bots can choose genuine wild camps through the same paid, checked invasion action. Their bounded local search first prefers a tribe objective they have not completed, then falls back to ordinary territory and backyard choices. The configured beginner-rival cohort remains excluded from Map Room bot actions and retains its existing low-level behavior.

## Source audit and host adaptation

The supplied source contains multiple distinct map branches. The original quest definitions are retained in `Content/Data/Original/Missions/client/scripts/QUESTS.as` at source lines 278-292, 877-921. Original localization is retained in that directory's `server/public/gamestage/assets/english.json`.

`client/scripts/com/monsters/ai/WMBASE.as` supplies the original rules: `CheckQuests` at lines 217-233 records a tribe once, while `End` at lines 315-328 checks Town Hall health. `QUESTS.Check` at lines 1599-1662 uses maximum-value progression and permits main-yard quest evaluation in MR3. The definition order values are 10, 18, 33 and 50.

There is an explicit adaptation here: the supplied legacy quest completion path and MR3 status path are not fully connected. `WMBASE.TownHallDestroyed` at lines 252-294 sets its legacy `_destroyed` flag only outside its ordinary MR2/3 branch. The supplied backend builds the legacy personal tribe status in `server/src/controllers/base/load/baseLoad.ts` only for MR1. This update adds an authoritative native bridge while preserving the original Town Hall objective and reward values. It does not claim that this bridge already worked in the supplied Flash MR3 client.

The distinct MR3 territory rule is retained from `server/src/controllers/base/save/baseSave.ts` lines 216-231: attack end plus damage of at least 90% captures ordinary structures or destroys a wild tribe camp. `server/src/controllers/maproom/v3/getCells.ts` lines 176-186 and `server/src/config/MapRoom3Config.ts` supply the three-day regeneration. The existing map preparation retains all authored layouts under `Content/Data/Original/MapRoom3/server/src/game-data/tribes/v3/outposts/`.

The original requested quest icon names, including `icon_tribe_legonnaire.png` and `icon_tribe_deadnaut.png`, are absent from the supplied assets. `mission-art.json` explicitly records their alternatives: the corresponding supplied, byte-identical 50-pixel monster portraits. All four requested `popups/tribe_*.v2.png` illustrations are present and used directly. No artwork is painted, stretched into new source art or presented as a recovered missing bitmap.

## Deliberate boundaries

The legacy MR1 personal-camp branch has twenty scaled templates plus a tutorial and a ten-minute respawn. Those rules are not merged into the shared MR3 camps. Incoming wild-monster attacks have their own warning, session/cooldown rules and PROCESS3/4/5/7 planners in `WMATTACK.as`; they are not implemented by adding outgoing tribe quests. Player truce diplomacy and Inferno/event tribes also remain separate.

## Verification

Source tests independently compare every selected mission's original definition, reward, localization and retained hashes. All 58 missions remain rebuildable from their shipped references. Artwork tests check exact original image bytes and explicit fallback provenance.

Native regression tests cover all four quests, exact rewards/XP, one-time claims and reloads, Town Hall destruction below the territory threshold, 90% territory success with a surviving Town Hall, original regeneration, missing/false/malformed save evidence, inherited ruins, undeployed scouting, and bounded target discovery with normal admission. Portable execution validates the production simulation against local Unreal-compatible adapters; it is not an Unreal Editor, UHT or Windows package build.
