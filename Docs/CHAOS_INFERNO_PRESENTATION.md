# Chaos and Inferno presentation — v0.3.6

Backyard Monsters NXT uses the supplied original artwork and source definitions for this update. The Unreal presentation follows authoritative server snapshots; local animation, audio, particles and targeting previews cannot spend currency, consume weapons, award loot or apply damage.

The Chaos buildings retain the original Inferno resource economy: Bones, Coal, Sulfur and Magma. Their original 100×100-pixel collision footprints are distinct from the nominal 90-pixel catalog size. Source requirement constants are resolved to their numeric IDs, including Under Hall prerequisite 999, while the original symbolic expressions remain in the retained provenance.

## Original Chaos artwork and clocks

| Structure or weapon | Original presentation used |
| --- | --- |
| Chaos Factory 133 | Separate static base and 35-frame 129×77 animation, advancing at 40 display ticks/second while producing a weapon. |
| Chaos Lab 134 | Separate static base and three independent 60-frame strips. Research advances them at 40 display ticks/second. |
| Candy Jars | Original 163×150 strip with 23 frames. The three intact/cracked poses follow server state; breaking continues from the current cracked pose at 72 simulation ticks/second and removes after frame 22. |
| Marilyn Monstroe | Original 45-frame waving strip, 21-frame fuse and 33-frame explosion. The source waving counter has 46 display ticks per loop because its zero pose repeats at the boundary. |
| Loot-O-Tron 5000 | Original 15-frame hose end and pipe strips, source two-second arrival/removal easing, original resource particles and sound files. |

Factory/Lab animation uses the host's actual job state. Finishing or cancelling resets the primary animation counter; the Lab's secondary counters retain their source behavior. Damaged and destroyed buildings use their separate original composites instead of intact animation overlays.

Candy Jars and Marilyn Monstroe retain their original 300-pixel, 0.6-second exponential drop. Marilyn's fuse begins during the final half-second, and its waving sound starts after landing. Loot-O-Tron's hose is assembled locally from bounded source segments. Its resource particles appear only after the host reports increasing loot, and stop after the final reported transfer. Projectile positions come from the server.

The native target outline follows the original displayed ellipse: width 1.2×source range, height 0.6×source range. Server placement admission remains a separate rule. Camera input sends the selected ground point through the same native controller path used by the preview, and UI modals block yard placement.

## Separate Inferno visuals

`catalog.infernoBuildings` retains 135 original alternate definitions independently from the 140 surface records. Reused numeric IDs do not overwrite surface buildings: Inferno 1 is the Bone Cruncher and Inferno 14 is the Under Hall. These 135 visual records describe available source data; the server's supported-building rules determine what can actually be built.

The four resource structures use their original separate moving layers. Their Inferno source branch advances on every tenth 40 Hz display tick. The Bone Cruncher's higher-tier strip contains 55 complete cells but its source playback uses only 50; the extra authored cells remain outside that playback cycle.

Under Hall, Cavern, Compound and the Inferno towers use their own source composites and footprints. Compound 128 has no original door-opening animation, so it retains its authored static artwork while its dispatched defenders use their original monster frames. Blast Tower 130 is supported through its Inferno definition even though its surface placeholder has no usable building art.

Quake Tower 129 samples its 33 source frames from the host's animation counter and source-tick phase. Local continuation preserves the slow windup and faster final poses between snapshots. Blast and Magma towers use independent aiming strips above their static bases. Their live cannonballs/fireballs follow authoritative projectile positions, and their launch sounds use the original Inferno audio.

Quake's three expanding vector ellipses retain their source color, proportions and one-second timing. The blue 20-pixel translucent glow underlay is a native rendering approximation of Flash's GlowFilter, not a pixel-identical implementation.

The Inferno terrain uses the four original embedded lava swatches and the existing port of `MAPBG.MakeTile`'s blended-tile recipe. It extends through the outer terrain border under the existing camera bounds. The four resource bars use the original Bones/Coal/Sulfur/Magma icons and authored placements. Building, attacking and defending select their original Inferno music tracks.

The single Inferno worker uses its own 30-direction original sheet. That supplied sheet has no yellow-hat row; the renderer does not sample nonexistent frames or recolor it to invent one.

## Asset preservation and source evidence

All 6,567 files already present in v0.3.5 `SourceAssets` were compared byte-for-byte and preserved. This update adds 107 images: two separate Chaos static bases and 105 Inferno composites, static bases, resource bars and terrain images. The complete asset manifest contains 6,674 files.

The preparation tools retain source-file hashes, original image dimensions, source offsets, atlas bounds, source clocks and derived-file hashes in:

- `Plugins/BackyardMMO/Content/Data/chaos-rules.json`
- `Plugins/BackyardMMO/Content/Data/chaos-art.json`
- `Plugins/BackyardMMO/Content/Data/inferno-art.json`
- `Plugins/BackyardMMO/Content/Data/asset-manifest.json`

`Tools/prepare_chaos_rules.py`, `prepare_chaos_presentation.py` and `prepare_inferno_art.py` generate these records from retained originals. The normal source-preparation pipeline calls them automatically. Source-only reconstruction tests reproduce the generated output in temporary directories without modifying pre-existing art.

## Explicit source and validation limits

The supplied archive does not contain 15 referenced Chaos preview/video/tiny-icon/brag media files. Their exact paths are listed in `chaos-art.json`; native previews use the available original animated weapon sheets. Missing video files are not represented as recreated footage.

The supplied Magma Tower damaged-animation strips are also absent. Its damaged state uses the available original damaged composite, with no intact turret pasted over it. Some original aiming strips have fewer cells than the source's 32 direction indices; the renderer holds the last authored cell instead of sampling outside the image. Other missing files belonging to alternate or unsupported templates are recorded in `inferno-art.json`.

The lava blending recipe and native glow have not been pixel-compared against Flash Player. Unreal texture upload, materials, audio playback and renderer behavior still require testing in the target engine.

The focused checks exercise source reconstruction, all new atlas bounds, clock sampling, snapshot reconciliation, realm selection, cleanup and modal input. The unchanged native visual-clock test body passes 7,217 assertions using explicit portable adapters. The Chaos/Inferno Board harness also compiles the actual presentation methods with engine substitutes and includes required negative controls for duplicate-clock rewind, explicit frame protection and separate realm-catalog selection.

These checks do not constitute UHT/UBT compilation, a Windows packaged build, native rendering/audio validation or a 100-player load test. See the release validation report for the checks run on the final packaged source revision.
