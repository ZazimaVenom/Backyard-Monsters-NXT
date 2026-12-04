# Champion presentation in v0.3.3

The Board uses the retained original assets and the source-derived `Content/Data/champions-art.json`. No existing source image is replaced. Champion Cage's open composite is an additive assembly of its original open top and original multiply shadow. Cage and Chamber have authored static open/damage variants; this update does not invent looping building animations for them.

## Source artwork and animation

- All 27 champion atlases retain their original pixels and dimensions. Gorgo, Drull, Fomor and Korath have six level sheets; Krallen has three power sheets. Ordinary acquisition/combat in this update is Gorgo, Drull and Fomor. Keeping event artwork does not unlock those original event systems.
- Each sheet has 16 facing columns. State rows come directly from `SPRITES.GetSprite`; animation uses the current source's 72 simulation ticks per second divided by eight: **9 FPS**. Static idle states remain static. Champion animation clocks continue across pose changes.
- Each level uses its original `CHAMPIONCAGE.props` sprite offsets, rather than shrinking an entire atlas into one sprite. Pending texture resources stay hidden until a validated atlas layout is ready; missing-asset retries rebind the actual texture. This preserves the previous ordinary-resident atlas fix.
- Korath level 3's original attack selector requests row 18 even though its sheet has rows 0–17. The retained descriptor explicitly clamps that final request to row 17. Sampling outside the atlas is never allowed.
- Fomor is grounded at levels 1–2 and flies from level 3. Flying combat uses the source `-144 + 10*sin(frame/50)` body offset, with the separate original ground shadow. Flying champions do not receive the ground champion's deployment bounce. Cage residents use the original grounded level pivot.
- Fomor projectiles use **FIREBALL_CLIP frame 3**, traced to original shape 2549, at original scale. Authoritative projectile positions already include altitude; presentation does not apply the altitude a second time. Repeated snapshots do not duplicate projectiles, and battle/yard changes clear them.

## Resident and combat lifecycle

One active champion is presented separately from the maximum 50 ordinary yard residents. It belongs to the currently displayed yard, never the visitor's home. Freezing, deployment, missing/dead cage, yard changes and battle entry remove the cage resident. Combat uses the unique champion identity; champions never enter normal Hatchery/Housing resident stock.

The local cage walker uses the source logical `PointInCage` rectangle (40–80 source pixels along each ground axis), the source 72 Hz clock and a 1-in-150 target-change chance after the first 240 ticks. The host supplies level/food-bonus pen speed (`9 * sourceSpeed` isometric pixels per second). This is cosmetic local movement and sends no per-frame network traffic. It does not determine combat, health, resources or saves.

A defeated combat champion can visibly retreat at zero health until the server marks it retreated. There is no invented champion death atlas. Battle disappearance removes the champion immediately rather than recycling an ordinary troop's death pose.

## Rendering adaptations and remaining visual parity

Flash's Fomor Enrage `GlowFilter` is approximated with eight offset samples of the affected monster's **same original atlas frame**. It is not a new aura texture or a range ring. The stable, sorted recipient selection is limited to eight visible recipients, so a 200-unit invasion adds at most **64 glow quads**. Existing quads and dynamic materials are reused while the recipient remains selected. Loss of the host's aura source, death, removal or a yard/battle change removes the overlays. Every eligible unit still receives the authoritative buff regardless of this visual budget. The source filter's exact blur, colour replacement and per-pixel appearance are not reproduced by this simple alpha-material approximation.

The original 0.3.3 Board did not include food-monster sacrifice journeys or detailed Chamber travel. **Update 0.3.4 adds feeding, freeze/thaw and Juicer release journeys**, documented in `CHAMPION_LIFECYCLE_PRESENTATION.md`. Its source audit also corrects the earlier broad audio omission claim: the original raise/evolve/feed/freeze/thaw methods have no direct sound calls. Naming-popup and injured-combat retreat cues are separate work. Flying defender takeoff and combat return-to-cage landing are still not a frame-for-frame Flash reproduction.

## Validation

`python Tools/OfflineValidation/check_champion_presentation.py --record` compiles and executes actual Board method bodies with explicitly substituted Unreal texture, mesh and material services. It checks every atlas level/state/facing, pivots, async resource retry, evolution texture changes, ordinary Pokey compatibility, cage-only movement, independent champion stock, zero-health retreat, Fomor projectile reconciliation, the 64-quad glow budget, stable mesh/material reuse and cleanup. Required negative controls remove the old async-resource guard, retain an expired aura and suppress projectile cleanup; each altered version must compile and fail the corresponding behavioral assertion.

`BackyardMMO.Presentation.ChampionOriginalAtlasesAndLifecycle` is the included native editor test for actual imported assets and materials, 50 residents plus a champion, evolution, combat transitions and custom depth. **It has not been run here.** Portable checks are not an Unreal 5.8 engine build, UHT/UBT build, Windows package, rendered visual comparison, GPU benchmark or multiplayer session. Native rendering and the performance impact of the bounded glow remain to be measured in the engine.
