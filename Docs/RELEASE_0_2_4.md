# Backyard Monsters NXT 0.2.4 — original Yard Planner

The user confirmed the preceding 0.2.3 Quests build working. This update adds the original Yard Planner building and its native planning screen while retaining the full project, plugin, original assets and existing gameplay.

## What to find in game

Open **Buildings → Buildings**. **Yard Planner** is visible even before its Town Hall level 3 requirement is met. It costs **250,000 Twigs + 250,000 Pebbles**, takes **12 hours** at the default construction multiplier, and is limited to one per home yard. Select the finished, fully repaired structure to open its planning screen.

The Buildings category now contains **11 cards across two pages**. Monster Academy appears on the second page; Juicer, Hatchery Control Center and the other existing buildings remain available.

The planner uses the original type-specific footprint symbols, including each wall level. Click an eligible building to pick it up, choose a new position, then click to submit that move. Tower-range overlays, the original 0.3/0.75/1.2 zoom steps, bounded panning, building information and an Expand Yard shortcut complete the default old-planner workflow. Cancel a preview without moving the real building.

Every move passes the owning host's placement, ownership, work/health and battle checks. A stale preview cannot overwrite another accepted position change. Accepted coordinates are retained by the existing world save. Rivals can construct this building through the same rules and retain their existing layout-management behavior.

## Source fidelity and compatibility

`YARD_PLANNER.md` and `PLANNER_ART.md` identify the supplied source branch, original artwork and exact retained adaptations. This implements the original **default old planner**, not the separate later loadout system. Existing NXT integer placement cells and collision sizes remain compatible with established yards; the original Flash planner's finer 5-pixel snapping is not enabled. Existing move restrictions also continue to protect ongoing work and Juicer journeys.

Planner labels, artwork and range descriptions are loaded from the local package. The host sends only the small access state and ordinary yard changes through the existing compressed transport. The 60 FPS default, graphics preset, account `.sav` files, world/bot persistence, autosave behavior, quests and multiplayer configuration remain.

## Full-source update

Extract the complete archive into **BackyardMonstersNXT-v0.2.4** and open **BackyardMonstersNXT.uproject** normally. To transfer an existing host, stop it first and copy its complete **Saved** folder into the new project; retain the old copy as a backup. Keep old compiled Binaries/Intermediate files out of the fresh source folder. Host and clients should be rebuilt from this same version; the Menu shows compiled client and host versions.

## Validation

See `VALIDATION.md` for the final executed checks and their exact limits. Included checks exercise the real simulation, controller enrichment, construction paging and planner command path. Native Unreal/Windows compilation, Slate rendering, cooking and packaged multiplayer of this version cannot be run in this environment and are not claimed as completed.
