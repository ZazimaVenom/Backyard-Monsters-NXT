# Original resource bundles and Hatchery Overdrive: native UI

Version 0.2.6 extends the Speed Ups second page to **Boosts & Repairs**, adding Production Overdrive and Repair All Buildings before the three Hatchery stages. The existing flows below remain; see `PRODUCTION_REPAIR_NATIVE_UI.md` for the new actions and validation scope.

The General Store now exposes all twelve original main-yard resource products (`BR11`–`BR43`) in Resources, alongside the existing Improved Packing Skills storage upgrade. Speed Ups has the existing building-work page and the original Hatchery Overdrive page containing `HOD`, `HOD2`, and `HOD3`. Native cards use the retained source store icons and locally loaded source titles/descriptions; dynamic resource quantities, prices, XP, capacity, availability, and timers come from the owner-only host snapshot.

New consumables use a separate review/confirmation dialog. It displays the selected resource quantity and XP or boost multiplier/duration, exact current Shiny price, and wallet balance. The action freezes the host revision and maximum price; resource purchases additionally freeze maximum quantity and storage capacity. A changed revision, more expensive/larger offer, changed capacity, unavailable product, busy connection, scouting another yard, or invasion disables confirmation. Passive production can make a Fill purchase smaller and cheaper within those agreed limits. The host recalculates every purchase and remains the authority.

Back to Store and close clear the pending quote without submitting anything. A successful purchase returns to the selected store category. The source Hatchery and Hatchery Control Center expose an Overdrive shortcut and the active host multiplier/expiry countdown; the maximum active tier disables the shortcut, while the store still permits other eligible tiers. Parallel tiers keep separate timers and only the strongest active tier applies. Hatching countdowns use the host's expiry-aware wall-clock ETA; raw base-work values remain available for the original Finish Now calculations.

Source icons keep their fixed 72×73 store frame, and dialog text uses explicit wrapping widths. The complete dialog scales down proportionally for smaller viewports; card artwork is not stretched to fill spare page space. No payment, account, or external service UI was added.

## Native automation

Run `BackyardMMO.UI.StoreOriginalProductsQuotesAndOverdrive` in the Unreal Editor automation window. It creates a real simulation save fixture and passes its snapshot through the actual player-controller enrichment path and actual native widget builders. It covers:

- All twelve resource rows and all three Overdrive titles/descriptions/art paths.
- Confirmation layout, action visibility, and fixed icon aspect at 1920×1080, 800×600, 640×360, and 720×1280, each at 1.0, 1.5, and 2.0 DPI.
- Actual confirmation-helper payloads accepted by the simulation; frozen-revision rejection, pending repeat suppression, cancel-without-command, and active Overdrive clock/shortcut visibility.

The optional fixture bridge exists only under `WITH_DEV_AUTOMATION_TESTS`. Its action hook calls the same production confirmation helper bound to the visible button; it does not simulate pointer routing or claim a screenshot/GPU comparison. The editor test depends on the existing native Slate multi-paint geometry harness.

These engine tests have been supplied but were not executed in the source-editing environment because Unreal Engine is unavailable. Offline source validation and extracted production-helper checks are separate evidence and do not establish Windows compilation or in-engine visual correctness.
