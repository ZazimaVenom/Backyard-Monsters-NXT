# Optional source regression validation

## Rival growth and withdrawals 0.4.3

Use Python 3.9+, a C++17 compiler and zlib from the project root. The following probes compile the selected project's simulation with the portable adapters. Set OLD to the extracted 0.4.2 project directory for comparison. The older build should fail the new behavioral gates, so only request verification for the updated version.

```sh
python Tools/OfflineValidation/benchmark_bot_progression.py --hours 24 --verify --output growth.json
python Tools/OfflineValidation/benchmark_bot_progression.py --rivals 6 --hours 168 --verify --output week.json
python Tools/OfflineValidation/benchmark_bot_progression.py --withdrawal --verify --output withdrawal.json
python Tools/OfflineValidation/benchmark_bot_raids.py --seconds 600 --verify --output raids.json
python Tools/OfflineValidation/benchmark_bot_progression.py --project-root "$OLD" --hours 24
python Tools/OfflineValidation/benchmark_bot_progression.py --project-root "$OLD" --withdrawal
```

The 20-yard test advances an autonomous world. It identifies new structures by building ID, ignores traps and tracks unfinished work separately. It checks beginner state at each sample. The withdrawal probe deliberately sends one of two paid Pokeys against a new Sniper Tower. It runs normal combat and rival decisions after launch, comparing the reserve case for a bot and a human. The 5,000-rival probe uses an unshielded online Town Hall 3 observer to exercise real matchmaking. Timing samples measure a portable simulation on the test machine, with no GPU, rendering or Unreal networking.

The six new runtime tests are under `BackyardMMO.Bots`. They cover paid construction and reloading the worker, resource-depleted saves, paid Academy research alongside training, spent waves with reserves, undeployed invasions, and slow versus stalled fighters. See [the validation record](../../Docs/VALIDATION.md) for measured results.

## Rival invasions 0.4.2

Run from the project root with Python 3, a C++17 compiler and zlib. The simulation test uses an existing portable Unreal adapter. The 45-minute scenario uses nominal 60 Hz host frames, the project's host settings, an online Town Hall 3 player with 50 RP and no shield, and 5,000 new rivals. The optional comparison expects OLD to point to an extracted 0.4.1 project root. The simulation uses accelerated wall time without changing training or battle timers.

```sh
python Tools/OfflineValidation/run.py --filter 'Bots.|BeginnerRivals.|Rivals.'
python Tools/OfflineValidation/check_host_admin_backend.py
python Tools/OfflineValidation/benchmark_bot_raids.py --seconds 2700 --verify
python Tools/OfflineValidation/benchmark_bot_raids.py --seconds 2700 --project-root "$OLD"
```

The verification gate checks actual player defense and ranked rival activity. Simulation times and costs exclude rendering, network transport, snapshots, save I/O and the rest of the engine. Use BYMFrameStats in a Windows game session for end-to-end frame intervals. The 0.4.1 comparison records below describe that historical baseline.

## Frame pacing 0.4.1

The commands below use the included Linux adapters, a C++17 compiler, zlib and Python 3. The full suite can take time and several GB of memory. Run the host benchmark alone for more stable timings. Set OLD to the extracted 0.4.0 project root and OLDZIP to the full original ZIP. Run these commands from the updated project root.

```sh
python Tools/OfflineValidation/check_snapshot_publication.py
python Tools/OfflineValidation/check_hud_refresh.py
python Tools/OfflineValidation/check_board_frame_work.py
python Tools/OfflineValidation/check_frame_capture.py
python Tools/OfflineValidation/benchmark_host_frames.py --project-root "$OLD" --snapshot-output /tmp/yard040.jsonl --output /tmp/host040.json
python Tools/OfflineValidation/benchmark_host_frames.py --snapshot-output /tmp/yard041.jsonl --output /tmp/host041.json
python Tools/OfflineValidation/benchmark_presentation.py "$OLDZIP" /tmp/yard040.jsonl
python Tools/OfflineValidation/check_invasion_routes.py --baseline "$OLD"
python Tools/OfflineValidation/run.py
```

The release’s route experiment compares the original against the isolated pathfinding edit. Running the command above compares against the full updated source. Compare canonical gameplay hashes in the host reports, since the compiled version and serialized order differ. Keep the original replay file as the input for both phases of the presentation benchmark. Numbers vary with hardware. For a real game capture use [the Windows procedure](../../Docs/RELEASE_0_4_1.md).

**Planet Map Room 0.4.0**

Run the following optional checks from the project root. The full runtime suite includes projection round trips and compact host response parity. The focused checks compile extracted HUD, canvas and controller methods against explicit substitutes. UE rendering, input routing and automation still require Windows and UE 5.8.

```sh
python Tools/OfflineValidation/run.py --record
python Tools/OfflineValidation/check_planet_widget.py
python Tools/OfflineValidation/check_planet_hud.py
python Tools/OfflineValidation/check_planet_stream.py
python Tools/OfflineValidation/check_world_map_bounds.py --record
python Tools/OfflineValidation/check_inferno_map_ui.py --record
python Tools/OfflineValidation/check_automation_registration_flags.py --record
python Tools/validate_source.py
python -m unittest discover -s Tools -p "test_*.py"
```

The widget check requires a C++20 compiler. It reads the bundled world and verifies actual widget input and drawing geometry with a small test-only Slate substitute. Pass `--sanitize` with a compiler supporting AddressSanitizer and UndefinedBehaviorSanitizer. The adapter does not reproduce Unreal font metrics, GPU sampling or the real input router.

The prior 0.3.9.2 validation records are retained under `Baseline_0_3_9_2/`.

**Previous 0.3.9.2 compile correction.** `python Tools/OfflineValidation/check_automation_registration_flags.py --record` checks all actual registrations, syntax-compiles the real admission test file and rejects each original invalid declaration. The portable macro now evaluates flags. Native Windows/Unreal rebuilding is not claimed.

**Previous 0.3.9.1** focused account admission and map-capacity fix. `python Tools/OfflineValidation/run.py --filter 'AccountAdmission|MapRoom|Beginner|WorldMap' --record` executes the relevant native bodies through explicit substitutes. `python Tools/OfflineValidation/check_world_map_bounds.py --record` checks client bounds. These are optional developer checks, never required to open the `.uproject`. See the current validation section for executed results; older full-suite results below are historical.

**Previous v0.3.8** 405 production runtime test bodies / 288,958 assertions passed through explicit Unreal substitutes, plus all 37 focused release checks. This is not a UE5.8 build or Windows package. See `Docs/VALIDATION.md` and `Docs/DELIVERY_INTEGRITY.json` for current receipts and limits.

Optional developer commands: `python Tools/OfflineValidation/run.py --record` for the complete runtime suite; `python Tools/OfflineValidation/run.py --filter 'BuildingRecycle|InfernoMissions'` for the new gameplay; `python Tools/OfflineValidation/check_v038_native_ui.py --record` for UI helpers; and `python Tools/OfflineValidation/check_network_transport.py --record` for transport. They are never prerequisites for opening the `.uproject` normally. Prior 0.3.7 receipts are preserved under `Baseline_0_3_7/`.

**Retained v0.3.7:** 386 production runtime test bodies / 288,680 assertions pass with explicit Unreal substitutes, plus all 36 focused release checks. This is not a UE5.8 build or Windows package. See `Docs/VALIDATION.md` for exact scope and `Docs/DELIVERY_INTEGRITY.json` for verified current receipts.

Run the complete suite with `python Tools/OfflineValidation/run.py --record`. Focused additions: `python Tools/OfflineValidation/check_inferno_map_ui.py --record`, `python Tools/OfflineValidation/check_inferno_monster_presentation.py --record`, and the updated `python Tools/OfflineValidation/check_network_transport.py --record`. These are optional developer checks, never prerequisites for opening the `.uproject` normally.

**Current v0.3.6.1 compile correction:** six actual fixture translation units compile with a global Chaos namespace; strict Slate callback checks pass 22 assertions; checked-format probes pass 30 assertions. Four original-code compiler rejection controls are required across those checks. Targeted host regression passes 17 bodies / 710 assertions, Chaos UI 708 assertions and Store discovery 2,083 assertions. Source and module/editor-game contracts also pass. Native Unreal rebuilding is not claimed.

New optional developer commands: `python Tools/OfflineValidation/check_compile_fix_0361_names.py --record`, `python Tools/OfflineValidation/check_compile_fix_0361_ui.py --record`, and `python Tools/OfflineValidation/check_compile_fix_0361_format.py --record`. The focused host filter is `Chaos.Economy|Inferno.SharedShiny|Inferno.ShopDomain|StoreConsumables`. None is required to open the `.uproject`.

The original 0.3.6 receipts are copied under `Baseline_0_3_6/`; current executed reports are explicitly listed in `Docs/DELIVERY_INTEGRITY.json`. Retained reports do not claim reruns against changed inputs.

**Retained v0.3.6 baseline:** 358 runtime test bodies / 288,123 assertions pass with explicit Unreal substitutes. All 32 coordinated checks pass. Native UE5.8 compilation, rendering and Windows packaging remain unrun; see `Docs/VALIDATION.md` for scope.

Focused developer commands: `python Tools/OfflineValidation/run.py --filter 'Chaos|Inferno|TribeQuests'`, `python Tools/OfflineValidation/check_chaos_ui.py --record`, and `python Tools/OfflineValidation/check_chaos_presentation.py --record`. Run `python Tools/OfflineValidation/run.py --record` for the complete native-body suite. These checks are optional and are never prerequisites for opening the `.uproject` normally.

**Retained v0.3.5:** 324 production runtime bodies / 280,009 assertions pass with explicit Unreal substitutes. Store discovery: 2,083; protection controller: 1,117; champion/Store Board presentation: 16,195. All 30 final checks pass. Native Unreal build/rendering/packaging remain unrun. See `Docs/VALIDATION.md` for exact scope and limits.

Focused commands: `python Tools/OfflineValidation/check_store_discovery.py --record`, `python Tools/OfflineValidation/check_store_controller.py --record`, or `python Tools/OfflineValidation/run.py --filter Store`. Use `--filter MonsterSpeedups` for Locker/Academy rules. These are optional developer checks and never required to open the `.uproject`.

**Retained v0.3.4:** 298 production runtime bodies / 279,548 assertions pass with explicit Unreal substitutes. Champion presentation: 16,056 assertions; host administration backend: 1,923; all 29 final checks passed. Native Unreal build/rendering/packaging remain unrun. See `Docs/VALIDATION.md` for exact scope and limits.

**Retained v0.3.3:** 290 actual runtime bodies / 279,160 assertions pass with explicit Unreal substitutes. Champion controller: 278 assertions; champion HUD: 143 helper plus 53 real host/UI assertions; champion Board: 15,605 assertions. All 29 final checks passed. Native Unreal build/rendering/packaging remain unrun. See `Docs/VALIDATION.md`.

Focused commands: `python Tools/OfflineValidation/check_champion_ui.py --record`, `python Tools/OfflineValidation/check_champion_controller.py --record`, `python Tools/OfflineValidation/check_champion_presentation.py --record`, or `python Tools/OfflineValidation/run.py --filter Champions`. These are optional developer checks and never required to open the `.uproject`.

**Retained v0.3.2:** 269 actual runtime test bodies / 278,611 assertions pass with explicit Unreal substitutes. Admin backend passes 1,652 assertions, admin controller/camera 150, and admin UI helpers 86. All 26 release checks passed. See `Docs/VALIDATION.md` for exact scope and engine limits.

Focused commands: `python Tools/OfflineValidation/check_host_admin_backend.py --record`, `python Tools/OfflineValidation/check_admin_controller.py --record`, `python Tools/OfflineValidation/check_admin_ui.py --record`. These are optional developer checks and never required to open the `.uproject`.

**Retained v0.3.1:** 263 actual native test bodies / 277,535 assertions pass with explicit Unreal substitutes. Railgun discovery passes 282 assertions and 27 exact host/codec comparisons; Railgun presentation passes 605 assertions. See `Docs/VALIDATION.md` for all current checks and native-engine limits.

Use `python Tools/OfflineValidation/check_railgun_discovery.py --record`, `python Tools/OfflineValidation/check_railgun_presentation.py --record`, or `python Tools/OfflineValidation/run.py --filter Railgun` for focused developer validation. These tools are never required to open the `.uproject`.

**Retained v0.3.0:** 249 actual native bodies / 277,180 assertions pass with explicit Unreal substitutes. Trap discovery passes 225 behavioral assertions and 45 exact host/codec comparisons; trap presentation passes 638 assertions. Full executed checks and native-engine limits are recorded in `Docs/VALIDATION.md`.

Run `python Tools/OfflineValidation/check_trap_discovery.py --record` and `python Tools/OfflineValidation/check_trap_presentation.py --record` for the focused native-method paths, or `python Tools/OfflineValidation/run.py --filter Trap` for host policy tests. These optional developer tools are never required to open the `.uproject`.

**Retained v0.2.9:** 233 actual native bodies / 276,870 assertions pass with explicit Unreal substitutes. Beginner host/controller/HUD discovery passes 669 assertions and 14 exact codec comparisons. The complete current checks and target-engine limits are recorded in `Docs/VALIDATION.md`.

Run `python Tools/OfflineValidation/check_beginner_discovery.py --record` for the focused discovery path, or `python Tools/OfflineValidation/run.py --filter Beginner` for the host policy tests. These are optional developer tools, never required to open the `.uproject`.

**Retained v0.2.8:** 224 actual native bodies / 267,777 assertions passed with explicit Unreal substitutes. Catapult discovery: 466 assertions / 12 exact codec comparisons. Catapult Board: 2,997 assertions / 6 wiring checks / 3 negative controls. Network: 1,058 exact snapshots. All 158 Python tests pass. See `Docs/VALIDATION.md` for current source hashes, retained checks and native-engine limits.

Run `python Tools/OfflineValidation/check_catapult_discovery.py --record` for actual host/controller/HUD action coverage, and `python Tools/OfflineValidation/check_catapult_presentation.py --record` for actual Board methods with explicit mesh/material/audio substitutes. The complete runner also includes Catapult authority, save/reload, bots, Putty, upgrade-during-flight and battle-end tests. These commands are optional developer tools, never required to open the `.uproject`.

**Retained v0.2.7.1 compile correction:** `check_lab_presentation.py --record` compiles the corrected actual Board methods with inherited `AActor::Layers`, rejects the historical shadowing local, and passes 1,081 presentation assertions plus the existing wiring guards. Packaging/source checks were rerun. The earlier complete simulation and network results below remain 0.2.7 baseline evidence; only the local identifier and version labels changed. See `compile-fix-0.2.7.1-results.json`.

**Retained v0.2.7 validation:** 204 actual simulation bodies/215,660 assertions; Lab command discovery 1160 assertions/48 exact codec comparisons; full network scenario coverage 757 comparisons including all ten powers. All final source hashes match. Native Unreal execution is not claimed.

**Retained v0.2.6 validation:** 176 actual simulation bodies/192,996 assertions; menu exit 44 assertions and 11 source checks; Store 1036 assertions/17 codec comparisons; construction 48, Quests 498, Planner 330; transport 456 exact gameplay comparisons. Final source hashes match the recorded inputs. No Unreal execution is claimed.

**Retained v0.2.5 validation:** 162 actual simulation bodies/176,803 assertions; Store discovery 723 assertions/10 exact codec comparisons; construction 48 assertions plus eight sparse-grid source contracts; retained Quests 498 and Planner 330 assertions; codec/stream 238 assertions and 456 exact gameplay snapshots. Current report hashes match final inputs. Native Slate and Windows Unreal compilation have not been run.

**Retained 0.2.4.1 editor dependency correction:** `python Tools/OfflineValidation/check_module_dependencies.py --record` checks actual InputCore references against each module's direct Build.cs dependencies. It passed 3 modules/106 source files/58 references plus six required negative controls. Current construction discovery passed 48 assertions. The full 0.2.4 gameplay reports below are retained at their recorded source hashes; only the runtime version label changed. No corrected Unreal/Windows link is claimed.

**Retained v0.2.4 validation:** 154 actual simulation bodies/176,568 assertions; planner discovery 330 assertions/7 exact codec comparisons; construction discovery 48 assertions; missions 498/11; transport six bodies/238 assertions and 456 exact gameplay comparisons; controller 71 assertions. All current reports retain frozen input hashes. No Unreal execution is claimed.

The game opens normally through `BackyardMonstersNXT.uproject`. This directory is an optional developer test tool; it is not part of the game's build, launch, account system or server persistence.

From the project directory, with Python 3.9+, a C++17 compiler and system zlib development headers/library available:

```sh
python Tools/OfflineValidation/run.py
```

Use `--filter Bunker` to execute only Bunker tests, or `--cxx /path/to/compiler` to select the compiler. Add `--record` to save the run log and exact input hashes in this directory; a run fails validation if any recorded dependency changes while it is running. The tool creates its executable in an automatically removed temporary directory. It does not modify the project, source assets or `.sav` files. No Python package is required. The optional transport adapters link system zlib (`-lz`) to exercise the real codec's compression paths. The game itself uses Unreal Core's built-in compression and needs no separate zlib installation. The recorded run used GCC 14.2.0 on Linux.

## What is executed

The runner compiles the **current, complete `BYMSimulation.cpp`** and the actual economy, experience, combat rules, building lifecycle, Bunker rules, resident, sprite atlas, building animation, worker route, rival layout and original Map Room rule implementations. The Shiny, mushroom, store, map territory, four-emitter stronghold combat and host persistence implementations are included directly by the actual simulation source. It includes the **unchanged native runtime automation test bodies** directly from the plugin's `Private/Tests` directory. It reads the project's actual catalog, experience, original store rules, all 26 original map-yard templates and the complete 166,325-row original map data. Host settings defaults are extracted from the current production header during each run.

The recorded result is **204 test bodies, 215,660 assertions, zero failures**. `last-run.txt` lists each test; `last-run-manifest.json` records the exact input hashes. The suite covers command ownership and validation, construction, progression, parallel Hatchery queues, production and repair, XP, combat and targeting, 1,000-rival persistence, residents and sprite/animation arithmetic. The current native source contains 230 automation tests in total; this runner executes 204 of their actual bodies.


The 0.2.2 additions execute nine management tests (112 assertions), seven healer tests (124 assertions), and two Juicer-animation tests (20,036 assertions). They cover real commands, original prices/health gates, shared queues, destruction refunds, housing/quote/replay rules, delayed conversion, individually saved routes, a 1,000-unit batch with bounded public actors, Bunker stock and rival participation. Healing tests cover active-source targeting, moving ground/flying recipients, impact-only credit, in-flight reload, withdrawal, reserve deployment and ordinary tower/Stronghold damage controls. These counts are subsets of the complete run, not additional totals.

Engine-only additions exercise management Slate layout across resize/DPI, original Juicer frames/effects and yard-qualified resident presentation. They require Unreal and are not executed by this runner.

Ten Bunker authority/combat tests cover:

- Atomic mixed-species transfer, researched Goo prices and batch rounding, ordinary capacity, no duplication, ownership, busy/damaged/work gates, and dismissal without refunds.
- Historical world schemas 1–4, current schema 5, strict garrison and active battle validation, private owner inventory and public yard privacy.
- Real host invasion/deployment, door/release clocks, separate defender records, unchanged attacker deployment and Flinger accounting.
- Return and repeated record reuse, full health on the next ordinary sortie, death debited once, active reload, surviving released defenders after home destruction, and no lost-stock resurrection.
- Removal of returned defenders with dead attackers retaining retaliation references, followed by successful reload.
- Defensive Eye-Ra suicide and lethal damage, exact source linear ground blast and minimum damage, no repeated explosion after reload, and offensive Eye-Ra damage to defenders and nearby buildings.
- Contact target retention, movement before retarget expiry, persisted retarget clocks and invalid acquisition-cache clearing.

Sixteen additional worker/economy regressions cover:

- One free worker, nearest-worker travel clocks, arrival-gated paid work, ordinary repair without worker consumption, exact job assignment and release, mid-route reload, temporary migration workers for already-paid jobs, and strict assignment validation.
- Actual worker route calculation, source obstacle hops, exact small-distance endpoints, negative coordinates and expanded rectangular resident movement.
- General Store construction and its half-health gate, initial configured Shiny, original worker/expansion/packing prices and caps, stale-tier rejection, untrusted prices, ownership and private balances.
- All 73 normal priced decoration products, blocked and reward-only exclusions, source store-price overrides, instant placement while workers are occupied, atomic charging and persisted identity.
- The source mushroom seed population, regrowth interval and cap, persisted random state, private 0/3/8-Shiny rewards, worker-bound picking, save/reload, exact one-time reward and rejected orphan/tampered picking clocks.
- SP1–SP4 eligibility boundaries and price branches, partial-reduction revisions, stale replay after reload, maximum quoted charge, and source free completion before the first General Store's worker arrives.
- Decorations excluded from combat victory and health denominators, untouched by nearby Eye-Ra splash, and unchanged mushroom/worker records after battle.

The synthetic monster-entrypoint Academy now occupies the mushroom-free interior of its 100-cell fixture; its former (1,1) position could collide with the original random mushroom collar. All original access, health and payment assertions remain. The earlier geometry fixtures deploy at the actual rectangular right border. Contact/cadence fixtures retain their original controlled approach distance after deployment. Synthetic pre-worker paid-job fixtures explicitly omit the new worker extension so the compatibility path is tested; actual paid-job tests advance to the host's arrival-adjusted completion deadline. Independent worker tests cover the new strict current-save assignment path. Existing gameplay assertions remain in place.

Map Room regressions exercise the actual authoritative command path and full original world, including:

- Source odd-row hex topology against an independent breadth-first reference, original bounds, range, price, capacity, production, fortification reductions and exact capture thresholds.
- Progression gates, private bookmarks, bounded map windows, full bookmark/ownership-page payload limits, stale quotes, replay prevention, priced admission and online main-yard protection.
- Real deployment and contested 89/90-percent outcomes across resource outposts, strongholds and defenders; recapture, ranked owners, durable damage, repairs, nontransferable main backyards and one-hour main-yard shields.
- Fractional resource credit across short ticks and reload, ownership changes, abandonment, source-delta site saves, strict moved footprints and immutable core positions, malformed ownership and missing owned damage state.
- Four independent source stronghold emitters, distinct origins, source damage at half health, one-second clocks, target retention outside acquisition range, reload and invalid saved targets/clocks.
- Rival admission/deployment and safe migration of old identical starter layouts without altering paid queues, identities, army or resources.
- Pristine scout cache eviction/reconstruction without displaying the viewer's army, cached tribe replacement during new-player allocation, atomic random relocation and retained distant holdings.
- Original level protection and persisted retaliation counters, with credit consumed only by accepted attacks.

The engine-only additions cover yard-qualified resident sprite transitions, the original stronghold relationship lights and emitter origins, and native Map Room layout containment across resize and DPI. They remain unexecuted here.

The runner also checks the concrete API contracts reported by the user's UE 5.8.4 build log. Its JSON adapter exposes a distinct shared-string key during deduced iteration; passing that key directly to an FString gameplay map or comparison must fail compilation. Explicit `FString(*Entry.Key)` conversion and the existing explicitly typed pair-copy form remain supported. The actual map renderer guard and mouse-focus return expression are extracted from `SBYMWorldMap.cpp` and compiled against narrow signatures: a raw renderer pointer and `FReply::SetUserFocus`. Three corrected snippets must compile, five old invalid expressions must fail, and the math-using map test must directly include `<cmath>`. These checks catch the reported regressions; they do not compile Slate or establish general Unreal compatibility.

The separate sprite-texture packaging check is run with:

```sh
python Tools/OfflineValidation/check_packaging_contracts.py --record
```

It extracts the actual texture-readiness block from `ABYMBoard::TryConfigureAtlas`, including its preprocessor guards, and compiles and executes it with `WITH_EDITOR=0` and `WITH_EDITOR=1`. Its minimal packaged-game texture stub deliberately has no `IsDefaultTexture` method. Both current-source variants pass 12 behavior assertions each, covering missing textures, safe missing meshes, editor placeholder retry/hiding, ready textures and retry completion. The historical unguarded call passes the same 12 assertions in editor mode but must fail compilation in game mode. This gives three successful compile/run controls and one required compile failure; the current production block accounts for 24 of the 36 behavior assertions.

`packaging-contract-results.json` records this focused result and the exact board/checker hashes separately. The checker uses no game adapters or engine installation and does not establish Windows packaging, cooking or rendered behavior. This focused check remains separate from the complete current simulation run; both records carry their own input hashes.

## What this does not validate

This is **not an Unreal Engine build or Unreal automation run**. The adapters substitute engine containers, smart pointers, strings, vectors, math helpers, JSON parsing/serialization, settings defaults, plugin discovery, GUID generation, clock and random stream. The clock is deterministic; the random stream uses the C++ standard library instead of Unreal's exact RNG sequence. The actual resident gameplay helper is compiled, not replaced.

The run cannot establish UHT/UBT compatibility, Unreal JSON behavior in all edge cases, materials/rendering, input/UI, packaged asset cooking, multiplayer replication or transport, platform `.sav` I/O, or production server performance. It excludes the two runtime tests requiring native account/SaveGame services and all editor tests requiring Unreal objects, import/material services or actual Slate layout. These tests remain in the source and require Unreal; the current count is recorded in `last-run-manifest.json`. The native Slate suites cover login, shared dialogs/HUD, original image aspect, store/mushroom/decoration panels, the worker strip and Map Room canvas/details/paging/attack confirmation across resize and DPI, including short and portrait viewports; none has been executed by this runner.

The recorded dependency manifest includes every simulation `.inl`, the worker/rival/map rule implementations, the actual store and map JSON data, native test bodies, quoted local header dependencies and the isolated API adapters. It identifies the source compiled by this run; it does not establish engine ABI or Unreal rendering compatibility.

The portable build uses `-O1`; this keeps repeated parsing of the complete source map practical across independent fixtures and is not a production performance measurement. Compiler warnings are treated as errors for the compiled production source. Test adapters are marked system headers. Unused native test parameters and existing compact multi-statement indentation warnings are excluded. GCC's temporary shared-pointer reference warning is excluded because existing tests retain the owning save object while referencing its child arrays. GCC also leaves `-Wrange-loop-construct` visible but nonfatal: its warning on the adapter's JSON pair-copy conversion is specific to this emulation, while the supplied UE 5.8.4 log accepts those existing typed loops. Other enabled warnings remain errors. The test-only map adapter uses hashed key lookup with Key/Value iteration; it is not an implementation of Unreal allocation or pointer-stability guarantees. Numeric TestEqual assertions reject mixed arithmetic types so the adapter cannot conceal Unreal numeric-overload errors. These adapters are isolated from the plugin build and do not add game runtime dependencies.

## Bandwidth transport checks and measurements

```sh
python Tools/OfflineValidation/check_network_transport.py --record
```

This separate check compiles the actual snapshot codec, bounded stream helper and native network test bodies with the current host simulation. It verifies full/delta reconstruction, unchanged suppression, original JSON type/array/null values, Unicode, invalid data and decompression limits, semantic baseline identity, atomic rejection, partial-chunk credits, early/duplicate/wrong acknowledgements, ordered terminal-state barriers, bounded queues, sequence wrap and full recovery after rejected frames. Real snapshot fixtures exercise idle yards, production/hatching, invasion and the complete Map Room response at its two-second polling cadence, and HCC production alongside 200 Juicer journeys through final arrival payments.

Every real decoded snapshot is independently parsed and compared with its pre-encoding JSON by Python. `network-transport-results.json` records exact source hashes, native test counts and before/after **application payload bytes**. These figures exclude Unreal RPC/packet headers, acknowledgements, retransmissions and other applications' traffic. They are not measured socket throughput or a prediction for 100 clients. The portable adapter uses system zlib at level 1 for Unreal's speed-biased compression option and represents TCHAR strings as UTF-8 bytes; Unreal's UTF-16 conversion and its native networking still require engine execution.

The v0.3.9 extension retains all 22 previous cases and adds six Chaos quest/event/control cases, requiring 3,542 exact reconstructed snapshots. Chaos coverage performs real prerequisite claims, paid Decoy/Vacuum research, two original weapon gift claims, a full-Factory rejection even with partial consent, replay rejection, two stock-identity reloads, an invasion and gifted Decoy deployment. Event coverage uses separate accounts' real scouting requests, rejects cross-account targets, invades an authored Carnage yard, reloads the live battle, deploys ten Pokeys and crosses the host-local calendar deadline. It checks that expiry closes the battle without progress, reward or PvP RP, and that private event identities, full camp state and static layouts/art do not enter another account's ordinary snapshot.

Each extension has an exact same-snapshot control removing only the new private metadata. Separate budgets require less than 32 KiB of additional encoded application payload over each 60-second trace. These are measured metadata controls, not old-version equivalence or socket throughput. Completed buildings, ready monster stock and initial currency are explicit fixture setup; this network check does not construct the buildings, complete all ten event objectives, render the UI or award Vorg. The simulation's separate native event tests cover the objective/reward path. The mutable clock exists only in this benchmark's generated adapter; the game calendar reads the host system time.

## Construction discovery regression

```sh
python Tools/OfflineValidation/check_construction_discovery.py --record
```

This focused check starts an actual fresh-account simulation, obtains its host snapshot, runs the exact current `ABYMPlayerController::EnrichSnapshotLocally` implementation against the shipped catalog, and executes the exact entry selection and page bounds from the native HUD's `Construction()` method. It asserts all twelve Buildings cards across two pages: page one contains IDs 5, 8, 9, 10, 11, 12, 13, 14, 15 and 16; page two contains Monster Academy (26) and Monster Lab (116). It verifies page clamping, original artwork, fresh-account Juicer eligibility, and locked Yard Planner/HCC/Lab visibility with the host's prerequisite reasons. A negative control omits host-advertised types 9/10/16/116 and reproduces the earlier eight-card menu. The v0.2.7 run passed 58 assertions. The recorded result and source/dependency hashes are in `construction-discovery-results.json`; inputs are checked for changes during the run. Separate sparse-grid guards and native fixtures retain the one-card layout regression.

The separate native Unreal test `BackyardMMO.UI.FreshHostCatalogConstructionDiscovery` follows the same real snapshot through a spawned controller and the production Slate construction builder. It checks the actual card widgets and their arrangement at ordinary and short viewport sizes; the Yard Planner additions also cover the eleventh card on page two. The offline check does not run this Slate test, UHT/UBT, rendered asset validation or Windows packaging.

## Mission authority and discovery

The complete simulation now loads the actual `missions-rules.json`; this file is included in frozen input hashes. Ten mission tests add 113 assertions for migration/maxima, prerequisites, immediate completion latches, once-only resource/monster rewards, nominal XP, storage overflow, partial consent, researched quotes, accepted locked-stock proof and reload, real mushroom/Juicer events, paid Hatchery output and rival claims.

```sh
python Tools/OfflineValidation/check_mission_discovery.py --record
python Tools/OfflineValidation/check_construction_discovery.py --record
```

The mission checker extracts the actual controller loader/enrichment, RPC command allowlist and HUD selection/claim functions. Only engine types and command/fixture sinks are substituted. Its 498 assertions and 11 exact codec comparisons cover the complete fresh-account entry path, static metadata versus host authority, malformed/missing local data, one-time visible error status, private progress, partial loss, stale and active-battle refusals, replay and locked monster reload. The construction checker covers all eleven actual cards across two pages. These helpers do not compile/render Slate or execute the actual network RPC transport. Native editor suites separately instantiate the real controller, HUD and layout and remain unexecuted here.

## Yard Planner authority, discovery and interaction

```sh
python Tools/OfflineValidation/check_planner_discovery.py --record
```

The v0.2.4 Planner check passed **330 assertions and seven independently compared codec reconstructions**. It starts with an ordinary new account, verifies the locked original building in the real construction menu, supplies only the Town Hall prerequisite/resources in an explicit fixture, and then constructs the Planner through the actual host command, worker travel and completion path. It preserves the original 250,000 Twig and 250,000 Pebble costs; the fixture uses the existing construction-time setting to finish within its artificial clock.

The checker extracts the actual controller enrichment and command allowlist, HUD Planner availability/open/move methods, and the `PlannerDialog` data/delegate lambda bodies. It verifies that the real home summary has no building array and that the actual canvas binding instead receives the displayed home yard's buildings. This prevents an apparently available menu with an empty planning canvas from passing hand-built fixtures.

The actual `SBYMYardPlanner` methods execute pickup, snapped preview, invalid-drop reversal, range toggle, zoom steps, pan clamps and pointer-to-grid arithmetic. Eighteen candidate placements compare the real client preview decision with the actual host validator; each accepted trial is immediately restored through the host command. The geometry checks exercise three zooms, four supplied layout scales and three viewport sizes. A small explicit geometry adapter supplies those transforms: this does not execute native Slate layout, painting, focus, mouse capture or DPI handling.

The exact popup/store helpers also verify the Expand Yard shortcut selects `ENL`, returns to the Planner, clears world-placement input and cancels pending previews when opening the store or closing the dialog.

The complete move path follows the actual leaf callback into the actual HUD payload, the extracted controller operation allowlist, the host move validator, codec reconstruction and save/reload. Rejected stale coordinates, fractional/outside positions, foreign identities, overlapping buildings, local command pacing/disconnection, rival viewing and an actual invasion retain host authority. Real missing-file controls disable the feature with a one-time visible error; hostile local presentation metadata cannot replace host access or saved coordinates. The actual HUD attack-transition block is also executed with a real invasion snapshot: it clears a picked preview, popup, placement mode, modal guard and Planner-originated store return context. Repeated combat snapshots do not retrigger navigation. No Planner draft, alternate layout slot or separate save subsystem is introduced.

`planner-discovery-results.json` records the compiler, exact source/data/adapter hashes and output. Native editor tests separately exercise the real controller/HUD/widget and still require Unreal execution.

## Store authority, discovery and sparse construction pages

```sh
python Tools/OfflineValidation/check_store_discovery.py --record
```

This checker compiles the actual host simulation and codec plus verbatim controller enrichment and HUD Store label, category, selection, confirmation and purchase methods. The General Store is built through real host actions. Tests cover original resource math and fractional XP, empty/absent HOD template fallback, smaller Fill, stale/replayed/capacity/increased-price rejection, expiry, save/reload, missing/hostile local metadata and rival privacy. Six source wiring checks ensure production buttons use these handlers. Engine types, command/popup sinks and locale-neutral FText number formatting are explicit substitutes; this is not native Slate, UHT/UBT or Windows packaging.

The construction checker now also checks eight actual-source layout contracts and requires rejection if ten-slot reservation is removed. Native editor tests separately compare real card/image size and position on full and sparse pages over four viewports and four DPI values. The new Store editor test checks original labels/icons, consent geometry over twelve viewport/DPI combinations, actual handler payloads, stale/pending/cancel behavior and active clocks. These editor tests remain unexecuted here.

## Menu exit, production and repair additions

```sh
python Tools/OfflineValidation/check_menu_exit.py --record
python Tools/OfflineValidation/check_store_discovery.py --record
```

The exit checker compiles the actual local ExitGame and MenuSessionAction methods with explicit save/quit/role substitutes. It verifies failed-save refusal, host/client isolation, shutdown-save settings, pending-command independence, visible bindings and error presentation contracts. It does not quit Unreal, write a real save, lay out Slate or link Windows modules.

The Store checker also executes actual POD and FIX consent/purchase methods and the free repairAll action, verifies source product order and compact damage identity, exercises a destroyed completed General Store, and checks paid deduction, no repair XP, repeated requests, expiry and save/reload. Nine wiring checks bind these helpers to the production controls. The complete simulation suite includes original collector batches, empire-income overlap, doubled animation increments/odd wrapping, original repair price boundaries, retained paid work/queues/workers, bounded rival purchases and a real 1,000-building repair through the host command. Native editor tests separately cover the actual menu and production/repair layouts and remain unexecuted here.

## Monster Lab discovery

`python Tools/OfflineValidation/check_lab_discovery.py --record` compiles actual production simulation/codec, verbatim controller metadata enrichment and native HUD consent/payload helpers with explicit Unreal substitutes. It exercises all 30 original instant ranks, timed start/cancel/FinishNow, refund-loss disclosure and consent, stale/replay/price checks, ownership, missing/hostile local metadata and save/reload. Exact codec comparisons and static binding guards are separate from included but unrun native Slate tests.
