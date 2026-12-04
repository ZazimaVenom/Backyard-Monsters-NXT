# Native missions interface

The home HUD now exposes the original active Quests menu directly. Presentation uses the supplied source shapes and fonts recorded in `MISSION_ART.md`; gameplay state and claim quotes come only from the host's private `home.missions` snapshot. The controller adds immutable local source text, rewards and art from `missions-rules.json` and `mission-art.json`.

## Source behavior retained

- The source 380px menu uses its original header, alternating row backgrounds, ready check overlay, footer, controls and Verdana/Grobold fonts. Ready entries precede pending entries in original numeric order. Claimed and prerequisite-hidden missions do not appear.
- All ready entries remain available through scrolling. At most ten pending entries enter the list, plus one separate pending priority mission. The source four-row area gains a fifth row when there is no priority mission. All 53 missions in this release have priority zero, so the normal dock displays five rows.
- The dock supports minimized, open and expanded states, a live ready count, original names, shortened row descriptions and full description tooltips. It hides outside the main home yard, during a battle and while the Map Room is open. Its own input-blocking panel also collapses, preventing cached bounds from blocking a rival yard.
- Detail views retain the original description, progress token substitutions, hint, illustration, five-resource reward cards or monster reward portrait, and Collect action. Hints disappear when ready. Original named art that is absent from the supplied source uses the documented original-art alternatives in `mission-art.json`.
- Normal Collect sends only the host mission ID, current quote token and `acceptPartial=false`. A resource detail is the reviewable confirmation; there is no automatic claim-all action.
- Insufficient Housing opens the original full/partial housing warning, followed by explicit received and permanently lost monster counts and the one-time collection consequence. Going back leaves the reward unclaimed. Confirm sends `acceptPartial=true` only for the frozen, still-current host quote. A changed reward or housing quote disables confirmation until reviewed again. A zero-monster acceptance is explicitly shown. XP uses the host's full nominal source reward quote.
- Mission-gift stock can be deployed at its effective level, including level one for a still-locked species. This display does not unlock its Locker entry or allow training/research.

## Native layout adaptations

The bottom-right dock sits above the established native navigation/status controls. Windows shorter than 660 logical pixels retain a clear Quests header that opens the full scrolling menu; expanded height adapts to taller windows. This avoids covering the existing worker strip or shrinking the compact list to unreadable text. Window state is local to the current HUD session.

The source detail `frame_CLIP` is the supplied whole paper shape `source_client/shapes/1.png`. The native detail uses that same original shape at 460×560 instead of the original approximately 340×410, with a separately scrolling description/hint region and a fixed reward/action footer. The partial-claim confirmation uses 460×480. The extra size and explicit loss text are native accessibility and authoritative-quote adaptations. The source half-second expand/collapse tween is not reproduced; the native controls resize immediately.

Mission rows rebuild only when their IDs, readiness or priority structure changes. Progress text, ready count and claim eligibility use live snapshot attributes. No per-frame data loading, account service, network polling or graphics-setting change was added.

## Validation

Native editor tests added:

- `BackyardMMO.UI.FreshHostMissionDiscoveryAndHomeVisibility`: real fresh host simulation snapshot → spawned controller's actual local enrichment → actual home HUD, mission menu and detail. Checks original starter quest entries, original name/hint behavior, small-screen discovery and both parent/child visibility while scouting or using the map.
- `BackyardMMO.UI.MissionDockDetailsAndPartialClaimContainment`: nine production widget variants across four viewport shapes and four DPI scales. Includes source list limits, optional priority pin, minimized/expanded states, long text, zero-room and partial losses, stale confirmation text, footer containment and nonzero Collect targets.

These tests require Unreal's real Slate application and renderer. They have been added and inspected but were not executed here, and do not constitute a native UE build, rendered comparison or Windows packaging result. The separate offline mission discovery checker executes the actual production selection and confirmation methods with the real host simulation and catalog enrichment; its recorded scope and results are maintained by that checker.
