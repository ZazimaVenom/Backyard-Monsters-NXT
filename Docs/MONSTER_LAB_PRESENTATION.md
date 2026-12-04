# Monster Lab presentation

Building 116 uses its original shadow/top artwork and the three original research strips. The 32-frame central strip and two 5-frame side strips have separate source counters and stable per-building/per-layer starting poses. They advance on the original 40Hz display clock's 3-or-10 cadence, use the slower mode during battle or when yard creatures are present, and hold their last pose when research stops. Repeated snapshots do not restart those clocks. Damaged or destroyed Labs use their original damaged/destroyed composites without intact animation overlays.

`Tools/prepare_lab_presentation.py` derives one static base from the original shadow/top layers, keeping animation pixels out of that base. The runtime places the intact animated strips at their authored offsets. This preserves their independent 32/5/5 periods instead of prematurely resetting both side strips when the central strip wraps. All original source image bytes remain unchanged.

Powered monster presentation follows authoritative battle state:

- Bolt retains the original sprite at 30% opacity during Blink; positions and targetability remain host decisions.
- Brain uses the existing original invisible row, including while moving. Interpolation cannot replace that row with an ordinary walking pose.
- Bandito's source rotation counter selects its original facing columns. The display interpolates received rotation; it does not rotate or distort the flat sprite quad.
- Eye-Ra rises 40/60/80 source pixels using the original 0.4-second `Sine.easeOut` motion, then remains at the summit until its authoritative airburst/death state arrives.
- Fang venom uses the original status icon above the affected monster. The supplied image is 14×22 while the original descriptor requests 16×26; preparation copies the existing pixels unchanged into a transparent 16×26 bitmap. It does not stretch them.
- DAVE missiles use the original 32-direction rocket strip and the actual `FIREBALL.Setup` bitmap origin, centered at 8,8. Teratorn uses the retained original fireball artwork for its host-authored flights and bounces.

Live offensive projectiles are reconciled by their host identities, with at most 128 live projectile visuals. Between snapshots, the display follows the last host position and velocity for at most a quarter second and never projects past the target. Launches that occur and finish between snapshots can use the existing bounded transient-effect pool. Seen identities prevent duplicate launch copies; a later live record replaces its transient fallback. Battle/yard transitions remove projectiles and status children. These effects never decide damage, targets, poison, bounce counts or research.

The active Project X `AOEDamageOnDeath` implementation has no acid-pool visual callback. Its ordinary death effect is retained; no invented acid pool is substituted. Other area powers retain their real combat and ordinary attack/death effects rather than displaying an unrelated replacement animation.

## Verification and limits

Seven Python tests check independent frame counts and source offsets, source hashes, every strip's cell bounds, exact base composition, exact venom pixels/padding, the active rocket origin, manifest records and repeatable preparation. Two included native test bodies exercise the actual animation/UV helpers over independent 32/5/5 clocks, changing activity/slow states, repeated snapshots, all 32 rocket directions, Brain's invisible row and Eye-Ra's easing. These bodies also execute in the portable C++ adapter runner; they do not instantiate or render an Unreal Board.

`python3 Tools/OfflineValidation/check_lab_presentation.py --record` additionally compiles the actual Board layer, monster-state, projectile reconciliation and cleanup method bodies against explicitly substituted mesh/material operations. It checks 1,081 assertions, eight source wiring contracts and one negative control that must reject removal of the live-projectile snapshot hook. The recorded `Tools/OfflineValidation/lab-presentation-results.json` contains input hashes so later edits cannot silently reuse a stale pass. This executes the real reconciliation control flow but does not validate Unreal rendering or engine integration.

Unreal compilation, material rendering, native Board execution and packaged multiplayer presentation remain unrun here. The original Flash Magma glow filter is not reproduced exactly by the existing native sprite material. Live snapshots show the current Magma bounce position and target; a complete multi-bounce flight occurring entirely between snapshots receives one event-only launch fallback and does not replay every intermediate leg. Network interpolation, the bounded quarter-second velocity projection and the short-flight fallback are NXT presentation adaptations; they do not alter host combat timing or effects.

The 0.2.7.1 compile correction extends the Board substitute with inherited `AActor::Layers`. Its corrected method must compile under shadow warnings as errors, while the actual historical local-name form must fail. The existing 1,081 assertions and nine source checks remain intact.
