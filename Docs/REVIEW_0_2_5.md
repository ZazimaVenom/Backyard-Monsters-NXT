# Store and construction-page review

The reported page-two screenshot showed a single Monster Academy card expanding across the grid. The occupied-slot count controlled `SUniformGridPanel` dimensions, so a desired card size alone did not keep a sparse page aligned with the full page. Construction now reserves all ten slots, centers fixed-size cards and scales the complete grid uniformly. Artwork uses its source aspect ratio. Native tests compare actual page-one and page-two card positions, dimensions and image geometry; these native tests require Unreal and were not executed here.

Original-source review checked all twelve bundle codes against `STORE.as`, including the strict raw-quantity room comparison, independent resource/XP rounding and source price formula. Overdrive review checked all three prices, rates, one-hour timers, strongest-tier priority and the Control Center's unchanged base-work Finish Now cost. The host uses elapsed-time boundaries so a boost cannot apply beyond its expiry or to time before purchase.

Three presentation defects were found and corrected before packaging:

- Optional empty template fields hid Overdrive names and descriptions. The actual formatter now falls back to the original name/description when a template is empty or missing. Executable discovery checks cover both cases for all three stages.
- Resource descriptions originally selected the no-room text using rounded awards. They now use the original raw 10%/50% capacity fraction, matching the host's strict gate even at fractional boundaries.
- The retained packing upgrade initially appeared before the new resource bundles because of host snapshot order. Resource rows now follow the original `BR11` through `BR43` sequence, with Improved packing skills last, matching the source store grouping.

The controller copies only local presentation metadata onto host offers. It cannot replace the host price, quantity, XP, revision, eligibility, capacity, multiplier or expiry. New confirmations have once-only purchase revisions and maximum accepted price/quantity limits; actual host commands, stale rejection, smaller Fill quotes, save/reload and missing/hostile metadata are exercised by the store discovery checker.

Additional review checked repair crossing half health during expiry, paused/upgrading Hatcheries, independent queues, active production at purchase, offline expiry and old saves. Existing privacy, source assets, native account `.sav` handling, world-save behavior, graphics defaults and compressed transport remain intact.

A separate read-only C++/Slate review found no concrete signature, include, macro-guard or fixture-linkage error in the new UI. The prior editor `InputCore` dependency is retained and checked by the direct-module dependency guard. These reviews and portable compilations do not establish UHT/UBT compatibility or replace a Windows Unreal build. See `VALIDATION.md` for actual results and unexecuted engine checks.
