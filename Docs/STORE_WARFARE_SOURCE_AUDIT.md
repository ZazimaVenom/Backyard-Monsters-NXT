# v0.3.5 Store, combat boosts and research speedups: source audit

This update follows the supplied `backyard-monsters-refitted` ordinary overworld main-yard branch, not an asserted launch-era economy. The source's active Map Room 3 Store grouping is authoritative. The preparation tools read literals and selected expressions without executing ActionScript or TypeScript. Exact source copies and their SHA-256 hashes are retained under `Plugins/BackyardMMO/Content/Data/Original/Store/`.

## Products and original artwork

The fourth original Store tab uses the localization key `str_protection`, whose English value is **Combat**. Sharper Tools belongs to **Construction**, not Speed-Ups. Prices below are Shiny. The original Flash `store_icon_CLIP` symbol is 476; all listed icons are its depth-2 middle layer. Native UI supplies the surrounding card.

| Code | Active localized name | Price | Actual duration | Original frame | Original shape |
| --- | --- | ---: | --- | ---: | ---: |
| PRO1 | Daily Protection | 32 | 24 hours | 26 | 411 |
| PRO2 | Weekly Protection | 250 | 7 days | 27 | 413 |
| PRO3 | Ultimate Protection | 1,100 | 28 days | 28 | 415 |
| MOD | Monster Dust | 500 | **23 hours 30 minutes** | 34 | 427 |
| MDOD | Beast Mode | 500 | 24 hours | 38 | 435 |
| MSOD | Hyper Speed | 500 | 24 hours | 37 | 433 |
| TOD | Tower Overdrive | 600 | 24 hours | 33 | 425 |
| BST | Sharper Tools | 225 | 7 days | 1 | 366 |

All eight icons already exist in `SourceAssets/source_client/shapes/`. BST, POD and FIX genuinely share original shape 366; inventing different icons would be inaccurate. The combined catalog contains 25 products using 23 original 71 × 71 product images. This update does not modify or replace any SourceAssets file.

`STORE.as:206` supplies the active MR3 ordering: PRO1, PRO2, PRO3, MOD, MDOD, MSOD, TOD. `CLOD` is absent from that active Store group; `EXH` appears only in the non-MR3 alternative. Neither is newly exposed. Inferno products, event rewards, inventory coupons, subscriptions and promotional offers are not implied by this update.

## Duration conflict: Monster Dust

There are three different values in the supplied source:

- `server/src/game-data/store/storeItems.ts` sets MOD `du` to **84600 seconds**, but its old catalog description says **1 hour**.
- The description actually selected by `STORE.as:1588–1589`, `str_code_mod_body`, says **24 hours**.
- `STORE.Data` at lines 86–95 accepts the server item table; purchase handling at lines 2175–2187 uses `now + du` without a MOD duration override. The server `purchaseHandler.ts` likewise uses `currentTime + storeItem.du`.

NXT preserves the actual 84600-second timer and displays **23 hours 30 minutes**. It does not silently change the effect to either one hour or one day. Both original conflicting descriptions are retained as `sourceDescription` and `sourceCatalogDescription`, and `durationTextCorrection` records this correction. Extraction deliberately fails if this conflict changes, requiring a fresh audit.

## Combat effects

`MonsterBase.updateBuffs` at lines 798–860 applies the defender's own timers to friendly monsters and the attacker's timers to attacking monsters. Distinct buffs combine; modifier-presence checks prevent the same modifier from being added repeatedly.

| Product | Original rule | Retained source |
| --- | --- | --- |
| Monster Dust | Damage × 1.25 | `MonsterDust.as`: `MultiplicationPropertyModifier(1.25)` |
| Beast Mode | Remaining damage after existing armor × 0.7 | `BeastMode.as` and `ArmorPropertyModifier.as` |
| Hyper Speed | Movement × 1.5 and attack delay ÷ 1.5 | `HyperSpeed.as`: multiplication and division modifiers |
| Tower Overdrive | Tower damage × 1.25 | `BUILDING20/21/23/25/115/118.as`, `SpurtzCannon.as` |

Beast Mode compounds damage reduction with existing armor: `1 - (1 - armor) * (1 - 0.3)`. Multiplying the armor value itself would incorrectly weaken protection. `BUILDINGINFO.as:57` explicitly excludes building type **22, the Monster Bunker**, from Tower Overdrive; type 22 is not the Laser Tower. The existing catalog types with explicit source Tower Overdrive damage branches are 20, 21, 23, 25, 115, 118, 129, 130, 132, 136 and 137 (Black Spurtz inherits Spurtz). The native effect helper excludes the two Bunker types, traps and Map Room cores: 22, 24, 117, 128, 138, 139 and 140. This enumerates boost eligibility for existing catalog entries, not completion of every specialist tower mechanism.

The source monster glow colors are MOD `13421568` (`0xCCCC00`), MDOD `255` (`0x0000FF`) and MSOD `16711680` (`0xFF0000`). The source ORs active colors and uses glow blur 7 × 7, strength 6, quality 1. These original constants are retained as presentation provenance; native sprite presentation is an Unreal implementation, not Flash filter execution.

Timed effects use absolute server timestamps and one active purchase per code. NXT treats `expiresAt <= now` as expired consistently. Some source paths use `>= now` for the final equality instant while purchase cleanup uses `< now`; that boundary inconsistency is normalized rather than allowing an extra tick of a finished effect. The source update removes glow when timers expire but does not explicitly remove already-added property modifiers. NXT recomputes effective modifiers from current server timers, preventing permanent expired boosts. An attack already in cooldown retains its scheduled cooldown; expiry affects the next attack, rather than retroactively changing a shot already fired. The inherited monster modifiers also cover champions and the signed healing damage of Zafreeti.

## Protection stacking and attacking

`server/src/controllers/base/save/handlers/purchaseHandler.ts:45–49` extends protection from `max(existingExpiry, now)` by the purchased duration. The individual product's expiry is separately `now + duration`; it is not the accumulated shield deadline. Different protection products can extend the same shield. The normal original Store purchase quantity/price handling prevents another copy of the same product while its purchase remains active.

All three active descriptions explicitly warn that attacking anyone removes protection. NXT's authoritative hostile-action path clears the shield and associated protection purchases. Expired product timestamps remain valid history but no longer block repurchasing or provide an effect. These rules prevent stale source product records from permanently marking a product sold out; the client does not control shielding. The existing NXT maximum persisted shield horizon of 31,536,000 seconds remains the stack ceiling. Protection does not suppress the game's established one-hour post-invasion shield rule.

The preparation annotation `protectionRules.serverBoundaryAdaptation` describes expired records as removed at equality. This means removal from active-effect and purchase-blocking eligibility, not zeroing the persisted timestamp: the host retains that timestamp for fresh quotes and replay checks. Only the hostile shield-break path explicitly clears the three protection purchase timestamps.

## Sharper Tools and yellow hats

The active text emphasizes upgrades, but actual source behavior includes three newly started job types:

- Construction: `BFOUNDATION.as:1672–1676` subtracts 20% when the job starts.
- Upgrades: `STORE.ProcessPurchases:2513–2518` sets `GLOBAL._buildTime` to 0.8; `BFOUNDATION.as:2297` uses it for the new upgrade countdown.
- Fortification: `BFOUNDATION.as:2197` applies the same multiplier to the new fortification countdown.

The current native game starts construction and upgrade jobs, so those two paths receive BST. Per-building fortification jobs are not implemented; the original fortification multiplier is recorded as source evidence, not advertised as a newly playable job. Capturing surrounding MR3 fortification sites is a different existing mechanic.

Already-running jobs are not shortened by buying BST. Repair, research, monster production and mushroom clearing are not covered by this building-work multiplier. NXT preserves source rounding for boosted jobs: truncate positive original seconds × 0.8 to integer seconds, then apply the host construction-time multiplier and the established one-second native minimum. Unboosted jobs retain the existing host timing path. Thus a source seven-second job receives a five-second boosted base duration before applying the host rate. The empty BST block in `QUEUE.as` does not negate the head start: the reduction already happened when the work was created.

The retained `monsters/worker.png` is 810 × 54 with 30 direction columns of 27 × 27 pixels. Row 0 is normal and row 1 has yellow hats. `SPRITES.as:130–141` selects a direction and then the correct row. These are directional poses, not 30 temporal animation frames. The catalog already contains `worker.animations.boosted` for row 1.

The original worker HUD is also preserved: `UI_WORKERS.as:177–181` selects inner icon frame 2 while BST is present. SWF symbol `SWC_ALL_fla.workerIcon_433` (133) contains normal shape **130** at frame 1 and yellow-hat shape **132** at frame 2, both at depth 1. They are existing `source_client/shapes/130.png` and `132.png`. Hashes and frame mapping are in `builderBoostRules.workerArt`.

## Locker and Academy speedups

Selected-building SP1–SP4 speedups preserve the original priority: repair, construction, upgrade, fortification, then the selected Monster Locker unlock (building 8) or Monster Academy research (building 26). The source job deadline is converted to integer remaining seconds for quoting; research deadlines therefore use floor for positive remaining time. Existing native building-countdown rounding remains separate.

SP1 finishes jobs within the five-minute free threshold; SP2 costs 20 Shiny and removes one hour; SP3 costs 40 and removes two hours; SP4 quotes the existing `GetTimeCost` curve. Ordinary paid SP2/SP3 purchases require at least their full reduction duration. The source has a separate inventory-coupon exception; no new coupon inventory is represented as implemented here.

`STORE.as:2107–2127` reduces the actual research deadline. Locker finishing is scheduled at `now`; Academy Finish Now or a reduction past the deadline is scheduled at **now + 1 second**. This one-second Academy behavior is intentional source parity, not a failed purchase. Research continues while its building is damaged, repairing or undergoing work, as the deadline-driven `ACADEMY.Tick` and `CREATURELOCKER.Tick` show. Buying a speedup grants no additional XP. Timers and debits stay authoritative on the hosted server.

## Data contract and validation

`products` appends the eight rows above without changing the 17 existing product rows. New kinds are `protection`, `combat` and `tools`; effect types are `monsterDamage`, `monsterDefense`, `monsterSpeed`, `towerDamage` and `builderBoost`. Every timed row has original price, actual duration, localized name, texture, category, order and source icon mapping. Numeric `multiplier` is 1.25, 0.7, 1.5, 1.25 and 0.8 respectively; MDOD also exposes `damageTakenMultiplier`, BST `durationMultiplier`.

`protectionRules`, `combatBoostRules`, `builderBoostRules` and `speedupRules.researchJobs` record the audited semantics. `prepare_store_rules.py` regenerates these fields from the retained source; `prepare_store_warfare.py` is a nonexecuting helper. Tests verify price/duration/localization, source expression drift, excluded products, exact SWF frame labels, original image hashes and worker atlas selection. Existing resource, production, repair, worker and mushroom tests remain in place.

These preparation tests are not a UE 5.8 compilation or a rendered-game test. Native build, host/client play and visual acceptance require the Unreal toolchain and a running game.
