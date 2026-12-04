# Monster Lab: active original-source audit for NXT 0.2.7

Exact source references are retained with byte counts and SHA-256 checksums in `Plugins/BackyardMMO/Content/Data/Original/LabCombat/provenance.json`. Its 41 entries map the ten active classes/components plus shared dispatch, targeting, projectile, Bunker, clock and visual code. Twenty-seven small files are copied byte-for-byte under `LabCombat`; fourteen already-retained files are referenced by their `retainedPath` rather than duplicated. These are audit references, not runtime ActionScript execution.

Source root: `work/original/backyard-monsters-refitted`. All references below are relative to that root. This is a read-only audit, not evidence that the Unreal implementation has been executed.

## Active source branch

`client/scripts/CREATURELOCKER.as` binds the ordinary monster entries to `Bolt`, `Fink`, `Bandito`, `Fang`, `Eyera`, `Brain`, `ProjectX`, `DAVE`, `Wormzer` and `Teratorn`. The separate `creeps/rebalance/*v2.as` classes are not those active bindings. Do not import their abilities as if they were the active source game.

`MONSTERLAB.as` owns the actual ten-entry research table. `MONSTERLABPOPUP.as` owns original ordering, portrait references, currently researching display, research/instant/cancel/Finish Now routes. `YARD_PROPS.as:6228–6290` is the ordinary overworld Lab building.

## Building and access

- Type **116**, special/Buildings group2, order12. Footprint100×100 source pixels =5×5 existing20-pixel grid cells. Outer navigationcost10; inner80×80 cost200.
- Quantity is zero before Town Hall5 and one fromTH5 onward.
- Three legal building levels. The fourth HP/repair entries exist but there is no fourth cost level and must not accidentally create a fourth buildable level.

| Lab level | Twigs | Pebbles | Time | Required Town Hall / Locker / Academy | HP | Source repair time |
| --- | ---: | ---: | ---: | --- | ---: | ---: |
| 1 | 100,000 | 100,000 | 10,800s | 5 / 3 / 2 | 9,000 | 3,800s |
| 2 | 300,000 | 300,000 | 43,200s | 6 / 4 / 3 | 16,000 | 7,680s |
| 3 | 600,000 | 600,000 | 86,400s | 7 / 4 / 4 | 24,000 | 10,640s |

`BUILDINGINFO.as:95–130,235` hides the normal Open Lab shortcut while damaged, constructing or upgrading. `CanPowerup` itself does not repeat those checks; the host must use the coherent UI-access rules rather than trusting direct client calls. `MONSTERLAB.Upgrade` and `Recycle` explicitly refuse while research is active.

`MONSTERLAB.Tick:198–205` completes an absolute deadline after calling the base tick without a health/construction pause. A paid research job continues while the Lab is damaged, including zero health; the building's animation has separate gates. Existing researches must not lose their progress when damaged or when the host is offline.

## Research rules and transactions

`CanPowerup:269–313`: monster must be unlocked (`m_upgrades` present and Locker state`t>=2`); max power level3; target power level at most current Lab level; trained monster level at least target power level+1; ordinary start requires Putty. Native authority should also enforce sequential target=current+1, ownership, no battle/foreign-yard command, a single active job and a legal source power ID. These are server validation of the source UI flow.

`StartMonsterPowerup:315–325` charges Putty once and records `_upgrading`, `_upgradeLevel`, absolute `_upgradeFinishTime`. `FinishMonsterPowerup:327–368` changes only the monster power level and clears the job; no construction XP award. Source stores power level in player monster upgrades and job on the Lab export(`upg`,`upt`,`upl`). Native optional fields should preserve existing schema compatibility.

`CancelMonsterPowerupB:379–388` refunds the full original Putty cost, clears all job fields and saves. Use existing host storage-capacity refund semantics consistently. This is not a partial elapsed-time refund.

While a job is running `MONSTERLABPOPUP.Update:261–285` forces the active research selection, offers Cancel and Speed Up and hides new-start/instant actions. Its normal instant path is permitted when all CanPowerup gates pass **or the only failure is missing Putty**. It is not permitted while another job runs. `InstantMonsterPowerup:390–431` costs Shiny only; it must not also charge Putty:

`GetShinyCost = GetTimeCost(full source research seconds,false) + ceil(pow(sqrt(Putty / 2),0.75))`

`STORE.GetTimeCost:162–170` is `min(ceil(seconds*20/3600), floor(sqrt(seconds*0.8)))`; false disables the ordinary five-minute free allowance for this all-in instant purchase. Active research uses the separate source Speed Up route (`MONSTERLABPOPUP.SpeedUp:434–437`, `STORE.CalcCost:377`, `STORE.BuyB:2133–2145`): SP4 quote uses remaining time and the usual free<=300 seconds. The original executes completion on the next Tick by setting deadlineNow+1; NXT may settle immediately under one accepted transaction, but should document that deterministic host scheduling adaptation and retain once-only charging/completion.

## Source-ordered power table

All powers have three ranks. Costs are Putty; durations below apply to each corresponding rank.

| Order / Type | Name | Putty by rank | Hours by rank | Source display effect array |
| --- | --- | --- | --- | --- |
| 1 / C3 Bolt | Teleportation | 48,000 / 72,000 / 108,000 | 24 / 24 / 24 | 150 / 300 / 450 Blink Range |
| 2 / C4 Fink | Claws | 96,000 / 128,000 / 144,000 | 30 / 30 / 30 | 1 / 2 / 3 Extra Targets |
| 3 / C7 Bandito | Whirlwind | 1,000,000 / 1,500,000 / 2,000,000 | 32 / 32 / 32 | 1 / 1.5 / 2 speed |
| 4 / C8 Fang | Venom | 2,000,000 / 3,000,000 / 4,500,000 | 36 / 36 / 36 | 0.1 / 0.2 / 0.3 damage |
| 5 / C5 Eye-ra | Airburst | 3,560,000 / 4,120,000 / 5,120,000 | 48 / 54 / 60 | 0.2 / 0.3 / 0.4 bonus |
| 6 / C9 Brain | Invisibility | 3,000,000 / 4,500,000 / 6,000,000 | 48 / 48 / 48 | 0 / 4 / 8 seconds |
| 7 / C11 Project X | Acid Spores | 8,000,000 / 12,000,000 / 18,000,000 | 72 / 72 / 72 | 1 / 2 / 3 damage |
| 8 / C13 Wormzer | Splash Damage | 10,000,000 / 15,000,000 / 22,500,000 | 96 / 96 / 96 | 1 / 2 / 3 damage |
| 9 / C14 Teratorn | Ricochet | 12,000,000 / 18,000,000 / 27,000,000 | 120 / 120 / 120 | 1 / 2 / 3 bounces |
| 10 / C12 D.A.V.E. | Rockets | 15,000,000 / 22,500,000 / 33,750,000 | 144 / 144 / 144 | 140 / 180 / 220 range |

## Executable combat semantics (do not replace with table shorthand)

Files under `client/scripts/com/monsters/monsters/creeps/` install components from `components/abilities/`. Monsters on both sides read their correct owner: `MonsterBase.poweredUp/powerUpLevel:862–900` uses attacker upgrade data for attackers and defending player's data for friendly/defending units; wild-monster overrides are separate. Disposable monsters do not receive powers. Freeze the correct owner/rank on deployed/Bunker combat units in NXT to avoid cross-yard leakage.

### Shared area damage

`AOEDamage.dealAOEDamage` gathers targets about the **owner**, sorts distance ascending, limits count, then calls `Targeting.DealLinearAEDamage`. `Targeting.as:340–389` integer-truncates damage, applies full damage inside inner radius, linear falloff otherwise and a **minimum20%** damage. Ground flags exclude flying and invisible creatures. `AOEDamage.getAllTargets` explicitly strips building targets for friendly/defending monsters unless their initial target is itself a building: never damage the defending yard by applying attacker's area-target logic indiscriminately.

Range geometry differs by target kind: `GameObject.x/y` are the displayed `_mc` coordinates; `getBuildingsInRange` measures those projected screen positions directly, while `getCreepsInRange` transforms the owner and creature through `PATHING.FromISO` before measuring ground distance. Preserve the source distinction in shared area damage. The Eye-ra explosion has its own explicitly transformed building geometry.

The attack components receive the source `damageDealt` return value, not the victim's HP loss. `BFOUNDATION.modifyHealth:499–542` returns damage after primary fortification/armor but without clamping to remaining HP. `MonsterBase.modifyHealth:362–399` likewise returns damage after its defending components/armor without an HP clamp. Fink, Bandito and Wormzer must preserve that pre-HP-clamp value, including the first target's reductions, before each secondary target applies its own reduction. A one-HP initial target must not reduce all secondary hits to one damage. Fang poison and Project X death damage instead use the owner's damage property.

### C3 Bolt / Blink

`Bolt.as` installs `Blink` only when powered. `Blink.as`: requires a path, nonempty waypoint list, waypoint count strictly `<powerLevel*5`, distance to final waypoint at most150*rank, and not already at target. Starts ten blink points, integer movement increment=distance/10, graphic alpha0.3 and `targetableStatus++`. Each later component tick moves toward endpoint and consumes a point. Stops by marking at-target, restoring alpha1 and decrementing targetable status. Targetability must affect tower acquisition and existing tower/monster target retention, not just visuals. A direct teleport is a different behavior; if using continuous compressed host interpolation, preserve visible travel and temporary untargetability. Record how host simulation clocks map the component cadence.

### C4 Fink / Claws

`Fink.as` installs `AOEDamageOnAttack(60, buildings|ground|opposing side, powerLevel,60,false)`. Each successful ordinary attack additionally hits up to rank nearest eligible targets **excluding the initial target**, full attack damage within60. Ground monsters plus buildings for attackers; defending Finks must not hit friendly buildings. Uses actual supplied attack damage, not a separately invented DPS scalar.

### C7 Bandito / Whirlwind

`Bandito.as` installs `BanditoAOEDamageSpin(60, opposingground,60,false)`. Area effect is unlimited surrounding opposing ground monsters within60, excludes initial target, no buildings or flying units. `onRegister` changes attack delay to `attackDelay/(1+rank*0.5)` — **1.5× / 2× / 2.5× attack frequency**, despite table displaying1/1.5/2. Component locks/advances rotation while attacking a creep at target. Do not apply the UI array as the executable frequency multiplier.

### C8 Fang / Venom

`PoisonOnAttack.as` applies only when target is a `MonsterBase`, no building poison. Per stack damage=`owner.damage*rank*0.1`. `MonsterBase.addStatusEffect:408` renews an existing same-type status. `DOTEffect` keeps the **first application's initial DPS**, increments stack count, and applies initialDPS*stacks: a later stronger Fang does not silently replace the initial DPS. Default duration/renew counter=-1 so it persists until target death; no arbitrary five-second timeout. `CStatusEffect` damages after40 accumulated component ticks and repeats. Its original venom icon animates above the victim. Damage attribution should remain with the original attacker side and route through normal death/Bunker accounting.

### C5 Eye-ra / Airburst

`Eyera.as` sets targetMode1 (air/ground). Existing suicide explosion upgrades to the source airburst in `CreepBase.as:762–790,1075–1100,1735–1866`: jump0.4s, height40+20*(rank-1), then damage and death. Multiplier=1.1+rank*.1 =1.2/1.3/1.4. Attackers use building radiusfloor(60*multiplier), creep radiusfloor(90*multiplier), direct target full damage; other buildings receive source quadratic-distance splash. Defending airburst uses increased ground radius and a separate flying radius90 with extra factor0.1*rank+0.1, then multiplier, source nearest-target/full and remaining-distance falloff. Friendly buildings remain protected.

Important source defect: attacker nonprimary-defender loop around1791 reads stale `_loc2_/_loc3_` from building iteration rather than the current defender position. Do not pretend that is an intentional range mechanic; NXT should use each target's real distance and explicitly document this correction. Guardian/champion special-case air damage is separate from the ordinary ten-power milestone if those units are not implemented.

### C9 Brain / Invisibility

`Brain.as` installs `new Invisibility(powerUpLevel())`. Hence active code uses **1 / 2 / 3 seconds** at target before reveal, not advertised0/4/8. On having a target but not reaching it, invisibility starts, spriteAction=`invisible`, defenseFlags gets invisible, aggroRange becomes1. While moving, reveal deadline resets to0. On arrival first sets deadlineNow+rank; on expiry stops and restores aggroRange and walking action. This repeats for future travel. Ordinary towers reject invisible units both on selection and before firing (`BTOWER:208`); existing projectiles may still hit because projectile impact checks health rather than targetability. Blink is stronger temporary untargetability, and must not be conflated with Brain invisible flags.

### C11 Project X / Acid Spores

Active `ProjectX.as` installs **AOEDamageOnDeath(60, opposingground|buildings)**, not `AcidOnDeath`/persistent acid pools. `AOEDamageOnDeath` death event damage=`owner.damage*(1+rank*0.5)` =1.5/2/2.5, with shared linear/min20% area formula. It fires exactly once on actual death, including poison/projectile/area-damage deaths; recursive area deaths must not double-fire. Dead defender acid must not hurt its own yard. The original component has no dedicated acid-puddle animation call; avoid inventing persistent puddles as a source claim.

### C13 Wormzer / Splash Damage

`Wormzer.as` installs `AOEDamageOnAttackOncePerTarget(100, opposingground|buildings,powerLevel)`. Each attack against a **different previous target** adds damageDealt*rank in radius100 with shared linear/min20% falloff; initial target is included in this extra area damage. Tracks only last target, so A→B→A triggers again. It is not once per unique victim for the entire battle. Current target attacks after first do not retrigger. Source strict timestamp>`rechargedAt` also applies, but recharge duration default0.

### C14 Teratorn / Ricochet

`Teratorn.as` fires normal magma projectile then `GlavesOnAttack` sets its remaining bounces=rank. `FIREBALL.Move:176` on impact decrements bounces, finds next building and halves projectile damage. `FindGlaiveTarget:269–327` searches targetable alive nonwall/nonmushroom/nondecoration/nonimmovable/nonenemy/nontrap buildings within100 projected pixels, chooses nearest; if none uses wall fallback. Excludes current target. If nearest is previous target, removes just that nearest candidate and chooses next. Up to1/2/3 extra hits at .5/.25/.125 damage. No creature-to-creature bounce and no bounce from a projectile whose `_targetBuilding` is null. Source adjusts distance for differing footprint heights; use current projection helper consistently.

### C12 D.A.V.E. / Rockets

`DAVERockets.onRegister` sets targetMode1 and range100+40*rank. `DAVE.rangedAttack` fires **two missile projectiles**, each with half ordinary damage, not two full-damage shots. Both building and creature targets. Initial spread random±10 pixels each axis; source maxSpeed10. `CreepBase:968–981` has a powered DAVE special selection of defending Eye-ra/IC5 within400 source pixels every30frames when not already creature-targeting. Ensure this is included or explicitly scoped if parity is claimed. Existing melee behavior remains when not powered.

## Clock and projectile details requiring an explicit host adaptation

The supplied active refitted source is not simply40Hz: `GLOBAL.as:365–373` sets `SIM_STEPS_PER_MS=0.072`, and loop1260–1301 ticks creatures/towers/projectiles at72steps/s. Comments describe old fractional-bank/frame-pacing loss. `MonsterBase:200,519–535` only ticks components every3 simulation steps, passing accumulated3. Thus DOT40ticks is approximately0.556s average; Blink ignores accumulated ticks and advances once per component call, ten moves over30simulationsteps after initiation (~0.417s). The verified v0.2.6 baseline already uses `SourceSimulationHz=72`, attack data derived from72, and `HealingSourceStep=1/72`. Preserve those established source clocks. The40Hz constants govern particular display/Bunker-door/retarget behavior; they are not a general combat or healing clock. Lab components and projectiles extend the existing72Hz source timing, without introducing a new mixed-clock policy.

`FIREBALL.Setup` acceleration=.5; rockets acceleration disabled. Move speed=maxSpeed*.5, heading updated every5projectileticks, moving target re-read each Tick; impact when remaining distance<=maxSpeed. DAVE maxSpeed10→5pixels/step. Teratorn building projectile maxSpeed6→3pixels/step, monster projectile10→5. Damage occurs at impact, not launch. Projectile impact checks health; cloak alone doesn't cancel already-fired shots. Native snapshots need stable projectile identities and actual positions/endpoints so player animation and damage agree. Full FIREBALL quirks such as pooled state reset must not be emulated as memory bugs.

## Original assets and UI

Already supplied ordinary assets:
- `server/public/assets/buildings/monsterlab/`: top.1.v2.png, damaged/destroyed variants, shadow variants; anim.1.png32frames54×48 offset(-28,-30); anim.2 andanim.3 fiveframes33×31 offsets(-66,26)/(32,26).
- `server/public/assets/buildingbuttons/116.jpg` and116.silhouette.jpg.
- Thirty exact Lab portraits: each ofC3,C4,C7,C8,C5,C9,C11,C13,C14,C12 has `popups/<ID>-LAB-50.jpg`,75.jpg,150.png. Existing normal-monster portraits must not substitute for these.
- Popup UI classes `MONSTERLABPOPUP_CLIP` and `MONSTERLABITEM_CLIP` reference existing SWF exported graphics; use source displaylists/art layers rather than arbitrary generic rectangles.
- Original English keys in `server/public/gamestage/assets/english.json`; source labels/names listed above. Names/descriptions may stay source-authentic while executable effect readouts should accurately reflect implemented rules with documented corrections.
- Original selected left list uses60pixel rows, ten source-ordered monsters, portrait/status area, level3progress display, Putty+time start controls, separate Shiny instant action, working progress/cancel/speedup controls.

Research building animation (`MONSTERLAB.TickFast:210–220`) while researchactive and not building/upgrading: AnimFrame every3 rendered frames at home/help/view with no attacking creeps; every10otherwise. It is not always-on idle animation. Native host may publish coarse researching/active state and animate locally while maintaining existing bandwidth budget.

## Required complete milestone and checks

A working Lab milestone needs: building discovery/placement/prerequisites/upgrades and Planner; all30rank rules, queue/cancel/instant/finish authority and save migration; bots building/researching through same commands; both attacker/defender owner-specific powers; centralized damage/death hooks; delayed missiles/ricochet; movement blink and cloak targetability; source art/animation/UI; strict private research/public battle snapshot boundaries. A research list without those effects is incomplete.

Meaningful tests should include each power unpowered/powered at ranks1–3, correct opposing sides, no friendly yard damage, source range boundaries, status stacking, first-poison DPS, same-vs-changed-target Wormzer, projectile impact delay and bounce decay/wallfallback, multiple simultaneous deaths with once-onlyacid, cloak acquisition/retention vs already-fired shots, movement restart/expiry, research damaged/offline progression, fullrefund/caps, instant Putty bypass but othergatesheld, stale/replayed confirmations, corrupted save atomicity, bots/territory defenders and all previously passing systems. Native actual Slate layout at sparse/short/highDPI viewports is separately required; portable helper execution cannot establish rendered UI or Windows build success.

## Bunker anti-air and retention detail

`BUILDING22.FindTargets:80–159` maintains separate nearest-three ground and air caches. Air scanning is enabled only if garrison contains powered DAVE or powered Eye-ra (or source InfernoIC5/IC7). `TickFast:348–365` prioritizes releasable powered DAVE, then powered Eye-ra for air threats, then Inferno types, otherwise chooses a normal ground defender. `GetTarget:166–185` prefers a random air-cache target for targetMode>0, otherwise ground. This is more precise than simply letting every defender attack flying units.

`CreepBase.findDefenseTargets:660–702` scans200range eligible units using its targetMode, but its old-target fallback checks only health and retains/intercepts that target. Thus a previously acquired Brain may still be chased by a defender even after cloak, while ordinary towers explicitly drop invisible targets before firing. Do not claim invisibility makes all existing hostile attacks vanish. Blink increments generic untargetable status; new acquisition respects it, but some original retained-target paths fail to recheck it. A consistent NXT target invalidation rule should be documented as a correction if it intentionally closes that source omission.
