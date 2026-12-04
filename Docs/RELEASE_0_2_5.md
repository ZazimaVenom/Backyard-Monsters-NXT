# Backyard Monsters NXT 0.2.5

This full-source update continues the original game's General Store and fixes the reported construction page-two distortion. It includes the project, plugin, all earlier source assets and all previously delivered systems.

## Construction pages

The grid now reserves all five columns and two rows on every page. A single remaining Monster Academy card stays in the first position with the same 120 × 160 dimensions as page one. Empty positions do not draw or accept input. The grid scales uniformly when the viewport is smaller, and each original image retains its own aspect ratio. The previous/next controls remain outside the grid.

## General Store resources

The Resources category contains the original 10%, 50% and Fill offers for Twigs, Pebbles, Putty and Goo, alongside the existing packing upgrade. Their names, descriptions, order and icons come from the supplied Flash source. Prices, fractional rounding, nominal experience and storage gates follow that source.

The host quotes each purchase. The player confirms the maximum Shiny price and quantity before sending the request; the host recalculates the current offer and rejects changed capacity, increased cost, repeated requests and unavailable purchases. A Fill purchase can become cheaper if resources arrive while the confirmation is open. Missing local product data disables the affected offers with a matching-package message.

## Hatchery Overdrive

| Stage | Speed | Duration | Shiny |
| --- | --- | --- | --- |
| Hatchery Overdrive | 4× | 1 hour | 30 |
| Hatchery Overdrive Stage 2 | 6× | 1 hour | 50 |
| Hatchery Overdrive Stage 3 | 10× | 1 hour | 100 |

Open General Store → Speed Ups → Hatchery Overdrive, or use the shortcut beside Hatchery and Hatchery Control Center queues. The screen shows the active multiplier and remaining time. Buying the same active stage again is blocked. Different stages retain their own expiry times, and only the highest active stage applies; lower stages continue counting down.

Overdrive accelerates Hatchery production, including work supplied by the Control Center. Expiry is applied at its actual boundary during long elapsed intervals, save/reload and offline catch-up. Damage, construction work and full Housing retain their existing pause rules. Timers continue while paused; a purchase does not accelerate time before it was bought. Research, building work and the original Control Center Finish Now price are unchanged.

Rival bots can use the same host purchase commands. Their bounded purchase policy retains a 250-Shiny reserve; this is an NXT bot adaptation, not an original Flash bot feature.

## Updating

Extract the complete archive into its new `BackyardMonstersNXT-v0.2.5` folder and open `BackyardMonstersNXT.uproject` normally. Rebuild the host and all clients from this version. To retain host progress, stop the old host and copy its complete `Saved` folder into the new project. Do not carry over compiled `Binaries` or `Intermediate` folders.

Account records remain native host-only `.sav` files. World, rival, mission and economy state retain the existing host world save. The optional new purchase ledger and absolute boost expiry fields read older saves without changing the established world schema. Copying only `SaveGames` does not preserve the world.

Original source textures, normal-map prevention, custom depth, terrain, workers, quests, Planner, HCC, Juicer, combat and earlier fixes are retained. The automatic 60 FPS cap and compressed state transport remain in place. Store artwork and descriptions are loaded locally rather than repeated in network snapshots.

## Verification and remaining scope

`VALIDATION.md` records the current executable checks and their limits. These include actual host purchase and scheduler code, extracted production UI/controller methods, saved-state round trips, original-art provenance and retained feature regressions. Native Slate layout and interaction tests are included for construction pages and the store.

Unreal is not installed in the preparation environment: UHT/UBT, Windows compilation and packaging, native Slate rendering and packaged host/client play have not been run here. This is the next implemented recreation milestone, not a claim that every original game system is finished.
