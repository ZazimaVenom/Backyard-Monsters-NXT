# Backyard Monsters NXT 0.2.7 — Monster Lab

This complete source update adds the original Monster Lab building, research, native screen, animations and ten combat powers to the user-tested 0.2.6 baseline. It retains the project, plugin, original assets and previous game systems.

## Finding and building the Lab

Open **Buildings → Buildings → page 2**. Monster Lab is visible even before its prerequisites are met. The original single-Lab limit begins at **Town Hall 5**, with Monster Locker 3 and Monster Academy 2 also required. Its three building levels retain the original construction costs, times and prerequisites. The existing fixed construction grid and proportional card artwork are retained.

Select a completed Lab to open **Monster Laboratory**. Its original ten rows, portraits, detail artwork, source names and descriptions are backed by authoritative research state. Each power has three research levels, requiring the corresponding Lab level and an unlocked monster trained at least one level higher than the requested power.

## Research and spending

Putty starts one timed job. The original absolute deadline continues through building damage, invasions and host downtime. Research does not consume a construction worker or award construction XP. Building upgrades wait until research finishes or is cancelled.

The separate original Shiny routes are instant research and Finish Now for an existing job. Both show a host quote and require confirmation. Cancellation also requires confirmation, showing paid Putty, the amount returned to available storage and any overflow lost. A stale job, price, revision or reduced refund cannot silently use an old confirmation. Old saves load without fabricated powers.

## Actual battle powers

| Monster | Original Lab power |
| --- | --- |
| Bolt | Teleportation |
| Fink | Claws |
| Bandito | Whirlwind |
| Fang | Venom |
| Eye-Ra | Airburst |
| Brain | Invisibility |
| Project X | Acid Spores |
| Wormzer | Splash Damage |
| Teratorn | Ricochet |
| D.A.V.E. | Rockets |

Powers apply to real host-resolved combat, including eligible Bunker defenders. Defenders use their owner's research; a visitor's powers do not replace it. Research, projectile impacts, poison, targetability and damage remain host decisions. Rival bots build and research through the same progression and paid command rules. Missiles and poison retain their captured damage when host settings change before a reload. Missiles targeting a defender that has already returned to its Bunker are discarded, preserving its stored inventory and valid saved state.

The implementation follows the supplied source's active monster classes. Some advertised source effect arrays differ from those classes, especially Brain, Bandito and Project X. The native screen keeps the original names and descriptions without presenting contradictory numeric effect arrays. `MONSTER_LAB_SOURCE_AUDIT.md` documents these differences, the original clocks, and the correction to Eye-Ra's stale-coordinate splash calculation. This update does not silently rebalance every existing unpowered monster.

## Original animated presentation

The Lab's original 32/5/5-frame layers animate independently during research. Powered monsters use the original available invisible row, blink opacity, rotating facing, airburst jump, venom icon, rocket strip and fireball artwork. Live projectile identities support recovery between snapshots and prevent duplicate flight visuals. All 6,562 previous source assets remain byte-identical; two additional images are derived from original pixels for the Lab base and correctly padded venom icon.

The source Magma glow filter is not reproduced exactly by the existing native sprite material. Native rendering and complete original-game visual parity are not claimed. See `MONSTER_LAB_PRESENTATION.md` for the implementation and remaining presentation limits.

## Updating and validation

Extract **BackyardMonstersNXT-v0.2.7** and open **BackyardMonstersNXT.uproject** normally. Rebuild the host and clients from the same version. To retain progress, stop the old host and copy its complete **Saved** folder into the new project. Do not copy old Binaries or Intermediate directories. No setup script is required.

Accounts remain host-only native `.sav` files. World, bots, quests, map progress and Lab state use the established host world save. The Exit Game/menu fix, 60 FPS defaults, network compression, quests, Planner and previous store purchases remain included.

`VALIDATION.md` records the executed final checks. Portable C++ checks use explicit Unreal adapters; included native UI tests are separate. Unreal Engine is unavailable here, so Windows UHT/UBT compilation, cooking, rendered Slate/Board checks and packaged host/client play have not been run in this environment. The user confirmed 0.2.6 working; this new version still needs its own engine build and playtest. Remaining original systems are listed in `STATUS.md`.
