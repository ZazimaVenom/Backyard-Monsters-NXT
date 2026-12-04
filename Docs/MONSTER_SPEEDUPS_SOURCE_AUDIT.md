# Locker and Academy speedups: source and mechanics audit

This v0.3.5 change adds the original purchased SP1–SP4 shortcuts to an active
Monster Locker unlock and each occupied Monster Academy. It uses native Store
UI, authoritative host quotes and the existing host save system. It does not
change the monster catalog, research costs or ordinary research durations.

The source references below are retained with the project under
`Plugins/BackyardMMO/Content/Data/Original/Store/`. Line numbers refer to those
copies, not an external game guide.

## Product rules and integer prices

Let `s = floor(max(0, job.readyAt - host.now))`. The host uses this same value
for eligibility and price. A fractional native deadline therefore follows
the source's integer conversion rather than rounding up to another paid second.

| Product | Shiny price | Eligibility | Deadline change |
| --- | ---: | --- | --- |
| SP1 — Close enough | 0 | `0 < s <= 300` | Subtract 300 seconds, applying the source completion rule below. |
| SP2 — Reduce by 1 hour | 20 | `s >= 3600` | Subtract 3,600 seconds. |
| SP3 — Reduce by 2 hours | 40 | `s >= 7200` | Subtract 7,200 seconds. |
| SP4 — Finish now | `min(ceil(s * 20 / 3600), floor(sqrt(s * 0.8)))` | `s > 300` | Set the source-specific finish deadline below. |

Source evidence:

- [storeItems.ts](../Plugins/BackyardMMO/Content/Data/Original/Store/server/src/game-data/store/storeItems.ts#L47), lines 47–77, supplies the ordinary product names and fixed SP1–SP3 prices. SP4's stored `1` is a placeholder, not its charged price.
- [STORE.as](../Plugins/BackyardMMO/Content/Data/Original/Store/client/scripts/STORE.as#L162), lines 162–170, defines `GetTimeCost(int)` and its free final-five-minute window. Lines 353–380 recalculate SP4 for the selected job. `CalcCost` declares its remaining-time variable as `int` at line 891 and assigns Locker/Academy deadlines at lines 1058–1063.
- [STORE.as](../Plugins/BackyardMMO/Content/Data/Original/Store/client/scripts/STORE.as#L1068), lines 1068–1081, supplies the zero-work and purchase gates. Exactly 300 seconds is free under `CalcCost`; the alternate streamlined selector's inconsistent strict comparison is not used to charge at that boundary.
- [STORE.as](../Plugins/BackyardMMO/Content/Data/Original/Store/client/scripts/STORE.as#L2044), lines 2044–2054, applies 300/3,600/7,200-second reductions. Old localized keys containing “30minutes” and “60minutes” at lines 727–733 and 757–763 do not override these active amounts.

Existing building work retains its previous continuous-countdown rounding.
This update applies integer deadline conversion specifically to Locker and
Academy jobs; it does not silently reprice building construction.

## Selected-building priority

[STORE.as](../Plugins/BackyardMMO/Content/Data/Original/Store/client/scripts/STORE.as#L353),
lines 353–378 and 2056–2139, selects repair, construction, upgrade,
fortification, then the appropriate Locker/Academy/Lab job. It never selects
an unrelated Academy merely because that Academy has research running.
[BUILDING26.as](../Plugins/BackyardMMO/Content/Data/Original/Store/client/scripts/BUILDING26.as#L27),
lines 27–32, binds `ACADEMY._monsterID` to the clicked building's `_upgrading`.

NXT binds each quote to its exact building and paid job. The Locker has one
unlock; multiple Academies keep independent research jobs. A building with
construction or upgrade work exposes its existing building-work offer. Repair
hides the underlying monster offer. The host also rejects a stale monster
quote if repair or building work has taken priority after it was displayed.
These shortcuts do not require a General Store, and cannot be purchased while
the owning yard is in an invasion or defense.

**Limit:** this update does not add the source's separate SP repair-health
formula or fortification system. Existing repair actions, including the
separate instant-repair product, remain the repair routes. No monster purchase
is redirected into repair or another work type.

## Completion timing and cancellation

[STORE.as](../Plugins/BackyardMMO/Content/Data/Original/Store/client/scripts/STORE.as#L2106),
lines 2106–2131, applies these distinct completion rules:

- Locker SP4, or a reduction that would put its deadline strictly before now,
  sets the deadline to `now`.
- Academy SP4, or a reduction that would put its deadline strictly before now,
  sets the deadline to `now + 1 second`.
- A fixed reduction that lands exactly on `now` keeps that deadline. Thus a
  300-second Academy job reduced by SP1 finishes immediately, while a
  299-second job uses the source one-second overshoot rule.

The native purchase runs `Advance(yard, now)` after changing the deadline.
This deliberately performs a zero-elapsed completion pass: an immediately
finished Locker unlock is committed during the same host command, even when
no world time has advanced. Academy's one-second deadline remains a live job
until normal advancement reaches it. A positive fractional remainder is
retained; with less than one integer second remaining, further purchases are
disabled while the job finishes.

Natural and purchased completions use the same `CompleteMonsterJobs` path.
It removes the paid job, updates the monster level once, reports completion
and refreshes mission state. It does not award construction XP. Source
[CREATURELOCKER.as](../Plugins/BackyardMMO/Content/Data/Original/Store/client/scripts/CREATURELOCKER.as#L885),
lines 885–958, and [ACADEMY.as](../Plugins/BackyardMMO/Content/Data/Original/Store/client/scripts/ACADEMY.as#L148),
lines 148–217, complete by absolute deadline without damage, repair or building
work pause gates. Neither monster completion path grants a building XP award.
`STORE.as:2147` also checks quests after applying a speedup.

Cancellation still refunds only the original paid Putty, capped by available
storage; it does not refund Shiny spent on a speedup. Source
[CREATURELOCKER.as](../Plugins/BackyardMMO/Content/Data/Original/Store/client/scripts/CREATURELOCKER.as#L1027),
lines 1027–1034, refunds the unlock resource. Source
[ACADEMY.as](../Plugins/BackyardMMO/Content/Data/Original/Store/client/scripts/ACADEMY.as#L133),
lines 133–145, refunds the current research step's original training cost and
releases its specific Academy. Source building restrictions remain separate:
`BUILDING26.as:85–100` refuses upgrade/recycle while researching, while
`BUILDING8.as:105–118` cancels an unlock before confirmed Locker recycling.
This milestone does not introduce a new general building-recycle feature.

## Host identity, persistence and native UI

The following protections are native multiplayer adaptations, not claims
about the Flash client's purchase protocol:

- Every newly started job has a host-generated GUID and revision zero.
  Private/save job data records `jobId` and `speedupRevision` alongside its
  original Putty payment, building and deadlines.
- An old job with neither identity field receives one host identity when
  loaded. The paired fields must be valid when present; malformed pairs,
  invalid revisions and duplicate active monster-job identities are rejected.
  A legacy Locker job is attached to its existing Locker when available. An
  old orphaned paid unlock is preserved without exposing a building shortcut.
- Each `shop.speedups` quote includes `kind`, `building`, `job`, `revision`,
  remaining time and host-calculated SP options. `shopSpeedup` must echo those
  fields plus its product code and displayed maximum price. The host uses the
  authenticated owner's yard, rechecks current funds and eligibility, then
  debits Shiny and increments that job's revision once.
- A lower current Finish Now price may be charged under an older higher
  displayed maximum. A higher charge cannot exceed that maximum. Natural
  completion, cancellation/restart, an earlier purchase, a different Academy
  or a different account invalidates the old authorization.
- Locker/Academy UI shortcuts select the inspected monster's matching job.
  Native action guards compare kind, building/job identity, revision and
  price against the latest snapshot before dispatch. The host performs its
  own validation regardless of the UI result.

No external account service, crypto dependency or new save format is added.
Original inventory coupons, Locker subscription overdrive and additional
Monster Lab SP shortcuts are outside this feature. Existing Lab research
controls remain separate.

## Implementation and validation

The host implementation is
[`BYMSimulationMonsterSpeedups.inl`](../Plugins/BackyardMMO/Source/BackyardMMO/Private/BYMSimulationMonsterSpeedups.inl),
with state/save hooks in `BYMSimulation.cpp`, Store integration in
`BYMSimulationEconomy.inl`, and UI integration in `BYMHUD.cpp`.

[`BYMMonsterSpeedupTests.cpp`](../Plugins/BackyardMMO/Source/BackyardMMO/Private/Tests/BYMMonsterSpeedupTests.cpp)
contains nine native simulation tests covering source integer boundaries and
prices, two Academy isolation, source completion timing, zero-elapsed Locker
completion, no extra XP, cancellation/refunds, quote replay, save migration,
malformed identities, repair/build priority, natural completion races and
invasion rejection. The focused portable run executed **183 assertions with
zero failures**. That development run detected concurrent edits to other
shared runtime inputs, so final release validation must use a frozen source
tree; consult the release validation records for that final result. Portable
adapters do not constitute an Unreal/UHT/UBT build or an engine UI playtest.
