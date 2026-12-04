# Original free batch repair and instant yard repair

`repairAll` starts ordinary free repair on every eligible damaged building in the authenticated home yard. It does not require a General Store, spend Shiny, grant experience, skip time, or change construction/upgrade work or worker reservations. Existing per-building repair health rates and pause rules continue to apply. A second request does not restart an active repair. Active battles block both this action and instant repair.

The original `FIX` store item is a separate confirmed `shopBuy` purchase. It requires a completed General Store and at least one active repair. Its source force-open route works even when that Store is damaged or destroyed. A missing or unfinished Store cannot sell instant repair.

## Exact supplied-source rules

`STORE.as:383–397` counts only foundations currently marked `_repairing`. For each such building, `BFOUNDATION.as:2859–2864` obtains the integer remaining seconds by truncating the missing health before dividing by the source repair rate, then truncating that quotient. Existing NXT construction-time settings remain reflected in the same repair clock.

Only repair jobs whose integer remaining time is **greater than 300 seconds** contribute to the price:

- Sum those long jobs' integer remaining seconds.
- Apply the original `GetTimeCost` formula to that sum: the smaller of the ceiling of seconds × 20 / 3,600 and the floor of the square root of seconds × 0.8; totals at most 300 seconds are free.
- Add 10 Shiny for each contributing long repair.

The source description counts all active repairs, including short ones. `STORE.as:2149–2157` then restores **every damaged foundation**, not just the actively repairing subset, and calls its repaired transition. The implementation preserves that distinction. The snapshot and confirmation expose active repair count and total damaged-building count separately.

This supplied source has a notable direct-store behavior: one short active repair can make `FIX` free even when other damaged buildings are not yet repairing. `BASE.as:2084–2099` normally starts all idle repairs before the post-load Repair Now flow, but `BUILDINGINFO.as:530–531` opens `FIX` directly without that batch start. The original behavior is retained rather than silently changing its price. Players can explicitly use the free Start all repairs action first.

Repairing does not complete a paid construction or upgrade, release its worker, refund its cost, award its completion XP, reset a Hatchery order, collect stored resources, or reset a collector's cycle. The next ordinary simulation advance resumes eligible work from the existing countdowns. No new world schema or account format is introduced.

## Host quote and saved state

The private `FIX` product contains `price`, the common purchase `revision`, `repairCount`, `damagedCount`, `longRepairCount`, `remaining`, `billableSeconds`, `missingHealth`, and a compact `repairKey` identifying the damaged buildings and their paid jobs/repair states. Static title, description and art are loaded locally. The key is a bounded change detector rather than an authentication secret; authenticated ownership and server calculations determine every effect.

The confirmation sends `code`, `revision`, `maxPrice`, `repairKey`, `maxDamage`, and `maxCount`. The host recalculates the entire quote. Natural healing and a cheaper quote are accepted while the same damaged-building/job scope remains; additional damage, changed scope, increased cost and stale purchases are rejected. The common persisted store purchase revision prevents replay across save/reload. A 1,000-building yard retains a small confirmation payload within the existing network command limit.

Private shop offers and the repair key are not added to rival-yard snapshots. Ordinary host saves preserve restored health and all retained work. Account `.sav` handling, world storage, hourly autosave and logout retention remain unchanged.

## Rivals and verification

Rivals start normal free repairs through the existing repair command. On every 47th eligible decision they may use the same `FIX` host purchase: free offers are allowed, paid offers must cost at most 50 Shiny and leave a 250-Shiny reserve. This bounded scheduling policy is an NXT adaptation. It does not bypass source prices, grant free health outside valid `FIX` rules, or use a separate rival effect.

Seven native tests in `BYMInstantRepairTests.cpp` cover source price boundaries, free batch behavior, damaged Store access, literal direct-store pricing, preserved paid jobs/queues/workers/stock, quote limits and replay, reload, ownership and battle gates, private snapshots, actual rival decisions, and the full 1,000-building payload. The project's current validation report records execution results. Portable adapters are separate from Unreal compilation, native Slate rendering and Windows packaging; those engine operations have not been run in this environment.
