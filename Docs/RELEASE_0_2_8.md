# Backyard Monsters NXT v0.2.8 — Catapult warfare

This release adds a working Catapult to the ongoing Unreal Engine recreation: build and upgrade it in your yard, choose its original ammunition during an invasion, and aim a host-authorized bombardment at enemy buildings or Putty Rage at your deployed monsters. Rival bots can participate through the same server commands and resource rules.

## Finding and using the Catapult

1. Open **Buildings → Buildings → page 2**. The Catapult requires **Town Hall level 3** and **Flinger level 1**. Its original 90×90-pixel collision footprint is used for placement; its artwork keeps its original size and positioning.
2. Construct it, then upgrade through its **four original levels**. The attained level is captured when an invasion starts. Level 1 unlocks Twigs, level 2 adds Pebbles, and level 3 adds Putty; level 4 retains the source's level-3 artwork and ammunition unlocks.
3. Start an invasion and open **Catapult** in the invasion controls. The native ammunition panel uses the supplied original illustrations, source arrangement, resource prices and descriptions. Locked, unaffordable and already-used choices explain why they are unavailable.
4. Choose ammunition, wait for the **one-second preparation**, and aim the visible green/red ellipse. Click a valid target to launch. Coordinates remain precise between grid cells. The host checks the current battle, ownership, selection, price, resources and original overlap rules before accepting a shot.
5. **Escape or Cancel** leaves targeting without spending resources. A successful launch spends the selected resource and consumes that entire ammunition family for the invasion: at most **one Twig, one Pebble and one Putty launch**. Invalid or repeated requests cannot spend again.

The targeting ellipse preserves the original game's visual proportions. Its black/white/color outline remains readable over grass, buildings and troops. The source's admission geometry and affected-target geometry differ; touching a valid target does not imply that every object beneath the visible outline will receive an effect.

## All eleven original ammunition choices

Prices use the named resource, not Shiny.

| Family | Size | Required Catapult level | Cost |
|---|---|---:|---:|
| Twig Missile | Small | 1 | 10,000 Twigs |
| Twig Missile | Medium | 1 | 100,000 Twigs |
| Twig Missile | Large | 1 | 5,000,000 Twigs |
| Pebble Bomb | Small | 2 | 10,000 Pebbles |
| Pebble Bomb | Medium | 2 | 100,000 Pebbles |
| Pebble Bomb | Large | 2 | 2,000,000 Pebbles |
| Pebble Bomb | Huge | 2 | 10,000,000 Pebbles |
| Putty Rage | Small | 3 | 10,000 Putty |
| Putty Rage | Medium | 3 | 100,000 Putty |
| Putty Rage | Large | 3 | 5,000,000 Putty |
| Putty Rage | Huge | 3 | 10,000,000 Putty |

Twig and Pebble bombardments apply the original per-particle building damage, including source truncation and special building rules. Putty affects the attacker's deployed monsters, increasing movement and attack rate while reducing incoming damage. Its four strengths provide **20%, 40%, 70% and 90% incoming-damage reduction** for **10, 15, 30 and 40 seconds**. These are the effects implemented by the original active armor component; the native description corrects the source popup's conflicting complementary percentages.

## Original visuals with compact online updates

Twig and Pebble salvos each use **200 particles**; Putty uses **25, 37, 43 or 50**. The original falling sprites, impact strips, sound files, source pivots and `Sine.easeIn` motion are reconstructed locally from a compact launch identity, seed, time and target. The host uses the same deterministic particle schedule for impacts. There is no stream of hundreds of particle transforms or particle RPCs.

The board is bounded to **450 local particle planes** across all three families. Repeated snapshots do not duplicate launches, replay sounds or rewind falling sprites. A late snapshot reconstructs the current phase. Twig particles disappear at impact, as in the active source renderer. Pebble and Putty leave their final source ground bitmaps until the battle or yard changes. The source Putty sheet's incorrect vertical crop is corrected to its actual **52-pixel row stride**.

The Catapult uses its original intact, damaged and destroyed stage artwork. The source contains no separate Catapult firing strip. Putty's falling and burst artwork is present; the original pink Flash `GlowFilter` around affected monsters remains a material-level visual limitation. Gameplay effects work independently of that filter, without stretching or replacing monster sprites.

## Host persistence, bots and progression

Paid ammunition, consumed families, pending impact progress and active Putty effects are included in the existing host world-save state. Reloading a saved battle resumes paid salvos without charging or applying completed impacts again. An unlaunched selection is cancelled on host reload. Older saves without Catapult state remain supported.

This update does not change account storage or introduce an account service: account records still use the host's Unreal `.sav` account file. Bot/world state keeps the baseline's existing host-only `Saved/BackyardMMO/world.json` path. Clients do not own the Catapult economy or combat state.

Eligible bots build and upgrade Catapults and use the same arm/fire/cancel validation as players. Their launch choices respect their attained level, wallet and one-use-per-family limit, with a development budget to preserve resources for their yards.

The original **C51 “Build a Catapult”** quest is enabled with its original artwork and **20,000-Twig reward**, bringing the supported mission catalog to **54**. Quest completion and reward claiming remain host-authoritative.

## Project and validation

This is a staged recreation milestone, not a claim that every feature of the original game has been completed. The existing terrain, account model, rival population, 60 FPS default and network optimization settings are preserved.

Use the normal **BackyardMonstersNXT.uproject** workflow. The full updated project/plugin source and source-asset import data are included; no special launcher script is required. The normal in-editor asset tools refresh the bundled content; Catapult images and sounds reuse unchanged supplied assets.

See the accompanying [validation report](VALIDATION.md) for the final checks and their exact scope. Native helper tests and offline compilation of actual host/controller/Board methods exercise damage timing, persistence, command rejection, crop bounds, target geometry, duplicate suppression and cleanup. Those checks are not an Unreal Engine 5.8 Editor build, Windows package build, rendered UI check or live multiplayer test; those engine-level checks remain necessary on the target installation.
