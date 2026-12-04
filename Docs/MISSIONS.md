# Original home-yard Missions

This increment implements 54 original missions: 36 resource-reward missions, the two Town Hall monster rewards, twelve Locker unlock missions, and four Monster Juicer missions. Definitions, ordering, prerequisite IDs, rewards and localized text come from the supplied active `QUESTS.as`, with provenance retained in `Content/Data/missions-rules.json`. It does not enable the blocked C0/C1/C8 grants, social/platform missions, tutorial, Champion, Siege or Inferno missions, or invent achievement rewards.

## Completion and visibility

The host owns mission rules, statistics, readiness and claims. Source state1 means ready; state2 means collected. Readiness latches as soon as every rule is satisfied, independently of prerequisite visibility. A ready or pending mission appears only after every prerequisite is collected. Ready entries precede pending entries; each group follows source order. A completed building being damaged, upgraded or subsequently removed does not erase its recorded highest level.

Relevant original source paths are relative to `backyard-monsters-refitted/client/scripts`:

| Rule | Source |
| --- | --- |
| Highest completed building levels; no purchase/target-level credit | `BFOUNDATION.as:2451–2455,2908–2911,3187–3190` |
| Maximum statistics and latched readiness | `QUESTS.as:1599–1663` |
| Claimed-prerequisite visibility and ready-first ordering | `com/monsters/missions/UI_MISSIONMENU.as:322–399` |
| Unlocked species require completed Locker state | `QUESTS.Check`, `CREATURELOCKER.as:905–913` |
| Single collector record uses pre-transfer `min(stored,collectorCapacity)`, including zero accepted with full storage | `BRESOURCE.as:444–465` |
| Mushroom totals increase only after picking resolves; golden picks also count toward the total | `MUSHROOMS.as:226–229` |
| Juicer counts advance in `Prep`, when an owned monster commits to its journey | `BUILDING9.as:44–48`, `com/monsters/monsters/creeps/CreepBase.as:369–381` |

`singleclickbank` is the maximum individual attempt, never the sum of Collect All and never normal collector XP's accepted amount. `monstersblendedgoo` retains the source `ceil(current researched Goo cost × .7)` for each dispatched creature; this is a statistic, separate from the Juicer's actual level-dependent payout on arrival. A repeated rejected dispatch or a later arrival does not count another creature.

Completion evaluation runs only for dirty yards after relevant events, on migration, or on demand for a claim. Ordinary ticks do not scan all 54 rules for all rival yards. Rivals may collect one eligible mission on every seventh decision through the same quote and claim implementation; they wait instead of discarding a partially fitting creature reward.

## Claims, resources and monster rewards

`QUESTS.CollectB:1738–1824` permits a reward only from ready state1 and marks it collected once. Regular mission resources use `BASE.Fund(...,true)` and bypass normal storage capacity. The host therefore grants the entire original resource reward even above Silo capacity. Its existing 1,000,000,000-per-resource numeric safety ceiling remains a hard boundary: a transaction that would exceed it is rejected intact, with a reason. It is never silently truncated.

Mission XP is `ceil(nominalValue / 50)`. Nominal value includes all authored regular resource rewards and the **entire nominal** monster count times that species' current researched Goo cost. It does not use training multipliers, invasion multipliers, or only the monsters that fit. XP and RP remain independent.

Before a monster reward is claimed, the host quotes the nominal count, actual fitting count, lost count, effective level, Housing per creature, and XP. If some or all cannot fit, the UI requires a separate concrete confirmation explaining the permanent loss. Declining keeps the mission ready. This follows `QUESTS.CollectB:1759–1770`, `CollectSpecial:1911–1929`, and `HOUSING.HousingStore:92–130`, including the source behavior that a confirmed zero-fit reward is collected and grants full nominal XP.

The command is `missionClaim {id, token, acceptPartial}`. The token binds the account, mission state, prerequisite states, current monster level, fitting count, current Housing/usage and nominal XP. A changed quote rejects without changing wallet, army or claim state. Token comparison is an optimistic concurrency check using the existing host command model; it introduces no external identity, database, or cryptographic runtime dependency.

The native host additionally enforces the prerequisite eligibility that the source UI enforces, rather than trusting a client to hide an ineligible Collect button. Claims are unavailable while the owner invades or is being invaded. Ongoing construction, research and hatching do not themselves block claims. Every mutation is made to the authenticated owner's yard; the client cannot nominate another reward recipient.

## Locked reward species

Original Town Hall missions C15 and C16 can award C9 Bandito and C14 Project X before their normal Locker unlock. Source `CREATURES.GetProperty:45–47` gives an absent species level-one stats while keeping Locker state separate.

The optional saved mission extension records the **actual accepted count per claimed monster mission**. This proves ownership without changing `monsterLevels`. Such creatures can wander, deploy, enter eligible Bunkers, and travel to the Juicer at effective level1. They still cannot be trained or researched, and they do not satisfy an UNLOCK mission until the normal unlock finishes. An all-lost confirmation creates no usable gift proof.

Reload validates each grant against its authored count and claimed mission. For still-locked species, aggregate ready army, Bunker stock, active attacker deployments and pending Juicer journeys cannot exceed lifetime accepted grants. Living dispatched Bunker defenders are already included in Bunker stock and are not counted twice. This validates the retained host record; it does not reconstruct lost historical individual-monster records.

## Persistence and migration

Accounts and world data continue to use the existing Unreal `.sav` paths and SaveGame APIs. World schema5 gains an optional `missions` object with version1, `states`, `stats`, and accepted-monster `grants`. No account format or autosave schedule is replaced. Disconnects retain yard state in host memory under the existing save cadence.

Older saves without this extension derive only provable current completed building levels, normal unlocked species and already-persisted mushroom counts. They receive no invented past bank or Juicer records and no invented claims. Consequently, existing starter buildings can qualify for their original rewards once when Missions is introduced. Readiness and claims then persist across reload. Unknown mission/stat keys, malformed numbers, unsupported versions, impossible grants, invalid prerequisites, and unsupported ownership are rejected while the original save is retained by the existing loader.

Only the private owner summary contains `home.missions`. Public yard snapshots do not reveal another player's mission state. Runtime entries carry IDs, progress and authoritative claim quotes; original static text and art metadata are enriched locally. Missing source images and documented original-art substitutes are described in the mission-art provenance record.

## Validation limits

`Private/Tests/BYMMissionTests.cpp` exercises real initialization, saves, commands, timers, monster ownership, Bunker/Juicer paths and invasions. It covers migration and source gating, full and partial rewards, storage overflow, once-only XP, stale quotes, accepted monster proof, source counters and malformed state. Separate integration tests cover actual controller enrichment and native Missions widget entrypoints.

Consult the release validation reports for executed results. Offline execution of native test bodies uses explicit adapters; it is not Unreal Build Tool compilation, Unreal automation, GPU rendering, packaged host/client validation or a multiplayer soak test. This feature does not establish complete recreation of every original system.


Version 0.2.8 adds the original C51 Catapult construction mission: complete a level-1 Catapult for 20,000 Twigs. It retains original ordering and has no additional invented prerequisites. Its missing mission-specific icon uses the unchanged original `buildingthumbs/51.1.png`; the popup uses the supplied original `popups/building-catapult.png`.
