# Chaos combat source audit — v0.3.6

This document records the supplied Flash rules used by the native Chaos combat implementation, its host authority and persistence model, and deliberate adaptations or remaining limits. It is not a claim that the entire original game has reached feature parity.

Original file paths below are relative to `backyard-monsters-refitted/client/scripts`. Relevant retained inputs are under `Plugins/BackyardMMO/Content/Data/Original/Chaos`, `Original/Inferno` and `Original/InfernoArt`. Economy, research and production are documented separately in [CHAOS_ECONOMY_SOURCE_AUDIT.md](CHAOS_ECONOMY_SOURCE_AUDIT.md); Inferno progression and owned yards are in [INFERNO_SOURCE_AUDIT.md](INFERNO_SOURCE_AUDIT.md).

## Activation and authoritative admission

`com/monsters/siege/SiegeWeapons.as:52–67` activates the concrete weapon before decrementing quantity. A failed placement must not spend stock. `SIEGEWEAPONPOPUP.as:341–362,399–431` changes the popup to its already-fired state after a successful launch. The native host enforces that restriction independently of the UI: one manufactured stock item across all types, and at most one successful Chaos launch per invasion.

The `chaosDeploy` command supplies the battle identity, weapon type, manufactured stock identity, researched level and Chaos revision. Decoy and Jars also supply finite fractional native-grid coordinates. The host rechecks the current battle, ownership, deadline, unspent stock, current level/revision, yard bounds and actual eligible targets before validating shield consent and consuming anything. Vacuum selects its own eligible living core and ignores placement coordinates. A replay or stale quote cannot spend another item. `battle.chaosLaunch` is an attacker-only quote; public effects do not expose the manufacturing identity.

Original `UI_TOP.as:289–295` excludes Chaos deployment in Inferno. Both native quotes and commands enforce surface-yard deployment. Possessing Chaos stock does not grant a new invasion-entry bypass: existing NXT entry requirements remain, including its prior Catapult option. Original MR3 `UI_VISITOR.as:135–143` and `ATTACK.as:114–133` require an available ordinary army or healthy champion and do not count Chaos as an army.

Original `BASE.as:3049` treats successful Chaos activation as hostile action for protection loss. NXT uses its existing current-shield acknowledgement and first-valid-hostile-action flow. Rejected commands preserve both stock and protection. Chaos use also counts as contested combat for existing battle outcomes, defensive shields and applicable PvP ranking rules.

## Original level values

All sequences are ordered from weapon level 1 through 10. Research and production costs remain in the generated economy rules; these are combat values.

| Weapon | Property | Level 1 → 10 |
|---|---|---|
| Marilyn Monstroe (`decoy`) | Blast damage | 1000, 1500, 2500, 3500, 4500, 6500, 9000, 12500, 17000, 23500 |
| Decoy | Range, source pixels | 250, 270, 290, 310, 320, 350, 380, 410, 440, 480 |
| Decoy | Duration, seconds from launch | 10, 11, 12, 12, 14, 15, 17, 18, 19, 21 |
| Candy Jars (`jars`) | Range, source pixels | 200, 210, 235, 335, 360, 370, 380, 390, 400, 410 |
| Jars | Durability per covered tower | 2000, 3000, 4500, 7000, 11000, 13500, 16500, 20500, 25500, 31500 |
| Jars | Duration | No fixed duration; individual jars break or the invasion ends |
| Loot-O-Tron 5000 (`vacuum`) | Loot rate per second | 25000, 38153, 58225, 88856, 135604, 206945, 292002, 380324, 495361, 593977 |
| Vacuum | Durability | 6000, 7200, 7800, 9400, 10300, 11200, 14600, 20500, 29000, 44200 |
| Vacuum | Duration, seconds from launch | 30, 35, 40, 45, 50, 60, 65, 70, 80, 85 |

Source: `com/monsters/siege/weapons/Decoy.as:54–56`, `Jars.as:36–38`, `Vacuum.as:23–26`.

## Geometry and clocks

Native coordinates use 20 source pixels per grid cell. The projection is `screenX = 20 * (gridX - gridY)` and `screenY = 10 * (gridX + gridY)`. Original `GLOBAL.QuickDistance:2035–2038` measures ordinary Euclidean distance in whichever coordinate space its caller supplies. Display-space Decoy blast distances therefore differ from the ground-space distances used by ordinary tower acquisition.

`BASE.GetBuildingOverlap:4943–4968` uses projected building centers, including `_middle`, and the sum of the two elliptical edge distances along their center-to-center direction. `EllipseEdgeDistance:5004–5014` halves its size arguments. Weapon semiaxes are consequently `(range / 2, 0.4 * range)`, and building semiaxes are `(sourceSize / 4, 0.2 * sourceSize)`. Center distance is integer-truncated and compared with a strict `<` boundary. The native host and controller reuse `BYMCatapultRules::BuildingAdmission` and the same source footprint center, rather than treating the displayed range as a doubled circular radius.

Decoy placement uses the original special overlap size 30. Traps, destroyed buildings, decorations and mushrooms do not block it (`DROPZONE.as:191–198`, `BASE.as:4987`). Jars use the weapon range but additionally require at least one genuinely jarable live tower. The source UI could accept other building overlaps and spend a weapon with no valid tower; NXT rejects that case before mutation.

`GLOBAL.as:364–370` defines the supplied simulation clock as **72 Hz**. Projectile motion, Jar break tails and specialized tower clocks run on that host clock. Decoy and Vacuum visual animation originates from `ENTER_FRAME` at the supplied game SWF's nominal 40 Hz. The second argument of `SpriteSheetAnimation` is a frame count, not frames per second (`SpriteSheetAnimation.as:19–50`). Client animation cannot authorize damage or resource transfers.

## Decoy lure and explosion

`Decoy.as:192–227` drops the Decoy 300 source pixels over 0.6 seconds. Attraction begins after landing; expiry is measured from launch. Its source wave, fuse and explosion use 45, 21 and 33 frames respectively, and the fuse starts half a second before expiry. The source wave renderer repeats frame zero at its wrap boundary.

`Decoy.as:229–269` attracts ordinary defending `CreepBase` monsters and ejects eligible Monster Bunker occupants. They stop attacking and move toward the Decoy. `ChampionBase` is a sibling of `CreepBase` under `MonsterBase`: champions are **not lured**, although the blast can damage defending champions (`Decoy.as:332–356`). Attacking troops are not friendly-fire victims.

`BUILDING22.as:195–238` ejects one of every available species per visual update once the door reaches frame 15. Native lured defenders use existing bounded Bunker records, species stock, research and death bookkeeping; the weapon does not manufacture free units. Release continues without requiring an ordinary attacking troop to serve as a dummy target. When the lure ends, normal defender targeting resumes.

At expiry or normal attack termination, the host resolves one explosion. `ATTACK.as:882` deactivates the source weapon at battle end, so native retreat/end also resolves an unprocessed Decoy blast. Cleanup or restore does not replay it. The resulting destruction contributes to the existing native victory, damage, map-capture and quest paths before final rewards are settled.

The source selects non-mushroom buildings by projected **anchor** distance strictly below `0.65 * range`, not nearest footprint distance (`Decoy.as:278–305`). Defending creatures use the full blast range. For eligible targets, `Targeting.DealLinearAEDamage:340–389` uses:

`distance = trunc(measuredDistance)`

`damage = max(trunc(baseDamage * (range - distance) / range), trunc(baseDamage / 5))`

Building targetability and fortification still apply. Fortification level `N > 0` reduces incoming damage by `(10 * N + 10)%`, with applicable map armor compounding afterward. Jarred buildings remain immune. The Decoy is not a trained monster: Monster Overdrive, monster research and monster Lab attack bonuses are not added. NXT's configurable global combat multiplier remains an explicit native setting.

## Jars: targetability, self-damage and break tail

`Jars.as:219–230` applies jars to eligible `BTOWER` instances. Stronghold core 138 is an explicit exception: `GuardTower.as:38–39` overrides `ApplyJar` with a no-op. Monster Bunkers, traps, Resource Outpost cores and Fortification cores are not valid targets. Surface Splash, Sniper, Laser, Tesla, Aerial, Railgun and Spurtz towers retain their applicable source behavior.

`BTOWER.ApplyJar:255–282` makes a covered tower untargetable immediately, but redirects its outgoing shots only after landing. NXT uses the 0.6-second source landing branch. `BFOUNDATION.modifyHealth:502–505` rejects damage while untargetable, including already-launched attacks. Native immunity checks cover ordinary target acquisition, melee and death explosions, Lab/champion impacts and bounce candidates, Catapult impacts and Decoy blasts. The building remains a physical obstacle.

Once landed, a tower with a valid target spends normal firing opportunities damaging its own jar. A jar does not passively lose health when no target is available. Source self-damage factors are:

| Surface tower | Type | Factor applied before truncation |
|---|---:|---:|
| Splash | 20 | 6 |
| Sniper | 21 | 1 |
| Laser | 23 | 25 |
| Tesla | 25 | 1 |
| Aerial | 115 | 1 |
| Railgun | 118 | 3 |
| Spurtz | 136 | 0.25 |

The ordinary surface formula is `trunc(baseDamage * (0.5 + 0.5 * currentHP / maxHP) * applicableMultipliers * jarFactor)`. Current Tower Overdrive contributes 1.25; source-applicable map buffs and NXT's configured combat multiplier remain distinct. Truncating an ordinary shot before applying the factor would give a different result. Source evidence is in each tower's `Fire` method: `BUILDING20.as:27–37`, `BUILDING21.as:42–52`, `BUILDING23.as:47–57`, `BUILDING25.as:123–135`, `BUILDING115.as:126–136`, `BUILDING118.as:133–143`, and `SpurtzCannon.as:193–201`.

Tesla preserves its charge, burst and cooling phases; Railgun retains its own acquisition and cooldown state. For Chaos interactions, Aerial type 115 preserves its original burst sizes `[4, 4, 6, 8, 10, 12, 14, 16]`, one shot each four source simulation ticks, and its 30-tick acquisition/burst-cycle behavior (`BUILDING115.as:39–103`). Its burst phase is saved. This addition does not replace every existing ordinary Aerial combat path.

`BTOWER.UpdateJar:284–298` selects crack frame 2 below 30% health, frame 1 below 60%, otherwise frame 0. Killing a jar clears its durability and starts breaking from the prior crack frame. **Immunity persists through the break animation**, until the source frame counter reaches 23 (`BTOWER.as:300–321`); outgoing tower fire is no longer redirected during that tail. NXT persists the break age and starting frame.

Inferno Quake type 129 has a separate source Jar factor of 3 with no tower-HP attenuation; Magma is type **132**, not 130. Inferno Cannon type 130 does not contain a Jar branch. These source distinctions do not create an Inferno launch path: Chaos remains forbidden there.

## Vacuum: resources and attacks against the hose

`Vacuum.as:187–205` targets the living Town Hall (`BUILDING14`) or Resource Outpost core. It does not target the General Store, Stronghold core or Fortification core. The hose descends from 400 pixels above the target over two seconds to `targetY + spoutY - 50`, while loot starts at activation (`VacuumHose.as:183–228`). The core takes no building damage from siphoning.

The original loot value is a **rate per second**, not a total for the weapon duration. Native cumulative production is `floor(elapsedSeconds * rate)`; each 72 Hz step processes only the difference from the previous cumulative result. Resource selection uses a saved deterministic seed. Both the integer production counter and actual resource-transfer ledger survive reload.

`VacuumHose.VacuumLoot:81–138` removes a selected resource from the defending pool. In original `WMATTACK` mode the credited amount is `trunc(removed / 5)`; normal owned targets credit the full amount. `UI_VISITOR.as:183` selects `WMATTACK` for unowned MR3 cells, not merely for tribe-kind cells. Native unowned tribe/resource/Stronghold/Fortification sites therefore use the divisor of five; owned territory and player backyards do not. Owned territories use their established owner's native resource wallet.

A Resource Outpost snapshots a loot cap equal to 10% of its resource pool at activation (`VacuumHose.as:210–217`). The original `>` test and unclamped final update can exceed that cap. Native transfer clamps to the remaining cap, defending pool and attacker storage. Fractional division dust is not destroyed: a credited integer unit debits exactly the mode divisor. Credited loot is included in the battle summary without awarding it again at victory.

An empty pool, full attacker storage or exhausted cap stops resource transfer, but does not prematurely retract the weapon. It remains targetable until duration expiry, zero durability or core destruction. Retraction presentation awards no further loot.

`BTOWER.as:25–35,163–168` permits hose acquisition for Sniper 21, Tesla 25, Aerial 115 and Magma 132. Ground-only towers and Stronghold cores do not gain this ability. Inferno exclusion makes the Magma entry normally unreachable for a Chaos launch. Hose range checks use the source building anchor and projected hose position.

Sniper projectiles home at half their source speed per 72 Hz tick, recalculate heading every fifth tick, and damage the hose only on actual impact (`PROJECTILE.as:18–51`). Damage is captured when fired. Tesla applies direct pulse damage using its existing phases. Aerial prioritizes the hose during its source burst, but the supplied Aerial projectile uses the air-creep splash registry and then calls the direct hose target with **zero damage**. Native code retains that behavior: nearby eligible flying attackers can take the splash, while the hose receives no invented direct Aerial damage. Pending shots are discarded once their Chaos effect ends.

## Specialized Inferno tower behavior

The separate Inferno tower implementation supplies the actual defensive behavior used by authored Descent camps and owned Inferno yards.

| Tower | Type | Source behavior retained |
|---|---:|---|
| Quake | 129 | Delayed animation-driven ground area hit; no health attenuation |
| Inferno Cannon | 130 | Health-attenuated, captured projectile damage and ground splash |
| Magma | 132 | Health-attenuated FIREBALL projectile, source target categories and splash rules |

`INFERNOQUAKETOWER.as:150–177` freezes its ordinary firing clock during windup. With 33 source frames, its counter advances every sixth simulation tick until the final four poses, then every tick. The frame counter persists across shots. From phase zero, impact occurs after 179 source ticks; the sound occurs at the preincrement animation counter 27. Public snapshots provide the animation counter and source tick so presentation can interpolate without deciding damage.

`INFERNOQUAKETOWER.as:189–247` recalculates the current ground victims at impact, centered at the tower anchor plus 35 display pixels vertically. A departed target does not cancel a pending area hit. Range admission is strict. Damage is `max(trunc(baseDamage * (range - trunc(distance)) / range), trunc(baseDamage / 3))`, with current source Tower Overdrive and applicable native multipliers; the requested amount is clamped to current victim HP before its normal armor handling. Tower damage does not reduce Quake power.

`INFERNO_CANNON_TOWER.as:35–45` and `INFERNO_MAGMA_TOWER.as:61–84` capture `trunc(baseDamage * (0.5 + 0.5 * HP / maxHP) * applicableMultipliers)` at launch. Their projectiles use the source speed and actual flight/impact clocks; a surviving projectile does not recompute damage merely because its firing tower is damaged or destroyed afterward. Cannon uses ground splash with the source one-fifth minimum. Magma preserves the victim's air/ground splash category, full damage to its primary victim and the source 75% falloff for others where splash is present. The supplied Magma levels have zero splash. No persistent burn is invented: its `onProjectileCollision` flame handler is defined but never registered in the supplied tower class.

Tower target caches, windup phases, fractional source-clock accumulators and in-flight projectile identities are saved in an optional `infernoTowerState` extension. Public projectile presentation is bounded separately from host authority.

## Host save and bot integration

The existing Unreal `.sav` world save carries the new optional combat extensions. There is no new external account store. Legacy saves without them remain readable.

`chaosCombatState` records the consumed manufacturing identity, captured weapon level, effect identity, age, landing/break state, once-only explosion state, resource seed/counters/ledger, bounded projectiles and Aerial burst clocks. Readers validate identity, source ownership, source stats, finite bounds, duplicate IDs, phase consistency, target geometry and ledger conservation. Relative ages resume the remaining effect rather than replaying earlier rewards. Enemy-visible `chaosCombat` omits the private manufacturing data. Each visible projectile list is limited to 96 entries; host queues have a separate 4096-record safety bound.

Existing ordinary rivals manufacture and launch through the same paid, quoted commands as players. `BotChaosDeploy` chooses clear Decoy ground, an eligible Jar cluster or Vacuum's automatic target, then submits the real battle, stock, level, revision and shield receipt. It grants no free weapon or extra stock. Beginner rivals are excluded by the existing beginner policy.

Active Chaos and pending relevant effects prevent the native no-army completion check from ending an invasion before its effects resolve. This deliberately fixes the mismatch between original `GLOBAL.as:1262–1275`, which continues simulation for active Chaos, and `ATTACK.as:283–285`, which can end the attack without considering it. Normal duration, retreat, victory and battle-limit paths still terminate the invasion.

## Adaptations, limits and validation

- Empty Jar targets, dead Vacuum cores, nonfinite coordinates and stale stock quotes are rejected on the host before spending stock or protection.
- Vacuum caps and resource conservation deliberately close the original overshoot and integer-dust losses. Resource selection is deterministic and saved rather than dependent on a client render rate.
- Weapon stats are captured at accepted launch. NXT's existing configurable combat multipliers and territory ownership model are explicit native adaptations.
- Jar landing uses the 0.6-second source branch; the old renderer's alternative one-second drop is not exposed as another gameplay clock.
- Native Decoy Bunker release begins after landing and the staged door sequence for eligible overlap targets. The original wider, pre-landing `DecoyInRange` door-only animation branch is not reproduced. This is a timing/presentation approximation, not an additional source of defenders.
- The source cosmetic bug that cancels the fuse callback when one defender leaves the lure is not reproduced. Host expiry and the final explosion remain independent of that visual transition.
- This audit does not assert complete parity for every ordinary tower path or every Inferno monster special ability. It describes the new Chaos interactions and the specialized Inferno towers above.

Native implementation is in `BYMSimulationChaosCombat*.inl`, `BYMSimulationInfernoTower*.inl` and `Public/BYMChaosCombatRules.h`, with integration in the established simulation, Lab, champion, Catapult and Railgun paths. `Private/Tests/BYMChaosCombatTests.cpp` exercises real paid stock, authoritative admission/replay, Jar immunity and shots, Aerial burst reload, Vacuum rates/ledgers and actual rival launch decisions. `BYMInfernoTowerCombatTests.cpp` exercises real authored Descent entry, delayed Quake hits, health independence, projectile flight, saved phases and malformed-state rejection.

See the release validation records for final run results. These portable native test bodies execute production simulation code through test adapters; they do not establish a Windows Unreal Header Tool/Unreal Build Tool packaging result, a rendered-editor result, or live network performance measurements.
