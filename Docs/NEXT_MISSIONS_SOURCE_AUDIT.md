# Historical planning audit — original missions

Prepared 2026-12-02 against the earlier v0.2.1.1 baseline. This is retained planning/source evidence. The coherent 53-mission subset described below is now implemented in 0.2.3; see MISSIONS.md and current VALIDATION.md. Tutorial, unsupported missions and achievement presentation remain separate work. The Juicer hook recommendation below has been corrected against the actual dispatch call chain.

All original paths below are relative to `work/original/backyard-monsters-refitted/`. All native paths are relative to `deliverable/BackyardMonstersNXT/`.

## Recommendation

Implement the ordinary home-yard Missions panel with **35 exact original resource-reward missions** covering completed construction/upgrades, mushroom picking, and single-collector banking. Their prerequisites and underlying actions already exist in v0.2.1.1. Use original descriptions, hints, names, ordering, resource rewards and dependency IDs. No invented daily tasks, RP rewards, login streaks or external identity integrations are needed.

For a larger coherent increment, implement the original monster reward claim/partial-claim flow, then add Town Hall missions C15/C16 and the 12 UC2–UC13 unlock missions. After the current Juicer release is validated, BL1–BL4 can join using its host-owned completed blending count. Avoid advertising the tutorial or full achievements UI as complete merely because mission counters exist.

Migration should evaluate provable present state (completed building levels, completed species unlocks, persisted mushroom counters). It must not invent past collector records, kills, wall construction, blending, or quest claims. Existing starters legitimately qualify for several source building missions, and each may be claimed only once when missions are introduced. This is a documented migration policy, not recovered historical data.

## Active source and trust boundary

- `client/scripts/QUESTS.as:42–134`: stat keys and five source category IDs: 0 Construction, 1 Monsters, 2 Attacking, 3 Good, 4 Evil.
- `QUESTS.as:137–1064`: 59 literal main-yard definitions. C0, C1, C8 have `block:true` and must stay unavailable; C8 is the stale 1,000-Shiny tutorial/store reward, not a valid new-player grant.
- `QUESTS.as:1065–1154`: 5 platform-conditional FAN/INVITE/Radio entries. `QUESTS.as:1155–1382`: 12 unlock records. `QUESTS.as:1383–1581`: 9 siege records. Maximum main list is 85 before filtering blocks/platform conditions; Inferno is a separate catalog.
- `QUESTS.as:1599–1663`: Check runs in build/home modes, preserves maximum stat values, requires every rule, skips blocked/group99 entries, and latches completion `1`. UNLOCK requires a Locker record that is no longer in unlocking state. It does not itself enforce `prereq`.
- `client/scripts/com/monsters/missions/UI_MISSIONMENU.as:322–399`: active list requires prerequisite **claimed state2**, sorts available completions first by source `order`, then pending entries. `QUESTSPOPUP` is the older grouped interface; do not confuse it with the normal active HUD.
- `QUESTS.as:1738–1758`: collection requires an existing ID whose state is exactly1; it cannot collect state2 again. `QUESTS.as:1816–1824`: marks2, grants XP, saves, rechecks. `CollectB` does not separately gate `prereq`; the native host should enforce the same eligible UI contract as a security adaptation, with that deviation documented.
- `server/src/controllers/base/save/baseSave.ts:289–290` copies quest objects into the account; `client/scripts/BASE.as:2623–2634,3219` serializes stat/achievement state and achieved IDs. Source checks are substantially client-driven. Port formulas, not the client-trusted authority boundary: host owns progress, rule evaluation, claimed state, rewards and persistence; clients send mission ID only (plus explicit partial-claim confirmation when appropriate).
- Use an optional versioned quest extension inside the existing authoritative world state. Do not change account storage or introduce an external quest/account service.

## Exact reward rules

1. Resource order is Twigs, Pebbles, Putty, Goo, Shiny. `QUESTS.as:1780–1799` applies each positive regular reward with `BASE.Fund(type, value, true)`.
2. **Quest regular resources bypass silo capacity.** `BASE.as:4485–4510` treats third argument `param3=true` as allowing the full sum above max storage. Do not reuse the capped normal collector transfer. Retain native hard numeric safety bounds separately.
3. Quest action XP is `ceil(nominalValue/50)`, where nominalValue is the full five-resource sum plus the current researched Goo cost for every nominal monster reward. `QUESTS.as:1796,1809,1817`. C0 has an extra100XP (`1818–1820`) but is blocked and excluded.
4. Quest XP is independent from RP. Achievements have no resource/XP reward in their source class. Do not invent any.
5. All 35 recommended missions have zero Shiny. FAN/INVITE rewards are50/25/45/65 Shiny but need external platform facts absent from this host-and-play game. `server/src/game-data/store/purchaseKeys.ts:25–30` and `services/base/updateCredits.ts:35–41` contain those reward keys; they are not a reason to recreate a third-party service.
6. Claim transitions and all wallet/army changes must be atomic in host memory; repeated/stale requests, snapshots and reloads cannot repeat rewards. Keep disconnected yards in memory under the established save cadence.

## Complete resource-only subset

`bNlvl` is highest completed level of building type N; `blvl` is highest completed level of any building. `mushroomspicked` includes golden picks, `goldmushroomspicked` is its golden subset. `singleclickbank` is the record from one eligible collector. Source lines below identify each literal mission ID.

Rewards are `[Twigs, Pebbles, Putty, Goo]`; all have0Shiny.

| ID / original name | Rule | Prior mission claimed | Reward | XP | QUESTS.as line |
|---|---|---|---|---:|---:|
| U1 — Next Level | blvl ≥ 2 | — | [4000, 4600, 500, 0] | 182 | 191 |
| T1 — Sniper Tower | b21lvl ≥ 1 | — | [2000, 2000, 0, 0] | 80 | 206 |
| CR3 — Home Sweet Home | b15lvl ≥ 1 | — | [2000, 2000, 2000, 2000] | 160 | 236 |
| C18 — Flinger | b5lvl ≥ 1 | — | [0, 0, 0, 1000] | 20 | 251 |
| C17 — Monster Maps | b11lvl ≥ 1 | — | [0, 0, 0, 1000] | 20 | 266 |
| CR2 — Start Hatching | b13lvl ≥ 1 | — | [1000, 1000, 0, 1000] | 60 | 296 |
| S1 — Storage Silo | b6lvl ≥ 1 | — | [2000, 2000, 1000, 1000] | 120 | 323 |
| M1 — Mushroom Soup | mushroomspicked ≥ 5 | — | [1000, 1000, 500, 500] | 60 | 338 |
| CR1 — Monster Locker | b8lvl ≥ 1 | C13 | [1000, 1000, 5000, 0] | 140 | 353 |
| C3 — Next Level II | b1lvl ≥ 2, b2lvl ≥ 2, b3lvl ≥ 2, b4lvl ≥ 2 | — | [8000, 8000, 8000, 8000] | 640 | 369 |
| C13 — Town Hall Level 2 | b14lvl ≥ 2 | — | [4000, 4000, 0, 500] | 170 | 389 |
| T2 — Cannon Tower | b20lvl ≥ 1 | — | [2000, 2000, 0, 0] | 80 | 404 |
| T3 — Tesla Tower | b25lvl ≥ 1 | — | [10000, 10000, 10000, 0] | 600 | 419 |
| C9 — Level 3 Twig Snapper | b1lvl ≥ 3 | — | [20000, 0, 0, 0] | 400 | 434 |
| C10 — Level 3 Pebble Shiner | b2lvl ≥ 3 | — | [0, 10000, 0, 0] | 200 | 449 |
| C11 — Level 3 Putty Squisher | b3lvl ≥ 3 | — | [0, 0, 2500, 0] | 50 | 464 |
| C12 — Level 3 Goo Factory | b4lvl ≥ 3 | — | [0, 0, 0, 2000] | 40 | 479 |
| S2 — Storage Silo Level 2 | b6lvl ≥ 2 | S1 | [4000, 4000, 2000, 2000] | 240 | 494 |
| C4 — Level 4 Twig Snapper | b1lvl ≥ 4 | C9 | [20000, 0, 0, 0] | 400 | 510 |
| M4 — Golden Mushroom Booty | goldmushroomspicked ≥ 5 | M1 | [1000, 1000, 500, 500] | 60 | 526 |
| C5 — Level 4 Pebble Shiner | b2lvl ≥ 4 | C10 | [0, 20000, 0, 0] | 400 | 542 |
| C6 — Level 4 Putty Squisher | b3lvl ≥ 4 | C11 | [0, 0, 10000, 0] | 200 | 558 |
| C7 — Level 4 Goo Factory | b4lvl ≥ 4 | C12 | [0, 0, 0, 10000] | 200 | 574 |
| C14 — Town Hall Level 3 | b14lvl ≥ 3 | C13 | [5000, 5000, 2500, 2500] | 300 | 590 |
| S3 — Storage Silo Level 3 | b6lvl ≥ 3 | S2 | [8000, 8000, 4000, 4000] | 480 | 606 |
| S4 — Storage Silo Level 4 | b6lvl ≥ 4 | S3 | [16000, 16000, 8000, 8000] | 960 | 640 |
| S5 — Storage Silo Level 5 | b6lvl ≥ 5 | S4 | [32000, 32000, 16000, 16000] | 1920 | 674 |
| M2 — Mushroom Pizza | mushroomspicked ≥ 100 | M1 | [5000, 5000, 5000, 5000] | 400 | 690 |
| M5 — Golden Mushroom Bling | goldmushroomspicked ≥ 20 | M4 | [5000, 5000, 5000, 5000] | 400 | 706 |
| M6 — Golden Mushroom Jackpot | goldmushroomspicked ≥ 50 | M5 | [50000, 50000, 50000, 50000] | 4000 | 722 |
| M3 — Mushroom Burger | mushroomspicked ≥ 200 | M2 | [10000, 10000, 20000, 20000] | 1200 | 738 |
| BK1 — Resource Gatherer | singleclickbank ≥ 1000 | — | [1000, 1000, 1000, 1000] | 80 | 817 |
| BK2 — Resource Collector | singleclickbank ≥ 20000 | BK1 | [2000, 2000, 2000, 2000] | 160 | 832 |
| BK3 — Resource Trader | singleclickbank ≥ 100000 | BK2 | [10000, 10000, 10000, 10000] | 800 | 848 |
| BK4 — Resource Mogul | singleclickbank ≥ 500000 | BK3 | [50000, 50000, 50000, 50000] | 4000 | 864 |

## Tracking and current integration hooks

| Source fact | Exact source rule | Native insertion point / migration |
|---|---|---|
| Building level | `BFOUNDATION.as:2451–2455` and `2908–2911` record `blvl`, `b<type>lvl`, and `brlvl` for resource buildings on completed upgrade/construction. `3187–3190` reconstructs attained completed levels during load. Counters are maxima, not sums. | `BYMSimulation.cpp:1220` CompleteBuildingWork after committing level; NewYard/LoadSave can derive provable completed levels. Never use TargetLevel/unfinished purchase, and never lower after damage/recycle. |
| Mushroom totals | `MUSHROOMS.as:226–229` increments total on resolved pick and golden subset when golden. | Existing `BYMSimulationEconomy.inl:320–335` AdvanceEconomy already maintains and persists MushroomsPicked/GoldenMushroomsPicked at completed picking. Reuse these; no parallel inconsistent count. |
| Single collector record | `BRESOURCE.as:444–465` sets attempted=`min(stored, own collectorCapacity)` and, if >0, updates maximum after Bank. This record can advance even when a full wallet accepts0. It is not sum of Collect All and not accepted amount. | `BYMSimulation.cpp:2604` collect loop: capture bounded pre-bank stored amount for each eligible collector. Keep existing accepted amount for XP unchanged. Migration cannot infer historical maximum; start0. |
| Unlock completion | `CREATURELOCKER.as:905–913` changes Locker state to2; quest `UNLOCK` excludes in-progress state1. | `BYMSimulation.cpp:1268–1269` completed MonsterUnlock, and existing MonsterLevels at load. Do not mark a started job unlocked. |
| Juicer count (next release) | `BUILDING9.as:40–48` updates quest blended totals and achievements. | Hook the committed owned-creature conversion dispatch: source BUILDING9.Prep updates these counters before the walk/arrival payout. Do not increment again at arrival or during preview. New source counters are saved once; unknown past history is not invented. |
| Kills / First Blood | `MonsterBase.as:1203–1209` increments the client's global kills on a zero-health monster death; `TUTORIAL.as:458–460` explicitly completes D1 after scripted tutorial attack. | Do not reinterpret as PvP wins or buildings destroyed. Attribution across attacker, defender, Bunker units and tutorial needs a separate source-fidelity decision before exposing D1. |

Claim readiness should latch once satisfied, matching state1 even if later buildings are removed. Display source prerequisite chains without artificially requiring a new event after the prerequisite claim; the source allows a later mission to be already complete and appear as soon as its predecessor is collected.

Mushroom counts are already durable. Source `BASE.getStatsSaveData` saves mp/mg/mob/mobg but does not save singleclickbank or kills in this routine (`BASE.as:2623–2634`). Preserving a native bank high-water record across sessions is a sensible explicit persistence adaptation; do not claim it was reconstructed from legacy saves.

## Monster reward extension (implement the whole claim behavior)

- C15: Town Hall4, prerequisite **C14**,20C9; source `QUESTS.as:621–636`.
- C16: Town Hall5, prerequisite **C14**,5C14; source `QUESTS.as:655–670`. Do not silently change prerequisite toC15 just because that appears more sequential.
- All UC records require their species unlocked and have only monster rewards. Original amount vector `QUESTS.as:1155`: C2=10,C3=10,C4=10,C5=2,C6=15,C7=15,C8=15,C9=20,C10=20,C11=5,C12=2,C13=5.

| Mission | Species / quantity | Prerequisite | Source order |
|---|---|---|---:|
| UC2 | C2 ×10 | CR1 |20|
| UC3 | C3 ×10 | UC2 |21|
| UC4 | C4 ×10 | UC3 |22|
| UC5 | C5 ×2 | C14 |39|
| UC6 | C6 ×15 | UC5 |40|
| UC7 | C7 ×15 | UC6 |41|
| UC8 | C8 ×15 | UC7 |42|
| UC9 | C9 ×20 | C15 |47|
| UC10 | C10 ×20 | UC9 |48|
| UC11 | C11 ×5 | UC10 |49|
| UC13 | C13 ×5 | UC11 |55|
| UC12 | C12 ×2 | UC13 |56|

`QUESTS.as:1759–1770` checks housing for the entire reward. If space is insufficient, it displays a specific full/partial-housing confirmation and calls CollectSpecial only after confirmation. `HOUSING.as:92–130` rejects each creature that no longer fits. `CollectSpecial`, `QUESTS.as:1911–1929`, still iterates the nominal quantity, marks claimed, and awards XP using the entire nominal researched Goo value, even if some/all creatures could not be housed. Faithful UX must explain the loss and require a concrete confirmation; silently discarding rewards is not equivalent. Claim must use server-side current species stats/housing, and keep state1 untouched when the user declines. C15/C16 can grant species not yet normally unlocked, so integrate existing owned-species compatibility deliberately rather than inventing Locker unlocks.

With source partial-claim semantics implemented, 35resource +2TownHall +12unlock =49 coherent missions. A validated Juicer then supports BL1–BL4 as four more: counts10/100/1000/5000, rewards `[0,0,1000,1000]`, `[0,0,10000,10000]`, `[0,0,100000,100000]`, `[0,0,1000000,1000000]`; XP40/400/4000/40000; chain BL1→BL2→BL3→BL4 (`QUESTS.as:752–813`).

## UI and original artwork

The normal non-viximo client creates UI_MISSIONMENU in `com/monsters/ui/UI_BOTTOM.as:30–43`. Retain the source active compact mission list and detail popup rather than inventing a generic task board. The original Quests button can also expose the older grouped popup, but it is not the same layout.

- `com/monsters/missions/UI_MISSIONMENU.as`: width380, height208; rows32high with2px padding; default4visible slots, 10pending entries, plus1pinned priority (`34–51`). Ready entries precede pending; claimed disappear; visibility is disabled away from home or while Map Room is open (`260–286`). It has minimized/open/maximized states and an alert count, not arbitrary mission tabs.
- `MISSIONS_ITEM.as:11–69`: row340×32, source quest icon, bold original name, shortened description, ready check state; image loads from `missionicon/<questicon>`.
- `MISSIONS_INFO.as:36–155`: original description/hint, popup illustration from `popups/<questimage>`, five-resource or monster reward display, Collect button disabled unless ready. Original localized strings come from `server/public/gamestage/assets/english.json` and `KEYS.as` substitutions; preserve `#mushroomspicked#`, `#goldmushroomspicked#`, monster-name variables and original hints.
- Source archive is `client/scripts/_assets/assets.swf`; its parsed registration data is already available locally in `work/ui-swf-data.json` with parser `work/inspect_swf_ui.py`.

| Embedded symbol | SWF symbol ID | Relevant children / geometry |
|---|---:|---|
| UI_MISSIONMENU_CLIP |1948|frame1943, footer1947; dynamic layout controlled by UI_MISSIONMENU|
| UI_MISSIONS_ITEM_CLIP |2577|bg2571; name at42,2; description42,15.5; image registration0,0;5source frames|
| MISSIONS_INFO_CLIP |2850|frame2 at−170,−205 scaled.4473724×.7884521 (about340×410); illustration at−74,−137; resources sprite2039 across−146,−86.5,−27.5,31,89.95 atY96; Collect at44,150|
| QUESTSPOPUP_CLIP |525|older grouped popup, not active mission dock|
| QUESTITEM / QUESTGROUP / QUESTINFO |2017 /2022 /2041|older popup three-state rows, categories and info pane|
| TUTORIALPOPUPMC_CLIP / TUTORIALARROWMC_CLIP |1219 /1173|tutorial bubble/button/arrow assets, not a completed tutorial implementation|

Native widgets should use exact exported source shapes/placements with live text and interaction. No generated illustration is required. However many named bitmap assets are genuinely missing from this supplied source, so exact parity cannot be asserted merely by copying filenames. The existing target SourceAssets has the same gaps. For an unavailable icon, an explicitly documented thumbnail of its available original popup/building/monster art is possible; do not label it the missing original icon or silently show a broken slot. Preserve available originals exactly, and record any fallback in provenance.

### Missing named art for the recommended35missions

**missionicon** — missing exact files (duplicate usages grouped):

| Exact requested filename | Missions |
|---|---|
| icon_hatchery.png | CR2 |
| icon_storage.png | S1, S2, S3, S4, S5 |
| icon_mushroomsoup.png | M1 |
| icon_monsterlocker.png | CR1 |
| icon_nextlevel.png | C3 |
| icon_TH-L2.png | C13 |
| icon_cannon.png | T2 |
| icon_tesla.png | T3 |
| icon_B1-L3.png | C9, C4 |
| icon_B2-L3.png | C10, C5 |
| icon_B3-L3.png | C11, C6 |
| icon_B4-L3.png | C12, C7 |
| icon_mushroombooty.png | M4 |
| icon_TH-L3.png | C14 |
| icon_mushroompizza.png | M2 |
| icon_mushroombling.png | M5 |
| icon_slotmachine.png | M6 |
| icon_burger.png | M3 |
| icon_gatherer.png | BK1 |
| icon_trenchcoat.png | BK2 |
| icon_wallstreet.png | BK3 |

**popups** — missing exact files (duplicate usages grouped):

| Exact requested filename | Missions |
|---|---|
| building-sniper.png | T1 |
| building-cannon.v2.png | T2 |
| building-tesla.png | T3 |
| building-twig-L3.png | C9, C4 |
| building-pebbles-L3.v2.png | C10, C5 |
| building-putty-L3.v2.png | C11 |
| building-goo-L3.v2.png | C12 |
| mushroombooty.png | M4 |
| building-putty-L3.png | C6 |
| building-goo-L3.png | C7 |
| building-townhall-L3.v4.png | C14 |
| mushroompizza.png | M2 |

Available examples include missionicon/cat_construction.png, icon_sniper.png, icon_housing.png, icon_flinger.png, icon_maproom.png and icon_mogul.png; popups/nextlevel.v2.png, nextlevel2.v2.png, building-housing.png, building-hatchery.png, building-storage.v2.png, building-monsterlocker.v2.png, mushroomsoup.png, mushroombling.png, slotmachine.png, burger.png, gatherer.v2.png, trenchcoat.v2.png, wallstreet.v2.png, mogul.v2.png. Source alternatives such as building-cannon.png exist but must be documented as an alternative to the absent building-cannon.v2.png.

## Achievements: source facts, not an authored reward screen

`ACHIEVEMENTS.as:12–51` defines stats and23indexed records (0placeholder and9hugerage are blocked); `93–144` checks maxima and latches completed IDs; `148–166` reports IDs/exports `{s,c}`. There is no resource/XP award, no achievement title/description table, and no achievement presentation class connected to these checks in the inspected client. `BASE.as:3219` sends achieved IDs separately. The supplied server has sample saved achievement objects but no independently authored achievement reward/UI implementation found. A new named achievement screen or rewards would need to be explicitly identified as an NXT adaptation.

| ID | Exact rule | Current source-backed viability |
|---:|---|---|
|1,2,3,22|Town Hall levels2,5,8,10|Completed native building levels; source BUILDING14.as137,151,177|
|4|Any one champion upgraded|Champions absent; defer|
|5|All three champions upgraded|Champions absent; defer|
|6|map2=1|Specifically source Map Room2 switch/upgrade; do not conflate MR3 participation|
|7|wmoutpost=1|Source wild-monster outpost takeover; requires explicit mapping to native site semantics|
|8|playeroutpost≥5|Lifetime captured player outposts; do not substitute current territory count|
|9|hugerage=1|Blocked in source|
|10|wm2hall=1|Original tribe2 Town Hall route; do not substitute any PvP Town Hall|
|11|monstersblended≥5000|After real Juicer counter exists; no invented reward|
|12|blocksbuilt≥200|BUILDING17.Constructed increments once; historical count cannot be derived exactly from present walls|
|13|starterkit=1|Source prefab/store starter kit, not this project's seeded starting yard|
|14|alliance=1|Alliance system absent; defer|
|15|stockpile=1|All four wallet balances **strictly greater than25,000,000 at once**, BASE.as4734–4735|
|16|heavytraps≥8|BUILDING117.Constructed, not ordinary traps; defer unsupported item|
|17|unlock_monster=1|Any completed species unlock beyond default C1; CREATURELOCKER.as67–87,905–911|
|18,19|DESCENT_LEVEL1/max|Inferno Descent absent; defer|
|20|UNDERHALL_LEVEL5|Inferno absent; defer|
|21|INFERNO_QUESTS_COMPLETED10|Inferno missions absent; defer|

Source bug to avoid cargo-culting: ACHIEVEMENTS declares lowercase string constants (`descentLevel`, `underhallLevel`, `infernoQuestsCompleted`) while stats/rules use uppercase key names. Check only updates known `_stats` keys; blindly copying this mismatch leaves these checks broken. Those systems are not in the immediate subset anyway.

## Tutorial is a separate substantial port

`TUTORIAL.as:22` sets endstage205; `88–89` defines hasFinished. It is not a generic checklist. The active flow skips old stages2–30 (`154–164`), starts with fullscreen welcome, then scripted Sniper construction/speedup, an authored incoming attack, housing/free monsters, Flinger/Map Room, tutorial invasion, Hatchery, Goo and shield instructions. `Process:106–151` also rewrites stages on reload according to source state.

- `TUTORIAL.as:380–437`: exact building/menu gates and source-free resource top-ups to afford Sniper; stage37 uses one free speedup.
- `TUTORIAL.as:448–460`: TutorialAttack then repairs and force-completes First Blood D1; do not replace this with an arbitrary normal player raid.
- `CUSTOMATTACKS.as:79–108`: five authored C2 spawn groups (1,2,2,1,2) with fixed source offsets, all tutorial creeps forced to1HP; source attack flags and camera sequencing.
- `TUTORIAL.as:890–907`: original tutorial tribe1 completion; rest of flow tightly references specific UI and yard objects.
- `BRESOURCE.as:453–457`: tutorial stage<200 receives one XP peraccepted harvestedresource, post-tutorial ceilhalf. Native currently uses post-tutorial rules; enabling tutorial means implementing this timing distinction too.
- User-requested one-hour invasion shield overrides original tutorial/source damage-protection explanations; text would need a documented NXT adaptation.
- Existing NXT seeded working yards, user-selected resources, real rival players/bots and nonbrowser fullscreen controls do not directly match original first-session assumptions. A faithful tutorial requires its own isolated scenario/state machine and migration behavior. Do not mark existing users tutorial-complete by auto-claiming blocked C0/C1/C8.

## Deferred mission IDs and why

- C0/C1/C8 blocked; no free1000Shiny or stale onboarding grants.
- C51 needs Catapult; EM1 needs Radio/external email mechanics.
- D1 needs precise defensive/tutorial kill attribution; source generic MonsterBase death event is not a win counter.
- WM1–WM4 refer to original tribe histories/IDs and Town Hall victory paths; MR3 wild sites are not automatically equivalent (`com/monsters/ai/WMBASE.as:217–232`).
- HG1–HG3/UG1–UG3 require Champions.
- GA1–GA3 require accepted gifts/social transport.
- FAN/INVITE1/5/10 require unavailable platform facts; no external signup/service should be added.
- Siege missions require their real build/upgrade/inventory systems; Inferno has a separate catalog.

## Validation to require for a later mission implementation

1. Catalog extraction preserves exact IDs, order, rules, chains, rewards, block flags, original text and provenance; assert all selected prerequisite IDs are included and all named asset gaps are explicit.
2. Existing completed structures and mushroom counts migrate deterministically; missing historical counters begin0; unknown/malformed/duplicate mission state is rejected without resetting valid state or losing rewards.
3. Construction/upgrade completion, cancellation, damage, speedup, recycle, unlock and offline catch-up never manufacture repeated mission events. Once ready remains ready.
4. Percollector banking tests: full storage, partial storage, two collectors, Collect All, owncapacity clamp; mission record uses pretransferattempt, collector XP still acceptedamount.
5. Claim tests: locked, ready, claimed, stale prerequisite, invalid ID, duplicate request, remote-other-yard request, battle context, overflow boundary, save/reload, host-only rewards. Quest resources above silo capacity persist correctly.
6. Creature tests if included: exact nominal count, researched Goo XP, enough housing, partial/no room confirmation, declined confirmation, capacity changes before confirm, source discard semantics, claimedonce.
7. Source panel ready/pending ordering, chain visibility, clipped/long localizations, missing-art fallback, keyboard/mouse, scrolling, small-screen/DPI, remote refresh and source Collect feedback.
8. Native UE5.8 compile/cook, actual host-client runtime, UI comparison and persistence tests remain necessary; an offline parser or method harness does not establish visual or multiplayer parity.
