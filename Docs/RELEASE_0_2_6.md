# Backyard Monsters NXT 0.2.6

This complete source update fixes the clipped in-game menu controls and continues the original General Store's production and repair systems. It includes the project, plugin, original assets and all previously delivered features.

## Visible session controls

The previous menu had a fixed height too small for its contents, hiding its Stop Host/Log out action. Help text now occupies a scrollable area while Return to yard, General Store, Stop Host/Log out and the explicit Exit Game button remain outside it. Pending network commands cannot disable the local leave/exit actions.

Exit Game uses Unreal's normal quit path. When host shutdown saving is enabled, it first requests a host save. A failed save keeps the game running and displays a bounded error inside the menu so the host can retry. Client exit never asks another player's server to stop or save. Existing GameInstance shutdown and server-lock handling remain intact.

## Production Overdrive

Open **General Store → Speed Ups → Boosts & Repairs**, or use the shortcut on a collector. The original POD purchase costs **200 Shiny** and lasts **12 hours**. It doubles the resources produced by each completed collector batch and the owner's empire resource income. It also doubles original collector animation frame advance.

Collector capacity, time between batches, damage penalties, collection rules and administrative timing settings keep their existing roles. The boost uses an absolute host expiry and survives saves/restarts without being renewed. Buying an already active boost is refused; work and income before purchase do not receive a retroactive bonus. Bots can buy through the same host rules using a bounded policy and retained Shiny reserve.

The supplied Flash source handles exact expiry differently online and during offline catch-up. NXT consistently grants the boosted amount to a batch ending exactly at expiry, then uses normal production for following batches. This deliberate normalization and source references are recorded in `PRODUCTION_REPAIR_SOURCE_AUDIT.md`.

## Ordinary and instant yard repairs

**Start all repairs (free)** begins normal gradual repairs across eligible damaged buildings. The separate **Repair All Buildings** purchase shows the host's instant-repair quote and requires confirmation. Its original price sums long active repairs, applies the source time cost and adds ten Shiny for each active repair exceeding five minutes. Short active repairs do not add a charge.

As in the supplied source, the instant effect heals all damaged buildings, including idle damage. The confirmation distinguishes the active repairs used for pricing from all damaged buildings affected. A completed damaged or destroyed General Store can still access FIX. Missing or unfinished Stores cannot use the instant purchase; ordinary free repairs do not require a Store.

Repairing restores health while retaining paid construction/upgrade work, workers and training queues. It does not grant construction XP or finish an upgrade. The host checks ownership, invasion state, purchase revision, price and the confirmed damage/building identity. A compact identity key keeps large yards within existing command-size limits. Accepted purchases and replay protection use the current world-save path.

## Updating and verification

Extract `BackyardMonstersNXT-v0.2.6` and open **BackyardMonstersNXT.uproject** normally. Rebuild the host and clients from this version. To retain progress, stop the old host and copy its complete **Saved** folder into the new project. Do not inherit compiled Binaries or Intermediate directories. No setup script is required.

Account records remain host-only native `.sav` files. Existing world, bots, quests, store state and map progress retain their established host save. Original source textures, sparse construction page sizing, quests, Planner, earlier combat systems, network optimizations and the automatic 60 FPS cap remain included.

`VALIDATION.md` records current executed portable checks and exact source hashes. Native UI tests are included for menu visibility, pending actions, save-failure feedback, production/repair confirmations and resize/DPI layout. Unreal Engine is unavailable in the preparation environment, so Windows UHT/UBT compilation, cooking, rendering and packaged host/client execution have not been run here. This is a further implemented recreation milestone, not a claim that every original game system is complete.
