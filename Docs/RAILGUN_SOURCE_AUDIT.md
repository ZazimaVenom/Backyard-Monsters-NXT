# Original Railgun audit — 0.3.1

This update implements the original overworld **Railgun, building 118**, including its eight construction/upgrade levels, paid ordinary-rival use, native discovery and directional presentation, authoritative piercing combat and saved combat phase. It does not claim the remaining original game is complete. Aerial Defense, fortifications, champions and siege systems remain separate work.

`Tools/prepare_railgun.py` reads the original ActionScript literal catalog without executing it. The generated `Content/Data/railgun-rules.json` records gameplay constants; `railgun-art.json` records original media, embedded projectile provenance and the two new derived static bases. Original references already retained for other systems are reused and hash-checked. New retained references are `BUILDING118.as`, `RAILGUNPROJECTILE_CLIP.as` and the original compiler `asconfig.json`.

## Original levels

All Goo costs are zero. Source durations precede the existing host construction multiplier. Damage is the healthy tower's damage **per victim per shot**, not damage per second.

| Level | Town Hall | Twigs | Pebbles | Putty | Seconds | HP | Acquisition range | Damage |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| 1 | 5 | 2,000,000 | 2,400,000 | 1,600,000 | 43,200 | 17,640 | 300 | 400 |
| 2 | 6 | 3,600,000 | 4,320,000 | 2,880,000 | 86,400 | 34,400 | 315 | 600 |
| 3 | 7 | 6,480,000 | 7,776,000 | 5,184,000 | 172,800 | 45,000 | 330 | 900 |
| 4 | 7 | 11,664,000 | 13,996,800 | 9,331,200 | 345,600 | 58,000 | 345 | 1,200 |
| 5 | 8 | 16,995,200 | 18,194,240 | 16,796,160 | 518,400 | 75,500 | 360 | 1,600 |
| 6 | 9 | 20,220,000 | 24,202,000 | 19,000,000 | 691,200 | 90,000 | 380 | 2,000 |
| 7 | 10 | 25,000,000 | 25,000,000 | 22,000,000 | 864,000 | 100,000 | 390 | 2,200 |
| 8 | 10 | 27,000,000 | 27,000,000 | 26,500,000 | 1,209,600 | 110,000 | 400 | 2,500 |

Source quantity indexing is `[0,0,0,0,0,2,3,3,3,3,3]`: two at Town Hall 5, three from Town Hall 6. `BUILDING118` specifies a 70×70 source-pixel footprint and weighted path obstacles; the existing catalog's size64 becomes four native placement cells at20 pixels per cell. The actual collision footprint remains70×70. This update does not resize the original art or alter those existing placement records.

## Source clock and target retention

`GLOBAL.SIM_STEPS_PER_MS = 0.072` gives72 combat ticks per second. `BTOWER.Props` initializes `_fireTick` to rate160. `TickAttack` decrements it and, when due, adds `rate*2`. A missing/invalid cached target causes acquisition and resets the delay to30 ticks, plus integer-truncated `CREEPS._creepCount/15` when the count exceeds150. The source retains its selected target while valid instead of choosing the nearest target on every frame. Successful steady shots are320 ticks apart (approximately4.444 seconds).

These timings belong to combat simulation. The barrel pose and transient beam visuals have separate presentation rules. The native implementation retains the existing bounded global combat movement step; its dedicated Railgun state preserves source countdown ordering and samples the current positions. It does not claim that all gameplay movement now runs at72Hz or that collision trajectories between existing movement steps are identical to Flash.

## Four distinct origins and two coordinate domains

The source deliberately uses different positions:

| Purpose | Source position |
| --- | --- |
| Acquire a primary target | ISO art anchor plus `(0,35)`, then converted to Cartesian for range testing |
| Retain a cached target | Cartesian art anchor, with no added offset |
| Aim the rotating barrel | Cartesian art anchor plus `(35,35)` |
| Start the piercing shot | ISO art anchor plus `(0,15)` |

The retained-target difference includes an original bug: `Point.add` returns a new point, but `BTOWER.targetInRange` discards that return value. Replacing all four positions with a single footprint center changes source behaviour.

Railgun draws50 segments, each32 **ISO pixels** long. Its beam is therefore a finite1,600-ISO-pixel segment, despite the English description's phrase “infinite line of fire.” Candidate victims are first selected by `Targeting.getCreepsInRange(1600, muzzle, flags)`, which converts positions to Cartesian and uses a strict integer squared-distance radius check. Each candidate then goes through the source's **ISO-space** segment/circle equation with radius20.

The source rejects a discriminant of zero: exact tangency is not a hit. At least one circle-intersection root must lie between0 and1 on the finite segment. It is not a generic Cartesian capsule test; it does not stop at the first monster or at a building. The native implementation must preserve the separate candidate query and line intersection. An ordinary point-to-segment radius approximation would differ at tangency, endpoints and under the ISO transform.

## Primary targets, beam victims and damage

`BTOWER._targetFlyerMode[118] = 0` admits visible ground attackers for acquisition. The firing path also checks that the primary target remains alive, targetable and visible. `BUILDING118` separately sets its beam flags to `getOldStyleTargets(-1)`, which includes ground and invisible attackers. Thus a cloaked or burrowing ground monster can be struck incidentally by the beam even though it cannot provide the visible primary target. Blink's targetability counter still excludes it. Flyers and the defending side's own creatures are not beam victims.

Per-victim damage is:

`damage × (0.5 + 0.5 × currentTowerHP / maximumTowerHP) × applicableDamageModifiers × victimDamageMultiplier`

Damage remains fractional in `BUILDING118.Fire`; unlike several ordinary tower projectile implementations, this path does not truncate to an integer before modifying monster health. Existing supported defensive modifiers still apply. Railgun inherits `BTOWER`, so the source's Stronghold `TowerDamageBuff` changes its damage property; monster damage mitigation is handled through the existing health/defence path. These mechanics require interaction tests, including Putty armour, to avoid applying a modifier twice.

The original has additional Jar, Vacuum and fortification branches. Those depend on separate systems and are retained as source evidence, not advertised as newly implemented features. The v0.3.5 Store update implements global Tower Overdrive for Railgun, including fractional damage and paid Putty/Beast Mode mitigation interactions; see `STORE_WARFARE_SOURCE_AUDIT.md`. The original Jar self-damage multiplier of3 must not be applied to ordinary Railgun shots.

## Original barrel, beam and sound

All eight levels reuse the actual source image set. The healthy turret strip is3,072×56 pixels (32 cells of96×56); the damaged strip is3,104×56 (32 cells of97×56). Both use source offset `(-49,-9)`. The barrel is directional, not a looping firing animation. The source computes the Cartesian aim angle in degrees plus the authored30-degree offset, assigns that result to an integer, normalizes at0/360, and divides by12 with integer truncation. Finite source aim angles produce frames0 through29. The renderer and saved-state guard accept index30 as a conservative in-bounds compatibility value; this does not claim it is emitted by the normal aim formula. All32 original atlas cells remain preserved.

Damaged art begins strictly below half health. Existing static composites contain turret frame zero. To avoid rendering a second barrel beneath the live directional layer, this update adds exactly two deterministic original-derived bases:

- `derived/buildings/railgun/118_base.png`
- `derived/buildings/railgun/118_base_damaged.png`

They contain only the original unscaled top and shadow layers at their source offsets. The monochrome multiply shadow becomes alpha using the same established preparation method. Both bases are90×53 with pivot `(40,-7)`. Recombining either base with its original turret frame zero is tested byte-for-byte against the existing corresponding composite. **All6,564 existing SourceAssets files remain unchanged.** The two new files are registered in the asset manifest, whose digest is already part of automatic editor import revision checking. The existing final Default/sRGB texture import pass is unchanged.

The original beam particle is identified from the actual embedded SWF, not chosen by appearance: `RAILGUNPROJECTILE_CLIP` is symbol1564, a one-frame sprite that places shape1563 with an identity transform. The existing `source_client/shapes/1563.png` is a10×10 RGBA raster of a shape bounded by−4.5 to+4.5 on each axis. The source positions one such particle at each of the50 segment endpoints and adds a white one-pixel trail with a blue glow (colour35003).

Beam fading runs in `TickFast` through `ENTER_FRAME`. The original compiler `asconfig.json` sets40 FPS; the unused `GLOBAL.k_STAGE_FPS=24` constant and the independent60Hz presentation timer must not be mistaken for this clock. The beam stays opaque through frame10, fades by0.2 per frame from11 through15, and is removed after15. Native presentation uses elapsed time to preserve that source duration independently of client FPS.

The unchanged original `sound_railgun1.mp3` and existing PCM WAV provide the audio. Ordinary shots use source gain0.8; the0.4 gain belongs to the unimplemented Jar branch. The source references `buildingthumbs/118.png` and `top.3.destroyed.fire.png`, but those optional files are absent from the supplied assets. This update uses the real menu portrait and destroyed layers and does not fabricate the missing images.

## Existing authored Map Room sites

Unlike the previous trap update, Railguns already exist in **14 of the26 original templates**, with37 authored instances. The affected templates are resources30/40/50, strongholds30/40/50, defenders25/30/35/40/45/50 and Abunakki outposts45/50. Those template files and their layouts remain byte-identical. Implementing the specialized weapon therefore also replaces the previous generic tower treatment of those real source-site Railguns. Source-site and legacy active-battle tests must use these real templates, including retained cooldowns, saved phases and no repeated beam damage after reload.

Ordinary rival construction and upgrading uses the same paid host commands as players. The default15% beginner cohort remains restricted and cannot acquire a Railgun through autonomous behaviour or a command bypass.

## Validation limits

`Tools/test_railgun_source.py` checks the source catalog, eight levels, cadence, distinct coordinate domains, target masks, fractional damage, retained source hashes, SWF symbol provenance, exact atlas sizes, base/frame-zero pixel equivalence, automatic import records, sound, display-clock fade, missing optional art, source-only deterministic reconstruction, required rejection of mutated source semantics, and the37 existing map instances.

The final host, UI/controller, presentation and transport results are recorded in `VALIDATION.md`. Portable checks do not execute Unreal Header Tool, Unreal Build Tool, native Slate layout/rendering, audio playback, Windows packaging or live sockets. Those checks remain separate target-engine validation.
