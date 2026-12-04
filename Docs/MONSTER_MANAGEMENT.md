# Hatchery Control Center and Monster Juicer

Version 0.2.2 adds the original Hatchery Control Center (building 16), Monster Juicer (building 9), Bunker-to-Juicer action, and their native interfaces. The host owns purchases, queues, cancellation, conversion journeys and arrival payments. These are additions to the existing count-based monster roster and independent Hatcheries; the existing host-local Unreal `.sav` account/world persistence and save cadence remain in place.

The references below refer to the supplied original Flash project's `client/scripts` tree. They describe the specific systems implemented here, not completion of every feature of the original game.

## Source rules

| System | Original reference | Implemented behavior |
| --- | --- | --- |
| HCC construction | `YARD_PROPS.as:1664–1715` | One level: 4,000,000 each Twigs, Pebbles and Putty; 90,000 seconds; Town Hall 3 and three level-2 Hatcheries; one per yard; 64,000 HP and 300-second repair. Existing project time multipliers still apply. |
| Global waiting queue | `HATCHERYCC.as:8–10`; `HATCHERYCCPOPUP.as:316–349` | Seven FIFO groups, twenty monsters per group. Only an adjacent matching tail merges; nonadjacent species remain in order. Current researched Goo is paid on admission. Unlocked supported species share the same rules. |
| Parallel dispatch | `BUILDING16.as:104–140`; `BUILDING13.as:250–261` | A completed HCC with health strictly greater than ten feeds waiting creatures to idle operational Hatcheries. Each Hatchery owns its dispatched creature and countdown. Hatcheries pause during work, at health ten or less, or below half maximum HP. Housing is checked when a creature finishes. |
| First HCC completion | `BUILDING16.as:235–253` | Refund all individual Hatchery waiting entries at their current researched Goo value, within storage, and clear those waiting entries. Already incubating creatures remain in their Hatcheries. |
| Cancellation | `HATCHERYCCPOPUP.as:415–453` | Cancel one waiting or incubating creature, with a full current researched Goo refund within storage. Queue identity and displayed count prevent replaying an old cancellation. |
| HCC destruction | `BUILDING16.as:23–79` | Clear HCC waiting groups and refund `ceil(0.75 × total current Goo value)`. Dispatched creatures belong to their individual Hatcheries and are retained. |
| Finish Now | `BUILDING16.as:109–231`; `STORE.as:162–171` | Finish fitting active creatures first, then a fitting FIFO prefix. Cost is four times the original nonfree time price: `min(ceil(seconds × 20 / 3600), floor(sqrt(seconds × 0.8)))`. Seconds are integer-truncated as in the source. No housing overflow is created. |
| HCC access | `BUILDINGINFO.as:192–201` | Opening ordinary Hatchery management routes to HCC when the completed HCC exists. Damaged HCC state remains inspectable, with unavailable actions explained. |
| Juicer construction | `YARD_PROPS.as:1003–1068` | Three levels: 1,000 / 10,000 / 100,000 each Twigs, Pebbles and Putty; 300 / 7,200 / 21,600 seconds; Town Hall 1 / 2 / 3 and Housing 1. One Juicer per yard. |
| Juicer access | `HOUSINGPOPUP.as:303–329` | Completed, not upgrading, and **strictly above** half maximum HP. Exactly half HP does not permit a new order. |
| Conversion rate | `BUILDING9.as:49–65` | Per monster, return `ceil(current researched Goo × 60% / 80% / 100% × health fraction)`. This project's ready roster has no individual persistent injuries, so ready and ordinary Bunker monsters use health fraction one. |
| Reservation and payment | `HOUSINGPOPUP.as:333–364`; `com/monsters/monsters/creeps/CreepBase.as:369–382,1268–1288` | Selected monsters immediately leave the available roster and release Housing. They walk to the Juicer; flyers descend for the source 0.4-second final segment. Goo is credited **on arrival**, within available storage. Existing journeys still arrive if the Juicer is subsequently damaged or upgraded; the arrival uses its then-current attained level and the species' current researched Goo price. |
| Bunker action | `MONSTERBUNKERPOPUP.as:123–127,698–727` | A completed Juicer changes Bunker removal to Juice. A damaged/upgrading Juicer disables conversion; it does not silently fall back to discarding monsters. Without a Juicer the existing confirmed discard action remains available. |
| Juicer animation | `BUILDING9.as:75–113,203–204` | Shared source clock at 20 Hz, continuous cycles, queued blend amount `ceil(source Goo / 400)`, sound/gib events and source frame order. Arrivals during a cycle accumulate instead of restarting it. |

Finish Now quotes use the selected queue-entry identities, counts and researched levels. The host recalculates the quote on confirmation, rejects a changed selection or a cost above the confirmed maximum, and allows normal elapsed-time price decreases. At least one operational Hatchery is required. This avoids the original function's undefined random selection from an empty Hatchery list. The source quote can skip an unfitting group while its execution stops at that group; this implementation quotes the actual FIFO prefix it will execute, preventing a charge for creatures that cannot be finished.

## Native presentation

The Slate screens use the supplied monster portraits, original panel/card artwork and building assets. HCC has a five-column monster catalog, seven waiting cards, separate active Hatchery cards, Goo/housing information, cancel controls, and a confirmed Shiny Finish Now action. Juicer uses a three-column owned-species roster, per-species conversion values, quantity confirmation, pending status and storage explanation. Ordinary Bunker management uses the same conversion confirmation and host roster checks.

Reserved residents receive individual saved positions inside their Housing/Bunker's placement area. The count-based roster does not identify its cosmetic wandering actors as persistent individual stock, so these positions are generated when reservation succeeds. Ground residents walk from those positions to the shared planned route; flyers take their direct route. Actual route distance and current source speed determine each arrival time. There is no arbitrary per-monster payout delay. This prevents a large group from overlapping as one sprite.

Only fifty pending actors and fifty recent visual events from the viewed yard are sent for rendering, consistent with the existing resident cap. All reserved units remain in the authoritative queue and save. Public route, effect and animation arrays occur only in `snapshot.yard`, not a duplicate private-home summary; private HCC/Juicer controls occur only in `snapshot.home`. When viewing another yard, the board receives that yard's residents and conversion journeys, never the visiting player's private army.

The Juicer's original atlas physically contains 51 cells although its script counts through 52 positions. The final absent cell is safely displayed as the last real cell. The initial counter is two with displayed frame zero; the stopped cycle ends on real frame fifty. The original gib shape, curved flight, source sound assets and capped effect pool are reused. Entry/reload suppresses stale sounds. Local arrival prediction updates presentation only; it never changes Goo or owned monster counts.

## Authority, persistence and limits

The optional `monsterManagement` version-1 object is nested inside existing simulation schema 5 in the host's world save. It contains HCC waiting entries, every reserved Juicer journey, a bounded recent-effect list, and per-building animation clocks. Schemas 1–5 without this extension still load through the existing migration paths. No new external database, account system, encryption dependency or save service is introduced.

Loading validates array bounds, unique queue/journey identities, owned building references, species access, levels, route coordinates/times, matching arrival endpoints and finite bounded animation clocks. Invalid state is rejected before replacing the running simulation. A pending journey and its Goo payment cannot coexist after processing: payment, visual event and removal are one host mutation. Reloading before arrival preserves the route and reservation; reloading afterward cannot repeat the payout.

New commands are `hccFinish`, `juice` and `bunkerJuice`; ordinary `train` and `cancelTraining` retain their names and route to the appropriate owned queue. A conversion request includes the Juicer ID/expected level, selected counts and expected current roster counts, plus the Bunker ID for Bunker conversion. The host validates the whole selection and plans every route before removing any creatures. Clients supply no accepted currency values. Foreign building IDs, stale rosters, invalid species/counts and busy yards are rejected.

At most 1,000 creatures may be travelling to a yard's Juicer at once. The native UI exposes available slots and labels a bounded quantity accurately. This is an explicit host memory/work bound; it does not drop extra units or truncate a saved batch. Recent effects retain ten seconds, at most 1,000 entries. The Juicer cannot be moved while journeys are pending, preserving their authoritative endpoint. Completed building deletion/recycling is not added by this update; malformed saves with missing journey targets are rejected, so reserved units cannot silently disappear through a missing target.

Rivals build/upgrade Juicers and construct HCC through the same prerequisite/cost commands. HCC rivals use the shared paid queue. When a rival has a full starter-heavy army, more species available and low Goo, it can retire a small surplus through the same reserved-journey conversion path. It receives no immediate payment or free replacement monsters. Support-monster training/deployment remains a minority alongside attackers.

The existing hourly save cadence means an ungraceful host crash can still roll the world back to its most recent save. This feature does not claim to eliminate that existing behavior. Account records and all game ownership remain on the host.

## Validation

`Private/Tests/BYMMonsterManagementTests.cpp` exercises real simulation commands, save/load and actual invasion damage:

- Seven-by-twenty FIFO boundaries, adjacent-only grouping and parallel dispatch.
- One-unit refunds and stale cancellation rejection.
- HCC Finish Now cost/housing selection and replay rejection.
- First-construction refunds preserving active incubators.
- HCC health ten/eleven boundary and once-only 75% destruction refund.
- All three Juicer rates, delayed payout, distinct saved routes, restart before/after arrival and no duplicate credit.
- Exact half-health rejection, whole-selection atomicity, post-reservation damage behavior and storage cap.
- Bunker ownership, conversion, replay and absence of destructive fallback.
- A 1,000-unit reserved batch, fifty-actor public limit, nonduplicated private snapshot, corrupt-route rejection and full-batch payment.
- Rival paid HCC queues and delayed Juicer conversion.

The offline runner compiles these production simulation paths with small Unreal type substitutes. Its results are native algorithm evidence, not an Unreal Header Tool, Unreal Build Tool, packaged Windows build or rendered UE editor test. The included editor automation tests still require an actual UE5.8 environment for that verification. Source-mode Housing/Flinger differences, Inferno systems, overdrive and unrelated original-game systems remain outside this feature's completion claim.
