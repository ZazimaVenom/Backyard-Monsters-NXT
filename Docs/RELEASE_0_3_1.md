# Backyard Monsters NXT 0.3.1 — Railgun

This complete source update continues from the user-tested 0.3.0 build. It adds the original overworld Railgun, building 118, using its source economy, combat rules, artwork and sound.

## Building and upgrades

Find **Railgun** under **Buildings → Defensive**, including while its requirements are locked. Construction unlocks at **Town Hall 5** and costs **2,000,000 Twigs, 2,400,000 Pebbles and 1,600,000 Putty**. The original construction time is twelve hours before the existing host time multiplier. Town Hall 5 allows two Railguns; Town Hall 6 and above allow three. All eight source upgrade levels use the existing paid workers, repair, move, cancellation and experience systems.

Native blueprint and building details distinguish acquisition range from the longer piercing beam. The source description calls the line of fire infinite, but the actual source implements a finite 1,600-pixel beam; the UI and runtime use the finite rule.

## Original combat and presentation

The Railgun acquires visible ground attackers. Its beam can strike multiple eligible ground attackers along the original isometric segment, including incidental cloaked/burrowing monsters; flying and temporarily untargetable blinking units are excluded. Source acquisition, aiming and muzzle offsets differ and are kept distinct. Health scales damage, and supported Stronghold bonuses and Putty armour remain applicable.

A dedicated host-controlled source clock governs initial arming, reacquisition and steady fire. The beam damage happens on the host. Clients reconstruct the original particles, trail and sound from a compact event. Aiming uses the original directional sheet, independently of the static base; two additional base composites are derived from original layers, with every pre-existing asset retained unchanged.

Ordinary rivals can buy and upgrade Railguns through the same host rules. The 15% permanent beginner cohort retains its existing restrictions. Native account saves, the established bot/world save route, compressed state updates and the automatic 60 FPS cap remain included.

Captured Map Room sites also receive a repair fix: inactive sites now settle elapsed repair time when viewed, including after restart. Active invasions retain their own combat-time accrual, so viewing cannot grant extra repair progress during a raid.

## Scope and upgrade

Source Jar, Vacuum, global Tower Overdrive and Railgun fortification branches depend on separate systems and are outside this increment. Detailed source evidence, timing/renderer adaptations and tests are recorded in `RAILGUN_SOURCE_AUDIT.md` and `VALIDATION.md`. This update does not claim the entire original game has been recreated.

Open `BackyardMonstersNXT.uproject` normally and rebuild host and clients from the same 0.3.1 source. When moving progress to a new project folder, stop the host and copy its complete **Saved** folder. No setup script is required.

## Validation

All 23 final checks passed, including 263 production-C++ test bodies/277,535 assertions, 193 Python tests and the new host/UI/presentation regressions. Exact results and source hashes are recorded in `VALIDATION.md`. Unreal Engine 5.8 is unavailable in this environment: Windows UHT/UBT, cooking/packaging, native Slate rendering and live multiplayer must still be validated in the engine. Portable production-C++ tests do not certify those engine operations.
