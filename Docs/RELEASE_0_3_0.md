# Backyard Monsters NXT 0.3.0 — defensive traps

This full-source update continues from the user-tested 0.2.9 baseline with two original defensive buildings.

## New gameplay

| Building | Unlock | Resource cost | Trigger | Blast |
| --- | --- | --- | --- | --- |
| Booby Trap | Town Hall 2 | 1,000 Twigs, Pebbles and Putty each | Ground attackers within 20 source pixels | 1,000 base damage, 50-pixel radius, distance falloff |
| Heavy Trap | Town Hall 4 | 50,000 Twigs, Pebbles and Putty each | Crabatron, Project X or D.A.V.E. within 20 source pixels | 10,000 base ground damage, 90-pixel radius, distance falloff; half damage to nearby air units |

Both are visible under **Buildings → Defensive** even before unlocking. Their physical footprint is one placement cell; blast radius does not inflate placement size. Original construction takes five seconds before the existing host time multiplier. Normal workers, paid placement, Town Hall quantities and construction cancellation remain authoritative. Trap placement remains selected after each successful purchase, pauses while workers are occupied, and stops safely when funds or the quantity allowance run out. Escape and Home cancel it, including when an older placement acknowledgment arrives later.

Traps remain concealed from visiting/invading clients until detonation. They do not block monster paths or become normal attack targets. Traps are single-use: a spent trap disappears from the saved yard and its owner must pay to construct another. Ordinary rivals can build and replace traps through the same host rules; the 15% beginner cohort remains restricted to its starter profile.

A completed, unused trap can be recycled through its native confirmation panel for 50% of the original resource cost. The panel shows the actual refund and any storage overflow; the host rejects stale quotes or duplicate requests. Unfinished construction retains its existing full cancellation refund. Detonated traps cannot be refunded.

Presentation uses the bundled original trap and destroyed images, source scorch artwork and original sound. Post-blast records allow a resumed battle to restore spent visuals without replaying old sound. Native presentation still requires an Unreal playtest.

## Persistence and compatibility

Pending trigger timing and post-blast history are saved on the host. Consumed source-site traps use validated removal records so source-template restoration cannot recreate them. The shipped 26 Map Room templates contain no trap buildings; source-site positive tests use an explicitly synthetic template, without changing original content. Main backyards can use traps normally, including while participating in the world map.

The original Flash capture-score condition for traps is contradictory. NXT excludes traps from the Map Room damage denominator to remain consistent with its normal battle objectives and avoid consumed traps changing capture thresholds. A completed detonation is always consumed, including when its initial target leaves before impact. Exact source behavior and these adaptations are recorded in `TRAPS_SOURCE_AUDIT.md`.

All prior features, 6,564 original source assets, native account `.sav`, existing bot/world persistence, compressed state transport and default 60 FPS remain. No new external game dependency is introduced.

Open `BackyardMonstersNXT.uproject` normally. If moving existing progress to this new folder, stop the host and copy its complete **Saved** folder. Rebuild the host and clients from the same 0.3.0 source.

## Validation

The final executed checks and source hashes are recorded in `VALIDATION.md`. Unreal Engine 5.8 is unavailable in the preparation environment, so native Windows compilation, packaging, rendered Slate layouts and live multiplayer still require engine validation. Portable production-C++ tests do not certify those engine operations.
