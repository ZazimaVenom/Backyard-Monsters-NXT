# Backyard Monsters NXT 0.3.8 — Building recycling and Inferno quests

This full-source release continues from the user-tested 0.3.7 Inferno map and combat build. It adds completed-building recycling and 31 reachable quests from the original Inferno catalog. The project remains an ongoing recreation; complete original-game parity is not claimed.

## Completed-building recycling

Select a completed building in your own peaceful surface or Inferno yard and choose **Recycle building**. The original-art confirmation shows the current capped refund and any contents that will be lost. The host validates the exact refund and contents quote before changing the yard. Producers show their live stored resources and an explicit maximum loss, including production completed before confirmation.

- Refunds total all attained construction/upgrade resource costs, then return half, rounded down. Shiny is not refunded. Storage limits apply before a Silo is removed; existing wallet balances survive the resulting lower capacity.
- Housing and Compounds cannot be removed if the remaining capacity cannot hold the trained army. Active research, occupied champion storage, stocked Chaos weapons and pending Juicer deliveries have their appropriate restrictions.
- Recycling a Hatchery or Hatchery Control Center discards only its own queue without refunding that queue. Cancelling training first remains the way to recover its cancellation refund. Occupied Bunker garrisons and uncollected producer resources are also disclosed before removal.
- Recycling a Locker or Strongbox cancels its active unlock and credits the separate capped unlock refund before the building refund. Learned monsters and research remain learned.
- Inferno structures and surface Chaos structures refund the Inferno wallet. Surface construction refunds surface resources. The command cannot remove a foreign building or repeat a refund after removal or reload.

Town Hall, Under Hall and Cavern remain protected. Map Room recycling is excluded because its original departure and outpost-abandonment flow is not implemented. Captured-site structures and decorations retain their existing separate handling. Unused traps keep **Recycle trap**; unfinished construction and upgrades retain their existing cancellation controls. Recycling does not introduce persistent MR3 creature health or change the existing count-based army model.

See [BUILDING_RECYCLING.md](BUILDING_RECYCLING.md) for exact source rules and native confirmation details.

## Original Inferno quest progression

Enter your own Inferno yard after the existing Cavern and Descent unlock. Its native **Quests** panel now tracks original construction, upgrade, monster-unlock and single-collector banking objectives. Surface quests return when you return to your backyard.

The 31 missions use source prerequisites and rewards, the Inferno resource wallet, Inferno army space and Inferno experience. Resource rewards follow the original quest exception to ordinary storage capacity; the host numeric limit still applies. Monster rewards use the currently available Housing, with an explicit confirmation if some cannot fit. Claims are once-only and persist with the owning realm. Merely changing yards cannot copy or recollect rewards.

Ordinary progressed rivals collect earned Inferno quests within their existing bounded decision schedule. Permanent beginner rivals retain their low-level Pokey behavior. The original source's inconsistent IUC5 unlock condition/reward is documented and clarified in the native quest presentation. Seven unreachable source records depend on absent prerequisite identities and remain excluded rather than receiving invented conditions. Exact original rows, source references and exclusions are in [INFERNO_MISSIONS.md](INFERNO_MISSIONS.md).

Original quest frames, buttons, resource artwork, building illustrations and monster portraits are reused. Four additive IC portrait crops derive from original pixels; all previous source assets remain included.

## Full source and existing games

Open **BackyardMonstersNXT.uproject** normally from the complete **BackyardMonstersNXT-v0.3.8** folder. Rebuild host and clients together. The plugin imports its bundled SourceAssets automatically; no folder picker or setup script is required.

For an existing host, stop the game and retain a copy of its complete `Saved` folder before moving that folder to the new project. Native account `.sav` files and the existing separate world/bot data remain authoritative. No external account service or new cryptography dependency is added. Existing hourly saves/logout retention, 100-player default cap, 1,000 rivals, 15% beginner cohort, one-hour defense shields, compressed/delta networking and 60 FPS preset remain included.

Once 0.3.8 saves Inferno quest progress, 0.3.7 cannot read those new quest records. Use the retained pre-update `Saved` copy if you roll back; keep the updated save for returning to 0.3.8.

## Validation

See [VALIDATION.md](VALIDATION.md) for executed checks and exact results. Source/data checks, production simulation tests through explicit Unreal adapters, native UI helper tests and compressed-payload checks are provided. **UE5.8/Windows compilation, UHT/UBT, cooking, rendered Slate and live multiplayer were not executed in this environment.** Portable checks do not establish engine rendering, socket bandwidth or 100-player server capacity.
