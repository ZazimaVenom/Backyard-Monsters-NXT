# Inferno frontier original art and monster presentation

This v0.3.7 addition uses the supplied Flash source and the project's existing original assets. It adds 25 derived PNGs: twenty pin-atlas cells, one original portrait-placeholder composition, three Spurtz burn crops, and one three-frame dirt-particle atlas. No existing source image is edited. `Tools/prepare_inferno_frontier_art.py` reproduces these additions and records input hashes, retained ActionScript, and decoded source display-list records in `inferno-map-art.json` / `inferno-monster-art.json`.

## Original Inferno neighbour map

| Element | Existing original source | Registration |
|---|---|---|
| Map | `ui/inferno_maproom1.jpg` | 1600×1200, original 700×385 viewport |
| Pins | `source_client/images/2777_pushpins_pushpins.png` | Five 21×25 columns; green, yellow, orange, red rows; pin origin (−8,0) |
| Portrait | Original placeholder symbol 1285 or `monsters/tribe_moloch_50.jpg` | 44×44 at (−22,14) relative to pin anchor |
| Portrait frame | `source_client/shapes/2717.png` | 44.88×44.88 at (−22.19,13.56) |
| Nameplate | Shapes 2719 / 2765 | 66.07×17.47 at (−30.99,55.52) |
| Home nail | Shape 2725 through sprite 2726 | Original authored 28×35 at (−7,0) |
| Minimap | Shapes 2773 / 2775 | Original 133×100 map; frame origin (−3.5,−3.5) |

The native panel uses the existing original bone frame. The original Flash `old_maproom` shell instead used shape 1; that difference is an explicit native-UI adaptation. Offline accounts use the original placeholder instead of Facebook photos. The placeholder and dirt atlas use original exported shape pixels and authored transforms rounded to raster pixels; Flash rasterizer pixel parity has not been verified.

## Inferno monsters

The host owns movement, phase transitions, ability state and damage. Clients only interpolate the host's sprite state. The original directional art is retained: no attack strips or death poses are invented where the source provides only facing poses.

- **Spurtz:** its source death handler calls `EFFECTS.Burn`, replacing the ordinary blood mark. The source expression selects a blank crop one quarter of the time and the first three 80×40 source burns otherwise. Event identity selects a stable local choice. Marks share the existing bounded 128-mark yard cache, with no persistent client gameplay state.
- **Malphus:** its source wall jump uses 0.4 seconds Sine ease-out upward 60 pixels and 0.4 seconds Bounce ease-out downward. Board interpolation consumes the host jump timestamp.
- **Valgos / King Wormzer:** underground bodies are hidden; emergence restores the original pose, source dirt particles and original dig/arise sound. The emergence hop is 0.3 seconds Sine ease-in upward 15 pixels then 0.6 seconds Bounce ease-out down.
- **Balthazar:** high flight follows the original 72 Hz sine; low flight retains the host's last altitude instead of adding a nonexistent descent animation. The snapshot's absolute `graphicMC` displacement includes 36 pixels already canceled by `SpriteData`'s raster offset, so the Board subtracts 36 before applying additional lift. Its original 31×20 `flyingshadow.png` remains on the ground at the source center offset (5.5,20). Yard wandering uses the same 40 pixel mean flight lift. A dying airborne body uses the source 0.4 second sine fall.
- **Sabnox:** catalog provenance now identifies active `inferno/Sabnox.as`, not inactive `rebalance/Sabnoxv2.as`. Its actual magma projectile uses the existing host projectile path and original `FIREBALL_CLIP` pixels; the old duplicate generic attack projectile is suppressed. Source orange GlowFilter parameters are retained as metadata; native Flash GlowFilter parity is not claimed.
- **King Wormzer splash:** original source applies its once-per-target area damage through a component without a separate rendered blast. The client does not invent a replacement blast effect.

Dirt uses original `ParticlesObject_CLIP` / `mcDot` shape frames, authored size, scale, randomized offsets, source sine trajectory, and source particle timing. It shares the 128-effect pool and retains the original 80-dirt-particle ceiling. Very stale dig events are skipped. Landed dirt pixels expire locally instead of accumulating on a mutable ground bitmap; this is a bounded native rendering adaptation. Those particles never spawn the ordinary red giblet landing splat.

## Verification scope

`python -m unittest discover -s Tools -p test_inferno_frontier_art.py -v` checks exact original crop pixels, source registration, hashes, manifest coverage, active Sabnox provenance, original shadow registration, and reproducibility without changing inputs.

`python Tools/OfflineValidation/check_inferno_monster_presentation.py --record` compiles actual Board sprite/phase/effect method bodies and production interpolation helpers with explicit mesh, texture, material and audio substitutes. It exercises every IC1–IC8 facing, hide/reappear transitions, repeated snapshots, source shadow offsets, jump/flight/death clocks, original burn selection, bounded dirt pooling and audio routing. Removing underground visibility or the duplicate-clock guard must compile and then fail its respective behavioral assertion.

These checks do not run Unreal, UHT/UBT, Windows packaging, a network session or the actual renderer. Test records describe that boundary explicitly. UE5.8 editor and packaged Windows acceptance must check the native map panel, delayed texture loading, burrow transitions, Balthazar altitude/shadow, fresh and resumed raids, and completed-battle cleanup in the real engine.
