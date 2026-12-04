# Zafreeti support combat

C15 Zafreeti is now available through the existing Monster Locker, Hatcheries, Monster Academy and Flinger. It heals deployed allies during invasions and never follows the ordinary building-damage or retaliation path. The supplied source's blocked C16 Vorg remains unavailable; its negative-damage value is not enough to make it a supported playable species.

## Source rules implemented

References below are relative to the supplied `backyard-monsters-refitted/client/scripts` tree. These are the active classes, not the separate `creeps/rebalance` variants.

| Rule | Implemented behavior | Source evidence |
| --- | --- | --- |
| Unlock and research | Locker level 3; 6,192,000 Putty and 216,000 seconds; existing paid, saved research advances through five levels | `CREATURELOCKER.as:455–483`, existing `ACADEMY.as` progression |
| Health and housing | 8,000 HP and 200 housing at every level | `CREATURELOCKER.as:455–483` |
| Healing | 400 / 550 / 700 / 850 / 1,000 HP per projectile, capped at the recipient's maximum HP | `CREATURELOCKER.as:455–483`; `FIREBALL.as:142–159` |
| Eligible recipients | Living deployed allies; no enemy units, buildings, other Zafreeti, or other species marked `antiHeal` | `CreepBase.as:597–658`; source `antiHeal` catalog fields |
| Acquisition | Nearest wounded eligible ally within 600 original ground pixels; follow a healthy ally if none is wounded; retain an existing wounded ally when it leaves the scan | `CreepBase.findHealingTargets` |
| Healing range | 150 projected pixels, distinct from the ground-space acquisition radius; resume pursuit beyond squared range × 1.25 while healing | `CreepBase.as:1302–1372` |
| Retarget checks | Missing/dead targets immediately; full-health target on frame multiples of 100; nonattacking pursuit on multiples of 120 | `CreepBase.tickBHeal` |
| Pulse clock | Original 20-tick cooldown, checked before decrement: successful pulses are 21 source ticks apart while in range | `CreepBase.tickBHeal`; `GLOBAL.as:370` defines 72 simulation ticks/second |
| Flight | Original catalogued projected movement speed; source flyer altitude and bob phase; flyers pass over building obstacles | `CreepBase` constructor, `tickState`, and movement |
| Projectile | Active `Zafreeti.rangedAttack` launches a speed-25 healball; source acceleration factor 0.5 gives 12.5 pixels/tick, steering every fifth tick; healing occurs at impact | `creeps/Zafreeti.as:35`; `FIREBALL.as:92–159`; `FIREBALLS.as:85–90` |
| Withdrawal | After 800 unsuccessful target searches, return to the deployment point; no remaining objectives also triggers retreat | `CreepBase.findHealingTargets`; `MonsterBase.changeModeRetreat` |
| Bunker restriction | Zafreeti remains excluded from ordinary Bunker transfer | `MONSTERBUNKERPOPUP.as:48–73` |

The 800 value counts unsuccessful searches, not seconds. A completely unsupported healer searches every source tick, whereas a healer following a healthy ally checks less often. Damage and healing remain separate: healing does not gain ordinary attack, damage, fortification or loot multipliers.

Retreat is a living withdrawal, so it does not display a death splat or remain targetable after leaving. It does not refund a deployed monster into the ready army. In the source, `CreepBase.tickBDeathRun:1289` has a separate Map Room 3 data-unlink branch; the ordinary branch returns completion, and `CREATURES.Tick:93–106` removes the actor. `MonsterBase.dieFinish:1204` only emits the kill/splat event when health is zero. This implementation follows the existing ordinary deployed-army consumption model, not an unimplemented Map Room 3 persistent individual-monster roster.

## Host authority and compatibility

Healing targets, cooldowns, search budget, original deployment point, source phase and pending projectiles are host state inside the existing Unreal SaveGame world payload. Existing saves may omit these additive fields. Invalid allied identities, enemy targets, forged heal amounts, impossible timer values and invalid projectile motion are rejected when loading.

A dead recipient cannot be resurrected. A projectile already launched before its caster dies can still arrive. A resumed battle preserves pending projectiles and flying recipients' bob phases. Reserves can still be deployed after a healer withdraws; a withdrawn healer alone cannot prevent battle completion.

The host runs only healer logic and heal projectiles at the original 72 Hz inside the existing bounded combat step. Normal attackers, snapshots, the 60 FPS default and network cadence retain their established configuration. Troop identities are indexed once per combat step; source target scans happen only at their source retarget moments. Pending projectiles are save-only rather than a second replicated actor stream. Visual launch events use `monsterHeal`; `healImpact` carries the actual restored HP and does not cause another projectile or a damaging hit effect.

The original Zafreeti image has 32 directional poses in one row. It has no separate multi-frame attack animation to invent. Presentation uses those poses, original hover behavior and the prepared original healball effect.

## Validation and limits

`Private/Tests/BYMHealingTests.cpp` exercises the real simulation, invasion and deployment command paths. It covers original unlock/research, source pulse timing and level scaling, no instant healing, maximum-HP clamping, ally selection, anti-healer restrictions, separate scan/heal ranges, pursuit, projectile and moving-flyer save/reload, caster and recipient death, malformed saves, healer-only withdrawal, reserves, no army duplication, and ordinary/Stronghold defense exclusion after withdrawal.

The included offline harness executes native test bodies against explicit adapters; it is not an Unreal, UHT, UBT, packaged Windows, rendering, or multiplayer soak test. Native Editor and packaged-host testing remain necessary for those claims.

This is a focused implementation of ordinary C15 support combat, not a claim that every original system is complete. Source Champion healing has a separate ten-percent modifier and depends on a future playable Champion system. C16, special-event hostile-healer behavior and Map Room 3 individual-roster semantics are not enabled. The existing battle host step still quantizes non-healer movement; this change does not replace the entire combat engine with the Flash simulation. Initial source flyer phases use a stable per-troop hash instead of local random values so saves resume deterministically. A defensive bound of 2,000 simultaneous heal projectiles and a ten-second stale-projectile lifetime prevents unbounded retained effects.
