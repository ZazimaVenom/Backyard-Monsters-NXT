# Backyard Monsters NXT 0.2.9 — permanent beginner rivals

This update builds on the user-tested 0.2.8 full source. It keeps opponents available for new players after the rest of a server has progressed.

## Gameplay

- **15% of active rival bots remain at starter strength.** With the default 1,000 rivals, that is 150 beginner opponents. Smaller nonzero populations round up to a whole rival.
- Beginner rivals gather resources, repair damage and train/attack with **level-one Pokeys** using the ordinary host costs, capacity, raid and protection rules. They do not unlock, upgrade or obtain advanced armies, structures or territory.
- **Rankings → Beginner rivals** lists the selected active beginner opponents with their level and Town Hall information. Global RP positions remain visible. Scout opens the real rival yard through the existing host-controlled flow.
- The other bots retain their normal progression and behavior.

## Existing servers

Copy the complete existing host **Saved** folder into the new project while the host is stopped. Open `BackyardMonstersNXT.uproject` normally and rebuild using the normal Unreal workflow. The host selects a stable share of its configured active bot identities. Progressed selected bots receive varied starter yards; identity, RP, wins/losses, Shiny, protection and logs are retained. Advanced buildings, upgrades, armies and territories are removed only from that selected beginner group. Conversion waits if a relevant invasion is active.

Already-normalized beginner yards retain ordinary damage, repairs, resources and paid Pokey queues across restarts. The default percent is exposed in **Project Settings → Plugins → Backyard Monsters NXT → Rivals**. Zero disables the special cohort; unselected bots resume normal behavior. The active bot cap still governs dormant saved bots.

Rebuild **both host and clients** from 0.2.9: the native Rankings request now carries the filter. Existing account `.sav`, bot/world save route, original assets, compressed update system and default 60 FPS preset remain in place. No new third-party dependency is introduced.

## Validation

See `VALIDATION.md` for the executed checks and their dependency hashes. Unreal Engine 5.8 is not installed in the preparation environment: a native Windows build/package and engine playtest remain required. Portable production-C++ checks are not a substitute for those engine checks.
