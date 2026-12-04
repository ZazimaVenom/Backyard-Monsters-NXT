# Backyard Monsters NXT 0.3.9.1 — Large-world hosting and account creation fix

The 0.3.9 host could not start with 5,000 configured rivals. Every backyard required a sector in one fixed 500×500 Map Room region; its legal sectors ran out before all bots were placed. The login screen then reported “No legal main-yard sector remains on this host’s world map.” This was a world-startup capacity defect, before account `.sav` creation.

## Fixed

- The host now expands the world using additional regions derived from the original bundled map. A 5,000-rival world receives a 1500×500 map with room for player registration. Larger configured populations and later account growth expand it further.
- Existing backyards keep their coordinates, armies, resources and progression. Existing territory ownership, damage and surrounding defenses remain intact. No bots are deleted or reduced to avoid the failure.
- The seven-cell home separation, original source terrain, outpost layouts, fortifications, capture rules and progression gates remain in use. Added regions are an NXT hosting-capacity extension.
- Versioned map saves retain expanded dimensions. Existing version-1 map saves load as their original 500×500 world and expand without resetting it. Lowering the active bot setting does not shrink the saved world or remove dormant rivals.
- Map panning, Find Base, coordinate Jump, client requests, server viewport validation and distant attack prices support the expanded dimensions. Network map responses remain bounded windows rather than transmitting the entire expanded world.
- Registration remains independent of the simultaneous online-player setting. This fix does not claim infinite hardware capacity or a live 100-player load benchmark.
- This full-source project's `DefaultGame.ini` is set to **5,000 rivals**, matching the reported host configuration. The normal default online-player cap remains **100**.
- Native host-only account `.sav` storage, the separate existing world/bot saves, hourly autosaves, beginner rivals, compressed networking and the 60 FPS preset remain included.

## Validation

The exact 5,000-rival startup failure was reproduced against the unmodified 0.3.9 source. The corrected production simulation is tested with 5,000 rivals and 100 new accounts, save/reload and further registration; it also exercises migration from an older world and larger rival counts. Current executed counts and receipts are in `Docs/VALIDATION.md` and `Docs/DELIVERY_INTEGRITY.json`.

Portable C++ and source/UI contract checks are not a native Unreal Engine Windows build. Unreal, Windows packaging, real Slate rendering and socket/load testing are unavailable in this environment.

## Use

1. Stop the old host and keep a backup of its complete `Saved` folder. **Do not delete or reset existing saves.**
2. Extract the complete `BackyardMonstersNXT-v0.3.9.1` project. Open `BackyardMonstersNXT.uproject` normally and package it again through Unreal. Keep your existing host/client connection settings.
3. Run the rebuilt package. The sign-in screen should show **0.3.9.1**. The existing 0.3.9 executable cannot receive this C++ correction without rebuilding.

Use matching host/client builds. If returning to an older version, restore the matching pre-upgrade `Saved` backup; older code does not understand expanded version-2 map saves.
