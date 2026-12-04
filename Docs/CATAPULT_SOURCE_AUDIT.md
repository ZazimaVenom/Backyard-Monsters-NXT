# Catapult source audit — 0.2.8

This audit traces the supplied `backyard-monsters-refitted` source, rather than a wiki or the wording of old tooltips. Source paths below are relative to its `client/scripts/` directory; copies are retained with the project. The target is the ordinary overworld Resource Catapult. Inferno Chaos Weapons, champions, alliance Jard configuration, and Map Room source-cell range selection are separate systems and are not claimed by this milestone.

## Building and ammunition

`BUILDING51.as:9–14` identifies the Catapult as building 51, with a 90×90 source-pixel collision footprint. Its art size is separately 190. `YARD_PROPS.as` supplies four paid levels, and the current converted catalog retains them:

| Level | Twigs | Pebbles | Putty | Seconds | HP | Requirement |
|---|---:|---:|---:|---:|---:|---|
| 1 | 75,000 | 75,000 | 75,000 | 5,400 | 4,000 | Town Hall 3, Flinger 1 |
| 2 | 128,600 | 128,600 | 128,600 | 10,800 | 8,000 | Town Hall 4, Flinger 1 |
| 3 | 257,200 | 257,200 | 257,200 | 21,600 | 16,000 | Town Hall 5, Flinger 1 |
| 4 | 514,400 | 514,400 | 514,400 | 43,200 | 32,000 | Town Hall 6, Flinger 1 |

The quantity array permits one Catapult from Town Hall 3. Level 4 reuses level-3 art and unlocks no fourth resource family. `BUILDING51.Tick:17–24` calculates a functional flag using construction and 50% health, but the actual attack-level capture in `GLOBAL.as:816–869`, `BUILDING51.Setup:109–117`, and `BASE.Save:3188` reads the attained level without consulting that flag. Capturing the attained level at invasion entry, rather than repeatedly reading the home building during combat, follows that active path. An unfinished level-0 building grants no ammunition.

`com/monsters/effects/ResourceBombs.as:48–228` is the authoritative ammunition table:

| ID | Family | Required level | Cost | Source diameter | Damage | Particles | Speed | Duration | Armor reduction |
|---|---|---:|---:|---:|---:|---:|---:|---:|---:|
| tw0 | Twigs | 1 | 10,000 | 200 | 2,200 | 200 | — | — | — |
| tw1 | Twigs | 1 | 100,000 | 200 | 7,000 | 200 | — | — | — |
| tw2 | Twigs | 1 | 5,000,000 | 200 | 50,000 | 200 | — | — | — |
| pb0 | Pebbles | 2 | 10,000 | 200 | 2,400 | 200 | — | — | — |
| pb1 | Pebbles | 2 | 100,000 | 300 | 9,000 | 200 | — | — | — |
| pb2 | Pebbles | 2 | 2,000,000 | 350 | 30,000 | 200 | — | — | — |
| pb3 | Pebbles | 2 | 10,000,000 | 400 | 75,000 | 200 | — | — | — |
| pu0 | Putty | 3 | 10,000 | 150 | 0 | 25 | 1.2× | 10 s | 20% |
| pu1 | Putty | 3 | 100,000 | 150 | 0 | 37 | 1.4× | 15 s | 40% |
| pu2 | Putty | 3 | 5,000,000 | 300 | 0 | 43 | 1.8× | 30 s | 70% |
| pu3 | Putty | 3 | 10,000,000 | 500 | 0 | 50 | 2× | 40 s | 90% |

The source field is named `radius`, but the geometry routines divide axis inputs by two. This document uses “diameter” to avoid inadvertently doubling the actual area.

## Admission, arming, and payment

`CATAPULTITEM.Update:64–80` disables unavailable levels, spent families, and unaffordable offers. `CATAPULTPOPUP.Fire:200–212` sets a one-second waiting deadline. `ResourceBombs.BombDrop:306–347` rejects early clicks, pays the selected resource, and marks **every offer in that resource family** used. There is one Twigs, one Pebbles, and one Putty use per invasion, not one use per ammunition tier.

`DROPZONE.Drop:155–171` requires an overlap before dropping a bomb. Offensive ammunition uses `BASE.BuildingOverlap` with trap/dead/decoration exclusions. Putty uses `CREEPS.CreepOverlap`. These are broader admission checks than the eventual launch snapshot below; the two must not be silently treated as one formula.

The old browser code depends on a trusted UI for several checks. NXT moves price, battle owner, current arm identity, one-second wait, coordinates, family use, overlap, and wallet checks to the host. `catapultArm` does not spend resources or remove protection; a successful `catapultFire` does both once. An opaque arm identity makes a duplicate, stale, or delayed click harmless. Canceling an arm does not refund anything because nothing has been charged yet. These are host-authority adaptations, not extra purchasable game mechanics.

## Geometry and target snapshot

The board uses native Cartesian grid cells with 20 source pixels per cell. Projection into the source display is `(x−y, (x+y)/2)`. `BASE._angle` is **0.8** (`BASE.as:332`), which is distinct from the ground's isometric 0.5 projection. `BASE.EllipseEdgeDistance` and `EllipseEdgeDistanceSqrd:5000–5027` coerce both axis arguments to integers, then halve them internally.

For a damaging bomb, `ResourceBomb` captures target identities only once (`ResourceBomb.as:83–99`). The source building center is its display anchor plus `_middle`, not its collision rectangle center. The eligibility exclusions are trap, dead, decoration, enemy, and immovable. Given direction-dependent ellipse-edge squares B for the bomb and S for the building, the active test is `distanceSquared < B + S`. It is **not** `distance < sqrt(B)+sqrt(S)`: the source squares both sides of the already-squared quantities. The bomb axis inputs are `diameter, diameter×0.8`; the building axis inputs are `buildingSize/2, buildingSize×0.4`. Therefore horizontal semiaxes are `diameter/2` and `buildingSize/4`.

The click-admission test in `BASE.BuildingOverlap:4973–5000` instead compares integer-truncated distance with the **sum** of the ellipse edge distances. It excludes mushrooms and (with the supplied flags) traps, dead buildings, and decorations; enemy/immovable exclusions are not passed by the Catapult. The highlighting function `GetBuildingOverlap` is also broader than actual damaging targets. A valid edge click can consequently spend a bomb while producing no narrower damage targets; that is a supplied-source distinction.

Putty launch snapshots use `PATHING.FromISO` (integer Cartesian output coordinates) and strict Cartesian distance `< diameter/2` (`ResourceBomb.as:101–118`). The call `tempPoint.add(sprite.middle)` ignores the returned Point; it does not change the target point. Putty click-admission instead uses sprite-middle display coordinates and an ellipse sum with sprite width (`CREEPS.CreepOverlap:308–337`).

**Only attacking creeps are in the Putty snapshot.** This is established by container ownership, not by a visible allegiance predicate: `CREEPS.Spawn:246–265` inserts attackers into `CREEPS._creeps`; Bunker release in `BUILDING22.as:413` uses `CREATURES.Spawn`, which inserts into the separate `CREATURES._creatures` (`CREATURES.as:114–134`). Defender combat instances and stored Bunker inventory are not Putty recipients. New arrivals after launch are not added; a recipient may move outside the original circle before impact and still receive its captured effect.

## Damage and timing

`ResourceBombParticle` delays offensive impacts by `1 + random×4` seconds and takes another `0.3 + random×0.5` seconds to fall. Putty starts after one second and falls for the same 0.3–0.8 seconds. `ResourceBomb.Damage` executes **at each particle's impact**, not instantly at fire time. The particle's visual landing position is not another area-damage query: every impact applies to the launch snapshot.

`ResourceBomb.as:130,151–173` stores damage-per-particle as an integer. The unused `dist` member defaults to zero, so its apparent distance falloff stays exactly 1. Each impacted building receives the full calculated per-particle amount independently; damage is not divided among buildings. Per-particle integer conversions matter:

- Storage Silo type 6 multiplies damage-per-particle by its attained building level at each impact. A previously paid upgrade can complete during the salvo, changing later damage. The save validates captured base particle damage and applies current building modifiers at impact, so that legitimate level change neither freezes old damage nor invalidates reload.
- Walls multiply by 0.06, truncating each particle. For example, tw0 deals `int(11×0.06)=0` wall damage, not a final 132-point aggregate.
- Towers multiply by 0.9, truncating each particle. Bunkers are towers for this rule.
- The source's Jard tower immunity excludes Bunkers (22) and type 128. NXT does not claim the absent alliance Jard system.
- Champion Cage type 114 is immune. This immunity is not a claim that Champion gameplay is implemented. Resource Outpost139 is also immune: `YARD_PROPS.as` sets `isUntargetable`, `BFOUNDATION.Setup` maps it to status1, and `modifyHealth` rejects damage. Other untargetable source objects27/127 are already excluded as enemy-class targets.

The presentation must reconstruct seeded particles locally; transmitting hundreds of particle transforms is unnecessary. The source also stores scatter distance as an integer before projecting it; NXT retains that quantization. Deterministic random scatter/timing is an NXT host-client adaptation of the source's `Math.random`, retaining source bounds and staggered damage. Public bombardments contain compact launch records; target IDs, paid amount, processed impact cursor, and family state remain host-save/private state.

## Putty effect and source/UI discrepancies

`ResourceBomb.Damage:175–187` requires a captured creep to remain visible and alive at impact, and adds a named `PuttyBombEnrage` component only if it does not already exist. Repeated particles do **not** stack or extend its duration. The original `_visible` flag is distinct from targetability: `MonsterBase.renderBurrow:656–682` hides a moving Wormzer, while `Blink.startBlink:75–82` only lowers Pokey alpha and changes targetability. A burrowing Wormzer is excluded at impact; a blinking Pokey remains eligible. `TemporaryComponent` removes its child after the absolute expiry (`TemporaryComponent.as:18–43`).

`Enrage.as:22–27,43–62` multiplies movement speed, divides attack delay, and applies an armor modifier. The attack path then integer-truncates its source-frame cooldown; combinations must preserve that rounding. The healer path `CreepBase.tickBHeal:1349–1359` also reads modified attack delay, so Putty accelerates healing shots as well as healer movement. It does **not** multiply outgoing hit damage. `ArmorPropertyModifier.as:18–27` in this supplied refitted source compounds reductions: `newArmor = 1−(1−oldArmor)×(1−puttyArmor)`. Thus existing 30% armor plus pu0 20% armor leaves 56% incoming damage. Movement and attack-delay modifiers must coexist with Monster Lab powers and expire independently.

Two old display errors are corrected explicitly:

1. `CATAPULTITEM.ShowOver:85–89` formats `1−damageMult`, but the active `Enrage` receives `damageMult` as armor reduction. Actual reductions are 20/40/70/90%, and the UI should describe these actual results.
2. `ResourceBombParticle` indexes Putty animation rows at stride 81 despite 81×52 frames. The supplied sheet uses four 52-pixel rows. NXT uses stride 52, preserving the original pictures rather than reproducing cross-row corruption.

Twig particle art has five 24×30 variants and two rows (falling/debris). Pebble art has eighteen 27×17 variants, with four 80×85 impact rows and twenty impact frames. Putty has four 81×52 rows and fourteen impact frames. Original assets are `effects/twigs.png`, `effects/pebble.png`, `effects/pebblehit.png`, `effects/putty.png`, the eleven `bombbuttons/` images, and the Catapult building layers. Level 4 reuses level-3 building layers.

## Protection and battle completion

`BASE.as:3049–3056` removes the attacking home cell's protection after any launched Resource Bomb, including an attack with no monster deployment. Previewing/selecting/canceling does not count as a launch. Defender protection and invasion admission continue through the existing NXT one-hour post-invasion system.

`ATTACK.Tick:254–270` keeps combat eligible while an unlocked damaging resource family remains unused, or any active bomb exists. Unused Putty matters only if army remains. The original completion predicate omits affordability; NXT preserves that predicate, with the ordinary battle timer still imposing its deadline. Pending impacts keep a troop-free battle and a reached victory condition alive until the salvo finishes. Explicit retreat or timeout settles the battle and removes its pending effects; they cannot mutate a later battle.

NXT rivals use the same arm/fire commands, prices, delay, captured-level gates, and family limits. Their spending policy is an NXT AI adaptation: at most 10% of the current resource wallet and never more than 100,000 per shot, preserving development funds. A rival does not aim Putty without a deployed living attacker.

## Persistence and validation boundary

The source was a browser-simulated game; its save system is not reused as a network trust boundary. NXT persists an optional versioned `catapultState` extension inside the existing host `world.json` save. Account persistence remains Unreal `USaveGame` `.sav`; the established host world and bot save route is unchanged. It records captured attained level, family use, seeded paid launches, captured targets, and completed impact progress. Putty persists its own launch provenance and remaining lifetime, reconstructing the expiry on the resumed simulation clock. Reload must not rebill, retarget, or repeat completed hits. Arm selection is intentionally canceled across host reload; legacy saves with no extension initialize without invented past launches. Malformed known extensions must fail validation rather than silently granting ammunition or damage.

Native automation tests exercise the actual simulation through build/upgrade/invade/arm/fire commands and actual host serialization. Test fixtures may position schema-valid buildings/units to isolate boundary cases; they do not replace damage or command handlers. The portable runner compiles those real native test bodies using explicit Unreal adapters. Passing that runner is not a claim of a Windows Unreal build, packaged-client network run, or visual editor validation. Those remain separate engine checks.
