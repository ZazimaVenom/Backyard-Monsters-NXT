# Original General Store resource bundles and Hatchery Overdrive

**v0.3.5 extension:** protection, four combat boosts, Sharper Tools and selected Locker/Academy speedups are now included. See `STORE_WARFARE_SOURCE_AUDIT.md`, `MONSTER_SPEEDUPS_SOURCE_AUDIT.md` and `RELEASE_0_3_5.md`. The earlier resource/Hatchery rules below remain in effect.

This update implements the main-yard BR11–BR43 resource purchases and HOD/HOD2/HOD3 purchases in the existing native General Store. The host charges and applies every purchase; the client displays and confirms the current offer. The source catalog/art remains in the project. The construction catalog and its page sizing are separate from this General Store addition.

## Source rules

The supplied original `client/scripts/STORE.as` defines bundle quantities, availability, pricing, experience, purchase handling and expiry priority. `server/src/game-data/store/storeItems.ts` supplies product names, descriptions, artwork and the three overdrive prices/durations. `BUILDING13.as` supplies incubation eligibility and accelerated countdown behavior. `BUILDING16.as` preserves the Control Center's unboosted Finish Now pricing.

| Product family | Quantity/effect | Shiny price | Availability |
| --- | --- | --- | --- |
| BR11 / BR21 / BR31 / BR41 | 10% of capacity for Twigs / Pebbles / Putty / Goo | `ceil(pow(sqrt(raw quantity / 2), .75))` | Current balance plus raw bundle must be **strictly below** capacity |
| BR12 / BR22 / BR32 / BR42 | 50% of capacity | Same formula | Same strict room check |
| BR13 / BR23 / BR33 / BR43 | Fill missing storage | Same formula | At least one missing resource unit |
| HOD | Hatchery Overdrive Stage 1, 4× incubation for one hour | 30 | Completed Hatchery; this stage not already active |
| HOD2 | Hatchery Overdrive Stage 2, 6× incubation for one hour | 50 | Same gate for its own stage |
| HOD3 | Hatchery Overdrive Stage 3, 10× incubation for one hour | 100 | Same gate for its own stage |

Bundle funding receives `ceil(raw quantity)` and clamps to available room. Experience is independently `ceil(raw quantity * .3)`, before rounding the funded quantity. All products keep the existing General Store and battle access gates, wallet limits and host resource capacity calculation. This project already incorporates map storage and packing into that capacity. Products are for the existing main-yard store; they do not add Inferno or outpost shop interfaces.

Different overdrive stages may coexist. The strongest active stage applies; effects do not multiply. Each expires one hour after its own purchase, including while another stage is stronger, the owner is offline, a Hatchery is damaged/upgrading, housing is full, or the host is stopped. Expiry returns to the next strongest remaining stage. Repurchasing an active stage cannot extend its timer. A completed but damaged/upgrading Hatchery permits purchase, matching source ownership checks, while the existing incubation pause rules still apply.

## Host simulation and persistence

Incubation state continues to store remaining **base work seconds**. The simulation divides elapsed wall time at every active boost expiry, repair eligibility transition, construction completion and existing job boundary. It applies the current overdrive rate only to eligible Hatchery work. Existing active monsters, following queue entries, independent Hatcheries and Control Center dispatch all use this path. Production collectors, repairs, construction, research and unlocking retain their own clocks.

The native display adds `wallRemaining` and computes active `readyAt` from known future expiry transitions. Existing `remaining` and `duration` fields retain base work units for consistent progress, cancellation and Control Center Finish Now calculations. Readiness is an estimate while eligible; paused incubators expose no promised `readyAt`, and housing capacity can still delay output.

Existing world schema 5 and economy extension version 1 remain readable. Each economy may now contain optional `storePurchases` with version 1, an integer `revision`, and three absolute `overdriveExpires` values. Old saves default to revision zero and no active boosts. Malformed new fields fail validation without replacing the original save. The host's existing UTC clock, bounded offline catch-up and clock-rollback behavior are retained. Expiry is not converted to a fresh duration on restart.

Account storage remains the existing server-owned Unreal `.sav` implementation. This change introduces no account format, external service, database, or authentication dependency. The existing world snapshot persistence path remains in use.

## Confirmation and replay handling

New products remain on `shopBuy`; existing BEW/ENL/BIP purchases retain their original tier contract. New offers expose a yard purchase revision. An overdrive confirmation includes `code`, `revision`, and `maxPrice`. A resource confirmation also includes `maxQuantity` and `capacity`. The host identifies the authenticated yard, advances it to current time, checks eligibility, recomputes every quantity/price/experience award, validates the quote limits, and only then changes the wallet and increments the revision.

A repeated successful confirmation is stale, including after saving and reloading. A stale capacity or a price/quantity exceeding the player's confirmation is rejected without spending. A Fill offer becoming smaller and cheaper through collection is allowed and charges the new lower host price. Client-supplied prices, quantities, rewards, multipliers and durations cannot set the effect. UI labels and original artwork are enriched locally from prepared source metadata to avoid repeating them in online snapshots. Private offers, wallet state and boost state stay in the authenticated home snapshot.

Rivals may use these same commands and validation. Their bounded policy considers one consumable action every 41 decisions, keeps at least 250 Shiny, buys only Stage 1 when an eligible active job has at least 300 base seconds left, or buys a 10% resource bundle costing at most 30 Shiny when that resource is below 10% capacity. No free rival resources or boost privileges are introduced.

## Verification and limits

Native regression tests live in `BYMStoreConsumablesTests.cpp`. They exercise all twelve bundles, raw quantity and XP rounding, strict capacity gates, confirmation limits, persisted replay protection, tier prices/priority/expiry, already-running and parallel Hatcheries, expiry-aware ETA, offline catch-up, paused incubation, repair/work transitions, optional save validation and Control Center dispatch/pricing. A rival-policy test executes actual scheduled bot turns, paid bundle and boost purchases, cadence/budget limits and save/reload. The project-wide validation report records the executed checks separately.

Portable test adapters execute the production C++ simulation; they do not replace Windows Unreal Header Tool, Unreal Build Tool, cooking, packaging, or an in-engine listen-server test. Those engine checks remain necessary on the target UE installation before a release. This feature is a bounded addition to the ongoing recreation, not a claim that every original game system is implemented.
