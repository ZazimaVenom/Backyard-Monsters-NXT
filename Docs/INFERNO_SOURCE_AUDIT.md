# Inferno source audit for v0.3.6

This implementation reads the supplied Backyard Monsters source. `Tools/prepare_inferno_rules.py` extracts restricted literals without running the Flash or server code. Its generated rules include SHA-256 provenance for the retained sources in `Plugins/BackyardMMO/Content/Data/Original/Inferno`.

## Cavern and Descent

| Rule | Original source | Native implementation |
| --- | --- | --- |
| Town Hall requirement | `INFERNO_EMERGENCE_EVENT.as`, post-event requirement 5 | Town Hall Level 5 |
| Cavern progression | Five levels, 43,200-second intermission | Host clock validates every stage; it cannot be skipped with an enter command |
| Progress versus defense | `UpgradePortal` saves its level before attacking | Winning the defense is not a fabricated extra requirement |
| Ruined first yard | `SetupPortal` always reveals the first stage; `UpgradePortal` then checks health | First reveal advances even at 10% health or less and suppresses its wave; later reveals require more than 10% aggregate health |
| Warning | Three-second source warning | Three-second battle delay following the player's acknowledgment |
| Wave size | `INFERNO_PORTAL_ATTACK.as` level formula and per-group ceil/floor | Original groups and rounding retained |
| Wave HP/damage strength | `WMATTACK.SpawnB`, raw base points plus base value | Original strict thresholds at 1m, 3m, 6m, 15m, 50m; native raw points are not divided for display |
| Descent | `MAPROOM_DESCENT.as`, supplied Moloch templates 201–213 | Thirteen complete ordered camps |
| Victory | Actual Under Hall destruction | Half-destroying the camp does not unlock the next stage |
| Failed raid | Supplied Inferno camp state | Damage, collector stores and surviving trained defenders persist |
| Final victory | `BASE.as` starter setup plus `createInfernoSave` | Creates the original starting yard, not a copy of Moloch's final camp |

The complete Descent layouts contain 242, 234, 589, 405, 546, 477, 415, 419, 469, 578, 496, 689 and 264 source structures respectively. Positions and levels are retained, including fractional native-cell coordinates needed to represent original 70-pixel spacing.

The first Inferno yard contains Under Hall Level 1, Bone and Coal harvesters Level 1, and two Silos Level 3. Its original supplied wallet is 59,168 Bone, 60,090 Coal, 59,849 Sulfur and 55,864 Magma. Its unmodified storage is 70,000 per resource.

## Account and realm separation

An Inferno yard belongs to an existing account. It does not create another account, ranking entry or rival bot. Surface and Inferno building definitions are distinct even when original numeric IDs are reused. The realm has independent resources, storage, building work, trained IC army, monster progression and Packing purchases. Shiny remains the existing primary account's single balance; secondary saves cannot create another Shiny wallet.

`QUEUE.as` restricts purchased extra builders to the surface main yard, so Inferno has one worker. `MUSHROOMS.as` likewise excludes Inferno. The existing beginner-rival policy is checked before bot Cavern progression. Other bots use the same host commands, delays, resource checks and construction rules as players.

Inferno campaign battles do not create artificial PvP ranking rewards. The account save mechanism is unchanged. Secondary yards, authored camp damage and active campaign battles are an optional extension of the existing host world save and never client-authored account data.

## Compound defenders

`HOUSINGBUNKER.as` uses the existing trained army. It can cache four ground targets and four air targets; IC5 and IC7 can intercept flyers. Dispatch uses the original 30/40-second interval. It releases available ground defenders toward the closest selected ground attacker.

`HOUSING.Populate` assigns creatures to surviving Compounds. Native assignments are host-seeded, saved per Compound and preserved through reload. Hatchery completions receive new assignments without moving existing inhabitants. A destroyed Compound loses only its own residents; the original capacity cull applies if surviving housing is insufficient. Defeated dispatched defenders decrement owned stock once. Clients receive their animated troops and a small public Compound activity summary, while resident counts, target lists and dispatch clocks remain in the host save.

Original Compound type 128 has top, shadow, damaged and destroyed artwork, but no door-opening animation sequence. Normal Monster Bunker type 22 animation must not be substituted for it.

## Explicit native adaptations and scope

- A player acknowledges a due Cavern warning. An offline account is not silently attacked by an automatically triggered event.
- The source 186-degree emergence approach is represented by a fan inside the native yard's left playable edge. Its source radius values are not mistaken for timed spawn delays.
- Original Flash display-tick rules are expressed as host simulation timers.
- Twenty-one additional post-Descent Moloch templates are retained as data, but this update exposes the thirteen-stage Descent. It does not claim a complete Inferno PvP world map.
- Core Inferno monster unlock, training, research and combat use original data; this document does not claim parity for every Flash monster-specific special ability.
- Progressed bots bank all eligible Inferno collectors and can build, repair, train and upgrade through ordinary host commands. Their current Inferno training priority is IC1; autonomous unlocking and research of later IC species are not implemented in this update. This is not a claim of complete Inferno AI parity.

## Validation

`Tools/test_inferno_rules.py` verifies exact regeneration from retained source, provenance hashes, gate and wave rules, all thirteen complete layouts, original starter economy, alternate catalog coverage, and worker/mushroom domains. Seven source tests passed during implementation.

`Private/Tests/BYMInfernoProgressionTests.cpp` exercises production simulation code for timed emergence, saved real waves, sequential camp damage, actual final Under Hall victory, original starter state, Compound dispatch and save isolation, multi-Compound destruction, and raw point strength thresholds. The release validation report records the final native run. Portable native validation does not establish a Windows UHT/UBT/package or rendered Unreal Editor result.

The final focused Inferno diagnostic passed all 17 native test bodies and 558 assertions, including all seven progression, Compound and bot tests owned by this implementation. It also covers rejecting an orphan emergence raider, collecting both ready bot harvesters before paid construction, and retaining residents of an undamaged Compound after another Compound is destroyed.
