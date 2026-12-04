# Original Inferno monster combat

This implementation follows the supplied `backyard-monsters-refitted/client/scripts` source. It uses the active `CREATURELOCKER` definitions, not the disabled rebalanced roster. `CREATURELOCKER.as:30` sets `k_USE_REBALANCED_MONSTERS=false`; lines 825–831 guard the alternate classes. The six original levels of each IC monster remain in the catalog.

## The eight monsters

| Monster | Active behavior and native integration |
| --- | --- |
| IC1 Spurtz | Ordinary ground attacker. Its `deathSplat` override places the original Burn graphic; it does not cause an explosion or burning damage. |
| IC2 Zagnoid | Prefers defenses. The original group-4 melee multiplier doubles damage against tower-class buildings. |
| IC3 Malphus | Prefers resource buildings; its per-hit looting factor is 2.0, versus the ordinary 0.5. It can traverse living wall nodes and uses the original wall-jump timing. Jumping remains a ground target. |
| IC4 Valgos | Prefers walls and deals double wall damage. It takes a direct route toward an original random-side contact point, hides while burrowing, and emerges to attack. Underground visibility is a targeting flag, not damage immunity. |
| IC5 Balthazar | Hunts defending monsters and occupied Bunkers/Compounds. Monster bites deal triple damage. It moves in flight with the original low altitude and close orbit. Its constructor clears both layer flags, making it eligible for both ground and air targeting. |
| IC6 Grokus | Ground resource attacker with the same resource preference and 2.0 per-hit looting factor as Malphus; it has no invented jump, poison or ranged ability. |
| IC7 Sabnox | Launches an actual homing Magma projectile at source speed 10, moved at half speed per simulation tick. Captures double damage only when shooting a tower. No Lab research or bounce ability is required. |
| IC8 King Wormzer | Direct underground movement and emergence. In the pre-MR3 source branch, its first hit after changing targets produces an owner-centered, 100-pixel building-only pulse using four times applied hit damage and original linear falloff. MR3 removes that component entirely. |

`CREATURELOCKER.as:604–790` contains the active IC1–IC8 properties and specialized class assignments. `creeps/inferno/Spurtz.as:12–14`, `Sabnox.as:12–22`, `Balthazar.as:9–18`, and `KingWormzer.as:10–25` contain their class-specific behavior.

## Timing, movement and targeting

The supplied game simulation runs at 72 Hz. `CreepBase.as:84` halves the configured movement speed, and `move:1456` halves it again; defending movement multiplies this by 1.5. The source attack cooldown adds 60 on a strike and decrements on subsequent ticks, giving 61 source ticks between uninterrupted ordinary Inferno attacks. The host retains fractional cooldowns within the existing bounded combat update loop.

Malphus uses a 0.4-second, 60-pixel sine ascent followed by a 0.4-second bounce descent (`CreepBase.as:1497–1528`). Its movement multiplier is three during ascent and two during descent (`1472–1478`). `MonsterBase.WaypointTo:1173–1183` enables wall traversal. Although PATHING calls its registered obstacle a `building`, only `BWALL.as:13,32` registers this field: the jump applies to living walls, not every structure. The native pathfinder continues to respect other building footprints.

`MonsterBase.renderBurrow:656–690` hides moving burrowers, sets their invisible flag, emits dirt, and restores visibility when they stop. The emergence hop is separate from Malphus's jump: 15 pixels, 0.3 seconds up and 0.6 down. `CreepBase.interceptTarget:577–584` disables defensive burrowing for a newly acquired target within 120 source pixels; subsequent direct pursuit can burrow. Native saved movement state preserves the chosen approach point, frame remainder, jump/emergence timers and underground flag.

Burrow arrival follows the source's selected side, including its quarter-footprint offsets outside the normal melee envelope. `MonsterBase.findTarget:1093–1119` creates one of four approach points; `CreepBase.move:1497–1502,1578–1580` consumes its final waypoint within ten source pixels and marks the building target reached. Native Valgos and King Wormzer can therefore emerge and attack from all four original sides. That arrival exception requires a waypoint for the current target and the ten-pixel distance; an empty or previous target's waypoint cannot grant a remote hit. Ordinary melee range is unchanged.

`Targeting.canHitCreep:322–325` checks that a target's defense flags are a subset of the attack mask. Removing both GROUND and FLYING in Balthazar's constructor therefore allows both masks to hit it; it does not make Balthazar immune. Physical flight height remains separate from this targeting rule. Its physical altitude is `40 - sin(frame/50)*5`; its graphic registration displacement is `76 - sin(frame/50)*10`. The Board subtracts SpriteData's 36-pixel registration baseline when placing the sprite. `fly_low` retains the last visual altitude instead of inventing a descent tween; projectile targeting nevertheless uses the ground position because `PROJECTILE.as:24` and `FIREBALL.as:99–100` subtract altitude only for movement `fly` (`CreepBase.as:260–264,879–881,965–966`). Balthazar's building orbit uses the original 30–40-pixel radius and ±20-degree angle adjustment (`MonsterBase.as:1130–1148`).

Native changes apply to attacking troops and dispatched Compound defenders. The Compound exit uses its actual 160-pixel source footprint, rather than the 90-pixel ordinary Bunker exit. Empty Compounds do not count as occupied preferred defenses. Sabnox uses the existing bounded projectile queue rather than a second visual-only damage path. Balthazar's defending bite uses the same source triple damage as its attacking hunt (`CreepBase.as:1166–1170`). Normal tower, Inferno tower, Railgun, champion and monster target filters honor its dual-layer target mask. Burrow visibility also prevents Putty from attaching while the source monster is hidden.

## King Wormzer and Map Room mode

The source branch is a Map Room mode check, not simply an Inferno-versus-surface check. `MapRoomManager.as:119–126` preserves MR3 for an existing MR3 account even when the Inferno map requests mode 1; `BASE.as:839–843` does the same when loading an Inferno yard. Consequently, entering the Inferno neighbour map must not restore a burst that MR3 disabled.

The host captures `sourceMapRoom3` when creating a battle from the actual primary account's Map Room participation. A nonempty world-map cell is also MR3. This field is host-generated and persisted with the battle; deployment messages cannot choose it. Legacy battle saves derive the branch from the actual owner. Inferno owned-yard IDs and Cavern raider IDs resolve back to their primary account.

`AOEDamageOnAttackOncePerTarget.as:18–24` remembers the previous target, not a lifetime set: A → B → A can pulse three times, subject to the source integer-second recharge boundary. `AOEDamage.as:28–38` centers on the attacking worm. `Targeting.as:151–169,340–378` uses building anchors, integer distances, a strict outer radius, linear damage and a one-fifth minimum. No attackers/defenders flags are present in King Wormzer's active component, so it does not damage nearby monsters. A defending worm does not damage its own buildings.

The same primary-account mode governs Inferno training. `CREATURELOCKER.as:843–858` multiplies training resource costs and times by three for the whole roster after MR3 entry, including IC1–IC8. The owned Inferno yard resolves its primary owner for this rule; existing surface and map-site checks remain unchanged. At level one, Spurtz therefore costs 500 Magma and 15 seconds before entry, and 1,500 Magma and 45 seconds afterward. Already paid queue groups retain their captured price scale across entry and host reload, including their original duration and cancellation refund.

## Inferno environmental damage

Non-Inferno ordinary monsters attacking an Inferno yard lose 10 HP each 60 source ticks: once every 60/72 seconds. This is approximately 12 HP per second, not 10 HP per second. Inferno monsters are exempt, and the behavior belongs to `CreepBase`, not champions.

The Descent path is explicit: `maproom_inferno/PlayerHandler.as:332–334` loads `INFERNO_YARD`; `BASE.as:5418–5420` recognizes that realm; `GLOBAL.Setup:791–797` normalizes the Inferno attack mode; `CreepBase.applyInfernoVenom:1867–1870` installs the penalty and `tickState:249–255` applies it. The native source-frame remainder persists through reload. Tower timing tests account for this exact independent loss rather than confusing it with an early tower hit.

## Resource-target exhaustion

`BRESOURCE.Loot:95–124` marks an emptied collector `_looted`. `CreepBase:853` releases that target, and `MonsterBase:1019–1023` excludes it from the resource-preferred set. Native Inferno battles record that event after an actual hit; they do not skip an initially empty collector before its first hit. The exhausted set survives host reloads and is bounded by the defending yard's collector identities. A resource hunter can leave a looted collector alive and move to another resource building. The static loot multiplier remains four times ordinary even if its mutable target group later falls back to general targets.

## Assets and presentation

All monster sheets, portraits, Magma effects, dirt, shadows and sounds are original bundled assets. `SPRITES.as:45–52` registers the eight sheets. Spurtz has two walking rows, Malphus eight, and Balthazar six; the other sheets supply directional poses instead of separate attack strips. No invented attack strip is claimed for a single-row source sheet.

The original Spurtz direction expression requests 32 directions from an actual 30-column image. The native atlas sampler deliberately stays within the real 30 columns. Animation advances independently of the source cache-key bug that could freeze animation at a constant heading. IC7 catalog provenance now identifies the active `inferno/Sabnox.as` Magma path, not inactive `rebalance/Sabnoxv2.as`; preparation scripts reproduce that correction.

Presentation receives bounded host snapshots and events. Public movement data contains phase, source frame, jump/emergence start times, burrow flag and physical/visual flight heights. Clients animate those values; they cannot submit an impact, movement phase or resource award. Spurtz's Burn event replaces its ordinary splat and creates no combat damage. King Wormzer's component has no separate authored effect, so no new explosion graphic is fabricated.

## Persistence and validation

The existing host world-save path remains authoritative; accounts continue to use native `BackyardMonstersNXT_Accounts.sav`, while the established bots/world mechanism remains unchanged. Pending Sabnox missiles save their unique identity, target, side, damage, speed, source age, velocity and frame. Load checks reject incompatible species, forged speed, Lab bounces, nonhostile targets and damage exceeding the source tower/unit branch. Projectiles continue after a reload without paying damage at launch, and outstanding missiles keep an otherwise depleted battle alive until they resolve.

Movement saves validate bounded source clocks, species-specific phases, finite geometry, target identities, flight heights and the captured MR3 branch. A saved burrow waypoint must lie on one of the original target-building side segments after the normal yard-edge clamp; valid saved choices are retained without rerolling, while a forged remote waypoint cannot grant an arrival hit. Completed effects do not replay on reload. These changes add no external account, persistence, cryptography or networking dependency.

## Practical limits

The native host still uses its bounded simulation cadence and existing collision-grid pathfinder, rather than executing the Flash PATHING implementation verbatim. Malphus admits wall cells while respecting other structures; the exact Flash weighted path choice (wall cost 20 versus floor cost 10, including diagonal costs) can produce a different route. Burrow/orbit random choices are deterministic per troop/target for stable host saves, rather than Flash's global random stream. These adaptations do not confer wall damage, flight immunity or additional attacks.

Portable native tests exercise the production simulation with test adapters. They are useful for source-rule, damage, timing, ownership and reload regression checks. They do not replace Unreal Header Tool, Windows packaging, or an editor playtest of the rendered effects.
