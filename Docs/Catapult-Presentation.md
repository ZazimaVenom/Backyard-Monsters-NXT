# Catapult presentation in v0.2.8

The native board reconstructs each host-authorized salvo from one public launch record: identity, ammunition, seed, simulation launch time and fractional target point. The same `BYMCatapultRules::Particle` function supplies the host impact schedule and each client's ground positions. Individual particles do not create actors, replicated transforms or RPCs.

## Original artwork and motion

- Twig and Pebble salvos each contain 200 particles. Putty uses 25, 37, 43 or 50 according to the selected original ammunition.
- Twig and Pebble delays are between one and five seconds; Putty begins after one second. Travel takes 0.3–0.8 seconds with the source TweenLite `Sine.easeIn` curve.
- The original top-left flight pivots, including Pebble's unusual offset, are converted to native plane centers. The flight's starting height follows the current orthographic viewport in source-pixel units.
- `effects/twigs.png`: original 24×30 cells, five selected variants, flight row zero. The source selects row one on impact but immediately disposes the Twig bitmap; NXT likewise removes it.
- `effects/pebble.png`: all eighteen original 27×17 falling variants. `effects/pebblehit.png`: twenty 80×85 impact frames in each of four rows.
- `effects/putty.png`: original 81×52 cells, four impact rows and fourteen played frames. The original ActionScript uses an incorrect 81-pixel vertical stride; NXT uses the actual 52-pixel row height to prevent cropping adjacent rows or transparent sheet space.
- Impact sequences follow the source's nominal 40 Hz display clock, including the initial frame-zero hold. Final Pebble/Putty bitmaps remain as local ground debris until the battle or yard changes; Twig particles disappear at impact.
- The original `twigbomb`, `pebblebomb` and `puttybomb` sound assets are eligible once for a newly observed, recent launch, subject to the existing combat sound limits (two per snapshot batch and twelve per second). Repeated snapshots do not repeat them; old catch-up launches stay silent.

The aiming ellipse retains `DROPZONE.Update`'s exact proportions: width `radius × 1.2`, height `radius × 0.6`. Its center retains fractional logical coordinates. Black, white and green/red strokes make it visible over the existing terrain and buildings. Admission rules are separate from this original visual indicator and are validated by the host.

## Bounds and recovery

A battle can retain at most three visual batches, one per resource family: at most 450 local particle planes. A repeat record cannot allocate another salvo, rewind existing particles or repeat a sound. Delayed snapshots reconstruct the current flight or impact phase directly. Completed Pebble/Putty debris stops updating its material each frame; completed Twig planes are destroyed. Battle/yard cleanup destroys every particle plane; the four immutable atlas descriptors can be reused.

Public launch records are retained by the host for seven seconds. A client joining during that interval reconstructs the current salvo. A later join does not rebuild old decorative debris whose launch record has expired; authoritative damage remains present in the host snapshot.

All planes use the existing unlit original-art alpha material, custom depth and standard color texture imports. No terrain, normal-map detection, camera bounds, 60 FPS default or network settings are changed by this presentation code.

## Scope and validation

The supplied source does not contain a Catapult firing strip; the Catapult keeps its original stage, damaged and destroyed building images. Putty's original falling/burst art is displayed. Its source pink Flash `GlowFilter` around affected monsters is not reproduced by the current native sprite material. Monster sprites are not resized, recolored or replaced to imitate that filter. Host movement, attack-rate and armor changes operate independently of this visual limitation.

Native automation tests exercise authored sheet dimensions and all crop selections, source pivot/easing behavior, shared impact timing, late reconstruction, invalid inputs and the target ellipse. A separate offline checker compiles the actual Board reconciliation/drawing methods with explicitly substituted engine components and inherited-member shadow guards. These checks do not replace an Unreal Editor, Windows packaging, rendering or multiplayer play test.
