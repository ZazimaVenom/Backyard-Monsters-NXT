# Completed recycling and Inferno quest interfaces

The completed-building recycle action sits in the existing selected-building panel. It uses the original game frame and stone buttons, with a scrolling review above pinned Back/Recycle actions. Traps keep their existing dedicated recycle flow; construction and upgrade cancellation remain separate actions.

The review shows the exact capped refund for all attained levels, any separate Monster Locker unlock cancellation/refund, paid training lost without refund, removed garrison monsters, uncollected production lost, and resulting storage/Housing capacity. A surface Chaos building uses Inferno resource names for its refund but still identifies the surface yard's Housing capacity. No Shiny refund is implied. Opening or backing out sends no gameplay command.

Confirmation captures a deep copy of the full private host quote, including building identity/type/level, resource domain, both nominal and capped refunds, Locker job identity/species, training entry identities/counts, garrison contents, a stable production-loss ceiling and resulting capacities. A collector explicitly warns that all uncollected production, including production while reviewing, is discarded up to its source capacity; the current stored amount updates live outside the quote. This native consent adaptation prevents ordinary production or Overdrive ticks from making the confirmation unusable. The host rejects any stored amount above the quoted ceiling. Comparison is recursive, type-sensitive and independent of JSON object key order. Any changed field or loss of owner/battle eligibility disables confirmation. The host independently rechecks the same quote before applying the removal.

Inferno quests use the same native quest dock, detail panel and partial-monster reward confirmation as surface quests. The currently owned realm supplies the quest list, reward wallet, XP label and claim destination. The dock hides when scouting, fighting or using either world map. Each claim carries the quoted owned yard; a partial reward confirmation also binds that yard and its host token. Inferno reward overflow names the Inferno Compound, and the panel explicitly identifies Inferno XP.

The source's IUC5 title says to unlock Valgos, while its active objective is unlocking Balthazar and its reward is two Valgos. The authored title/rule/reward remain intact. A visible clarification reads: “Requirement: unlock Balthazar. Reward: 2 Valgos.”

## Original Inferno artwork

No existing image pixels are changed. `mission-art.json` already retains the original SWF frame records, and all required PNGs were already present. Native realm selection now uses those exact frame-two alternatives:

| Native element | Original sprite/frame | Shape PNG |
| --- | --- | --- |
| Canvas | 1913 frame 2 | `source_client/shapes/1912.png` |
| Dock border | 1922 frame 2 | `source_client/shapes/1921.png` |
| Header | 1929 frame 2 | `source_client/shapes/1928.png` |
| Expand arrow | 1934 `on2`, frame 3 | `source_client/shapes/1932.png` |
| Open/closed toggles | 1941 `on2` / `close2`, frames 5/6 | `1939.png` / `1940.png` |
| Footer | 1947 frame 2 | `source_client/shapes/1946.png` |
| Alternating rows | 2571 `on2` / `off2`, frames 5/6 | `97.png` / `2570.png` |
| Bones/Coal/Sulfur/Magma reward tiles | 2039 `bone` / `coal` / `sulfur` / `magma`, frames 7–10 | `2035.png`–`2038.png` |

The surface canvas uses sprite1913 frame1 (shape1911); Inferno uses frame2 (shape1912), matching the source skin switch. Priority rows, completion checks and Shiny reward tiles are shared where the original movie shares them. Missing named quest illustrations use the separately recorded original-asset fallbacks from `inferno-mission-art.json`.

## Validation limits

`Tools/OfflineValidation/check_v038_native_ui.py` compiles the actual quote comparison, native action helpers, realm selection, reward labels and claim payload methods using the project's explicit portable adapters. It executes stale-state/foreign-yard/battle/queue/Locker/partial-reward cases and deliberate failing mutations, and verifies the original frame-to-shape mappings. Its JSON receipt records the exact inputs and distinguishes those helper checks from Unreal execution.

`BYMRecycleInfernoMissionUILayoutTests.cpp` adds native Slate tests for the actual widgets at 1920×1080, 800×600, 640×360 and 720×1280, each at 1×, 1.5× and 2× DPI. These check clipped-body containment, pinned actions, changed-quote button state and actual native action payloads. They are supplied for the Unreal Editor; this workspace has no Unreal toolchain, so native geometry/rendering and Windows packaging are not claimed as tested here.
