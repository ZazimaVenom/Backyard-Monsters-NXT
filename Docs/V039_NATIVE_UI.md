# Creature Carnage and Chaos mission native UI — 0.3.9

## Finding the additions

- **Menu → Events** opens Creature Carnage. It shows all ten authored stages, the current stage, your completed count, the Vorg reward, the host's calendar dates and the event countdown. The stage list and details scroll independently; Scout, Attack and Back remain below the scrolling content.
- **Scout yard** displays the real event yard. Its ordinary **Attack!** button routes back to the event's quoted attack confirmation, rather than issuing a generic player invasion.
- **Quests** includes the nine Chaos weapon milestones when their source prerequisites are collected. Their reward area displays one finished weapon and the host's current research level. The Chaos Lab and Chaos Factory shortcuts retain the quest's weapon selection.
- Earned event availability makes Vorg visible in the native Locker, Academy and Hatchery through the host's `monsterOptions.sourceBlocked` decision. Other source-blocked and fake/split entries remain hidden. The event's Locker shortcut opens C16 when that reward route is available and the player is in their home yard.

## Calendar and confirmations

The event window reads `events.now`, `start`, `end` and `nextStart` from the authoritative host. Local monotonic elapsed seconds animate the display between snapshots. It never reads the joining player's calendar or wall clock. The displayed date labels are the host-formatted `startLabel`, `endLabel` and `nextStartLabel` strings. A fresh snapshot replaces that sampled epoch, including after a host clock correction.

An attack confirmation captures the source event identity, stage, run start, target, target generation and exact attacker protection expiry. Before dispatch, the native handler compares the whole captured request with the current host offer and checks the event's half-open active window (`start <= now < end`). A changed run, repaired yard, changed protection, expired event, battle transition, cancellation or pending command prevents dispatch. The host repeats all authority checks independently.

The protection warning appears before attack when the quoted yard shield remains active. Scouting has no protection-consent field and never sends an invasion command. Only successful scout/invade replies close the event window; read-only event information does not close it. Event windows own camera input while open.

Chaos rewards use the existing authenticated `missionClaim` command and host token. The client never specifies a rewarded weapon or research level. Completed quests with a full or producing Factory stay visible with the host's blocked reason. There is no partial weapon collection. Unrelated Lab research may continue. Zero resource/XP reward behavior comes from the original mission rules.

## Original presentation

The event uses the retained 620×340 original `fp_event1start.v2.jpg` and the original 150×125 Vorg portrait, both fitted proportionally. Frames and buttons reuse the existing original bone-frame and stone-button builders. `creature-carnage-art.json` supplies local presentation paths; these images are not sent in network snapshots.

Chaos quest reward rows use the existing original Chaos portraits, with the mission's original-art fallback if that presentation mapping is unavailable. Current levels and blocked reasons update from the latest host snapshot. The original quest paper, dock artwork and pinned Collect action are preserved. Menu height includes the Events row so **Log out/Stop host** and **Exit Game** remain present.

No source image was redrawn for these native windows. This is a native reconstruction using original assets, not a claim that Flash widget painting has been reproduced pixel-for-pixel.

## Validation scope

`Tools/OfflineValidation/check_chaos_mission_ui.py` compiles and executes the production reward, progress, navigation and mission claim helpers. `check_carnage_ui.py` executes the production host-clock display, stage routing, exact attack consent, transition cleanup and earned C16 picker helpers. Both run behavior mutations which must fail the assertions, as well as source bindings for native controls and original-art usage. Their receipts enumerate the exact tested inputs.

Native editor fixtures are supplied in `BYMChaosMissionUILayoutTests.cpp` and `BYMCarnageUILayoutTests.cpp`. They exercise the actual Slate builders, fixed-action geometry at desktop, small landscape and portrait sizes with 1×/1.5×/2× DPI, reward updates, event expiry, cancelled consent, real command payloads and the retained menu exit controls. **Those editor tests, native rendering, UHT/UBT and Windows packaging require UE5.8 and were not executed in the portable environment.** See the release validation record for the final coordinated results.
