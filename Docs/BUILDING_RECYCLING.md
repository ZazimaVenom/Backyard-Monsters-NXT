# Completed-building recycling

Backyard Monsters NXT now has a host-authoritative recycling action for the supported completed buildings in the owner's surface and Inferno home yards. The building dialog opens a native confirmation using the existing original-art frame, stone buttons and fonts. The confirmation shows the actual refund, any permanently lost contents, and capacity changes before the server accepts removal.

This is separate from **Cancel construction**, **Cancel upgrade**, decoration storage, and the existing unused-trap recycling command. Those paths retain their own rules.

## Refund and capacity rules

For each of the four resource types, completed-building recycling returns:

`floor(sum(original costs of all attained building levels) / 2)`

This is half the cumulative investment through the current attained level, not half the latest upgrade alone. Fortification spending, Shiny, production stock and unfinished upgrades do not contribute. The source computes an r5 value but its payment path credits only r1–r4; NXT likewise refunds no Shiny.

Each resource refund is limited independently by the room in its appropriate wallet. Surface Chaos buildings refund Bones, Coal, Sulfur and Magma to the owner's separate Inferno yard. Ordinary Inferno buildings use that same yard's native resource wallet. No new currency or account-save format is introduced.

The original pays the refund **before** removing the building. Consequently, recycling a Storage Silo uses the capacity that includes that silo. After removal, the capacity decreases but resources already held are retained, even when their balance exceeds the smaller capacity. Full or over-capacity wallets receive zero additional resources for that component; recycling never reduces an existing balance.

Source references, relative to `backyard-monsters-refitted/client/scripts`:

- `BFOUNDATION.as:2627–2667`: zero refund for source rewarded definitions; full initial cost at level zero; cumulative completed costs halved and truncated once.
- `BFOUNDATION.as:2550–2577`: capped r1–r4 funding before removal, single-use `_recycled` guard, no r5 funding.
- `BASE.as:4485–4566`: `Fund` accepts only available storage room and preserves an existing over-capacity balance.
- `BASE.as:3160–3163,4714–4837`: recalculates capacity after removal without reducing held resources.

The active source's only literal `rewarded` property is `false` in `YARD_PROPS.as:7159`. NXT has no implemented event-reward building grant/provenance path for the supported ordinary definitions. The new command deliberately uses an explicit supported-ID/domain list rather than granting refunds for every catalog object. Event, gift, unsupported and future IDs cannot become recyclable merely by appearing in a save. Ordinary starter buildings retain their ordinary source costs; they are not reclassified as event rewards.

## Eligibility and side effects

| Building or state | Behavior |
| --- | --- |
| Unfinished construction | Use the existing job-specific Cancel construction action and its full source refund. |
| Building upgrade in progress | Finish or cancel the upgrade before completed recycling. |
| Damaged or repairing building | Fully repair it first. |
| An active invasion or defense in either owned realm | Recycling is unavailable. |
| Town Hall / Under Hall | Never recyclable. |
| Housing / Inferno Compound | Remaining capacity must fit all currently ready resident monsters. Queued monsters are not counted as residents; completed output can continue waiting for room. |
| Flinger | Recyclable when otherwise eligible. Ready armies remain; a functioning Flinger is required before another invasion. |
| Monster Locker / Strongbox | A matching active unlock is explicitly cancelled. Its full paid Putty/Sulfur is refunded within available capacity **before** the building refund. Previously learned monsters remain unlocked. |
| Monster Academy / Infernal Academy | A research job attached to that Academy blocks recycling until finished or cancelled. Learned monster levels remain. |
| Monster Lab | Its active power-research job blocks recycling. Completed powers remain. |
| Chaos Lab | Active Chaos research blocks recycling. Completed Chaos levels remain. |
| Chaos Factory | Active weapon production or an already stocked weapon blocks recycling. Deploy/cancel through the existing weapon workflow first. |
| Champion Cage | An active champion, including an injured one, blocks recycling. Frozen champions in the Chamber are retained when an empty Cage is removed. |
| Champion Chamber | Any frozen champion blocks recycling. |
| Hatchery / Incubator | The building's active and waiting entries are disclosed and lost without a training refund if recycling is confirmed. Cancel individual entries first to recover their normal cancellation refund. |
| Hatchery Control Center | Only entries still owned by the HCC are lost. Jobs already promoted into individual Hatcheries remain there. No queued Goo is automatically refunded. |
| Monster Bunker | Its entire resident garrison is disclosed and permanently removed on confirmation. It is not returned to Housing and grants no Goo/Putty refund. |
| Resource producer | Confirmation shows the current contents and explicitly consents to discarding all uncollected production up to the source capacity, including production completed before the click reaches the host. Collect before recycling to retain those resources. |
| Monster Juicer | Pending journeys destined for that Juicer block removal. After they finish, recycling clears only that Juicer's presentation state, keeping subsequent save reload valid. |

The current NXT resident model is preserved: surface ready Army and ordinary Bunker stock are separate counts; Inferno residents belong to their own ready Army. This update does not partially introduce the original MR3 persistent individual-monster-health model. Monsters already reserved for a Juicer journey have already left ready Army/Garrison and are not counted again against Housing. Removing their old source Housing or Bunker does not cancel the independent journey or pay it early.

Relevant original source:

- `BUILDINGINFO.as:99–128,252–269,509–516,585–586`: damaged/working buildings receive repair or cancellation controls; healthy idle buildings reach More, then recycling.
- `BUILDING15.as:31–50,86–90`, `HOUSINGBUNKER.as:59–75,109–113`, `HOUSING.as:55–85`: Housing/Compound capacity restrictions and resident relocation.
- `BUILDING5.as:55–60`: Flinger removal clears the registered Flinger and player Flinger level; no trained-army deletion or blocker.
- `BUILDING8.as:105–123`, `CREATURELOCKER.as:1027–1034`: explicit unlock-cancellation confirmation and full paid unlocking-resource refund before base recycling.
- `BUILDING26.as:93–100`, `MONSTERLAB.as:249–256`: active research blocks recycling.
- `com/monsters/siege/SiegeFactory.as:60–74`, `SiegeLab.as:48–63`: active/stocked Chaos dependencies.
- `CHAMPIONCAGE.as:898–905`, `CHAMPIONCHAMBER.as:93–100`: active and frozen champion restrictions.
- `BUILDING13.as:453–455`, `BUILDING16.as:270–272`, `HatcheryBase.as`: completed recycling does not call their combat-destruction refund routine.
- `YARD_PROPS.as:1675` and `server/public/gamestage/assets/english.json:3487`: HCC confirmation explicitly warns that queued Goo is lost.
- `BUILDING13.as:67–136`: the separate **combat destruction** path grants a 75% training refund; recycling must not reuse it.
- `BUILDING22.as:533–550,553–585`: Bunker-specific recycle checks followed by zero-capacity culling.
- `BFOUNDATION.as:2580–2615`, `QUEUE.as:189–205`: footprint/object removal and release of the associated worker reservation.

## Explicit boundaries

Map Room recycling remains unavailable. Its original action is a separate world-map departure and outpost-abandonment migration, not a simple building deletion. `BUILDING11.as:201–275` includes alliance checks, a server set-map-version request, map-bookmark resets, outpost loss and Map Room downgrade. Refitted comments distinguish its re-enabled MR3 path from the historical original restriction. NXT reports this unfinished workflow rather than abandoning territories through a generic removal command.

Captured territories retain fixed structures. The source foundation sets `_blockRecycle` in outposts (`BFOUNDATION.as:380–381,2894–2896`), with special exceptions in some subclasses. NXT's existing captured-site command boundary remains intact; this release does not port those exceptions or site-layout editing. The Inferno Cavern and world-map core buildings are progression/site objects and remain protected. Decorations keep their separate storage workflow. Unused traps keep the established `recycleTrap` path.

## Confirmation and authority

Only the owner's private placed-building snapshot contains `recycle`. The object includes availability/reason, an explicit warning and a host-calculated quote. It is absent from rival/public building snapshots.

`recycleBuilding` accepts a building ID and `expectedQuote`. The complete quote contains building identity/type/attained level, resource-wallet domain, actual and nominal building refunds, separate unlock refunds and unlock job identity, exact queue entry IDs/types/counts, exact doomed garrison counts, the producer's `storedLossLimit`, and resulting Housing/storage capacity. Typed field-by-field comparison is independent of JSON member ordering. Missing, surplus, wrongly typed, changed or altered fields reject the action. No client-proposed refund is credited.

The host rechecks ownership, realm, battle state, work/health, dependencies and the entire current quote before mutation. A missing building or replay cannot issue a second refund. Changing an unlock to a new job of the same species invalidates old confirmation. Real changes to queues, garrison contents or actual refunds invalidate the quote.

Producer storage uses a deliberately bounded native confirmation adaptation. `storedLossLimit` inside the exact quote is the building's stable source capacity; `storedLost` outside the quote is the live current amount. The user explicitly consents to losing all uncollected production up to that displayed capacity. The server rejects a forged capacity and checks current contents are within it, then discards the actual contents without auto-collection or reimbursement. Thus normal production and paid Overdrive cannot force the player to race a continuously invalidating confirmation, while the maximum possible loss is disclosed before acceptance. Timers and animation state are never quote fields.

The mutation preserves earned experience, retained base value, latched mission readiness, claimed rewards, trained Army not housed in the removed Bunker, researched upgrades, bot roles, account storage, autosave settings and network defaults. It adds no external storage or service and requires no migration of existing saves.

## Validation coverage

`BYMBuildingRecycleTests.cpp` exercises cumulative/odd refunds, owner isolation, strict quote fields, replay/reload, pre-removal silo caps, over-capacity preservation, separate Locker cancellation and new-job staleness, native building-state gates, Academy research, invasion/defense exclusion, Chaos resource-domain/dependency handling, champion dependencies, retained mission/experience state and usable bounded-loss producer confirmation after real elapsed-time production.

`BYMBuildingRecycleDependencyTests.cpp` exercises current ready Army capacity, Compound isolation, exact-fit and overflow Housing, explicit Bunker stock loss, Hatchery/HCC queue ownership, held paid output, Juicer reservations/settlement and removed-Juicer save consistency.

These are native automation tests against the real simulation. Consult the release validation report for what was actually executed in the build environment; source tests being present do not establish a Windows Unreal build or an editor visual test.
