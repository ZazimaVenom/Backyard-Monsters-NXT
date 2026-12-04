# Original Monster Lab research

The next recreation milestone makes original **Monster Lab (building 116)** an operational home-yard building. Its three levels retain the original catalogue costs, prerequisites and single-building limit: Town Hall 5/6/7, Monster Locker 3/4/4 and Monster Academy 2/3/4. The existing source image layers and building button remain the artwork authority.

The Lab exposes the original ten powers in source order: Bolt, Fink, Bandito, Fang, Eye-Ra, Brain, Project X, Wormzer, Teratorn and D.A.V.E. Each has three power levels. Power research is distinct from ordinary Academy training. The next power requires the monster to be unlocked, trained to at least one level above the requested power, and a Lab at least as high as that power level.

`Content/Data/lab-rules.json` retains all thirty original Putty/time pairs. The host loads and validates these records; client-facing artwork and localized text cannot override the authoritative price, requirements or acquired levels. The host permits one active Lab research job, charged in Putty when accepted. The existing Monster Progression Time Multiplier applies to that job's duration. Research neither occupies a construction worker nor awards construction experience.

## Research clock and building damage

New Lab actions require a completed, fully repaired Lab that is not being upgraded, matching the source building-information access gate. An active invasion also blocks owner management actions. Once paid, the original absolute research deadline continues during damage, an invasion and host downtime. Reloading does not restart or extend it. The next source level is granted once at expiry, and the job is removed. Lab building upgrades are blocked until the current research finishes or is cancelled.

The public building snapshot exposes only a working pose for the original research animation. Other players do not receive the owner's power catalogue, research choice, purchase revision, Putty charge or deadline. Visible monster combat effects are separately synchronized during battles.

## Instant purchase, Finish Now and cancellation

There are two separate Shiny paths:

- **Research instantly** buys the next power without a background job or Putty charge. As in the original popup, it bypasses insufficient Putty only; it cannot bypass Locker unlocks, Academy training, Lab level, damaged-building access or another active Lab job. Its price is the original `GetTimeCost(full source duration, false) + ceil(pow(sqrt(Putty / 2), 0.75))`. Administrative time scaling does not change this original full-purchase price.
- **Finish Now** completes the existing paid job for its remaining-time SP4 quote. The original integer remaining-time conversion applies, including a free finish when that integer is at most 300 seconds. The already paid Putty is not charged again.

Both actions require an explicit current host quote and check the owner, Lab identity, research revision and accepted maximum price. A completed or changed job cannot be replayed to charge Shiny or grant a second power.

Cancellation refunds the original paid Putty up to available storage. The quote exposes the amount refunded and any overflow lost. The confirmed minimum refund prevents a later storage change from silently losing more Putty than the player reviewed. Cancellation removes only that exact research job; it grants no power, experience or additional worker availability. Starting research also carries a maximum Putty consent check.

The source `InstantMonsterPowerup` method unconditionally clears `_upgrading`, but the source popup removes its action while research is active. The native host enforces that popup rule: instant purchase cannot silently discard an unrelated paid job.

## Persistence and rivals

Native account `.sav` storage is unchanged. Lab progression lives in the established host world save as an optional schema-5 `lab` object containing version 1, a revision, earned power levels and at most one job. Older saves lacking it load with no fabricated powers or charges. New saved states validate supported species, integer levels, trained prerequisites, job identity, Lab ownership/type/level, exact Putty payment and bounded finite deadlines before accepting their Lab fields. Invalid new state refuses world startup; it is not silently erased.

Rivals use the same `labStart` host action and prerequisites. Their bounded policy checks once per 31 ordinary decisions, rotates available species and spends at most three quarters of current Putty. It grants no free abilities and preserves a reserve for normal progression. Construction and Academy progression remain necessary before a rival can use its Lab. Existing rival counts, hourly autosaving and logout retention remain unchanged.

## Validation scope

`BYMMonsterLabResearchTests.cpp` includes a real host construction/upgrade path through all three Lab building levels, checking original prerequisites, charges, worker travel and completion, health, the single-Lab limit and usable power actions. It also includes native automation bodies for all thirty timed research levels and all thirty original instant-price calculations; ownership, prerequisites, revisions and the single-job rule; cancellation and overflow consent; paid/free Finish Now boundaries; damaged and battling research clocks; save/reload and malformed optional state; and paid rival participation. Separate native UI and combat tests cover their actual implementations.

The optional portable runner executes production C++ and these native bodies with explicit Unreal substitutes. Its final result is recorded in `VALIDATION.md`; inclusion here is not a claim that a check has run. Unreal UHT/UBT compilation, Slate rendering and Windows host/client execution require the target engine and are not established by the portable runner. Source-description and active-class differences for the ten combat powers are documented in the accompanying Lab source audit.
