# Backyard Monsters NXT — original Missions

Version **0.2.3**, continuing from the user-confirmed working **0.2.2.1** baseline.

## Added

- **53 original missions:** 35 resource-reward missions, 14 monster-reward missions and four Juicer milestones, using the supplied source IDs, text, ordering, prerequisite chains and reward amounts.
- **Native Quests HUD:** the original compact mission list with ready entries first, five normal rows, scrolling, minimized/expanded states and original mission detail artwork. It appears at home and yields input correctly when hidden, visiting, fighting or viewing the world map.
- **Host-owned progress and claims:** completed-building maxima, resolved mushroom counts, source collector records, completed unlocks and committed Juicer conversions drive progress. Ready state latches; prerequisite missions must be claimed before dependent missions appear.
- **Original resource rewards and XP:** mission resources may exceed Silo capacity, within the existing host numeric bound. Nominal source rewards determine XP; missions do not grant RP.
- **Monster rewards with explicit consent:** the UI shows what fits in Housing and what would be lost. Partial or zero-capacity claims require confirmation; changed Housing/research invalidates stale confirmation. Gifted locked species can be used without granting their normal Locker unlock or research access.
- **Rival participation:** bots collect one eligible source mission through the same authoritative path on every seventh scheduled decision, preserving their ordinary building/training/combat schedule.

## Original assets and source fidelity

All 6,562 existing SourceAssets files remain unchanged. The mission preparation checks 97 existing original image files and original SWF layout relationships. Named images absent from the supplied source use documented alternatives from that same source; `MISSION_ART.md` identifies these substitutions instead of presenting them as exact missing artwork. Original localization and 21 relevant source files are retained with hashes.

The selected missions exclude blocked, external-platform, siege, unsupported tribe/tutorial and Inferno content. This update does not claim a completed original tutorial, achievement screen or 100% recreation. `MISSIONS.md`, `MISSIONS_NATIVE_UI.md` and `STATUS.md` describe the implemented boundary and native adaptations.

## Persistence and compatibility

Mission state is an optional versioned extension in the existing host world. Existing accounts, native account `.sav` files, save cadence, progress, bots and online configuration retain their existing paths and methods. Migration uses provable completed levels/unlocks and existing mushroom counts; it does not invent historical banking/conversion records or past mission claims. Accepted mission monster grants retain proof for locked stock across Housing, Bunker, deployment and pending Juicer journeys.

The established compressed snapshot transport and automatic 60 FPS graphics defaults remain. Static mission text/art is loaded locally; only owner progress and claim quotes are transmitted. Missing local mission data reports a visible status instead of silently pretending the feature is unavailable.

## Opening the full source

Extract into the new `BackyardMonstersNXT-v0.2.3` folder and open `BackyardMonstersNXT.uproject` normally. The archive contains the complete project/plugin/source assets and no old compiled modules. To retain an existing host's progress, stop that host and copy its complete `Saved` folder into the new project before resuming. Keep the original as a backup and never distribute host save data to clients. Rebuild the host and clients from the same source version.

## Validation

See `VALIDATION.md` for final executed results and exact scope. Tests cover real fresh-host snapshots, actual controller enrichment/command admission and actual mission selection/claim handlers, alongside existing construction discovery, full simulation and transport checks. Native Unreal/Windows compilation, Slate rendering, cooking and packaged multiplayer of this version have not been run in this environment.
