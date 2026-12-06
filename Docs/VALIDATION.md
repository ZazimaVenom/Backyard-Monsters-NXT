# Validation record

## 0.4.3 • Rival growth and invasion endings

### What changed in a fresh world

We ran the portable authority simulation for 24 game hours with 17 regular rivals and three beginners. Both runs used the default costs, timers and 60 Hz host schedule with a reduced population. No commands, bonuses or starting armies were supplied. A new completion requires a new building ID and a finished level. Moving, upgrading or repairing a starter building does not count. The totals exclude both trap types.

| Observation | 0.4.2 | 0.4.3 |
| --- | ---: | ---: |
| Regular yards with a new visible building after 2 minutes | 0 of 17 | 17 of 17 |
| Visible additions after 30 minutes | 0 | 63 |
| Visible additions after 6 hours | 0 | 214 |
| Visible additions after 12 hours | 0 | 222 |
| Visible additions after 24 hours | 133 | 433 |
| Regular rivals at Town Hall 3 after 24 hours | 0 | 15 |
| Settled battles in 24 hours | 706 | 370 |
| Unchanged beginner profiles | 3 of 3 | 3 of 3 |

The updated population completed 380 structures and 53 wall blocks. That included 17 General Stores, 17 Map Rooms, 17 extra Hatcheries, 31 Silos, 80 towers and 188 extra collectors. All regular rivals banked resources, upgraded buildings, hired workers, picked mushrooms, claimed missions, unlocked extra species and recorded a battle result. The first raid started at 183 seconds on both builds. In this small population, the number of raids fell as rivals spent time growing. The 24-hour sample did not reach completed Academy research. A separate mature-yard test verified 4,000 Putty paid, level one until the end of the 7,200-second timer, then level two alongside ordinary training.

**One week of autonomous play.** A separate [seven-day run](../Tools/OfflineValidation/bot-growth-043-week.json) used five regular rivals and one beginner. All five regular rivals built Academies and completed monster research on their own. Three reached Town Hall 4. The beginner kept the starter profile. The host used the same prices and timers throughout.

**Save compatibility.** A separate 0.4.2 executable ran 20 fresh rivals for one hour and wrote a whole world. On 0.4.3 all 20 serialized yard records matched immediately after loading, including 1,043 prior decisions. Of the 17 regular rivals, 16 completed a new visible structure within one additional game hour and all 17 did so within two hours. They completed 214 additions in six hours. The three beginner yards retained their original building IDs. This exercise used a generated test save.

### Defending against an idle rival

The controlled test paid for a Sniper Tower and two Pokeys, then placed one Pokey and kept one eligible reserve. The host ran normal AI decisions after the launch. The last deployed monster fell at 4.6 seconds in both versions.

| Measurement | 0.4.2 | 0.4.3 |
| --- | ---: | ---: |
| Time the empty bot attack remained open | 295.4 s | 1.3 s |
| Bot defense settled at | 300 s | 5.9 s |
| Unused Pokeys retained | 1 | 1 |
| Idle human attacker kept control until | 300 s | 300 s |

This fixture isolates one failure mode. Separate tests verified a playable second human wave, an uncontested empty launch, a very slow moving fighter, a stalled fighter, single credit for RP and shield, and no repeat settlement after reload. Additional probes covered an isolated healer, unused Catapult ammo and a pending salvo that could still win.

### Population and frame work

The 5,000-rival, 600-second benchmark used an online unshielded Town Hall 3 observer. Both versions sent 12 troops at 180 seconds, settled that defense and ended with 75 player RP. Total settled raids increased from 11 to 16. Peak simultaneous fights remained three. Across 36,000 nominal frames in 0.4.3, 95% of host simulation samples took at most 0.746 ms. The maximum elapsed sample was 28.69 ms, with 11 over 16.67 ms. These shared Linux host timings exclude rendering and networking, so they cannot guarantee a smooth 60 FPS in the Windows game.

### Regression checks

- All 442 eligible portable runtime tests passed 335,676 assertions. The suite ran the four account-admission cases together and isolated each other test. This excludes two native account tests and editor-only automation.

- All 485 automation registrations passed the offline flag check. The host and admin harness passed 2,119 assertions. Module dependencies, packaging contracts and map bounds checks passed.
- 286 Python tests passed. Seven optional tests requiring external Flash inputs were skipped.
- 70,378 source and asset checks passed. All 6,703 source assets match the previous archive. Eight pre-existing surface catalog art warnings remain for IDs 112, 122, 123, 124, 125, 126, 128 and 130.

Windows UE 5.8 compilation, editor automation and a packaged multiplayer playtest remain unverified. See the [installation and verification guide](RELEASE_0_4_3.md).

[Reproduce the benchmarks](../Tools/OfflineValidation/README.md) · [Growth before](../Tools/OfflineValidation/bot-growth-042.json) · [Growth after](../Tools/OfflineValidation/bot-growth-043.json) · [Defense before](../Tools/OfflineValidation/bot-withdrawal-042.json) · [Defense after](../Tools/OfflineValidation/bot-withdrawal-043.json) · [5,000 rivals before](../Tools/OfflineValidation/bot-raids-042-600s.json) · [5,000 rivals after](../Tools/OfflineValidation/bot-raids-043-600s.json) · [Summary](OFFLINE_VALIDATION.json)

The records below describe earlier releases.

## 0.4.2 • Rival invasions

The portable C++ simulation reproduced the delay on 0.4.1. The comparison used one idle online Town Hall 3 player with 50 RP, no shield and 5,000 new rivals. Each simulated host ran for 45 minutes at a nominal 60 Hz. The benchmark advanced game time without changing recruitment costs, combat speed or settlement rules. The only seeded player changes were Town Hall state, protection and RP. No armies or battle results were seeded.

| Measurement | 0.4.1 | 0.4.2 |
| --- | ---: | ---: |
| First raid | 41 min 44 s | 3 min |
| First defense of the test player | None observed | 3 min |
| Troops in the player's first incoming wave | 0 | 12 |
| Settled raids across the world | 56 | 94 |
| Peak simultaneous battles | 32 | 3 |
| Rivals ending with nonzero RP | 112 | 173 |
| Final player RP | 50 | 75 |

A separate 80-minute run produced 178 settled raids, including 2 completed player defenses. It ended with 314 rivals on nonzero RP and the player on 100 RP. A diagnostic replay recorded the first settlement after eight minutes and the second incoming wave of 25 troops 68.1 seconds after the one-hour shield expired.

An additional 300-rival world generated by the 0.4.1 binary loaded in the new binary with the same 186 decisions and 731 training entries. A raid started about 120 seconds after loading, and the first player defense produced an active shield and 75 RP. The original player's files were never used for these fixtures.

**Performance limits.** The 45-minute updated run spent at most 0.561 ms on simulation work in 95% of nominal host frames. The measured maximum was 64.17 ms, and 18 of 162,000 samples exceeded 16.67 ms. In the separate 80-minute run 87 of 288,000 samples exceeded this threshold. These wall times on a shared Linux machine include host scheduling effects. They omit graphics, engine work, network traffic, save I/O and UI refresh. They cannot establish a steady 60 FPS in Unreal. The [Windows checks](RELEASE_0_4_2.md) cover the remaining native build and in-game testing.

### Regression results

- All 436 portable runtime test bodies passed 335,602 assertions with no failures. They ran as isolated filters from the same executable with the four account-admission cases grouped. The suite uses Unreal substitutes and excludes two engine-dependent account cases and the editor tests.
- The new tests cover autonomous rival combat, paid deployments, matched contested reports, rankings, shields, overdue saved turns, the frame limit and population changes. The authority ticker and admin fixture passed 2,119 assertions, including a negative control that removes the new rival pump.
- All 479 automation registrations passed the offline flag check. The module, packaging and world-map boundary checks passed.
- 70,359 source and asset checks passed. The 6,703 original assets remain unchanged. Eight existing surface catalog entries lack usable building art. Their IDs are 112, 122, 123, 124, 125, 126, 128 and 130.
- 286 Python tests passed. Seven optional tests with external Flash dependencies were skipped.

[Benchmark instructions](../Tools/OfflineValidation/README.md) · [Baseline](../Tools/OfflineValidation/bot-raids-before.json) · [Updated run](../Tools/OfflineValidation/bot-raids-after.json) · [Long run](../Tools/OfflineValidation/bot-raids-80min.json) · [Validation summary](OFFLINE_VALIDATION.json)

The records below describe prior releases.

## 0.4.1 • Frame pacing

**Portable suite passed. Windows UE 5.8 verification is outstanding.** See the [release guide](RELEASE_0_4_1.md) for the update procedure, comparisons and local frame capture.

| Scope | Result |
| --- | --- |
| Simulation | 434 eligible C++ test bodies, 335,525 assertions, zero failures. Includes an isolation test for shared snapshots and private yard records. |
| Yard and invasion | 5,000 rivals, 220 matching gameplay snapshots and 220 matching enriched presentation views. The host comparison ignores JSON field order and the version identifier. The presentation comparison uses byte equality on the same input. |
| Movement | 600 step-by-step world saves matched the original across two controlled 100-Pokey scenarios. The recorded experiment isolates the route changes. |
| Snapshot handling | 128 checks on the actual publication code. A warm listen host did no JSON encoding or decoding during the test refreshes. A remote transfer used one server encode and one client decode in the publication layer. The wire protocol may perform additional work. |
| Network transport | Six test bodies passed 238 assertions. A second decoder reconstructed all 3,542 snapshots through the original compressed full and delta transport. |
| Graphics work | The 200-unit board fixture checked unchanged frames, motion continuity, turning and effect cleanup. Seven related board suites passed 27,020 assertions. These are logic and work-count tests with substitute rendering calls. |
| HUD and diagnostics | 3,619 HUD checks and 15 synthetic frame capture checks passed. The updated HUD kept a single deployment tray across 100 sample revisions with changing health and troop counts. |
| Map Room | Planet controls passed 517 checks, request handling passed 136, surface bounds passed 692 and the separate Inferno map passed 816. |
| Build and content | 477 automation registrations checked through substitutes, plus module and packaging contracts. 70,350 source checks passed. All 6,703 bundled source assets are unchanged. |
| Tooling | 286 Python tests passed. Seven optional reconstruction tests need external Flash source files or SWFs and were skipped. |

The portable simulation suite compiled the production test bodies and used disjoint filters on the same executable. The account-admission cases ran as a group, with one process for each remaining test. The combined set matched all eligible registrations. Forty-one editor cases and two runtime tests requiring Unreal’s account save or password APIs were excluded. The combined compile found ambiguous names in the new test helper. Its references now use an explicit namespace, and the final executable includes that correction.

The [current report](OFFLINE_VALIDATION.json) identifies the release records. The [test guide](../Tools/OfflineValidation/README.md) includes reproduction commands. Earlier standalone reports are historical unless listed for this release. The existing surface art warnings affect IDs 112, 122, 123, 124, 125, 126, 128 and 130.

No Windows build, UBT, UHT, Slate rendering, cooked package, real socket session, 100-player load, GPU or end-to-end frame pacing test ran here. The portable measurements identify specific work saved. They cannot establish a fixed 60 FPS on a particular PC.

## Previous 0.4.0 • Planet Map Room

**Portable checks passed. Windows and UE 5.8 validation is outstanding.** The test programs run the project’s C++ logic with test substitutes for Unreal APIs. The [release checklist](RELEASE_0_4_0.md) covers the next steps in the editor and packaged client.

| Area | Executed checks |
| --- | --- |
| Runtime simulation | All 433 portable test bodies passed with 335,511 assertions. The 44 map, beginner, territory, quest and related cases account for 43,621 of those assertions. |
| Map widget | Built the complete production widget with the test Slate implementation, AddressSanitizer and UndefinedBehaviorSanitizer. Verified 693 cell selections, 40 sprite lookups, three 40-frame animation strips, geometry bounds, zoom, drag, lost capture and late snapshot replacement. No sanitizer failures. Leak detection was disabled under the process tracer. |
| HUD and requests | 517 HUD assertions, including 120 viewport and DPI combinations and 14 artwork paths, plus 136 request-stream assertions. These checks use extracted methods and test substitutes. |
| Client continuity | 692 surface map bounds assertions and six negative controls. The separate Inferno map passed 816 assertions and nine negative controls. Network and store controller checks passed 71 and 1,117 assertions respectively. |
| Network transport | Six transport test bodies passed 238 assertions. An independent decoder compared 3,542 reconstructed snapshots. This uses offline adapters without live sockets. |
| Large worlds | Created 100 accounts with 5,000 configured rivals. The condensed world save occupied 40,525,593 bytes. Legacy-world migration to 5,000 and 10,000 rivals passed. Concurrent player throughput remains untested. |
| Build checks | Compiled registration expressions for 476 automation tests with stubs. Confirmed the four previous invalid flag uses are rejected. Module dependencies and source packaging checks passed. |
| Source and assets | 70,344 source and data checks passed. All 6,703 supplied source assets are unchanged. The original surface catalog still lacks usable building artwork for IDs 112, 122, 123, 124, 125, 126, 128 and 130. |
| Python tools | 286 tests passed. Seven reconstruction tests require the external original Flash tree or SWF files and were skipped. |

### Reproducing the checks

The [portable test guide](../Tools/OfflineValidation/README.md) lists commands. The simulation runner built a single executable. To finish the suite in parallel, we ran the account-admission group, the focused map group and each of the other 385 test names in separate filtered processes. The combined result contains each eligible registration exactly once. Interrupted attempts were discarded and rerun. The final test-name list and input hashes are in [last-run.txt](../Tools/OfflineValidation/last-run.txt) and [last-run-manifest.json](../Tools/OfflineValidation/last-run-manifest.json). [OFFLINE_VALIDATION.json](OFFLINE_VALIDATION.json) identifies the current reports. Reports for earlier versions are historical.

### What still needs Unreal

The 41 editor tests and two runtime tests requiring Unreal account save and password APIs were excluded from portable execution. UHT, UBT, Windows packaging, the asset importer, actual Slate focus, fonts, GPU output, live multiplayer, resource use and frame rate remain unverified. The preview uses a software renderer, test data and scripted input. Its scope is the map canvas. The release includes the surrounding native HUD for testing in Unreal.


## Previous 0.3.9.2 UE5.8.4 compile correction

The supplied UE5.8.4 Windows build reported eight fatal diagnostics from four `ApplicationContextMask` references in `BYMAccountAdmissionTests.cpp`. All four registrations now use `EditorContext | EngineFilter`, matching existing tests accepted by that build.

Focused verification passed **all 474 actual runtime/editor test registration expressions**, a syntax compile of the **complete actual admission-test translation unit**, and **four required compiler-failure controls** restoring each original invalid declaration. The optional adapter now evaluates the flags expression so this error cannot be silently discarded again. Exact current inputs/results are in `Tools/OfflineValidation/automation-registration-flags-results.json`.

The 5,000/10,000-rival gameplay and persistence code is byte-identical to the prior capacity hotfix. Its executed admission/map results below remain historical; they were not rerun for a test-registration-only correction. Original 0.3.9.1 receipts are preserved in `Tools/OfflineValidation/Baseline_0_3_9_1/`.

These focused checks use explicit Unreal substitutes. Native Windows/Unreal rebuilding and final linking were not executed here; the supplied log establishes the actual rejected symbols and shows the updated runtime translation units compiling before overall failure.


## Current 0.3.9.1 map-capacity correction

The unmodified 0.3.9 production simulation reproduced the user's exact startup error with **5,000 rivals**. The corrected source passed:

- **4 admission test bodies / 25,757 assertions:** 1,000 and 5,000 rivals with 100 player accounts; rollback, save/reload and further registration; migration of an old world through 5,000 and 10,000 rivals; unchanged existing homes/human progression; lower active counts retaining dormant yards; malformed dimensions rejected.
- **36 existing map/beginner and new client-bound test bodies / 23,142 assertions:** original map geometry, capture/combat, territory persistence, allocation, relocation, privacy and beginner policies. These executed from the same compiled binary and matching source hashes as the admission run.
- **692 client bounds assertions, 6 required negative controls and 8 integration checks:** actual helper/canvas/controller expressions with explicit substitutes.
- Module-dependency and editor/game texture packaging-contract checks passed.
- A 5,000-rival/100-account condensed world envelope measured **40,525,593 bytes**; a migrated 10,000-rival envelope measured **79,641,033 bytes**. Both are below the existing 128 MiB host-save limit.

All 40 executed runtime test bodies passed with zero assertion failures. The complete earlier 426-body suite was **not rerun** for this focused correction. Historical 0.3.9 receipts are preserved unchanged under `Tools/OfflineValidation/Baseline_0_3_9/`; the current reports are listed in `DELIVERY_INTEGRITY.json`. These tests execute production C++ through explicit Unreal substitutes, not the Unreal engine. Native Windows compilation, packaging, real Slate rendering, native `.sav` disk I/O and live multiplayer/load tests were not run here.


## Current Creature Carnage, Vorg and Chaos mission validation — 0.3.9

This release continues from the user-tested 0.3.8 full source. Its implemented scope and original/NXT distinctions are described in [RELEASE_0_3_9.md](RELEASE_0_3_9.md). It remains a source preview, not complete original-game parity.

| Check | Executed result | Scope |
| --- | --- | --- |
| Complete host regression | **426 production C++ test bodies; 289,434 assertions; zero failures** | Unfiltered simulation/runtime bodies compiled and executed through explicit Unreal substitutes. Includes the existing gameplay suite and the new Carnage, adversarial event, Vorg and Chaos quest cases. |
| Host-local calendar | **1,365 assertions across five timezones** | Actual production C++ calendar: local start/end boundaries, DST, leap dates, year changes, disabled and invalid settings. Includes Australia/Sydney. |
| Native UI helpers | **267 Carnage assertions with 9 required negative controls; 208 Chaos mission assertions with 7 controls** | Actual command/quote/selection helpers, host-time countdown, artwork bindings and camera/Exit routing. Native Slate geometry and painting are not executed. |
| Coordinated release checks | **All 41 checks passed** | Full runtime plus 40 source/data, UI/controller, presentation, network, compile-contract, module/packaging-contract, camera and preparation checks. Current receipt input hashes match the delivered files. |
| Source/data/art | **293 Python tests; 70,310 source checks; 6,703 source assets** | Every baseline file retained. All 6,703 existing SourceAssets are byte-identical to the verified 0.3.8 archive. |
| Compressed transport | **3,542 exact snapshot comparisons across 28 cases** | Six actual codec/stream test bodies and 238 assertions; real event and Chaos quest actions, reload, expiry and metadata controls. Application codec bytes only. |
| Included native automation | **469 tests in source** | Additional engine-only account/SaveGame and editor fixtures are included but not executed here. |
| UE5.8 Windows build, UHT/UBT, cooking, native rendering and live multiplayer | **Not run** | This environment has no Unreal Engine or Windows build toolchain. Portable checks do not certify native builds, visual parity, socket traffic, GPU performance or 100-player capacity. |

The event regression wins all ten stages by executing actual deployed-monster Town Hall strikes, then checks the permanent Vorg reward, restart and next-week nonduplication. Independent adversarial bodies reject foreign/private yards, mistyped and forged requests, stale generations, saved forgery and clock rollback. Repairs invalidate old invasion quotes without replenishing already-taken loot. Event expiry ends an active battle and prevents late generic deployment. Actual host clock initialization is injectable only in development automation, before loading; no client command can supply event time.

Vorg checks cover the active original healing class, ten-tick cadence, research scaling, mixed healers, flight, anti-heal effects, projectile reload, dead recipients, earned training, Bunker exclusion and withdrawal without duplication. The nine Chaos rewards test original prerequisites, current research level, empty Factory capacity, independent research, replay protection, persistence, ordinary-rival claims and both paid completion routes. Validation found and fixed an immediate quest-readiness refresh after paid research completion. A separate discovery adapter was updated for the newly added local event-art cache, and all affected discovery checks were rerun. The first full run exposed a pre-existing XP fixture that assumed a randomly populated mushroom plot was clear. Scratch diagnostics reproduced the actual footprint rejection; only the test now searches for a valid plot through real host build commands. Production collision rules are unchanged. A Railgun gate fixture also manually downgraded an already eligible Town Hall 5 save to level 4 while retaining its earned Vorg eligibility. Its synthetic negative branch now uses a separate save without that impossible history; the real paid progression path retains its entitlement. Production save validation was not weakened. The complete suite was rerun after both fixture corrections.

The network fixture retains every prior case and adds six for Chaos missions and event states. Same-snapshot controls measure **2,535 additional compressed application bytes over 60 seconds for Chaos quests**, **1,916 for idle event metadata**, and **14,968 for active event combat including reconnect and expiry**. These figures exclude RPC headers, acknowledgements, retransmissions and socket overhead; they are not live bandwidth predictions.

Champion, Chaos and Catapult event-loot dispatch was reviewed and corrected, but dedicated Carnage golden tests for those three damage paths were not added. Shared combat tests remain part of the complete run. Native artwork layout, imported materials, rendered Vorg healing effects and packaged host/client play still require target-engine testing. Existing world-loader future-timestamp safeguards remain in place; arbitrary large host clock rollbacks are not a supported save migration.

The pre-update validation receipts remain unchanged in `Tools/OfflineValidation/Baseline_0_3_8/`. Current executed results, input hashes and asset/file preservation are recorded in `VALIDATION_0_3_9_CHECKS.json` and `DELIVERY_INTEGRITY.json`. Back up `Saved`, open the `.uproject` normally, and rebuild host and clients together. Accounts remain native host-only `.sav`; separate world/bot saves, autosaves, beginner rivals, compressed transport and the 60 FPS preset remain included.

## Retained recycling and Inferno mission validation — 0.3.8

This release continues from the user-tested 0.3.7 source. It adds completed-building recycling and 31 reachable original Inferno missions. Original conditions/refunds/rewards and explicit native adaptations are documented in [BUILDING_RECYCLING.md](BUILDING_RECYCLING.md), [INFERNO_MISSIONS.md](INFERNO_MISSIONS.md) and [V038_NATIVE_UI.md](V038_NATIVE_UI.md).

| Check | Executed result | Scope |
| --- | --- | --- |
| Complete host regression | **405 production C++ test bodies; 288,958 assertions; zero failures** | Actual simulation and native runtime bodies through explicit Unreal substitutes, with no test filter. Includes 12 recycling and 7 Inferno mission test bodies. |
| New native UI helpers | **158 assertions; 8 required behavioral negative controls; 13 original-art mappings** | Real quote/command/realm-selection helper bodies, bounded collector consent, pinned action bindings, original quest frame and reward art. Slate paint and native geometry remain unexecuted. |
| Retained mission discovery | **597 assertions; 11 exact codec comparisons** | Existing surface discovery, consent, claims and local-only presentation remain intact. |
| Coordinated release checks | **All 38 checks passed** | Complete host run plus 37 source/data, UI/controller, presentation, network, compile-contract, module/packaging contract and camera checks. Receipt input hashes are verified against the delivered files. |
| Source/data/art | **276 Python tests; 70,230 source checks; 6,703 source assets** | Every one of the 6,699 baseline source assets remains byte-identical; four additive portraits derive from original IC sprite pixels. All baseline files remain included. |
| Compressed transport | **2,816 exact snapshot comparisons across 22 cases** | Existing 18 cases plus actual surface/Inferno quest and recycling actions with identical-snapshot controls. Application codec measurements, not socket bandwidth. |
| Native UE5.8/Windows build, cooking, rendering and live multiplayer | **Not run** | No Unreal Engine or Windows build toolchain is available here. Portable checks do not certify UHT/UBT, native Slate, actual socket traffic, GPU performance or 100-player capacity. |

The gameplay checks cover cumulative half-cost refunds, strict typed/stale/foreign quote rejection, full/over-cap wallets, pre-removal Silo capacity, Locker cancellation ordering, queue and garrison losses, Housing/Compound fit, held hatch output, Juicer reservations and save cleanup, research/Chaos/champion/battle restrictions, preserved experience/mission progress, realm-specific quest wallets and XP, real Strongbox unlocks, partial creature rewards, source oddities and malformed persistence.

A collector regression executes real production between opening and confirming recycling. Its explicit maximum-loss consent remains usable during production, rejects a forged ceiling, and neither auto-collects nor refunds stored output. All other financial/contents fields remain exact. The initial focused pass exposed an invalid test Map Room HP value; the fixture was corrected to source maximum HP 5,000 without relaxing production validation. All new test bodies subsequently passed together and in the complete run.

In the new network scenario, two quest claims and two recycling actions use real host commands; ownership/domain errors and immediate/reloaded replays are rejected. Private quotes and quest progress stay out of rival views; static quest descriptions and artwork load locally. Over 60 seconds/31 snapshots, same-snapshot controls measure **1,238 additional compressed application bytes for surface metadata** and **4,299 for Inferno metadata**. Actual totals are 22,789 and 18,455 bytes respectively. Controls remove only the new fields from identical snapshots; they are not complete previous-version comparisons. RPC headers, acknowledgements, retransmissions and socket traffic are excluded.

The optional Windows test action now selects both shipped test families (`BackyardMMO` and `BackyardMonstersNXT`); the previous filter omitted 19 of the 446 declared tests. Its existing report-completeness guard remains. Selection was checked against the source inventory; PowerShell/Unreal execution remains unrun. The filter union follows [Epic's automation filter syntax](https://dev.epicgames.com/documentation/unreal-engine/API/Plugins/AutomationTestToolset/UAutomationTestToolset/RunTestsByFilter?application_version=5.8).

Prior 0.3.7 receipts are preserved unchanged under `Tools/OfflineValidation/Baseline_0_3_7/`. Current receipts and exact asset/file preservation are listed in `DELIVERY_INTEGRITY.json`; historical receipts are not represented as current runs. Account `.sav` storage, separate world/bot saves, configured autosaves, beginner rivals, default online cap, compressed networking and the 60 FPS preset remain in place.

## Retained Inferno map, monster and rival validation — 0.3.7

This release continues from the user-tested 0.3.6.1 baseline. It adds the original post-Descent neighbour map, personal Moloch camps, Inferno PvP, active IC monster behaviors, paid mixed rival armies and original-art presentation. The source audits distinguish original rules from NXT's native adaptations; full game parity is not claimed.

| Check | Executed result | Scope |
| --- | --- | --- |
| Complete host regression | **386 production C++ test bodies; 288,680 assertions; zero failures** | Actual production simulation and native runtime test bodies through explicit Unreal substitutes. No filter: prior gameplay and new systems run together. |
| Inferno native UI helpers | **815 assertions; 9 required negative controls** | Map refresh/focus, page and target identity, source geometry, shield consent, army context, accurate results and return routing. Actual helper bodies; native Slate rendering is not executed. |
| Inferno Board presentation | **5,455 assertions; 2 compiled negative controls** | Actual methods for burrow/jump/flight/death phases and bounded effects with explicit texture/material/audio substitutes. Existing champion, trap and Chaos presentation checks also pass. |
| Complete coordinated checks | **All 37 checks pass** | Full host run plus 36 source, UI/controller, presentation, transport, compile-contract, packaging-contract, camera and preparation checks. Current receipt hashes are checked against the delivered files. |
| Source, data and artwork | **269 Python tests; 70,156 source checks; 6,699 source assets** | All 6,674 baseline media files remain byte-identical; 25 additive original-pixel derivatives are included. |
| Compressed transport | **2,692 exact snapshot comparisons across 18 cases** | All prior cases retained plus actual Inferno map/closed-map cases. Application codec measurements only, not socket bandwidth or capacity. |
| Reported compile-error regressions | **12 shared-fixture translation units compile with the engine namespace; required old-code failures reproduced** | The retained shared-pointer callback and checked-format-string probes also pass. These probes are deliberately narrow and do not substitute for UHT/UBT. |
| Included native automation | **425 tests in source** | Account/SaveGame tests and engine/editor fixtures remain unexecuted here. |
| UE5.8 Windows build, cook, rendering/audio and live multiplayer | **Not run** | No Unreal toolchain is installed in this preparation environment. Portable validation cannot certify target-engine builds, native Slate geometry, packaged asset import, physical save failures, socket traffic or large-population performance. |

The new host cases cover personal ownership and band selection, retained camp damage, strict one-hour regeneration and stale generations, neighbour refresh/history/retaliation, genuine observed last-seen timestamps, independent shields and primary RP, fatal-strike loot without a second payout, source low-level bonuses, full-storage debits without phantom XP, and malformed save rejection. Cross-realm admission is tested with unshielded positive controls and both battle orders. Camp cache tests cover immediate bot unloading, damaged human-preview reconstruction and active bot battles coexisting with retained human previews.

IC combat cases exercise real Sabnox projectile flight/impact/reload, source mode capture for King Wormzer, Valgos burrow phases and malformed waypoints, Malphus living-wall jumps, Balthazar flight/target flags and Compound triple bites, real Compound Magma dispatch, collector exhaustion and reload. MR3 training uses the primary account's source multiplier while preserving captured queue prices, clocks and refunds. Rival cases exercise paid unlock/research, real ready-plus-queued composition, source caps, empty wallets, permanent beginner exclusion, mixed deployment, Flinger capacity, later-raid rotation and restart.

The Inferno transport fixture uses two real simulated owners, materializes a private rival camp, then records five requested map replies at fifteen-second intervals and 31 ordinary yard snapshots. It verifies seven owner-private camps, public neighbour metadata, exact compressed reconstruction and unchanged normal snapshots at the same clock. The five compressed full map responses total **3,276 application bytes** for this fixture. The identical-snapshot control finds **zero incremental map-list bytes** while the map is closed. This is not a live bandwidth prediction, client scheduler test, maximum-neighbour benchmark or Inferno combat throughput measurement.

Accounts remain native host-only `BackyardMonstersNXT_Accounts.sav`; the established separate host world/bot save mechanism is extended in place. Automatic 60 FPS settings, compressed/delta transport, hourly saves, beginner policy, original assets, host administration and normal `.uproject` opening remain included. No external account service or new game runtime dependency is added.

Open the project normally and rebuild host and clients from the same source. Target-engine acceptance still needs fresh/existing saves, primary and Inferno army routing, active-research/projectile restarts, normal/high-DPI menus, rendered original-art effects and packaged host/client play. The supplied editor fixtures cover these layout paths but were not executed here. See `RELEASE_0_3_7.md`, `INFERNO_MAP_SOURCE_AUDIT.md`, `INFERNO_MONSTER_SOURCE_AUDIT.md`, `INFERNO_FRONTIER_ART.md` and `INFERNO_BOTS.md` for exact scope and limits.

## Retained compile correction — 0.3.6.1

The supplied UE5.8.4 log passed UHT but failed C++ compilation. This correction addresses all three independent causes identified in its 49 error diagnostics. The earlier portable suite did not model those Unreal contracts closely enough; the three new checks now require the original code to fail compilation.

| Current check | Executed result | Scope |
| --- | --- | --- |
| Namespace collision | 6 actual test translation units compile; 1 required original-code rejection | Global `Chaos` namespace, actual shared fixture and portable dependency adapters. |
| Slate brush callback | 22 assertions; 1 required original-code rejection | Strict shared-reference/shared-pointer distinction, callback pointer type, animation and ownership lifetime. |
| Checked format strings | 30 assertions; 2 required original-code rejections | Actual expressions, literal-only C++20 format contract, all 24 resource product codes and 6 completion messages; 183 Printf calls audited. |
| Focused host regression | 17 production test bodies; 710 assertions; zero failures | Chaos economy, shared Inferno Shiny/shop and Store consumables. Actual simulation with explicit Unreal substitutes. |
| Chaos/Inferno native UI helpers | 708 assertions; 4 negative controls | Extracted command, quote, selection and confirmation helpers. |
| Store discovery | 2,083 assertions; 33 snapshot comparisons; 6 negative controls | Actual host/controller/HUD purchase flow, save/reload and existing product behavior. |
| Module dependencies and editor/game packaging contracts | Pass | 3 modules, 181 source files, 61 references; texture readiness compiled under both editor and game flags. Not UBT or a cook. |
| Source/data/assets | 69,809 checks; 6,674 source assets | Source/data validation. All assets are retained unchanged from 0.3.6. |
| UE5.8.4 Windows build, cook, rendering and live multiplayer | Not run | No local Unreal toolchain is available. Portable checks are not a substitute for the target build. |

The current manifest records the explicit 17-test filter. The full 358-test/288,123-assertion run below belongs to **0.3.6**, not a rerun on 0.3.6.1. Its original receipts are preserved in `Tools/OfflineValidation/Baseline_0_3_6/`. Other retained reports are historical unless listed as current in `Docs/DELIVERY_INTEGRITY.json`. No prior report has been rehashed to imply a new execution.

See `COMPILE_FIX_0_3_6_1.md` for the exact changes. Existing nonfatal font-deprecation warnings are outside this correction.

## Retained baseline validation — 0.3.6 (before the compile correction)

This release extends the user-tested 0.3.5 source with the original Inferno prerequisite path and resource economy, Chaos Factory/Lab and three weapons, and four tribe quests. It does not claim full parity with every part of the original game.

| Check | Executed result | Scope |
| --- | --- | --- |
| Complete host regression | **358 production C++ test bodies; 288,123 assertions; zero failures** | Actual runtime simulation/test bodies compiled with explicit substitutes for Unreal services. Includes old gameplay and new Chaos economy/combat, Inferno progression/ownership/shops/housing/towers, tribe rewards, source clocks and persistence. |
| Chaos/Inferno native UI helpers | **708 assertions** | Actual extracted HUD/controller helper bodies, quotes, ownership, confirmation and deployment rules. Native Slate rendering is not executed. |
| Chaos/Inferno Board presentation | **47 assertions** | Actual Board methods with substitute texture/material/audio services; atlas bounds, realm selection, effects, replay clocks and cleanup. Includes required behavior-negative controls. |
| Full release checks | **All 32 checks pass** | Complete host run plus 31 focused gameplay, UI, source, presentation, network, packaging/module contracts, camera and preparation checks. Recorded input hashes match the original 0.3.6 baseline source. |
| Source/data/assets | **248 Python tests; 69,809 source checks; 6,674 source assets** | Original-derived rules, artwork, exact source values and reproducible additive composites. All 6,567 prior media assets remain byte-identical. |
| Retained compressed transport | **2,656 exact snapshots across 16 scenarios** | Existing network fixtures rerun against the expanded runtime. Application-codec measurements only; this is not a new Chaos/Inferno live bandwidth or server-capacity benchmark. |
| Included native automation | **396 tests in source** | Engine-only account/password tests and editor fixtures remain unexecuted here. |
| UE5.8 Windows compilation, cooking, rendering/audio and live multiplayer | **Not run** | Unreal Engine is unavailable. These portable checks cannot certify UHT/UBT, Slate geometry, rendered Flash parity, physical save failures, actual sockets, GPU load or 100-client capacity. |

Important integration checks cover exactly-once paid stock and Shiny operations, original Inferno resource costs, cancellation refunds, job pauses/repair resumes, independent Factory/Lab queues, all thirty weapon research levels, saved active weapon/projectile clocks, Aerial bursts, Quake windup, original starter geometry, cross-account rejection, main-account identity, and Town Hall-specific tribe rewards. Regression fixtures also exercise Inferno overdrive expiry and shared-wallet repairs. Negative controls check that selected deliberate behavior breaks are detected; they are not replacements for engine execution.

The retained Map Room and Railgun bot fixtures place the bot inside the original twelve-hour Cavern intermission so their scheduled decision exercises map admission or paid defense construction. They retain their cost, placement, worker completion, army-consumption and restart assertions; dedicated Inferno tests separately execute the new emergence path.

Normal accounts retain native `.sav` storage. The pre-existing separate world/bot save mechanism remains in place, extended with authoritative Inferno and Chaos state. This release does not add OpenSSL, a new account service, or a launcher/setup requirement. Existing automatic 60 FPS settings, compressed/delta transport, hourly autosaves, host admin grants, and the permanent beginner bot policy remain included.

The original five emergence stages and thirteen Moloch Descent camps lead to an owned Inferno yard. The other twenty-one supplied Inferno camp templates remain source data; a complete later Inferno world map is not implemented in this release. The four tribe quests use the existing NXT map's authentic tribe camps and original Town Hall objectives/rewards. Later tribe truce/incoming-raid systems are outside this update. See `RELEASE_0_3_6.md` and the source audits for presentation fallbacks and deliberate NXT adaptations.

Open the `.uproject` normally and rebuild host and clients together. Target-engine acceptance still needs fresh and existing host saves, restart during active research/combat, client ownership/privacy, packaged account login, short/high-DPI menus, real original-art animation/audio, and deployment in both realms. No portable check is presented as having performed those engine tests.

## Retained Store warfare and research speedups validation — 0.3.5

This update continues from the user-tested 0.3.4 champion presentation/admin-grant build. Eight original Store products, Locker/Academy speedups, authoritative effects and expiry, shield consent, source-art presentation and paid rival participation are integrated. Full original-game parity is not claimed.

| Check | Executed result | Scope |
| --- | --- | --- |
| Complete host regression | **324 production C++ test bodies; 280,009 assertions; zero failures** | Actual simulation/runtime bodies compiled with explicit Unreal API substitutes. Includes new Store, combat, per-job speedups, beginner migration, legacy protected bot resumption and retained gameplay. |
| Store discovery and purchases | **2,083 assertions; 33 exact codec comparisons; 6 compiled mutations** | Actual host → controller enrichment → native HUD helpers, all 28 offers, eight timed purchases, original order/art, stale/replayed quotes, private expiry, live local countdowns, worker hats and independent Locker/two-Academy jobs. |
| Protection controller | **1,117 assertions; 13 compiled mutations** | Actual queue, confirmation, snapshot-transition prefix and RPC dispatcher with explicit service substitutes. All five hostile routes, stale shield/account/yard/battle identity, cancellation, completed battles and unchanged authority checks. |
| Champion/Store Board presentation | **16,195 assertions; 20 wiring checks; 12 compiled mutations** | Actual Board methods, retained champion journeys/atlases, OR-combined Store colours, exact sampled frames, attacker/defender separation, expiry, shared 64-quad budget and Hyper Speed pen movement. Mesh/material/texture services are substitutes. |
| Full release checks | **All 30 checks pass** | Full host run plus 29 focused gameplay, UI/controller, source, presentation, network, packaging/module contracts, camera and preparation checks. Receipt hashes are checked against the packaged inputs. |
| Source/data/assets | **216 Python tests; 68,462 source checks; 6,567 original source assets** | All 6,567 previous media assets retained byte-for-byte. New source references/rules use original art already present in the project. |
| Existing compressed transport | **2,656 exact snapshots across 16 scenarios** | All 13 earlier cases retained. New owner/purchase, boosted battle and identical-snapshot metadata control cover expiry/reload and measured combat effects. Application payloads only. |
| Included native automation | **361 tests in source** | Engine-only account/password tests and editor fixtures remain unexecuted here. |
| Native UE5.8 Windows compilation, rendering/audio, cooking and live multiplayer | **Not run** | Unreal Engine is unavailable. Portable tests cannot certify UHT/UBT, rendered Slate geometry, visual/audio parity, physical filesystem failure behaviour, actual socket traffic, GPU load or server capacity. |

The Store network case executes 9 real paid purchases and rejects their replays, with 664 privacy/static-data checks, 3 reload checks and 5 final expiry checks. Paired actual hosts verify movement × 1.5, incoming damage × 0.7 and outgoing damage × 1.25. The native rule tests separately cover armour composition, Lab/champion effects, Zafreeti healing, cooldown continuity, captured territory and launched damage retained across expiry/reload.

Identical 60-second battle snapshots encode 120,089 bytes with the new boost view and 119,436 bytes without it: **653 additional compressed application bytes**. The actual purchased 84,600-second Monster Dust deadline expires during the case; the network-only test clock advances alongside the host clock, without shortening purchased durations or relaxing production load validation. This excludes Unreal RPC/packet overhead, retransmission and other traffic.

Normal accounts remain native `.sav`. Boosts and per-job identities extend the established host world/yard data; separate bot/world persistence, hourly autosaves, logout retention, host administration/grants, beginner policy, compressed transport and automatic 60 FPS defaults remain included. Timed effects are server-owned; sprite samples and countdown displays do not perform purchases or decide damage.

The full-suite Catapult test was updated to explicitly confirm shield loss under the new rule. It first verifies that an unconsented launch leaves resources, shield and ammunition unchanged, then verifies exactly one charge and launch after consent. Production consent checks were not bypassed to satisfy the old test. A retained captured-damage fixture now exercises the legal host × Monster Dust maximum of 125, retains that launch damage after expiry/reload and rejects 125.000001; its previous pre-boost boundary was no longer invalid.

See `RELEASE_0_3_5.md`, `STORE_WARFARE_SOURCE_AUDIT.md` and `MONSTER_SPEEDUPS_SOURCE_AUDIT.md` for exact source behaviour, intentional fixes and remaining limits. The included native editor fixtures cover Store/protection layout, Locker/Academy access, worker hats and bounded glow, but require target-engine execution. Open the `.uproject` normally and rebuild host and clients together before checking fresh/existing saves, high-DPI/short-screen controls, active boost restarts and both invasion routes in a packaged session.

## Retained champion presentation and admin grants validation — 0.3.4

This update continues from the user-tested 0.3.3 Cage and Chamber build. It adds source-based feeding, freeze/thaw and Juicer release journeys, plus the requested host-only account grant commands in the same complete source package. It does not claim complete original-game parity.

| Check | Executed result | Scope |
| --- | --- | --- |
| Complete host regression | **298 production C++ test bodies; 279,548 assertions; zero failures** | Actual simulation/runtime bodies with explicit Unreal API substitutes. Includes champion receipts and administrative grant validation, commit/rollback and persistence cases. |
| Champion Board presentation | **16,056 assertions; 18 wiring checks; 7 required behavioral negatives** | Actual Board methods and path helpers, source atlases, resident transfer, food sacrifice, freeze/thaw/release, flight, duplicate/history suppression, coalesced actions, ownership changes and bounded cleanup. Mesh/material/texture services are substituted. |
| Host administration backend | **1,923 assertions** | Actual parser/policy and selected actual subsystem command methods, with explicit account/role/save/controller substitutes. Includes grant dispatch, exact account lookup, denied remote callers, strict amounts and save failure. |
| Full release checks | **All 29 checks pass** | Full host run plus 28 focused gameplay, UI/controller, source, presentation, network, module/packaging contract, camera and preparation checks. Receipt hashes are checked again against the packaged inputs. |
| Source/data/assets | **205 Python tests; 68,389 source checks; 6,567 source assets** | All 6,567 previous media assets are unchanged. Three additional original source references document the existing food and giblet behavior; they are not new executable Flash dependencies. |
| Compressed transport | **2,023 exact snapshot comparisons across 13 scenarios** | Retains all 11 earlier scenarios. The new actual-host lifecycle and identical-snapshot control verify privacy, quiet reload/expiry, immutability and duplicate suppression. |
| Included native automation | **332 tests in source** | Engine-only account/password and editor fixtures remain unexecuted here. |
| Native UE5.8 Windows build, rendering/audio, cooking and live multiplayer | **Not run** | Unreal Engine is unavailable. Portable tests cannot certify UHT/UBT, rendered visual parity, physical filesystem failure behavior, actual socket traffic, GPU performance or server capacity. |

The controlled sixty-second lifecycle scenario contains 4 successful host actions and 31 snapshots at the existing two-second peaceful cadence. With notifications it encodes 20,495 bytes; the same snapshots stripped only of those notifications encode 19,764 bytes. The additional 731 application bytes describe the four actions, not per-frame trajectories. This excludes Unreal RPC/packet overhead, retransmissions and other traffic.

The host retains at most 16 recent private presentation receipts for 120 seconds; they are not persisted or exposed in a rival view. Local animation is bounded and never performs an economic transaction. Successful grants use the existing synchronous world save route; failed commits restore the affected fields in memory. Accounts remain native `.sav`, and existing separate world/bot persistence, graphics defaults and transport code are preserved.

Source route, flight and effect adaptations are documented in `CHAMPION_LIFECYCLE_PRESENTATION.md`; admin syntax and limits are in `HOST_ADMIN.md`. The new native editor lifecycle fixture still requires execution in Unreal. Rebuild host and clients together by opening the `.uproject` normally, then verify the described transitions and grants in a packaged host/client session.

## Retained normal champions validation — 0.3.3

This update continues from the user-tested World Server administration build. It implements the normal MR3 lifecycle for Gorgo, Drull and Fomor; Korath and Krallen retain their original event locks. Source and presentation limitations are explicit in `CHAMPIONS_SOURCE_AUDIT.md` and `CHAMPIONS_PRESENTATION.md`.

| Check | Executed result | Scope |
| --- | --- | --- |
| Complete host regression | **290 production C++ test bodies; 279,160 assertions; zero failures** | Actual simulation/runtime bodies with explicit Unreal API substitutes. |
| Champion lifecycle and combat | **21 new runtime test bodies** | Raising, strict feed deadlines, paid quotes, evolution/bonuses, injury/healing, rename, Juicer release, freeze/thaw, optional old-save migration, paid construction and beginner conversion; source melee/projectiles/aura/flight, defense, individual retreat, harvesting and reload. Included in the complete host run above. |
| Champion controller | **278 assertions; 10 required behavioral negatives** | Actual selection/reconciliation/grid dispatch, complete server dispatcher for all ten champion operations, authenticated-owner routing and modal camera methods. Engine/input/backend/RPC services are substitutes. |
| Champion native UI helpers | **143 helper assertions plus 53 real host/UI assertions; 20 bindings** | Actual HUD quote capture, consent, stale rejection, source choices, naming, frozen roster, full host lifecycle and individual retreat while the invasion continues. Four wiring and two behavioral negatives. Native Slate geometry is not executed. |
| Champion Board presentation | **15,605 assertions; 13 wiring checks; 7 wiring and 3 behavioral negatives** | Original atlas frames/facing/pivots, texture readiness, independent cage residents, Fomor ground/air, projectiles, stable 64-quad aura limit and cleanup. Mesh/material/texture services are substitutes. A strict shared-reference compiler contract rejects the incorrect native fixture expression. |
| Construction discovery | **Actual host → controller enrichment → native menu selection passes** | Cage/Chamber are discoverable under the source **Defensive** group, including while locked at Town Hall 1. The expanded Defensive pages retain Railgun; general Buildings page 2 retains its original three cards and fixed layout. |
| Full release checks | **All 29 checks pass** | Full host run plus 28 focused gameplay, UI/controller, presentation, source, network, module/packaging contract, camera and preparation checks. Every current receipt's hashes match the packaged inputs. |
| Source/data/assets | **203 Python tests; 68,365 source checks; 6,567 assets** | All 6,566 prior source assets preserved byte-for-byte; one additive original-layer open-Cage composite. All 27 original champion atlases retained; 39 source references retained. |
| Compressed state transport | **1,961 exact snapshots across eleven scenarios** | Includes 301 actual Fomor invasion snapshots with real aura, projectiles, injury and a midflight reload. This measures codec payloads, not socket throughput. |
| Included native automation | **323 tests in source** | Editor and engine-only account persistence/password cases remain unexecuted. |
| Native UE5.8 Windows build, UI rendering, cooking/packaging and live multiplayer | **Not run** | Unreal Engine is unavailable. Portable C++/source checks cannot certify UHT, UBT, Slate geometry, rendered/audio parity, GPU performance or 100-client/1,000-bot capacity. |

Commands are gated in the real controller dispatcher and use the authenticated session's owner ID. The UI copies authoritative quotes; the host rechecks unique champion identity, revision, feeding deadline, price and current battle. Artifact checks keep static definitions/art local and private frozen rival information out of public snapshots. Native accounts remain in their existing `.sav`, while champion state extends the established host world/yard data without a storage-format migration. Existing autosaves, logout retention, beginner rivals, compressed transport and the 60 FPS defaults are retained.

The source audit distinguishes Gorgo/Drull direct-hit harvesting from Fomor's projectile-target exception. Harvesting debits the current collector or owner bank once; saved totals report prior credits without repaying them at settlement. NXT's existing storage cap and normal victory-loot fraction remain explicit adaptations. Frozen timers pause; offline starvation applies one observed expiry loss and establishes a new 23-hour deadline, rather than reproducing the Flash session catch-up bug.

The new native editor fixtures are `BackyardMMO.UI.ChampionOriginalLifecycleAndConsent` and `BackyardMMO.Presentation.ChampionOriginalAtlasesAndLifecycle`. Open the `.uproject` normally on the target engine, rebuild host and clients together, and check fresh/existing saves, Defensive construction cards, every Cage/Chamber action, short/high-DPI screens, six-level art, Fomor's level-3 flight, individual retreat, simultaneous attacker/defender views and active-battle restart. These target-engine checks have not been run here.

## Retained World Server administration validation — 0.3.2

Validated against the final source on 3 December 2026. The user confirmed the Railgun build working before this update. The new World Server console is available through Menu → Server Admin only to the authenticated local host. It includes the live human player count/cap, separate rival count, online roster, bounded activity and moderation/hosting commands.

| Check | Executed result | Scope |
| --- | --- | --- |
| Complete host regression | **269 production C++ test bodies; 278,611 assertions; zero failures** | Actual simulation and runtime test bodies compiled with explicit Unreal substitutes. |
| Admin backend and policy | **1,652 assertions; 8 behavioral negative controls** | Actual command helper and subsystem methods, role/world/session checks, exact target lookup, native-save commit decisions/rollback, authentication races, player counter/roster, moderation order, bounded private events and UTF-16 control-character policy. Native engine serialization and disk I/O are substitutes. |
| Admin controller and modal input | **150 assertions; 9 wiring contracts; 8 behavioral negative controls** | Actual controller/camera methods: remote denial before backend calls, command bounds, shutdown success/failure, revoke-before-kick and camera/placement suppression/restoration. |
| Admin native UI logic | **86 assertions; 20 wiring checks; 4 wiring and 2 behavioral negative controls** | Actual HUD availability/polling/counter/filter/history/dispatch helpers with explicit Slate/controller/time substitutes. Pause keeps counters live; normal updates retain input; clear is view-only. |
| Activity observer | **6 new simulation cases; 1,076 focused assertions** | Accepted actions versus queries/rejections, paid construction/hatching completion, autonomous invasion end, bot-on-human events, five-second bot aggregation, 512-entry bound, sanitization and absence from saves/public snapshots. Included in the complete host run above. |
| Full release checks | **All 26 final checks pass** | Existing quests, building lifecycle/UI, Planner, store, Lab, Catapult, traps, Railgun, beginner rivals, menu/Exit, camera, network, source preparation and all three new admin checks. |
| Source/data/assets | **193 Python tests; 68,267 source checks; 6,566 source assets** | Original data/art retained. Delivery integrity separately compares every prior asset byte-for-byte and verifies all prior files remain included. |
| Existing compressed transport | **1,660 exact snapshot comparisons across ten scenarios** | Existing actual codec/simulation fixtures pass. No admin stream is added; the feed uses direct local calls. These are offline application-payload checks, not socket throughput or server capacity. |
| Included Unreal automation | **300 tests, including 29 editor tests** | Native account metadata serialization and admin layout/input fixtures are included but not executed in Unreal. |
| UE5.8 Windows build/render/cook/package, old native GVAS migration and live multiplayer | **Not run** | Unreal Engine is unavailable. Portable checks do not certify UHT/UBT, actual saved bytes, native Slate geometry, socket teardown or live online capacity. |

Backend tests require current authoritative first local player identity, matching world/GameInstance and both session mappings. A remote server-side controller that passes the older IsHost predicate still fails these checks. Both admin snapshot and command entry points use the same backend boundary, and neither is an RPC. Negative controls deliberately remove privilege checks, rollback, asynchronous ban revalidation, revocation ordering, save-failure handling, credential filtering and log bounds; the corresponding tests must then fail.

Ban metadata is validated in native account records. New saves use schema 2; schema 1 is accepted and missing reflected fields have unbanned defaults. The native serialization fixture covers current metadata round-trip and schema-1 defaults, but a genuine old GVAS file has not been deserialized under the new engine class here. The portable backend uses explicit serialization/durability substitutes, so rollback and save-order evidence must not be confused with native disk validation. Existing world/bot persistence and ordinary logout retention are unchanged.

The activity path is a transient observer with no fields in Serialize, gameplay Snapshot, Map Room or ladder payloads. Pure bot activity aggregates into fixed categories; human-involved battles remain individual. UI polling is local at one-second intervals only while visible. The 1,000-entry host history, latest-200 view and 512-entry intermediate queue are bounded. Password metadata and raw request payloads are not part of the admin snapshot.

The added native Slate fixture covers five viewport sizes and three DPI scales, host/remote menu visibility, fixed controls and live counters while paused; it remains unrun in Unreal. All current receipt input hashes are checked before packaging. The labelled 0.2.7.1 receipt remains historical.

### Target-engine acceptance

Open `BackyardMonstersNXT.uproject` normally and rebuild host and clients. On a copy of an existing host save, confirm schema-1 accounts still log in and the host alone sees Menu → Server Admin. Join a separate remote client; verify the human counter rises from one to two, bots remain separate, and disconnect reduces the count. Verify command draft/focus, camera input isolation, feed filters, pause with live counters, scrolling and footer/Exit access at short and high-DPI viewports.

Use disposable test accounts for kick, timed/permanent ban, restart persistence, expiry and unban. Check new remote sign-ins are blocked by lock, current sessions remain online, unlock restores entry, and a restart clears the session lock. Verify announcements appear in the existing game status area. Test save failure on a copied host before testing shutdown confirm: a failure must leave the host running. These native engine actions have not been executed here.

## Retained Railgun validation — 0.3.1

Validated against frozen final inputs on 3 December 2026. The user confirmed 0.3.0 working before this update. Railgun 118 now has original paid construction/upgrades, source targeting and piercing combat, saved host firing state, original directional artwork, native discovery and paid ordinary-rival use.

| Check | Executed result | Scope |
| --- | --- | --- |
| Complete host regression | **263 production C++ test bodies; 277,535 assertions; zero failures** | Actual simulation and native runtime test bodies compiled with explicit Unreal API substitutes. |
| Railgun discovery and paid lifecycle | **282 behavioral assertions; 27 exact host/codec comparisons** | Production HUD/controller helpers, locked and unaffordable cards, quotas, paid placement, all eight upgrades, busy/replayed/foreign requests, genuine upgrade saves and damage/repair information. |
| Railgun presentation | **605 behavioral assertions; 8 wiring checks; 7 wiring and 1 behavioural negative controls** | Actual Board sprite/UV/material-binding and beam methods with explicit engine substitutes. Original base/turret layers, atlas boundaries, health variants, orb order, source fade, silent stale/reload effects, missing-texture retry and bounded cleanup. |
| Full release checks | **All 23 final checks pass** | Retained construction, quests, Planner, store, Lab, Catapult, traps, beginner rankings, menu/Exit, camera, controller, packaging/dependencies, new Railgun paths and preparation. |
| Source/data/art preparation | **193 Python tests; 68,235 source checks; 6,566 assets** | Exact rules/provenance, original SWF projectile mapping and reproducible layer composites. All 6,564 prior SourceAssets remain byte-identical; only two derived original-layer bases are added. |
| Compressed state transport | **1,660 exact gameplay snapshot comparisons across ten scenarios** | Actual simulation and codec paths with adapters. Railgun case includes 10 real shots, 8,000 damage and a mid-cooldown reload. Payload measurements are not socket throughput. |
| Included native Unreal automation | **293 tests, including 28 editor tests** | All test source is included. Editor tests and engine-only account persistence/password tests were not executed here. |
| UE5.8 Windows compilation, native rendering/UI, cook/package and live multiplayer | **Not run** | Unreal Engine is unavailable. Portable checks cannot certify UHT, UBT, actual Slate layout, rendered/audio output or live network capacity. |

The Railgun tests exercise source level costs/prerequisites, purchase/cancel/replay/quantity validation, actual paid bot construction/upgrades and beginner exclusion. Combat checks separate acquisition, retained-target, aim and muzzle origins; Cartesian candidate range and isometric segment intersections; strict tangency; initial/reacquisition/steady timing; health-scaled fractional piercing damage; invisible collateral, flying/Blink exclusions, Stronghold bonuses and paid Putty armour. Crowded-battle checks exercise the 150/151 threshold and exclude released Bunker defenders from the attacking-creep count.

The shipped templates contain 37 Railguns across 14 authored sites. Tests use a real original source site for legacy generic-cooldown migration, precise saved phase, source damage/capture, ownership transfer, repair and restart. Migration preserves positive remaining cooldown and performs source reacquisition; loading never replays prior shot events or damage. The source templates remain unchanged. The real source-site lifecycle test also exposed and now guards a previous inactive-site repair stall: viewing an inactive site settles saved elapsed repairs, while active raids stay on their simulation clock.

The new presentation checker compiles actual `PutSprite` and material-binding behaviour under explicit substitutes. It detects the reported readiness edge where a newly available base image could remain unbound; removing the scoped fix causes the required behavioural negative test to fail. Native rendering remains an engine acceptance step. The included editor fixture uses a restored construction-time setting and host ready times; only the portable all-level/restart fixture supplies an explicit advancing wall-clock substitute. Production time validation is unchanged.

Source differences and unported Jar/Vacuum/global-Tower-Overdrive/fortification dependencies are explicit in `RAILGUN_SOURCE_AUDIT.md`. The trap/other combat systems are retained. Native account `.sav`, existing separate bot/world persistence, default 15% beginner cohort, compressed update cadence and automatic 60 FPS remain included. Every current receipt's dependency hashes were checked before packaging; the labelled 0.2.7.1 receipt remains historical.

### Target-engine acceptance

Open `BackyardMonstersNXT.uproject` normally and rebuild both host and clients from 0.3.1. Verify **Buildings → Defensive → Railgun** remains visible while locked; at Town Hall 5, construct it through the normal worker/cost rules. Check healthy, damaged and destroyed art, original turret aiming, selection over the roof, all upgrade details, scroll/footer layout at short/high-DPI viewports, and Menu → Exit Game.

With a separate attacker client, check initial aiming delay, retained targets, piercing across multiple ground attackers and buildings, no flying damage, source beam/sound fade and cleanup. Save/restart during a cooldown and verify no extra shot. On a copy of an older world, test an authored Map Room Railgun battle and capture/repair/restart. Observe normal rivals buying/upgrading it while beginner rivals remain restricted. These native engine steps have not been executed here.

## Retained defensive traps validation — 0.3.0

Validated against frozen final inputs on 3 December 2026. The user confirmed 0.2.9 working before this update. This release adds the original Booby Trap and Heavy Trap with authoritative paid construction, combat, concealment, recycling, repeated placement and ordinary-rival use. Existing gameplay and original assets are retained.

| Check | Executed result | Scope |
| --- | --- | --- |
| Complete host regression | **249 production C++ test bodies; 277,180 assertions; zero failures** | Actual simulation and native runtime test bodies compiled with explicit Unreal API substitutes. |
| Trap discovery, purchase and recycling | **225 behavioral assertions; 45 exact real host/codec snapshots** | Production HUD/controller helper bodies; locked gates, repeated paid placement, worker waits, exhausted funds/quotas, Escape/Home and late acknowledgments, ownership, capped/stale/replayed recycling quotes. |
| Trap presentation | **638 behavioral assertions** | Production Board methods, spent/scorch artwork, sound/giblet deduplication, silent restored history, texture readiness, bounded cleanup, nonblocking resident movement and negative controls; engine services are substitutes. |
| Retained gameplay and UI checks | **All 21 final checks pass** | Construction, quests, Planner, store, Monster Lab, Catapult, beginner discovery, menu/Exit Game, camera, network/controller, packaging/dependency guards and preparation. |
| Source and preparation | **175 Python tests; 68,136 source/asset checks** | Original source-derived data and media validation. Delivery integrity separately verifies all 6,564 prior source assets byte-for-byte. |
| Compressed state transport | **1,359 exact gameplay snapshot comparisons** | Nine application codec/stream scenarios, including an actual single-use trap detonation and a concealed surviving Heavy Trap. These are payload measurements, not socket traffic. |
| Included native Unreal automation | **278 tests, including 27 editor tests** | Native test source is included. Editor tests and engine-only persistence/password tests were not executed here. |
| UE5.8 Windows compilation, native UI/rendering, packaging and live multiplayer | **Not run** | Unreal Engine is unavailable in this environment. Portable checks cannot certify UHT, UBT, native Slate geometry, rendered sprites or live networking. |

New host regressions exercise exact source costs/prerequisites/quantities, one-cell footprints, original poll/next-tick timing, selective trigger species, radial ground/air damage, burrow/cloak/Blink targeting, paid Putty armour, actual ordinary-bot trap purchase/replacement, and beginner-bot exclusion. Save tests cover pending phases, consumed buildings, blast age, restored one-shots, legacy spent traps, malformed state and private target references. Recycling tests cover half refunds, storage limits, battle locks, stale/duplicate requests and retained full unfinished-construction cancellation.

Map persistence tests use the genuine resources_30 template with one explicitly synthetic trap. The shipped 26 original templates contain no traps and remain unchanged. The tests exercise real legal deployment, detonation, removal tombstones, live-battle reload, capture/repair/restart, malformed records and nonleaking map bounds. NXT's explicit trap exclusion from the map damage denominator is documented in `TRAPS_SOURCE_AUDIT.md`.

Every current report's recorded input hashes were verified again before packaging. The historical 0.2.7.1 focused receipt remains labelled historical. Native account `.sav`, separate bot/world persistence, the 15% beginner-rival feature, compressed update cadence and automatic 60 FPS default remain included.

### Target-engine acceptance

Open `BackyardMonstersNXT.uproject` normally and rebuild host and clients from 0.3.0. Check **Buildings → Defensive** at Town Hall 1, 2 and 4: both cards remain visible and show the correct locked requirements. Place several traps with limited workers, funds and quantity; check Escape/Home during an outstanding request. Inspect the completed-trap recycling confirmation with empty/full storage and cancel/confirm it.

Using two clients, confirm an enemy cannot see an armed trap or worker clues before detonation. Trigger Booby Traps with ground monsters and Heavy Traps with Crabatron, Project X or D.A.V.E.; verify original spent art/scorch/audio and single-use removal. Save/restart before and after a trigger to check correct phase and silent restored effects. Observe ordinary rivals rebuilding with resources while beginner rivals remain unchanged. Check short/high-DPI layouts and Menu → Exit Game. These native engine acceptance steps remain unexecuted here.

## Retained beginner rivals validation — 0.2.9

Validated against frozen final inputs on 3 December 2026. The user confirmed 0.2.8 working before this update. This release reserves permanent beginner rivals and adds the native Rankings filter; existing gameplay and all source assets are retained.

| Check | Executed result | Scope |
| --- | --- | --- |
| Complete host regression | **233 production C++ test bodies; 276,870 assertions; zero failures** | Actual simulation and native runtime test bodies compiled with explicit Unreal API substitutes. |
| Beginner discovery and Scout | **669 assertions; 14 exact codec comparisons** | Real host ladder, production controller/HUD helper bodies, bounded pages, global rank, stale-filter responses, authenticated query/Scout and ordinary invasion/retreat. |
| Retained gameplay and UI checks | **All current reports pass** | Construction cards, quests, Planner, store, Monster Lab, Catapult, menu/Exit Game, camera, network/controller and packaging/dependency guards. |
| Source and preparation | **158 Python tests; 68,065 source/asset checks** | Full original data and asset validation. Delivery integrity separately verifies all 6,564 prior source assets byte-for-byte. |
| Compressed state transport | **1,058 exact real gameplay snapshot comparisons** | Application codec/stream checks, including retained Catapult salvos; not a socket-throughput measurement. |
| Included native Unreal automation | **261 tests, including 26 editor tests** | Native test source is included. The editor tests and engine-only persistence/password tests were not executed here. |
| UE5.8 Windows compilation, native UI/rendering, packaging and live multiplayer | **Not run** | Unreal Engine is unavailable in this environment. Portable checks cannot certify UHT, UBT, native Slate geometry or live networking. |

New host tests exercise zero/small/default population quotas, stable selection across resizing/reload, ordinary-bot isolation, one-time progressed-save migration, preserved history and protection, active home/territory battle deferral, ownership isolation, command restrictions, actual paid autonomous Pokey combat, collection/loot XP suppression and persistent damage/queues. A dedicated destroyed-Housing regression proves restart or cohort off/on cannot freely heal the yard, replace surviving Pokeys, discard paid training or refund its Goo. Existing tests that deliberately exercise normal advanced-bot behavior explicitly use a zero-percent fixture and restore the host settings afterward.

Every current report's recorded input hashes were checked again before packaging. The historical 0.2.7.1 focused compile receipt remains labelled historical; it is not substituted for this release's checks. Native account `.sav`, separate bot/world persistence, original assets, compressed update cadence and the automatic 60 FPS default remain unchanged.

### Target-engine acceptance

Open `BackyardMonstersNXT.uproject` normally and rebuild both host and clients from 0.2.9. With 1,000 configured bots and 15%, verify Rankings → Beginner rivals lists 150 total entries across three pages, shows level 2/Town Hall 1/Pokeys, and Scout opens the chosen yard. Check the normal and short/high-DPI layouts, switching filters rapidly, empty lists at zero bots, and Menu → Exit Game.

On a copy of a progressed save, confirm only the selected bots normalize, ongoing invasions settle first, and human/ordinary-bot progression remains intact. Raid a beginner, save/restart and confirm its damage, shield, paid Pokey training and RP survive. Leave it running to observe ordinary collection, repairs and paid Pokey raids without progression. These Unreal acceptance steps remain unexecuted here.

## Retained Catapult validation — 0.2.8

Validated on 3 December 2026 against frozen source inputs. The user confirmed 0.2.7.1 working before this update. This release adds the original Catapult, its native selection/targeting, paid rival participation and C51 construction quest. All previous assets remain included.

| Check | Result | Practical scope |
| --- | --- | --- |
| Complete host regression | **224 native C++ test bodies; 267,777 assertions; zero failures** | Actual production C++ and native test bodies compiled with explicit Unreal API adapters. Includes all retained gameplay and 20 Catapult/presentation bodies with 52,117 assertions. |
| Catapult discovery and commands | **466 assertions; 12 exact codec comparisons; 10 wiring checks** | Real host state, actual controller/HUD action bodies, missing/hostile local metadata, late acknowledgements, retired arm identities, ESC/Home during arming and fractional coordinates. |
| Catapult Board presentation | **2,997 assertions; 6 wiring checks; 3 required negative controls** | Actual Board methods with explicit mesh/material/audio/camera substitutes. Covers the 450-plane bound, crop safety, sound deduplication, terminal snapshot clocks, targeting and cleanup. The three shared-helper native bodies additionally pass 42,301 assertions within the complete suite. |
| Retained construction, quests, Planner, store and Lab | **68, 519, 332, 1036, 1160 assertions** | Current production discovery/command paths, source art enrichment, page-two fixed card sizes, mission rewards, planning and prior purchase/research behavior. |
| Retained Lab Board regression | **1,081 assertions; 9 source checks** | Includes the actual inherited `AActor::Layers` collision regression from 0.2.7.1. |
| Source preparation and assets | **158 Python tests; 68,025 source/asset checks** | 6,564 assets, 140 building records and 28 monster records. Original Catapult images/audio and source references are hash-verified. Full archive comparison confirms every prior source asset is unchanged. |
| Transport and controller | **238 codec/stream and 71 controller assertions; 1,058 exact gameplay snapshot comparisons** | Includes three overlapping paid Catapult salvos and real Putty status. No per-particle transforms or private target lists are transmitted. |
| Menu, packaging, module and camera guards | **44 menu assertions; 24 texture-guard assertions; 3 modules/128 source files/58 InputCore references; 13,366 camera cases** | Selected actual source with explicit substitutes and static dependency checks. Retains the worker assertion-overload negative control. |
| Included native automation | **251 tests; not executed in Unreal** | Includes 25 editor tests. Native Catapult tests instantiate real controller/widget flows and normal, short, portrait and high-DPI layouts. |
| UE5.8 Windows compile, native rendering, packaging and live multiplayer | **Not run here** | Unreal Engine is unavailable. Portable checks cannot certify UHT/UBT, native Slate layout, rendering, sound playback or socket behavior. |

The new host tests cover all four building levels, source costs and level gates; once-per-family payment; delay and replay rejection; source admission versus damage geometry; class rounding and immunity; Putty ownership, armor, movement and interval effects; moving versus surfaced Wormzer visibility; paid bots; C51 reward/replay; malformed saves; launch-target snapshots; and bomb-only victory/retreat. A paid Silo upgrade completing between launch and impact is exercised through real commands and save/reload: target identities stay captured while each impact reads the current attained level. Both uninterrupted and resumed runs end at the same 166,000 HP.

Every current report's dependency hashes were checked again before packaging. Source/UI fixes found during review include the Home cancellation command-slot race, stale same-item arm identities, retreated-monster previews, completed-battle visual clocks, source-untargetable outposts and Silo upgrade persistence. The existing host account `.sav` and separate bot/world save routes are unchanged.

### Target-engine acceptance still required

Open the normal `.uproject` and rebuild the host and clients. Inspect Buildings → Buildings → page 2: Academy, Catapult and Monster Lab should retain normal card/image proportions. Check Catapult's Town Hall 3/Flinger 1 lock, construction and all four levels. In a real invasion inspect all eleven original cards at normal, short and high-DPI sizes, the one-second arm delay, fractional cursor, red/green contrast, ESC and Home cancellation, costs, impacts and original sounds. Confirm the host rejection text remains visible when a target or wallet changes.

Save/restart a disposable battle during impacts and during active Putty; verify no duplicate charge or damage. Confirm no lingering visuals after retreat or yard change, no frozen final bursts, and no rival-private ammunition details. Recheck Menu → Exit Game and packaged remote-client play. The Flash pink Putty GlowFilter remains an explicitly documented visual limitation. These engine acceptance checks have not been run here.

## Retained compile correction — 0.2.7.1

The supplied UE 5.8.4 Windows log identifies one C4458 error: local `Layers` hides `AActor::Layers`. Renaming that variable to `LabAnimationLayers` is the only behavior-bearing source-file edit; the six substitutions do not change behavior. The compiled version label also changes.

Current checks pass: **1,081 actual Board assertions**, all **nine existing wiring/negative-control checks**, corrected-source compilation with inherited `AActor::Layers`, required rejection of the old name, **24 packaged/editor texture-guard assertions**, module dependencies, and **67,796 source/asset checks**. All 6,564 assets and game data remain byte-identical to 0.2.7. Current focused receipts have matching hashes.

The complete 0.2.7 simulation/network/Python results below are retained; they were not rerun for this local rename/version label. Native Windows rebuilding, final linking, rendering and multiplayer playtesting remain **not run here**. See `COMPILE_FIX_0_2_7_1.md` and `Tools/OfflineValidation/compile-fix-0.2.7.1-results.json`.

## Retained Monster Lab validation — 0.2.7

The user confirmed 0.2.6 working in their engine. This update implements building 116, all thirty original Lab research ranks, ten active-class combat powers, native research UI and source-based presentation. These reports were executed against frozen 0.2.7 inputs. The compile-only patch above distinguishes subsequent source/version changes from that retained baseline.

| Check | Result | Practical scope |
| --- | --- | --- |
| Complete host regression | **204 native C++ test bodies; 215,660 assertions; zero failures** | Actual production simulation and test bodies compiled with explicit Unreal API adapters. Includes retained gameplay and the new Lab research, combat and presentation checks. |
| Lab discovery and command flow | **1,160 assertions; 48 exact codec comparisons** | Actual host state, verbatim controller enrichment and HUD consent/payload methods; timed research, all instant ranks, cancellation/refund loss, paid/free Finish Now, stale/replayed commands, missing/hostile local metadata, privacy and reload. Source wiring guards include negative controls. |
| Board presentation control flow | **1,081 assertions; 9 source checks** | Actual Lab reconciliation and cleanup methods with explicit mesh/material substitutes; live-flight deduplication, visual limits, status cleanup and layered placement. Not native Board execution or rendering. |
| Original data and artwork preparation | **148 Python tests passed** | Existing source-preparation tests plus original Lab costs/ranks, SWF artwork traces, independent animation strips, original pixel composition/padding and preparation repeatability. |
| Source and asset integrity | **67,796 checks passed** | 6,564 assets, 140 building records and 28 monster records. The complete archive separately verifies all 6,562 prior asset bytes remain unchanged. Two additional assets are derived from original pixels. |
| Retained construction, store, missions and Planner | **58, 1036, 499 and 331 assertions** | Includes real Lab116 page-two discovery, retained sparse-grid guards, old purchase/repair behavior, quest claims and Planner commands. |
| Transport and controller | **238 codec/stream and 71 controller assertions; 757 exact real snapshot comparisons** | Retained scenarios plus a powered invasion using all ten Lab species and a mixed defending garrison. Actual snapshot codec; no native sockets or engine RPC traffic. |
| Menu exit and leave routing | **44 assertions; 11 source checks** | Actual local exit/menu action code with explicit role/save/quit substitutes. No native process exit or save I/O is claimed. |
| Packaging and module guards | **24 texture-guard assertions; 3 modules/119 source files/58 InputCore references** | Targeted source compilation and direct dependency checks, including negative controls. Not an Unreal Windows build or cook. |
| Included native Unreal automation | **230 tests; not executed in Unreal** | 206 runtime and 24 editor tests. Native Lab tests cover real host/controller widget construction, confirmations, original art, page-two discovery and resize/DPI geometry. |
| UE5.8 Windows compile, native rendering, packaged host/client execution | **Not run here** | Unreal Engine is unavailable. The portable adapter runner cannot establish UHT/UBT compatibility, rendered Slate/Board behavior or native multiplayer execution. |

The Lab source audit records active-class behavior where source UI effect arrays disagree. Lab components use the existing 72 Hz source simulation clock; separate original display clocks retain their own cadence. The implementation corrects the original Eye-Ra stale-coordinate splash calculation and documents native presentation limits. These source decisions are distinct from executed test results.

Idle recurring encoded application payload is **2,550 bytes over 60 seconds**, plus an initial **13,291 bytes**. The all-ten-power invasion scenario records **401,288 recurring bytes over 60 seconds**, with a largest encoded frame of **10,654 bytes**. These are offline application payload measurements, excluding native RPC/packet headers, acknowledgements and other traffic; they are not live connection throughput or a 100-player capacity result. Existing network settings and 60 FPS defaults are unchanged.

### Target-engine acceptance still required

Open the normal `.uproject`, rebuild host and clients, and verify Monster Lab on Buildings → Buildings → page 2. Check locked requirements at TH1, construction at TH5 with Locker 3/Academy 2, and all three building levels. Open the native Lab at normal, short and high-DPI sizes; list/details may scroll while confirmation actions remain usable. Check the original artwork and independent research layers without ghosted first frames or atlas bleeding.

Exercise a timed Putty research job, cancellation with restricted storage, Shiny instant research and paid/free Finish Now. Restart during a job and during a disposable powered invasion. Check all ten powers against buildings and defending creatures, research ownership, poison after the attacker dies, cloak/death transitions, delayed missiles/bounces, Bunker destruction and once-only damage. Confirm a remote client receives no rival research details. Recheck Menu→Exit Game and the existing quests/Planner/store flows. These engine acceptance steps have not been run here.

## Retained menu, production and repair validation — 0.2.6

The user confirmed the preceding 0.2.5 build working. This update restores menu session controls and adds original Production Overdrive, instant yard repair and a free batch repair-start action. All reports below use frozen final source inputs.

| Check | Result | Scope |
| --- | --- | --- |
| Complete host regression | **176 native bodies; 192,996 assertions; zero failures** | Actual production C++ and unchanged native test bodies with explicit Unreal adapters. Includes seven POD bodies/16,113 assertions and seven instant-repair bodies/79 assertions. |
| Exit and leave routing | **44 assertions; 11 source checks** | Actual controller ExitGame and native menu action methods with substituted local-role, host-save and quit services. Covers save refusal, host/client separation, disabled shutdown saving and pending-command independence. No native process exit or filesystem save was executed. |
| Store discovery and commands | **1,036 assertions; 17 exact codec comparisons; 9 wiring checks** | Actual host construction, controller metadata enrichment, source ordering, confirmation methods, POD purchase/expiry/save, repairAll/FIX through a destroyed Store, cost/identity/replay, no repair XP, missing/hostile metadata and retained resource/Hatchery offers. |
| Retained construction, Quests and Planner | **48, 498 and 330 assertions** | Actual discovery/command paths, sparse-page source guards, quest reward authority and Planner placement; Quests/Planner include 11/7 exact codec comparisons. |
| Original-source preparation | **125 Python tests passed** | All prior preparation tests plus source POD/FIX metadata, rules, exact original SWF display lists and shared shape366. |
| Source/assets | **67,152 checks passed** | 6,562 SourceAssets, 140 building records and 28 monster records. Baseline and final ZIP checks separately verify every original asset byte is preserved. |
| Transport and controller | **238 codec/stream and 71 controller assertions; 456 exact real snapshot comparisons** | Idle, production, invasion, map, HCC/Juicer and missions. No native sockets or engine RPC transport are executed. |
| Packaging and module guards | **24 texture-guard assertions; 3 modules/111 source files/58 InputCore references** | Actual selected packaged/editor source guard and direct module dependencies, including required negative controls. These are not Windows compilation/cooking. |
| Native Unreal automation | **201 included tests; not executed in Unreal** | 178 runtime and 23 editor tests. Includes menu action/layout coverage at five viewports/four DPI settings and production/repair store coverage at four viewports/three DPI settings. |
| UE5.8 Windows build, native UI/rendering, packaging and host/client play | **Not run here** | Unreal Engine is unavailable. Portable source checks cannot establish UHT/UBT compatibility, Slate geometry or native save/quit behavior. |

Current input hashes in `Tools/OfflineValidation` were checked again before packaging. No native automation result is inferred from the portable runner. Source review identified and corrected oversized repair consent data; a 1,000-building native-body test proves that the actual host purchase remains within the existing request-size limit. A retained construction test's hard-coded coordinate overlapped a generated mushroom after the new fixtures changed its yard seed. It now selects one empty footprint from the live snapshot and issues one ordinary build; sixteen executions across advancing mushroom seeds passed 432 assertions. No production collision check was relaxed. New test-fixture ownership and margin mistakes were also corrected before this clean run.

Idle recurring encoded application payload is **2,550 bytes over 60 seconds**, with an initial frame of **12,803 bytes**. These values exclude native RPC/packet overhead and are not measured connection throughput. Default network cadence, compression and the automatic 60 FPS preset are unchanged.

### Target-engine acceptance

Open the normal `.uproject`, rebuild and check Menu at normal, short and high-DPI sizes. Help may scroll; Stop Host/Log out and Exit Game must remain visible. In a disposable host test, verify normal exit saves and returns control through Unreal, then simulate a save failure and confirm the game remains open with the error visible inside the menu. A remote client's exit must not stop the host.

Inspect General Store → Speed Ups → Boosts & Repairs. Confirm POD's original icon, 200-Shiny price and twelve-hour duration, then check doubled collector batches, normal batch intervals, faster source animation, territory income, expiry and restart. Test free Start all repairs and separately confirmed FIX, including a destroyed completed Store and a building with unfinished paid work. Verify health restores while upgrade/construction progress, queues and workers remain intact. Repeat from a packaged remote client. These are unexecuted engine acceptance steps.

## Retained Store and sparse-page validation — 0.2.5

Validated on 2 December 2026 against frozen inputs. This update adds original resource bundles and Hatchery Overdrive and fixes the reported stretched page-two card. It retains the earlier Quests, Yard Planner and editor-link correction.

| Check | Result | Scope |
| --- | --- | --- |
| Complete host simulation | **162 native test bodies, 176,803 assertions, zero failures** | Actual production implementation and unchanged test bodies compiled with explicit non-Unreal adapters; includes source purchase math, quote/replay, tier priority, expiry, independent queues, repair/work boundaries, offline saves and rival purchases. |
| Store entry, labels and purchases | **723 assertions; 10 exact codec comparisons; 6 wiring checks** | Real host construction, controller enrichment, actual HUD selection/confirmation methods, original HOD label fallbacks, resource rounding, stale/increased/replayed quotes, smaller Fill, local metadata controls and save/reload. |
| Construction discovery/paging | **48 assertions; 8 sparse-layout source checks** | Actual fresh host → enrichment → HUD page selection, eleven cards across two pages, reserved grid dimensions and a required missing-reservation rejection. These source checks do not execute Slate geometry. |
| Retained Quests and Planner | **498 / 330 assertions; 11 / 7 exact codec comparisons** | Current source entry and command paths, preserved quest reward authority, Planner moves, save/reload and missing/hostile local data. |
| Original-source preparation | **121 tests passed** | Includes exact original Store symbol/frame extraction, all fifteen icon hashes, source labels, pricing/rates/duration and all retained preparation tests. |
| Source/assets | **67,123 checks passed** | 6,562 SourceAssets, 140 building records, 28 monster records. Full archive comparison separately verifies original asset bytes are unchanged. |
| Codec/stream and real snapshots | **6 bodies/238 assertions; 456 exact comparisons** | Idle, production, invasion, map, HCC/Juicer and missions. Idle recurring encoded application payload remains 2,550 bytes over 60 seconds, excluding the initial state and native networking overhead. |
| Controller and packaging guards | **71 controller assertions, 3 RPC checks; 24 packaging-guard assertions** | Actual selected source with isolated engine/API substitutes; not a packaged Windows build. |
| Direct module dependencies | **3 modules, 108 source files, 58 InputCore references** | Direct Build.cs dependencies plus six negative controls retain the previous editor link fix. Static check only. |
| Native Unreal automation | **185 included tests; not executed in Unreal** | 164 runtime and 21 editor tests. Native construction tests compare full/sparse page card/art geometry; new Store tests use actual enriched host data, visibility, confirmation actions and viewport/DPI layout. |
| UE5.8 Windows compilation/cook, rendering and packaged host/client | **Not run here** | Unreal is unavailable in this environment. Portable C++ and source checks cannot certify UHT/UBT or native rendering. |

Every current executable report is recorded under `Tools/OfflineValidation`, with exact dependency hashes checked again before packaging. The optional tools and their adapters are isolated from the game build and do not add runtime dependencies. `REVIEW_0_2_5.md` records the corrected label/rounding defects and source review.

### Target-engine acceptance

Open the normal `.uproject` in `BackyardMonstersNXT-v0.2.5`, rebuild and inspect Buildings → Buildings pages one and two. The Academy card should match page-one size and retain its original proportions; repeat after viewport resizing and DPI changes. Empty slots must not accept clicks.

Build/open the General Store. Inspect the twelve resource offers, full-storage reasons, Shiny price and explicit confirmation. Buy a small bundle and confirm the host resource/XP/Shiny changes. Open Speed Ups → Hatchery Overdrive; inspect all three original labels/icons, buy a tier during hatching and check the active clock and shorter wall-time estimate in both Hatchery and HCC. Test simultaneous different stages, damaged/full-Housing pauses, expiry and host restart. Earlier quest/Planner screens should remain available.

Repeat purchases from a remote client and run the included native automation. These are unexecuted engine acceptance steps, not reported results. Preserve progress by stopping the old host and copying its complete Saved folder to the new project.

## Retained editor link correction — 0.2.4.1

The supplied UE5.8.4 Windows log identifies two missing InputCore key symbols in the editor DLL. The corrected editor Build.cs now declares InputCore directly. No gameplay/UI implementation or assets changed; the compiled version stamp identifies this correction.

| Check | Result | Scope |
| --- | --- | --- |
| Direct module dependency regression | **PASS: 3 modules, 106 source files, 58 references** | Actual source and literal Build.cs dependency lists; six negative controls reject the previous missing dependency and misleading mentions. This is a static contract, not an Unreal link. |
| Fresh construction discovery | **48 assertions passed** | Current compiled-version source, actual simulation, controller enrichment and construction selection; all eleven cards remain reachable. Explicit non-Unreal adapters. |
| Source/asset validation | **67,109 checks passed** | All 6,562 SourceAssets retained. Full archive comparison also verifies unchanged gameplay, native UI and content bytes. |
| Supplied native build evidence | **Previous UHT/C++/runtime DLL stages completed** | Observed in the user's log; editor DLL failed on the two reported keys. The two font deprecations were warnings. |
| Corrected UE5.8 Windows editor link | **Not run here** | Unreal Engine/Windows toolchain unavailable. Open the normal project to rebuild the corrected dependency list. |

The complete 0.2.4 simulation run below (154 bodies/176,568 assertions), Planner/Missions checks and network records retain their original hashes. They were not rerun for this build-rule correction. Their only runtime-source hash difference is the compiled version label; current construction discovery verifies the new label. Current checks are `module-dependency-results.json`, `construction-discovery-results.json` and `OFFLINE_VALIDATION.json`. See `COMPILE_FIX_0_2_4_1.md`.

## Retained Yard Planner validation — 0.2.4

Validated on 2 December 2026 against frozen current inputs. The user confirmed the preceding 0.2.3 Quests build working. This update adds original building 10 and its default old-planner workflow; it does not claim complete original-game parity.

| Check | Result | Scope |
| --- | --- | --- |
| Complete host simulation | **154 native test bodies, 176,568 assertions, zero failures** | Current actual simulation and test bodies compiled with explicit non-Unreal adapters; includes six planner cases and 105 assertions. |
| Planner entry, interaction and authority | **330 assertions; 7 exact codec comparisons** | Real host construction, controller enrichment, actual canvas data binding, pickup/placement, HUD command, ownership/stale/busy rejection, save/reload, source zoom and inverse geometry. |
| Construction discovery/paging | **48 assertions** | Fresh host → exact enrichment → exact HUD selection: ten first-page cards including Planner 10, Juicer 9 and HCC 16; Academy 26 on page two. Locked prerequisites remain visible. |
| Retained Quests discovery | **498 assertions; 11 exact codec comparisons** | Actual mission UI handlers, private progress/claims, missing-data controls, partial quotes/replay and locked-monster ownership. |
| Original-source preparation | **113 tests passed** | Includes nine planner tests, actual SWF decoding, all 205 timeline frames, 144 glyph mappings and 37 existing original image hashes. |
| Source/assets | **67,109 checks passed** | All 6,562 SourceAssets retained; 140 buildings and 28 monsters. No new or rewritten SourceAssets. |
| Codec/stream and gameplay snapshots | **6 bodies/238 assertions; 456 exact snapshot comparisons** | Idle, production, invasion, Map Room, HCC/Juicer and mission activity. Payload statistics exclude native Unreal packet overhead. |
| Controller and packaging guards | **71 controller assertions, 3 RPC checks; 24 texture-guard assertions** | Actual selected source with isolated engine/API substitutes; not a packaged Windows build. |
| Native Unreal automation | **176 tests included; not executed in Unreal** | 156 runtime and 20 editor tests, including actual Planner Slate layout/pointer coverage and two-page construction discovery. |
| UE5.8 Windows build/cook, rendering and packaged host/client | **Not run here** | Unreal is unavailable in this environment. The preceding version's user confirmation does not verify this version's engine build. |

All current executable reports record their dependency hashes under `Tools/OfflineValidation`; inputs were checked again before packaging. Planner validation compiles the actual leaf interaction/geometry and HUD action methods, with explicit layout-coordinate/RPC substitutes. It cannot validate Slate painting or engine event routing. Source review corrected the empty-canvas binding, stale/local rejection feedback, next-expansion display and preview cleanup; see `REVIEW_0_2_4.md`.

### Target-engine acceptance

Open the normal `.uproject` from the versioned source folder and rebuild. In **Buildings → Buildings**, check both pages and the Planner's Town Hall 3 prerequisite. Build it, open the completed structure and inspect original glyphs, tower ranges and wall levels. Pick/place buildings, attempt overlaps and border crossings, cancel with Esc/right-click, and check zoom/pan at small and high-DPI viewports. Ordinary snapshots and completed building work should preserve the open planner's zoom/pan.

Open Expand Yard, inspect the existing source price/quote, purchase an expansion and use Back to Yard Planner. Confirm the new real border and next border, including the maximum-size case. Reject a stale move, begin an invasion, visit a rival and disconnect while a preview is picked; no unconfirmed move should alter the host. Save/restart the host and compare accepted positions. Repeat from a remote client and run the included native automation. These are unexecuted engine acceptance steps, not reported test results.

## Retained original-Missions validation — 0.2.3

Validated on 2 December 2026 against frozen current inputs. The user confirmed the preceding 0.2.2.1 build working. This update adds 53 original missions and their native UI/host rules; it does not claim complete original-game parity.

| Check | Result | Scope |
| --- | --- | --- |
| Complete host simulation regression | **148 bodies, 176,463 assertions, zero failures** | Actual complete current simulation and native runtime bodies with explicit Unreal substitutes; includes ten new mission bodies/113 assertions. |
| Actual mission discovery and claim integration | **496 assertions; 11 exact codec snapshot comparisons** | Fresh host → actual controller enrichment/command allowlist → actual HUD list/claim handlers; prerequisites, over-cap resources, stale/replayed/active-battle requests, private views, partial loss and locked gift reload. |
| Existing construction discovery | **34 assertions passed** | Actual fresh owner snapshot, enrichment and construction selection still expose all ten Buildings cards, including Juicer and HCC. |
| Original-source and asset tests | **104 tests passed** | Original mission definitions/localization, strict parser controls, all 21 retained source references, original SWF relationships, 97 mission art inputs and unchanged existing conversion tests. |
| Source and asset integrity | **67,095 checks passed** | All 6,562 SourceAssets, 140 building definitions and 28 monster records. No existing asset bytes changed. |
| Actual transport and gameplay snapshots | **6 bodies/238 assertions; 456 snapshots match** | Idle, production, invasion, Map Room, HCC/200 Juicer arrivals and actual mission claim/replay. Application bytes only; no socket-throughput or capacity claim. The six bodies are also in the complete-suite count. |
| Controller transport integration | **71 assertions and 3 RPC declaration checks passed** | Actual controller dispatch/ACK/reset functions with role/clock/RPC substitutes. |
| Reported compiler-error contracts | **3 corrected snippets compile; 5 invalid expressions fail as expected** | Strict shared-string JSON keys, narrow Slate API signatures, math include controls. |
| Texture-readiness packaging contract | **24 actual-source behavior assertions passed** | WITH_EDITOR=0/1 strict stubs, plus required failure for the old game-target expression; not a complete Windows package. |
| Independent review | **Completed; concrete findings corrected** | Source reward/latching semantics, gifted stock, private save state, UI hit blocking/levels, stale confirmation and actual discovery. |
| Native Unreal automation | **169 included; not executed in Unreal here** | 150 runtime and 19 editor tests. 148 runtime bodies execute in the portable harness; two account/SaveGame bodies and editor tests require the engine. |
| UE5.8 Windows build/cook, rendering and packaged multiplayer | **Not run here** | Unreal is unavailable. Source/body execution does not prove UHT/UBT, native Slate rendering or production server capacity. |

Exact current input hashes and output are in the reports under `Tools/OfflineValidation`: `last-run-manifest.json`, `last-run.txt`, `mission-discovery-results.json`, `construction-discovery-results.json`, `network-transport-results.json`, `network-controller-results.json` and `packaging-contract-results.json`. Mission integration additionally checks missing local data becomes a visible one-time status and cannot change host authority. An injected local reward/quote object cannot replace the host's claim outcome. The source/asset report is `OFFLINE_VALIDATION.json`.

### Target-engine acceptance for Missions

Open the normal `.uproject` from the new versioned source folder and rebuild. In a starter yard, inspect the visible Quests dock, ready-first rows, scroll/minimize/expand controls, original artwork and details. Confirm both new management buildings remain in Buildings. Change viewport size/DPI and verify the dock never blocks yard input while hidden, visiting, in battle or viewing the world map.

Claim a starter mission, inspect the resource/XP result, and verify its disappearance plus newly eligible prerequisites. Upgrade/complete a building, including free Shiny speedup completion, and check readiness immediately. Complete mushroom picking, bank a collector into a full wallet, unlock a species and dispatch a Juicer conversion; check exact source counters and one-time progress. Normal mission resource rewards must remain over storage capacity after ticking and reload.

Exercise a monster reward with full, partial and no Housing space. Decline confirmation and verify no change. Change Housing or research while confirmation is open and verify stale consent cannot collect. Confirm a partial reward, use its locked species through Housing/Bunker/deployment/Juicer, reload, and verify no Locker unlock or repeat reward appears. Repeat with a remote client and the existing host save. Run the included native mission layout/discovery suites. These are unexecuted engine acceptance steps, not reported engine-test results.

## Retained construction discovery check — 0.2.2.1

Validated on 2 December 2026. The exact fresh simulation → controller enrichment → construction selection/page path passed **34 assertions**, with **93 unchanged input hashes**. It produces all ten Buildings cards, including Juicer 9 (buildable on the default starter) and HCC 16 (visible with locked prerequisites). A negative control omitting only advertised host types 9/16 reproduces the screenshot's eight cards. This does not establish which binary or data was loaded on the user's computer.

The current transport rerun passed **6 bodies/238 assertions and 425 exact gameplay-snapshot comparisons**. The controller check passed **71 assertions plus 3 RPC declaration checks**. Current source/asset validation passed **67,074 checks**. Production gameplay and asset bytes are unchanged apart from the additional host runtime-version field and menu version labels. The previous full 138-body/176,350-assertion run below was not repeated; its manifest remains revision-specific. The previous readiness-guard check remains applicable to the unchanged board source.

`Tools/OfflineValidation/construction-discovery-results.json` records exact current dependencies and output. The source contains 157 native automation tests (140 runtime and 17 editor). The new editor test drives a spawned actual controller and actual Slate Construction screen; it has not run in Unreal. Native UE5.8 Windows compilation, rendering, cooking and packaged execution remain unverified here.

## Retained full monster-management validation — 0.2.2

Validated on 2 December 2026 against frozen source inputs. This update adds the Hatchery Control Center, Monster Juicer, C15 Zafreeti healing and their native UI/presentation. The complete portable simulation run finished successfully. The checks below execute production source with explicit engine substitutes or inspect original data; they are not an Unreal build.

| Check | Result | Scope |
| --- | --- | --- |
| Complete host simulation regression | **138 native test bodies, 176,350 assertions, zero failures** | Current complete simulation, actual runtime test bodies, existing gameplay and all new management/healing/animation cases. Frozen input hashes match. |
| Original-source and prepared-asset tests | **86 tests passed** | Includes all 51 Juicer image cells independently recomposed from original pixels, source queue/prices and all 27 retained management source references. |
| Source and asset integrity | **67,065 checks passed** | 6,562 prepared assets, 6,450 importable images/WAVs, 140 buildings and 28 monsters. One new derived Juicer atlas; existing source asset bytes are retained. |
| Actual codec/stream and gameplay snapshots | **6 bodies, 238 assertions; all 425 snapshots match** | Idle, production, invasion, Map Room, and HCC production with 200 Juicer journeys through arrival/payout. These six bodies are also included in the full-suite count above. |
| Controller transport integration | **71 assertions and 3 RPC declaration checks passed** | Actual dispatch/receive/ACK/reset methods with engine-role, clock and RPC substitutes. |
| Previous compile-error regression contracts | **3 corrected snippets compile; 5 invalid expressions fail as expected** | JSON shared-key and narrow Slate API signatures; direct math include and missing-include control. |
| Packaged/editor texture-readiness guard | **24 actual-source behavior assertions passed** | WITH_EDITOR=0/1 strict stubs; old game expression must fail compilation. This is a focused compile check, not a Windows package. |
| Independent implementation review | **Completed; concrete findings corrected** | Authority, save/load, costs, UI contracts, bounded presentation and duplicate network fields. See REVIEW_0_2_2.md. |
| Native Unreal automation | **156 tests included; not executed in Unreal** | 140 runtime tests and 16 editor tests. The portable runner executes 138 actual runtime bodies; two account/SaveGame bodies and editor tests require Unreal. |
| UE5.8 Windows build/cook, Slate/material rendering and packaged host/client | **Not run here** | Unreal is unavailable. The preceding 0.2.1.1 build was confirmed working by the user; that confirmation does not establish this version's native build. |

Exact current source hashes and outputs are stored in `Tools/OfflineValidation/last-run-manifest.json`, `last-run.txt`, `network-transport-results.json`, `network-controller-results.json` and `packaging-contract-results.json`. `OFFLINE_VALIDATION.json` records current asset checks. Historical records below retain their original revision scope and do not replace these current results. None of the check counts measures original-game completeness or establishes 100-player capacity.

### Target-engine acceptance for this update

Open the ordinary `BackyardMonstersNXT.uproject` and rebuild normally. Allow automatic asset refresh to finish; verify the new Juicer atlas retains Default compression, sRGB and alpha. Inspect the machine at all three levels, stopped and blending, with its original sound/giblets and no atlas spill.

Use an eligible yard to build the HCC. Check seven waiting groups, simultaneous Hatcheries, adjacent grouping, cancellation, Housing limits, damage and repair, and Finish Now's confirmation/charge. Test both owning-player and visiting-yard views. Resize management panels and confirmations at normal and high DPI, including long text, empty rosters and damaged buildings; run the included layout fixtures.

Convert several ready species and Bunker stock. Verify distinct travel positions, capped visible journeys, no early Goo credit, one arrival payment, storage limits and pending-work reload. Repeated snapshots must not replay sounds or reset the machine. Test a large batch, switch yards while it travels, and return; only the displayed yard's actors should appear.

Unlock/research/hatch C15 and deploy it alongside injured ground and flying allies. Inspect original directional cells, hover/shadow, projectile travel, healing at impact and withdrawal. Reload an active battle, deploy reserves after withdrawal, and finish normally. Repeat management and combat with a remote client and confirm the existing 60 FPS setting and bandwidth counters. These are unexecuted engine acceptance steps, not assertions of completed rendering or Windows tests.

## Retained graphics-default update — 0.2.1.1

Adds automatic 60 FPS rendering and conservative graphics defaults at game startup and local map entry. Source/asset validation passes; original source assets are unchanged. Independent source review checked lifecycle placement, dedicated-server guards, API includes and CVar priorities. Engine compilation, Windows packaging, visual output and GPU/FPS measurements are not available in this environment. The network implementation remains the v0.2.1 implementation; only the local BeginPlay graphics call is added to its controller file. Earlier execution records below retain their original revision scope.

Prepared on 28 November 2026 for v0.2.1. Current network changes passed the focused checks below. The user requested immediate delivery; the broader simulation rerun was stopped while its completed groups were passing. No full current-suite completion or native Unreal build is claimed.

| Current check | Result | Scope |
| --- | --- | --- |
| Actual codec and stream | 6 tests, 238 assertions, zero failures | Lossless full/delta reconstruction, malformed input, bounds, one-chunk credit, ACK recovery and retained transitions. |
| Real game snapshot benchmark | 394 snapshots reconstructed identically | Idle, production/hatching, invasion and full Map Room responses. Application bytes only; see NETWORK_BANDWIDTH.md. |
| Actual controller integration | 71 assertions and 3 RPC declaration checks pass | Local-host bypass, shared budget, chunk credit, ACKs, coalescing, recovery, required transitions and timeout. |
| Source/asset integrity | 66,958 checks pass | 6,561 assets retained; no original asset changes. |
| Complete simulation rerun | Not completed for this release | Interrupted for the requested delivery deadline. Historical 114-test run below remains revision-specific. |
| Native Unreal/Windows package and live network | Not run here | No Unreal installation is available; all current execution uses explicit test-only engine substitutes. |

Exact current source hashes are in network-transport-results.json and network-controller-results.json under Tools/OfflineValidation. Both reports were verified against the packaged sources. The source includes 136 native automation tests; including a test is not the same as executing it in Unreal.

## Retained earlier validation

Prepared on 27 November 2026 for v0.2.0.2. Both new Windows packaging logs show one blocking C2039 error: the game-target atlas readiness check calls an editor-only texture method. The initial editor target reports success. Only the readiness block in `BYMBoard.cpp` changes production code in this correction.

## Retained Windows packaging correction

| Check | Result | Scope |
| --- | --- | --- |
| Actual corrected readiness block | **Game and editor compile/run checks pass; 24 behavior assertions pass** | Actual source extracted with its preprocessor guard. Strict game stub has no `IsDefaultTexture` method. Checks null textures, missing meshes, editor placeholders, ready textures and retry completion. |
| Historical negative/control cases | **Old game expression fails as expected; old editor control passes** | Demonstrates the reported target-specific error and preserves the old editor behavior. The old editor control runs 12 assertions separately from the corrected-source checks. |
| Source and asset integrity | **66,933 checks passed** | All 6,561 prepared assets checked. The full archive retains every prior file and byte-identical original SourceAssets. |
| Previous simulation evidence | **83 of 83 input hashes still match** | The v0.2.0.1 run passed 114 bodies and 155,840 assertions. Simulation, rules and data did not change, so that run is retained rather than presented as newly executed. It does not cover `BYMBoard.cpp`; the focused check above covers the changed block. |
| Runtime/editor dependency review | **No additional concrete blocker found** | Runtime modules exclude editor dependencies, setup remains an Editor module, and content/maps/data/fonts have cooking or staging declarations. The supplied logs show the other listed runtime translation units compiling. |
| Full native Windows package | **Not run here** | The focused compiler test uses strict substitutes, not Unreal headers or UBT. Native link, cook, staging, rendering and packaged host/client play remain unverified. |

`Tools/OfflineValidation/packaging-contract-results.json` records the checker, actual source and extracted-block hashes. Only the editor placeholder query is conditional; null-texture handling and sprite layout behavior remain intact. The existing HUD font-constructor and configuration-path warnings are nonblocking and unchanged.

## Retained v0.2.0.1 validation

Prepared on 27 November 2026 for v0.2.0.1. This correction addresses the 24 errors reported in `Log(10).txt` from UE 5.8.4. The supplied log completed UHT but failed the subsequent C++ build. Unreal is unavailable here, so the corrected project has not been rebuilt or run in Unreal in this environment.

### v0.2.0.1 compile correction

| Check | Result | Scope |
| --- | --- | --- |
| Focused compiler contracts | **3 corrected snippets compile; 5 old expressions fail as expected** | Strict JSON shared-key adapter plus the actual corrected renderer/focus expressions against narrow Slate stubs. Direct `<cmath>` ownership is checked, including a missing-include negative control. These checks are not Unreal compilation. |
| Complete host simulation regression | **114 test bodies, 155,840 assertions, zero failures** | Current simulation and native runtime test bodies compiled with C++17 against test-only Unreal adapters. JSON iteration keys now require explicit conversion, matching the constraint in the user log. Frozen inputs and compiler-contract results are in `Tools/OfflineValidation/last-run-manifest.json`. |
| Source and asset integrity | **66,933 checks passed** | 6,561 prepared files, 6,449 importable images/WAVs, 140 building records and 28 monster records. The full archive comparison retains every prior file and all 6,561 prior SourceAssets byte-for-byte. |
| Original source conversion and asset tests | **77 passed in v0.2.0; retained evidence** | Original and prepared assets, UI/worker/store data, map rules/art/monster values and deterministic world regeneration. No conversion code or asset bytes changed in this hotfix; this is not presented as a new execution of those 77 tests. |
| Native Unreal automation | **130 included; not run in Unreal here** | 116 runtime and 14 editor tests. The portable runner executes 114 runtime bodies. Two account/SaveGame tests and all editor tests require the engine. |
| UE 5.8 build, UI/rendering, cooking and host/client play | **Not run here** | Requires Unreal. A passing portable run does not establish UHT/UBT compatibility, native `.sav` behavior, rendering, network operation or production capacity. |

The prior portable JSON adapter exposed ordinary `FString` keys and included math transitively. Those differences hid the errors now shown by the real compiler. This hotfix corrects the production expressions and adds checks for both blind spots. GCC emits visible temporary-binding warnings for six older explicitly typed JSON loops under the stricter adapter; the supplied UE log accepted those loops. Only that adapter-specific warning is nonfatal; the production loops and other warning checks are retained.

The source correction changes only JSON key materialization, the missing test math include and two Slate API calls. Game rules, save formats, UI layout and bundled artwork are unchanged. The font-constructor deprecation remains a nonblocking warning.

## Retained evidence and earlier revision checks

The records below preserve the history of earlier fixes. Extracted-harness counts belong to their recorded source revisions; they are not presented as reruns of every changed v0.1.9 function. Current complete-simulation and asset results are above. Older per-revision counts below remain historical evidence.

| Check | Result | What the result establishes |
| --- | --- | --- |
| Two-part RAR extraction | Passed | Both supplied volumes extracted together; 297,169,261 source bytes recovered. |
| Asset pipeline tests | 18 passed | Original asset hashes, all thirty Pokey poses, exact source atlas dimensions/padding, prepared files, atlas/catalog integrity, all normalized monster levels/research transitions, reference noise sequence, stitched-mask continuity, blended terrain boundaries and transparent placement diamond, native UI artwork references and staged original fonts. |
| Experience source-data tests | 4 passed | All 100 active-client thresholds, identical compiled constants, the supplied server's shorter prefix, exact hashes of eight source references and rejection of malformed/executable table input. |
| Offline source/integrity validator | Passed | 6,557 prepared files, including 6,445 importable image/WAV files; 140 building records and 28 creature records. See OFFLINE_VALIDATION.json for individual check counts. |
| Resident algorithm C++ harness | Passed outside Unreal | Actual helper and native test bodies compiled with lightweight container/math substitutes; 10,801,639 assertions exercised variety, ownership, blocked paths, bounds, layout changes and invalid timing inputs. This does not establish Unreal compatibility. |
| Combat geometry/step C++ harness | Passed outside Unreal | Extracted actual geometry/path and combat-step methods exercised approach/contact, blockers, projected nearest points, discrete strikes and ranged-flyer movement. Engine types and unrelated presentation were substituted. |
| Combat asset review | Passed offline | Six original-layer defense atlases, source monster row selectors, 72/40 Hz clocks, effect references, closed selection borders and original source hashes checked. Missing source rows are explicitly recorded. |
| Independent source review | Completed with limitations | Cross-module contracts, save/login lifecycle, input authority, rendering metadata and package paths reviewed; findings and remaining gates in STATIC_REVIEW.md. |
| User-supplied UE 5.8.4 `Log(7).txt` | One automation-test compile error; corrected | UHT, runtime C++, runtime/game DLL linking and editor setup compilation succeeded. `TestNotNull` could not deduce a raw pointer from `TObjectPtr<UStaticMesh>` in the presentation test. The call now explicitly uses `.Get()`. No other errors were reported in that log. |
| Previous compile/visibility update | User confirmed working | The subsequent screenshots show the terrain and buildings rendering; the rectangular terrain assembly was incorrect. |
| User-supplied UE 5.8.4 `Log(8).txt` | One blocking compiler error; source corrected | UHT completed and the other listed runtime/editor translation units compiled. BYMSimulation.cpp failed C4456 because an inner `V` declaration hid the outer building loop variable. The inner name is now `CoordinateValue`; no warning policy was disabled. The FSlateFontInfo C4996 message was a nonblocking warning. |
| Compiler shadowing reproduction | Passed outside Unreal | The extracted original validation loop fails with `-Wshadow -Werror`; the corrected loop compiles and passes five valid/invalid input cases using minimal type adapters. A complete Unreal rebuild was not run. |
| User confirmation of 0.1.4 | Working build and improved invasions reported | The user reported that compilation works and invasions improved, but some wandering sprites render as narrow strips. This is user-provided runtime evidence, not a local engine test. |
| Sprite atlas C++ harness | 550,061 assertions passed outside Unreal | Actual helper and native layout test bodies exercised 50,000 randomized padded/fractional layouts, full Pokey cells, independent states, invalid input/overflow and retries. |
| Sprite metadata/image validation | Passed offline | 250 atlas descriptors match 107 PNG source headers, including padded source sheets; all previous source asset files retain their bytes. The earlier revision recorded 65,862 checks with zero errors; the current result is above. |
| Building activity pixel/timing tests | Passed offline | 28 new atlases cover 62 levels. Source layers, pivots, damaged fallbacks, authored frame cycles and available/missing cells checked. Source-static buildings retain their still artwork. |
| Building animation C++ helper | 68,875 assertions passed outside Unreal | Actual playback helper and three native test bodies cover copy-before-increment, union cadences, slow mode, hold/reset, elapsed-time partitioning and invalid input. |
| Hatchery C++ methods | 49,766 assertions passed outside Unreal | Actual queue/advance/refund methods; 10,000 randomized bulk-versus-one-second timelines plus parallel hatching, capacity, held output, damage/upgrade pauses, refunds and legacy queues. JSON loader and engine APIs require native tests. |
| Economy C++ helper | 250,077 assertions passed outside Unreal | Actual production/banking/repair helper and native test bodies; 25,000 randomized reference and time-partition comparisons. |
| Integrated economy and Hatchery advance | 20,007 assertions passed outside Unreal | Actual outer Advance and Hatchery methods with the real economy helper; 5,000 randomized partitions, UTC precision, repair-threshold eligibility, damage timestamp accrual and no clock rewind. |
| Combat parity C++ helper and step | Passed outside Unreal | 220,112 helper assertions with 50,000 randomized cases; extracted actual combat step checks Eye-Ra's once-only blast, reload continuity, destruction hooks, target tiers, damaged tower fire and existing movement/Tesla behavior. |
| Building lifecycle C++ methods | 60,017 assertions passed outside Unreal | Pre-XP integration pass: actual extracted Advance/Hatchery methods with real lifecycle/economy helpers; 15,000 randomized time partitions, damage/repair/work boundaries, UTC precision and completion. Ten additional assertions execute the native lifecycle boundary-test body through type adapters. |
| Player experience C++ helper | 1,200,542 assertions passed outside Unreal | Actual helper and four native test bodies; 100,000 randomized comparisons with binary-search levels and 128-bit reward arithmetic, including source rows, rounding, retained value and exact JSON bounds. |
| Historical v0.1.7 merged lifecycle/XP integration | 100,049 assertions passed outside Unreal | Exact v0.1.7 Advance/Hatchery/base-value methods and collector/loot transfer loops linked to the real helpers; 25,000 randomized partitions. Includes completion idempotence, prior-level awards, speed independence, retained value and accepted transfers. Type adapters and state copies do not test the real JSON serializer, networking or full EndBattle dispatch. |
| Historical v0.1.7 combat destruction methods | 137 assertions passed outside Unreal | Actual v0.1.7 TickBattle and DestroyHatcheryQueue with real combat/lifecycle helpers: melee/blast construction retention, upgrade setbacks during repair, capped refund isolation and duplicate prevention. Advance and selected engine dependencies are substituted; real engine save/reload remains unrun. |
| Bunker original source-data tests | 3 passed | Eleven unmodified source references, ordinary-mode capacity override, whitelist and batch-cost rules. |
| Bunker rules C++ helper | 590,178 assertions passed outside Unreal | Actual helper and three native test bodies; 100,000 randomized cases, independent 128-bit transfer arithmetic, blast formulas and separate door/release clocks. |
| Bunker door C++ helper | 150,112 assertions passed outside Unreal | Actual playback helper and two native test bodies; 50,000 randomized cases, phase/cell boundaries and partitioned time. Board source review also verified held-open endpoints. The actual editor material integration test is included but unrun. |
| Historical v0.1.8 host simulation and runtime regression bodies | 77 bodies / 71,632 assertions passed outside Unreal | Compiled the complete v0.1.8 BYMSimulation.cpp and eight actual helpers against the bundled catalog, then executes native runtime test bodies using test-only engine/container/JSON/time/settings adapters. Covers ten Bunker authority/combat tests plus existing construction, progression, training, combat, economy, XP, residents, 1,000-bot persistence, atlases and timing. No native SaveGame/password service, renderer, network transport, UHT/UBT or editor integration is exercised. |
| UI image/source invariants | 4 asset tests passed | Original logo and skin dimensions, 41 UI/frame PNG headers and hashes, retained resource-bar provenance and importability. Does not execute Slate layout or prove rendered appearance. |
| UI layout regression suites | Included; **not run** | Real Slate widgets, repeated prepass/arrange/paint, resized viewports, DPI changes and canonical image aspect. This test path requires Unreal, unlike the standalone simulation runner. See UI_LAYOUT_FIX.md. |
| Current 0.1.9 Unreal build/render | **Not run** | Unreal Engine 5.8 is unavailable in this environment. Native editor tests are included; the new changes still require target-engine compilation and rendering verification. |
| Terrain recipe and pixels | Passed offline; Flash pixel parity not verified | Original MAPBG blend order/parameters and embedded asset paths reviewed. Generated grass texture visually inspected; rectangular mosaic removed. Fixed original default seed 0; per-yard original seeds remain unimplemented. |
| Camera boundary calculation | 2,700 cases passed in extracted C++ harness | The actual constraint function compiled with C++17 and small math/vector stand-ins. Full viewport corners stayed over terrain across pan/zoom, supported grid settings and extreme aspect ratios. This is not Unreal rendering validation. |
| Isometric projection | 178,929 cases passed in extracted C++ harness | The actual projection/inverse methods round-trip fractional/outside coordinates and translated actors. This is numeric C++ verification, not Unreal execution. |
| Native UI and gameplay review | Source reviewed; engine execution not run | Verified artwork paths and client/host field contracts. Corrected quantity explanations, hidden invasion timeout, preview/host boundary mismatches and opaque-shadow material. |
| Native Unreal automation | **Not run** | 106 tests are included. Nineteen v0.1.9 additions cover worker authority/routes/migration, Shiny shop/mushroom/speedup rules, decoration combat exclusion, expanded resident bounds, two native Slate suites and a board-material integration test. Three v0.1.8.1 native Slate suites cover shared layout regressions and remain unexecuted. The 16 v0.1.8 additions cover ordinary Bunker rules, atomic owner-only transfers, dismissal, migration, active save validation, release/return/reuse, deaths/destruction, Eye-Ra interactions, door timing and actual board materials. All engine automation remains unrun; offline execution of selected native test bodies is reported separately. 19 v0.1.7 additions cover building lifecycle, source monster-building access and player experience helpers/authority. The 21 v0.1.6 additions cover economy helpers and authority, independent Hatcheries, combat rules and authority, building animation timing and actual board materials. Two new atlas layout/validation tests and a board/material resident integration test cover exact frame boundaries, padded sheets, retries, independent materials and roster refresh.  Eight new combat tests and two resident tests cover contact/blocked paths, ranged flyers, cooldowns, tower events, terminal effects, Tesla charge/burst/cooling save continuity, variety and privacy. Four new progression tests cover unlock/research prerequisites, timed completion, cancellation/refunds, two Academies, individual hatching, per-level deployment, migration, malformed saves and rival rules. Existing tests cover color texture defaults, editor terrain/camera, construction, invasion reserves, native account SaveGame, passwords, command validation, 1,000 rivals, snapshot boundaries, shields/RP and invalid saves. |
| Progression source and contract review | Completed; engine execution not run | Compared original Locker/Academy rules, normalized data, host commands, UI bindings and save behavior. Fixed empty UI stats/art fallbacks, capped/over-cap refunds, Academy repair reload and source-blocked/fake roster display. Remaining special training and combat differences are documented; the independent Hatchery state machine is now included. |
| Final color-texture defaults pass | Source reviewed; engine execution not run | After all import calls, every reached image is checked, including source-hash cache hits. The pass waits for texture compilation, applies TC_Default/sRGB and the original 2D alpha/wrapping policy, verifies settings and saves corrections. Normal-map detection notices can still appear during import. |
| Board visibility update | Source reviewed; engine execution not run | Fixed camera clipping and physical exposure are explicit. Editor registration builds a transient terrain preview; fresh maps open over the board. Setup checks material shader errors when a rendering resource is available, and runtime reports missing artwork. |
| Editor asset import / generated maps / shader build | **Not run** | Must be verified on the target editor. Asset integrity alone cannot prove correct engine import/rendering. |
| Windows packaging / two-machine host-and-join | **Not run** | No packaged game executable is included. |
| Disk failure / interrupted save / restart continuity | **Not run in Unreal** | Implementation and failure handling were reviewed; OS-level end-to-end behavior remains a test gate. |
| 100-player / 1,000-rival soak and bandwidth profiling | **Not run** | These are requested defaults, not a measured capacity guarantee. |
| Complete original-game parity / security audit | **Incomplete** | See STATUS.md and ORIGINAL_GAME_AUDIT.md. |

The offline validator performs thousands of file/field assertions. Its count is not a measure of gameplay completeness or a substitute for UHT, compilation and runtime tests. The eight source records without usable building art are original placeholders/unavailable entries, not fabricated art replacements.

## Run the engine checks

Open `BackyardMonstersNXT.uproject` normally and let Unreal rebuild the modules. Fresh setup performs the final color pass automatically. A changed bundled asset/catalog revision also triggers automatic setup on normal project opening. The toolbar **Backyard Monsters NXT → Import / Refresh Original Assets** remains available; wait for both the import and **Finalizing color texture defaults** phases. Confirm zero errors and inspect examples from the reported normal-map notices (such as `source_client/shapes/567.png`) for Default compression, sRGB enabled and intact alpha. Repeat Import / Refresh to verify that cached source files are still checked. Then run all included `BackyardMMO` tests through Unreal Editor's Automation tools. The bundled test script is optional.

For v0.2.0, use an original-progression eligible account with Town Hall 6 and an operational level-2 Map Room. Inspect the native map at both zoom scales; pan across terrain, use Find Base and coordinate Jump, change selected cells and paginate owned territory. Scout several rivals with different trained rosters, including an empty army, then return home and start/finish an invasion. Confirm that only the displayed yard's residents appear outside battle.

Attack a resource outpost, stronghold and surrounding fortification; check the displayed travel price against the host debit, deployment bounds, original layouts, four stronghold firing origins, damage progress, capture and recapture. Verify main backyards never change owner, online-home protection, one-hour main-yard shields, and unshielded territory. Check owned outpost production/storage, fortification armor and stronghold bonuses. Save/reload during combat and repairs; verify ownership, health, army, retaliation credit and income continuity. Inspect an owned site while a rival attacks it. Test relocation, its old home ring reset, retained captured holdings, bookmarks and a stale relocation confirmation. Destroy a tribal outpost and check its three-day regeneration.

Repeat with a remote client and existing host save, including an older identical-bot world. Existing paid jobs and inventory must survive migration; idle starters should differ and developed rivals should rearrange through ordinary move rules. Verify eligible bots attack, capture and repair territory without bypassing host costs. Test the new map layout fixtures at different viewport/DPI settings, and verify UI controls never pan or place objects in the yard behind the map. These are target-engine acceptance scenarios, not claims of completed engine runs.

For v0.1.9, construct the General Store and test worker admission/travel, cancellation and damage/repair pauses. Clear ordinary and golden mushrooms and verify visible completion feedback with one wallet award. Buy all six expansion tiers, inspect the border and placement/deployment limits, and pan/zoom toward each terrain edge. Buy extra workers and packing tiers, place several decorations, and exercise construction speedups including repeated/stale requests. Reload active worker/picking jobs and an older paid-job save. Resize Store, Workers and mushroom dialogs at different DPI scales. Inspect directional worker poses, obstacle hops, all five mushroom variants and animated flags/torch/fountain. Repeat the command and save flows with a remote client. See `WORKERS_AND_SHINY.md` for the precise scope and documented adaptations.

For v0.1.8.1, inspect the mainmenu and connected-server sign-in forms, resize the window and test different desktop DPI scales. Confirm the title and account caption remain readable, the logo keeps its original aspect, and actions stay within the frame even with a long error message. Inspect the HUD and every gameplay dialog as listed in `UI_LAYOUT_FIX.md`. Native Slate regression suites are included but unexecuted here.

For the retained v0.1.8 features, construct a Bunker after its original Town Hall/Housing prerequisites. Transfer several species in one batch and verify the exact Putty charge, ready-army debit and capacity. Test a stale selection, a full Bunker, damage/upgrade gating, permanent dismissal, and remote-owner privacy. Invade its yard with ground and flying units; inspect the original door frames/sound, release spacing, approach, retaliation, returns and Eye-Ra blasts. Save/reload while the door is opening and while defenders are outside. Destroy a Bunker with both stored and released monsters and verify that repair, reload and battle completion do not restore lost stock. Repeat with a remote client. See `MONSTER_BUNKER.md` for source rules, adaptations and native test coverage.

For the retained v0.1.7 features, test a damaged construction/upgrade, repair it, save/reload and confirm only the remaining work resumes. Check destruction setbacks, cancellation/refund confirmation, stale confirmations, completed prerequisites while damaged, and concurrent Locker/Academy building and monster work. Compare the original level-star/bar; confirm completion, per-collector banking and credited loot award XP once, including reloads. Load a schema-3 world and check preserved jobs and derived base value. These native authority tests are included but have not been run in Unreal. See `BUILDING_LIFECYCLE.md` and `PLAYER_EXPERIENCE.md`.

For the retained v0.1.6 features, inspect each collector working, filling and pausing with damage/upgrades; verify original activity frames in Hatchery, Locker and Academy, and Silo fullness changes. Run two Hatcheries concurrently, fill Housing to hold an output, cancel active and waiting monsters, reload a paid legacy queue, and destroy a queued Hatchery once. Check partial banking with nearly full storage and repairs crossing half health. Test Eye-Ra's single blast, target preferences and damaged/repairing tower fire. Included native tests cover these scenarios, but their inclusion is not a pass result. See `BUILDING_ANIMATION.md`, `HATCHERY_PRODUCTION.md`, `RESOURCE_PRODUCTION.md` and `COMBAT_PARITY.md`.

For the sprite fix, follow `SPRITE_ATLAS_FIX.md`: inspect several Pokeys and a varied roster through walking, pauses, turns, initial texture loading and yard refresh; check full sprites without repeated strips. Also verify varied yard residents, deployment highlighting at every edge/zoom, monster approach/attack/death presentation, tower firing and final battle effects. Repeat in a remote client, then reload an active battle. See `COMBAT_AND_YARD.md`. Also compare the native Hatchery/Locker/Academy screens with the original reference, test a new Pokey-only yard, unlock Octo-Ooze, research Pokey, observe individual hatch completions and test cancellations around completion. Load a copy of a previous host world and confirm existing armies, queues, accounts and active battles survive. Repeat with a remote client; only the host should author progress.

Then follow the acceptance scenarios in ORIGINAL_GAME_AUDIT.md, starting with a packaged host and one independent client. Check gameplay and save recovery before attempting the full capacity run. Preserve BuildLogs and TestResults when reporting a failure.

The included asset contact sheet is an original-art inspection reference. It is **not** a screenshot of this game running in Unreal.

## Engine references consulted

- [Unreal Engine 5.8 release](https://www.unrealengine.com/news/unreal-engine-5-8-is-now-available)
- [Epic networking overview](https://dev.epicgames.com/documentation/en-us/unreal-engine/networking-overview-for-unreal-engine?application_version=5.8)
- [FURL API](https://dev.epicgames.com/documentation/en-us/unreal-engine/API/Runtime/Engine/FURL)
- [PlayerController mouse-position API](https://dev.epicgames.com/documentation/unreal-engine/API/Runtime/Engine/APlayerController/GetMousePosition?application_version=5.8)

- [Epic USoundFactory API and AudioEditor ownership](https://dev.epicgames.com/documentation/en-us/unreal-engine/API/Editor/AudioEditor/USoundFactory)
- [Texture compilation manager and FinishCompilation](https://dev.epicgames.com/documentation/unreal-engine/API/Runtime/Engine/FTextureCompilingManager?application_version=5.8)
- [Legacy texture factory API](https://dev.epicgames.com/documentation/unreal-engine/API/Editor/UnrealEd/UTextureFactory?application_version=5.8)

- [Epic UTexture2D resource readiness / IsDefaultTexture](https://dev.epicgames.com/documentation/unreal-engine/API/Runtime/Engine/UTexture2D?application_version=5.8)
