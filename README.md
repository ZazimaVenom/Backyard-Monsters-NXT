# Backyard Monsters NXT — Unreal Engine 5.8 source preview

**Current package: 0.3.9.2.** Fixes the UE5.8.4 automation-test registration compile errors while retaining the complete large-world/account-admission correction and 5,000-rival project setting. See [the compile correction](Docs/COMPILE_FIX_0_3_9_2.md).

**Previous capacity hotfix: 0.3.9.1.** Fixes startup/account creation with 5,000 rivals by expanding world-map capacity without resetting existing yards. This project is configured for 5,000 rivals. Open the `.uproject` normally and rebuild/package. See [the hotfix notes](Docs/RELEASE_0_3_9_1.md).

Previous package **0.3.9** added **Creature Carnage**, the first playable original calendar event: ten original enemy yards and the operational **Vorg** healing-monster reward. Open **Menu → Events**. Runs follow the **host PC’s local date, time and timezone**, with editable weekly settings. Original entry is Town Hall 2–4; Town Hall 5+ retains the paid Monster Locker fallback. Nine original Chaos research quests now grant ready weapons through the actual Factory stock. See [the 0.3.9 release](Docs/RELEASE_0_3_9.md), [implementation status](Docs/STATUS.md) and [validation](Docs/VALIDATION.md).

Retained package **0.3.8** adds **completed-building recycling** and **31 original Inferno quests**, continuing from the user-tested 0.3.7 source. Recycling includes cumulative upgrade refunds, building-specific restrictions and an explicit confirmation for lost queues, garrisons and uncollected resources. Inferno quests have their own progression, resource rewards, monster gifts and experience. See [the 0.3.8 release](Docs/RELEASE_0_3_8.md), [implementation status](Docs/STATUS.md) and [validation](Docs/VALIDATION.md).

To recycle, select a completed building in your own peaceful yard and choose **Recycle building**. Review the exact refund and contents before confirming. Existing trap recycling retains its separate action. After completing the Descent, enter your own Inferno yard to use its **Quests** panel; the surface quest list returns when you return home. Ordinary progressed rivals can collect their earned Inferno rewards through the same host rules.

Retained package **0.3.7** adds the post-Descent **Inferno neighbour map**: seven personal Moloch camps from twenty-one original layouts, raids between owned Inferno yards, native Map/List views and the active original abilities of **IC1–IC8**. It builds on the user-tested 0.3.6.1 compile correction. See [the 0.3.7 release](Docs/RELEASE_0_3_7.md), [implementation status](Docs/STATUS.md) and [validation](Docs/VALIDATION.md).

After unlocking your Inferno yard, open **Menu → Inferno Cavern → Open Inferno Map Room**, or use the bottom **Map Room** button while in Inferno. Select a camp or neighbour, then **Scout** or **Attack!**. Personal camps retain failed-raid damage, rebuild one hour after defeat and award no RP. Inferno PvP uses the account's trained Inferno army, independent yard shield and primary-account ranking. Source map/pin/portrait art, a bounded minimap, seven-row list pages and explicit protection confirmations are included.

Inferno combat now includes wall jumping, burrowing, resource hunters, Balthazar's monster hunting, Sabnox Magma projectiles and the original King Wormzer mode-dependent behavior. King Wormzer's pre-MR3 pulse stays disabled after the account enters Map Room 3, including while in Inferno. Ordinary progressed rivals use paid mixed armies and the same host rules; permanent beginner rivals remain excluded. See [map rules](Docs/INFERNO_MAP_SOURCE_AUDIT.md), [monster rules](Docs/INFERNO_MONSTER_SOURCE_AUDIT.md) and [presentation](Docs/INFERNO_FRONTIER_ART.md) for exact source behavior and native adaptations.

Retained **0.3.6** features include the Town Hall 5 Cavern route—five emergence stages and thirteen authored Descent camps—the separate Inferno economy, **Chaos Factory / Chaos Lab**, and four original tribe quests. Bone, Coal, Sulfur and Magma stay separate from surface resources; both yards share Shiny. Surface Chaos buildings are found under **Buildings → Buildings → page 2** after the Under Hall unlock. Their three weapons retain thirty research levels, paid production and a one-weapon stock limit. See [the retained release](Docs/RELEASE_0_3_6.md).

This is the **full source project and plugin**. Open **BackyardMonstersNXT.uproject** normally; the plugin automatically reads its bundled `SourceAssets` folder. Native host account `.sav` files, world/bot saves, the automatic **60 FPS** preset and compressed/delta networking remain. Portable checks and engine fixtures are supplied, but **UE5.8/Windows compilation, cooking, rendering and live multiplayer execution were not performed in the preparation environment**. This is an ongoing recreation, with remaining scope documented in [STATUS.md](Docs/STATUS.md).

Retained package **0.3.5** expands the original **General Store** with three protection purchases, four timed combat boosts and **Sharper Tools**, plus selected Monster Locker/Academy **SP1–SP4 speedups**. Purchases use host quotes and saved expiry times; the native UI uses original product artwork, yellow worker hats and bounded monster boost glows. Attacking while protected requires an explicit confirmation. Ordinary rivals can buy these products through the same paid rules; permanent beginner rivals remain excluded. See `Docs/RELEASE_0_3_5.md`, `Docs/STORE_WARFARE_SOURCE_AUDIT.md` and current `Docs/VALIDATION.md` for implemented scope and validation limits.

Retained package **0.3.4** adds visible **champion feeding, freezing, thawing and release journeys**. Food monsters walk to the Cage using original sprites; champions travel between the Cage, Chamber and Juicer, with original sacrifice/Juicer effects. Compact host notifications drive local animation; costs, army consumption and champion storage still commit once on the host. See `Docs/CHAMPION_LIFECYCLE_PRESENTATION.md`, `Docs/RELEASE_0_3_4.md` and current `Docs/VALIDATION.md` for implemented scope, source adaptations and validation limits.

The same update adds host-only account grants in **Menu → Server Admin**: `giveshiny`, `giveresource`, `giveresources`, `givemonster`, `givexp` and `giverp`. Type `help` for exact syntax and limits. See `Docs/HOST_ADMIN.md`.

Retained package **0.3.3** adds the normal **Champion Cage and Champion Chamber** loop for **Gorgo, Drull and Fomor**, with six evolution levels, source feeding and Shiny actions, healing, naming, frozen storage, invasion deployment, yard defense and progressed-rival use. Their original portraits and directional animations are included. Find both buildings under **Buildings → Defensive**; the Cage unlocks at **Town Hall 4**. See `Docs/CHAMPIONS.md`, `Docs/CHAMPIONS_SOURCE_AUDIT.md`, `Docs/RELEASE_0_3_3.md` and current `Docs/VALIDATION.md`.

**Korath and Krallen remain event-locked.** Their original definitions and artwork are retained, but their separate event and KOTH unlock dependencies remain outside the implemented champion flow. The Inferno foundation in 0.3.6 does not unlock them. Existing host administration, account `.sav`, separate world saves, 15% beginner rivals, compressed network updates and automatic 60 FPS defaults remain included.

Retained package **0.3.2** adds a built-in **World Server** admin console for the authenticated local host. Open **Menu → Server Admin** for the live online-player count/cap, separate rival-bot count, player roster, timestamped activity, moderation and hosting commands. The window uses the existing original artwork and native Slate UI. See `Docs/HOST_ADMIN.md`, `Docs/RELEASE_0_3_2.md` and current `Docs/VALIDATION.md`.

Permanent and timed account bans are saved immediately in the host's native account `.sav`. Existing account schema 1 loads automatically; new account commits use schema 2 to retain bans. Keep a stopped-host backup of the complete `Saved` folder when upgrading. Bots and yards retain their established persistence. The admin console is a local host feature; no admin command or activity stream is exposed through a remote RPC.

Retained package **0.3.1** adds the original **Railgun (118)** with all eight source levels, paid construction and upgrades, original acquisition and piercing-ground combat, separate aiming layers, compact local beam effects and ordinary-rival use. Find it under **Buildings → Defensive**, including while locked. Its first construction unlocks at **Town Hall 5**. See `Docs/RELEASE_0_3_1.md`, `Docs/RAILGUN_SOURCE_AUDIT.md` and `Docs/VALIDATION.md` for scope and executed checks.

The permanent 15% beginner-rival policy, native account saves, prior gameplay, compressed network updates and automatic 60 FPS preset remain included. All 6,564 prior source assets are retained unchanged; two additional Railgun base composites derive from the original layers so the directional turret can aim independently.

Retained package **0.3.0** adds the original **Booby Trap (24)** and **Heavy Trap (117)** as functional defensive buildings: source costs, limits and one-cell placement, concealed host-owned positions, source trigger/damage rules, single-use consumption, original destroyed artwork/scorch/sound and paid rival use. Find both under **Buildings → Defensive**, including while their Town Hall requirements are locked. See `Docs/RELEASE_0_3_0.md`, `Docs/TRAPS_SOURCE_AUDIT.md` and `Docs/VALIDATION.md` for exact scope and validation.

Booby Traps unlock at **Town Hall 2** and Heavy Traps at **Town Hall 4**. Triggered traps are consumed and must be built again. Repeated trap placement retains the selected type while workers and funds permit; unused completed traps can be recycled for a host-validated 50% resource refund, limited by storage. The 15% beginner-rival policy, existing quests/UI, account saves, compressed network updates and default 60 FPS preset remain included.

Retained package **0.2.9** reserves **15% of the configured active rival population** for permanent beginner opponents: starter buildings, no level progression, resource collection and paid level-one Pokey armies. The default 1,000-bot server therefore keeps 150 beginner rivals. **Rankings → Beginner rivals** finds them directly, with level and Town Hall information. Existing progressed servers convert only the selected bot cohort; active battles defer conversion. See `Docs/RELEASE_0_2_9.md`, `Docs/BEGINNER_RIVALS.md` and `Docs/VALIDATION.md` for precise behavior and checks.

The host's **Project Settings → Plugins → Backyard Monsters NXT → Rivals** exposes **Beginner Rival Percent**, default 15. The quota uses the active **Rival Bot Count**, rounds up to a whole rival and remains stable across restarts. The remaining bots retain normal progression. Rebuild the host and clients from this same version because the Rankings request now includes its selected filter.

Retained package **0.2.8** adds the original **Catapult (building 51)** with all four building levels, eleven original ammunition choices, native targeting controls, timed bombardment effects and the Catapult construction quest. It retains the user-tested 0.2.7.1 baseline. See `Docs/RELEASE_0_2_8.md`, `Docs/CATAPULT_SOURCE_AUDIT.md` and `Docs/VALIDATION.md` for exact scope and executed checks.

Find **Catapult** under **Buildings → Buildings → page 2**. It becomes buildable at **Town Hall 3 with Flinger 1**. Level 1 unlocks Twig Missiles, level 2 Pebble Bombs, and level 3 Putty Rage. During an invasion, select Catapult ammunition, allow its one-second arming delay, then click a valid target. Each resource family can be launched once per invasion. The host charges only a successful launch. Escape cancels targeting.


Retained package **0.2.7.1** fixes the reported UE 5.8.4 `AActor::Layers` compile conflict in the Monster Lab animation code. The full 0.2.7 feature set and original assets remain included. See `Docs/COMPILE_FIX_0_2_7_1.md` for the narrow change and focused validation.

Retained feature update **0.2.7** adds the original **Monster Lab (building 116)**: three building levels, thirty research ranks, ten combat powers, host-validated research and spending, native original-art UI, independent building animation layers and powered monster effects. The user confirmed 0.2.6 working. See `Docs/RELEASE_0_2_7.md`, `Docs/MONSTER_LAB.md` and current `Docs/VALIDATION.md` for implementation scope and executed checks.

Find Monster Lab under **Buildings → Buildings → page 2**. Its construction unlocks at Town Hall 5 with Monster Locker 3 and Monster Academy 2. It remains visible with its requirements before those prerequisites are met.

Retained package **0.2.6** restores visible **Logout/Stop Host** controls and adds an explicit **Exit Game** action. It also implements original **Production Overdrive**, **Repair All Buildings** instant purchases and a separate free **Start all repairs** action. Original artwork, host quotes, saved boost expiry, collector animation and territory income are integrated. The user confirmed the preceding 0.2.5 build working. See `Docs/RELEASE_0_2_6.md` and `Docs/VALIDATION.md` for scope and verification.

Extract into **BackyardMonstersNXT-v0.3.9.2** and open **BackyardMonstersNXT.uproject** normally. If moving an existing host's progress, stop the host and copy its complete **Saved** folder into the fresh project. Do not copy old compiled Binaries or Intermediate files. No setup script is required.

Retained **0.2.5** fixes sparse construction pages and implements all twelve original resource bundles and three Hatchery Overdrive tiers. Quests, the Yard Planner and prior compile corrections remain included.


Feature update **0.2.4** adds the original **Yard Planner** building and a native planning screen: original footprint icons, host-validated building moves, defense-range overlays, zoom, bounded panning and access to yard expansions. The user confirmed the preceding **0.2.3 Quests** build working. See `Docs/RELEASE_0_2_4.md`, `Docs/YARD_PLANNER.md`, `Docs/PLANNER_ART.md` and `Docs/VALIDATION.md` for the exact scope and verification limits.

The in-game Menu displays the compiled client and host versions.

Retained **0.2.3** adds **53 original Missions**, the native **Quests** HUD, source prerequisite/reward rules, server-owned claims, explicit partial monster-reward confirmation and rival participation. See `Docs/RELEASE_0_2_3.md` and `Docs/MISSIONS.md`.

Retained discovery correction **0.2.2.1** adds an executed construction-menu discovery check and compiled client/host version display. The full archive extracts into its own **BackyardMonstersNXT-v0.2.2.1** folder, without inherited compiled modules. Open the `.uproject` in that folder normally. Both Monster Juicer and Hatchery Control Center belong in **Buildings → Buildings**, including when prerequisites are locked. See `Docs/RELEASE_0_2_2_1.md` for the findings and upgrade details.

Feature update **0.2.2** adds the original **Hatchery Control Center**, **Monster Juicer** and **Zafreeti healer** to the playable systems. Shared training queues, arrival-based Goo returns, native management screens, original Juicer animation and allied healing are handled by the host. The preceding **0.2.1.1** build was confirmed playable online by the user; validation of this new source is recorded in `Docs/VALIDATION.md`. See `Docs/MONSTER_MANAGEMENT.md` and `Docs/ZAFREETI.md` for original rules, save compatibility and remaining differences.

The retained **0.2.1.1** graphics defaults automatically cap rendering at **60 FPS** in the menu and gameplay, with low shadows, global illumination, reflections and post-processing, and medium effects. No Blueprint setup or console commands are needed. Project Settings > Plugins > Backyard Monsters NXT > Graphics exposes the cap and automatic-preset switch. Texture detail, resolution and Custom Depth are retained. See `Docs/GRAPHICS_DEFAULTS.md`.

This archive contains a C++ plugin, its bundled original assets, and a ready host project. It is an initial native recreation of the base-building and invasion loop. **It is not a finished 100% recreation, a compiled game, or a production-certified MMO.** Unreal Engine is not available in the development environment used to prepare this archive, so its C++ engine build, generated levels and multiplayer behavior must be verified on UE 5.8 before use.

The retained **0.2.1** network update substantially reduces repeated yard, Map Room and ranking data using lossless compression and updates containing only changed values. Large transfers wait for acknowledgement between chunks, and each player has a bounded queue with recovery from a lost baseline. Normal yard and combat update rates are retained. See `Docs/NETWORK_BANDWIDTH.md` for measurements, settings and validation limits. **Rebuild the host and every client from the same current version.** Existing host saves keep their current formats.

The retained **0.2.0.2** update fixes the Windows game-target compilation failure during packaging. The sprite atlas readiness check now calls the editor-only `IsDefaultTexture()` API only under `WITH_EDITOR`; the existing editor retry behavior is retained. The full project, plugin and original assets are included. See `Docs/PACKAGING_FIX_0_2_0_2.md`. Open `BackyardMonstersNXT.uproject` normally and use Unreal Editor's Windows packaging controls.

The retained **0.2.0.1** update fixes the compile errors reported in `Log(10).txt`: explicit UE 5.8 JSON key conversions, the math header for the map tests, and the renderer/focus Slate API calls. Gameplay, UI layout and all original assets are retained. See `Docs/COMPILE_FIX_0_2_0_1.md` for the changes and validation limits. Open `BackyardMonstersNXT.uproject` normally.

The retained **0.2.0** update adds the original Map Room 3 world, native visual scouting and territory commands, source defensive layouts, resource outposts, strongholds and fortifications. Rivals use the same host map rules. Bot yard layouts vary by identity and residents are tied to the displayed yard's roster. See `Docs/MAP_ROOM.md` for source rules, explicit NXT adaptations and remaining differences. The user confirmed the preceding **0.1.9.1** build worked well after testing; this new update still requires its own UE 5.8 build and playtest.

The retained **0.1.9** update adds source-based workers, mushroom clearing and regrowth, host-owned Shiny, the General Store, decorations, and paid yard expansions with a visible boundary. See `Docs/WORKERS_AND_SHINY.md` for exact source rules, migration behaviour and remaining differences.

The retained **0.1.8.1** update corrects shared native UI sizing: original image dimensions are read from the source manifest, short labels do not auto-wrap, prose uses explicit widths, and the login form keeps actions within its frame. See `Docs/UI_LAYOUT_FIX.md` for the reported issue and validation limits.

The **0.1.8** update adds the ordinary overworld **Monster Bunker**: its original two-column transfer screen, Putty fees and capacity rules, a saved garrison, released defensive monsters, attacks and retaliation, original door frames and sound, and bot use through the same host commands. Released defenders have separate inventory and battle state from the attacking army. See `Docs/MONSTER_BUNKER.md` for original source references, the specific game-mode branch and remaining differences.

The **0.1.7** experience and building lifecycle changes remain included: original player experience and the native level-star/progress bar, independent construction/upgrade and repair states, retained work after damage, original upgrade destruction setbacks, and cancellation with host-checked refunds. Completed building levels remain valid for prerequisites during damage and upgrades. The original Locker/Academy shortcut access rules are preserved. See `Docs/PLAYER_EXPERIENCE.md` and `Docs/BUILDING_LIFECYCLE.md`.

The **0.1.6** activity animations and gameplay changes remain included: 28 atlases cover 62 building levels, production is discrete and health-dependent, repairs restore health gradually, and each Hatchery has its own active creature and waiting groups. Combat includes Eye-Ra's original radial suicide blast, strict preferred-target categories and health-scaled tower damage. See `Docs/BUILDING_ANIMATION.md`, `Docs/RESOURCE_PRODUCTION.md`, `Docs/HATCHERY_PRODUCTION.md` and `Docs/COMBAT_PARITY.md`.

The 0.1.5 wandering-sprite fix is retained: original-image dimensions, safe frame edges and retryable texture readiness prevent invalid atlas sampling. See `Docs/SPRITE_ATLAS_FIX.md`. All previously bundled original source assets are retained.

Source preview **0.1.3** adds varied roaming yard residents, closer combat approach, state-driven animation and effects, and a clearer deployment marker. See `Docs/COMBAT_AND_YARD.md` for the implemented behavior and source-frame limitations.

The original source was audited instead of treating texture import as a complete port. See `Docs/STATUS.md` for exactly what is implemented and still missing, and `Docs/ORIGINAL_GAME_AUDIT.md` for the source comparison and acceptance plan.

## First run on Windows x64

1. Extract the entire `BackyardMonstersNXT-v0.3.9.2` folder to a writable location, for example `C:\Games\BackyardMonstersNXT-v0.3.9.2`. Keep `Plugins\BackyardMMO\SourceAssets` in place.
2. Install Unreal Engine **5.8** and its supported Visual Studio C++ toolchain/Windows SDK.
3. Open **`BackyardMonstersNXT.uproject`** normally and accept Unreal's module rebuild prompt if it appears.
4. Once the editor opens, the plugin automatically prepares missing assets, materials and maps from its bundled `SourceAssets` folder. Updated bundled asset/catalog revisions also trigger import automatically. Wait for setup to finish. The toolbar's **Set Up Everything** action can also run this inside the editor.
5. In Unreal, choose **Project Settings → Plugins → Backyard Monsters NXT** to set the host address, port and game rules. Use **Standalone Game** from the Play dropdown for the first test. Tick **Create a new account on this host**, enter a username/password and choose **Host & Play**.

The editor toolbar contains **Backyard Monsters NXT → Setup All, Import / Refresh Assets, Generate Maps, Validate Setup**. These use the fixed plugin `SourceAssets` folder; there is no asset directory picker. Existing maps and the generated material are preserved. Incremental importing resumes without reimporting unchanged files. After all imports finish, a separate **Finalizing color texture defaults** pass checks every source texture, including cached imports, applies **Default** compression with **sRGB enabled**, and saves corrected assets. Source transparency, sprite edge clamping and terrain wrapping are preserved. The final setup report lists how many textures were verified and corrected. Unreal may still display normal-map detection notices during import; these precede the final pass and are not its result.

If compilation fails before the editor opens, Unreal Build Tool records the error in `%LOCALAPPDATA%\UnrealBuildTool\Log.txt`.

## Build the shared game package

After setup completes, package the project using Unreal Editor's normal Windows packaging controls. The bundled command scripts remain optional convenience tools.

Distribute the **whole Windows output folder** to every player. The same executable has both **Host & Play** and **Join Server**. Never include an existing host's `Saved` folder in the distributed package.

Players join the host IP/DNS name shown in the menu. The configurable game port defaults to UDP 7777. For a remote internet connection, that port must be reachable on the host; this project does not provide a relay or automatic router traversal. Using the host's LAN IP works for machines on the same reachable LAN. A client on another computer must not use `127.0.0.1`, which points to itself.

Login and account creation use the normal Unreal client/server connection to the selected host. The same game package can host and play or join another host. Accounts belong to the host that created them; hosting on another computer does not copy an account or its progress.

## Controls and gameplay

- **WASD / arrows:** pan. **Mouse wheel:** zoom. **Right or middle drag:** pan. **Home:** center the yard.
- **Left click:** select a structure or confirm placement. **Escape:** cancel the active placement/deploy tool.
- **Selected building:** collect accumulated resources, upgrade, repair, move, or cancel its current construction/upgrade with confirmation. Damaged work retains its countdown while repair restores health; the panel shows both states and the host-approved refund. Construction and upgrade speedups offer the original free finish at five minutes or less, one/two-hour reductions and quoted Finish Now action.
- **Buildings:** choose a supported structure, then place its complete footprint inside the yard. Costs, prerequisites, counts and construction times are checked by the host.
- **Workers:** one worker starts free. Timed construction, upgrades and mushroom picking reserve an available worker; repairs do not. Click a worker icon to focus the camera. Buy up to four additional workers in the General Store.
- **Mushrooms:** select one in your yard or its surrounding terrain and choose Pick. A worker travels to it and clears it; the host awards any Shiny once. Mushrooms grow back over time.
- **General Store:** construct the original building, then select it or use the Shiny control. Buy extra workers, More Yardage, Improved packing skills and 10%/50%/Fill bundles for all four resources using earned Shiny. New consumable purchases show a confirmation with the host quote. Decorations retain their own catalogue.
- **Hatchery Overdrive:** choose Speed Ups → Boosts & Repairs in the store or its shortcut in the Hatchery/Control Center. The original 4×, 6× and 10× tiers cost 30, 50 and 100 Shiny for one hour. The highest active tier applies; timers continue while offline or production is paused. Active speed and remaining time appear beside the queues.
- **Production Overdrive:** under the same Boosts & Repairs page, spend 200 Shiny for twelve hours of double collector batches and empire resource income. Collector capacity and batch timing remain unchanged; original production animation advances faster. Collector details and the store show the active boost clock.
- **Yard repair:** Start all repairs begins normal gradual repairs for free. Repair All Buildings offers a separate instant host quote based on the original active-repair rules; it restores damaged health without completing construction or upgrades. A completed damaged General Store can still use this repair action.
- **Inferno Cavern:** open it from Menu or select the Cavern in your surface yard. Town Hall 5 unlocks the five emergence stages, separated by at least twelve hours. Acknowledge the warning when ready to defend. Scout and invade the thirteen Descent camps in order; destroy the actual Under Hall to advance. The final victory creates the original starter Inferno yard. Enter and return through the same panel.
- **Inferno neighbour map:** after the Descent unlock, choose **Open Inferno Map Room** in the Cavern panel or **Map Room** while viewing Inferno. Map/List views expose seven personal Moloch camps and eligible player/bot neighbours. Scout before invading. Destroy a wild camp's Under Hall to earn its one-hour rebuild; failed damage and earned loot remain, with no wild-camp RP. PvP uses independent Inferno shields and the account's main RP. This is not a capture/outpost map.
- **Inferno monster combat:** IC1–IC8 use the active source abilities, including wall jumps, burrow visibility, resource-hunting loot, monster hunting and actual Magma projectiles. King Wormzer's pulse follows the account's captured MR3 mode; visiting Inferno does not reset it. See `Docs/INFERNO_MONSTER_SOURCE_AUDIT.md` for exact rules and differences.
- **Inferno economy:** construct and upgrade the original supported Inferno buildings, collect their own resources, and unlock/research/train IC1–IC8 through the Inferno monster buildings. The yard has its own army, storage, packing and one worker. Its Store offers original Inferno bundles, Incubator Overdrive, packing, expansions, repairs and supported protection/tower boosts using shared Shiny. It requires no surface General Store building.
- **Chaos Factory / Lab:** both are surface buildings paid from Inferno resources. Choose a weapon in the two-tab native panel, review research or production, then confirm timed work, missing-resource purchase or instant completion. Factory and Lab jobs are independent; only one completed weapon can be stocked. Job cancellation shows capped material refunds and any storage loss.
- **Chaos deployment:** during a surface invasion, choose the stocked weapon. Place Marilyn Monstroe on clear ground or Candy Jars over eligible towers; Loot-O-Tron targets a surviving Town Hall or Resource Outpost automatically. Only a valid host-authorized launch consumes the stock, with one Chaos weapon per invasion and the existing explicit shield-loss consent.
- **Tribe quests:** open Junior Destroyer, Novice Destroyer, Savage Destroyer or Dread Destroyer in Quests, then choose Find tribe on map. Scout/attack uses the existing Map Room rules. Destroying the camp Town Hall completes the quest; the separate 90% outpost-destruction rule still applies.
- **Menu:** Logout/Stop Host and Exit Game stay outside the scrolling help area. Exit follows normal Unreal shutdown. With host saving enabled, a failed save leaves the game open and shows the error in the menu.
- **Yard border:** the white outline marks the usable yard. More Yardage expands it; terrain continues beyond it.
- **Monsters → Hatchery:** select a Hatchery and monster, then queue within its waiting-group capacity and available Goo. Each Hatchery works independently. Waiting orders do not reserve housing; a completed creature waits for space. The screen shows active/waiting groups, pause reasons and one-creature cancellation.
- **Hatchery Control Center:** build the original central controller to manage seven ordered groups of up to twenty monsters each. Idle Hatcheries pull from its shared queue. The native screen shows individual Hatchery progress, cancellation/refunds and a server-priced Finish Now confirmation for monsters that fit Housing.
- **Monster Juicer:** build and upgrade the original Juicer to reclaim 60%, 80% or 100% of researched Goo cost from selected ready monsters. Units walk or fly to the machine; Goo arrives only when they do, within available storage. Pending trips survive host saves. Bunker stock uses its separate confirmed Juicer action.
- **Zafreeti:** unlock, research, hatch and deploy the original flying healer. It follows eligible allies, sends healing projectiles to injured monsters and withdraws when it cannot help; it does not attack buildings or heal other healers.
- **Monsters → Locker:** unlock new species using the original Putty cost, Locker requirement and timer. Pokey starts unlocked.
- **Monsters → Academy:** research unlocked species using Putty. Each completed Academy has its own research slot; the Academy level gates the next monster level. Inspect before/after stats and cancel active work for a refund within available storage.
- **Monster Lab:** select the completed Lab or use Monsters → Lab. Review original power levels, training/Lab requirements and host Putty/time quotes. Start timed research, buy the next power instantly with Shiny, finish an active job, or cancel with a displayed refund and overflow loss. Eligible Bunker defenders and rival bots use their own research too.
- **Monster Bunker:** construct it from Buildings after reaching its source prerequisites, then select it in your own yard. Choose ready monsters in the Housing column and transfer the selection with Putty. They become defensive garrison units and leave your attacking army. Removing a stored monster permanently dismisses it; it does not return to Housing or refund resources.
- **Map Room:** after the original progression requirements, explore the visual hex world, scout backyards and defensive sites, bookmark destinations and confirm host-priced attacks. Capture resource outposts, strongholds and fortifications at 90% health-weighted damage. Inspect owned territory through its paged list.
- **Rankings:** browse the combined player/bot RP ladder. MR3 participants use the same map attack rules when attacking from a scouted yard. Deploy troops along the yard boundary; return home or retreat through the UI.

Pre-MR3 backyard battles retain the existing Town Hall/half-building objective. MR3 battles use the original 90% health-weighted damage objective. Main backyards never transfer ownership; territory types have their own capture or regeneration outcome. These additions do not complete every original monster ability or game mode; see `Docs/MAP_ROOM.md` and the source audit.

The level star and progress bar use the original active client's complete threshold table. Player points combine earned action experience with retained completed-yard value. Construction, upgrades, accepted collector transfers and credited invasion loot award their source-derived amounts. Player level is separate from Town Hall level, monster levels and the requested RP ladder.

## Default host rules

| Setting | Default |
| --- | --- |
| Online player limit, including the host | 100 |
| Persistent rival bots | 1,000 |
| Visible trained yard residents | Up to 50, varied across ready species |
| Starting Shiny | 1,500, matching the supplied source configuration |
| Workers | 1 free; up to 4 extra hires with Shiny |
| Base yard | 50 × 40 cells; 6 More Yardage purchases |
| Mushroom regrowth | One per 4 hours 48 minutes, up to 10 regrown mushrooms |
| Active battle snapshot interval | 0.2 seconds |
| Gameplay autosave | 3,600 seconds |
| Main-backyard post-invasion shield | 3,600 seconds; MR3 territories use their source no-shield rule |
| Starting ranking points | 0 |
| Winner RP / loser RP | +25 / −15 |
| Negative RP | Allowed; optional clamp setting |
| Battle time limit | 300 seconds |
| Concurrent battle limit | 32 |
| Troops per battle limit | 200 |
| Loot fraction on an invasion win | 10% |

Project Settings also exposes bot scheduling, resource starts/storage, yard size, camera width, construction/training time, monster unlock/research time, production, damage, movement, audio and request limits. `MonsterProgressionTimeMultiplier` defaults to 1, preserving the source unlock/research durations. Original item-specific progression is preserved in the local data catalog; not every original system is executable yet. Settings affect the host's rules; remote clients cannot replace them.

Bots are persistent simulated rivals, not 1,000 constantly spawned visible actors. Their yards are displayed when inspected or invaded. Bounded scheduling lets them collect, unlock/research monsters, train, build, upgrade, repair and attack through the same command validation as players. They currently use a basic policy with armies chosen from the supported monster types; this is not human-equivalent strategic AI. Lowering the active-rival setting preserves extra saved rivals as dormant yards rather than deleting progress.

## Host-only saves

Account records use Unreal's native `USaveGame` serialization in `Saved\SaveGames\BackyardMonstersNXT_Accounts.sav`, written only by the host. Passwords are stored as salted verifiers. Bot and world simulation retain their existing host-only `Saved\BackyardMMO` persistence. Clients receive sanitized views. Logout removes the session and leaves the yard in host memory. Hourly autosaves persist gameplay progress. Account creation commits immediately, and orderly host shutdown also saves by default.

This update retains simulation schema 5 and reads schemas 1–4, preserving existing armies, paid training and battles. Optional Inferno map fields retain sparse personal-camp damage/generations, neighbour links and history, and active raids without adding another account or ladder entry. Optional Inferno and Chaos extensions store each owned Inferno yard, progression, independent wallets/armies, paid weapon jobs, stock and active effect state inside the existing host world save. Account identity, Shiny and RP remain attached to the primary account; creating an Inferno yard does not create another account or rival. Existing saves receive no free Inferno unlock, weapon research or stock. An optional versioned world-map extension records home positions, participation, territory ownership, modified site state, bookmarks and resource timing; original world geometry remains in bundled content. Versioned economy and worker extensions retain Shiny, purchases, mushrooms and paid assignments. Older yards receive their initial Shiny and mushrooms once when the extension is first introduced. Existing simultaneous paid building jobs retain their workers, including temporary legacy assignments that retire when finished; no paid job is discarded to enforce the new worker limit. Bunker garrisons, active defenders and door/release progress are saved independently of attacking troops. Construction/upgrade work and repair remain independent. Worlds from before experience tracking derive their known completed-yard value and start earned experience at zero; unverifiable historical action rewards are not invented. Oversized legacy queues drain without truncation; their original batch deadlines are preserved. Existing owned, queued or deployed monster species retain level-one access during migration; new yards follow the original Pokey-only starting unlock. Unlocks, researched levels and active jobs are saved with the next world snapshot. See `Docs/MONSTER_PROGRESSION.md` for the implemented rules and remaining source differences.

A process crash before the next successful save can lose unsaved progress. A previous committed snapshot is retained for recovery; corrupt saves are refused instead of silently reset. See `Docs/SERVER_SECURITY_AND_SAVES.md` for file names and recovery.

## Flat 2D presentation

The grass terrain uses the original ordered, noise-blended texture recipe and repeats at source-pixel scale, with continuous ground beyond the yard. Viewport-aware pan and zoom limits keep the terrain border offscreen, including after window resizing. Original logical yard coordinates are projected into the source 2:1 isometric layout on horizontal XY planes under a straight-down orthographic camera. Pointer picking uses the inverse projection; placement shows the selected building and its diamond footprint. The terrain and sprite materials are unlit: image colors are emitted directly and do not require scene lights. The game camera uses fixed exposure without physical-camera darkening, and an explicit clip range covering the board. Building activity atlases retain original layers, pivots, cadence and pause behavior, with translucent soft shadows and explicit depth ordering; monster atlas columns select facing and only recognized animation rows are cycled. Direction-only species receive modest NXT attack motion from the original pose, timed by server attack events; no unavailable original frames are claimed. Invasions show source-derived tower frames, projectiles and hit/death presentation. Peaceful yards show a bounded, varied sample of ready monsters roaming around buildings. The imported art is stored under `/BackyardMMO/Art` and read from plugin content. Opening a generated map displays a transient terrain preview before Play; player buildings and monsters appear from the host snapshot during play. Fresh maps store a downward editor view centered over the terrain.

Unreal textures themselves have no **Render CustomDepth** property. Every generated board sprite/terrain primitive has `SetRenderCustomDepth(true)`, and setup enables the project's custom-depth stencil pass. This is the applicable Unreal implementation of the requested custom-depth setting.

## Validation commands

- `Run-Unreal-Tests.cmd`: builds, runs setup and executes the included native `BackyardMMO` automation tests. This must be run on the target engine; it has not been run here.
- `python Tools/validate_source.py`: offline project/catalog/asset checks; Python standard library only.
- `python Tools/test_asset_pipeline.py`: source artwork, atlas, provenance and data integrity tests; requires Pillow.
- `python Tools/test_experience_pipeline.py`: complete original XP table, compiled constants and exact source-reference hashes; Python standard library only.
- `python Tools/test_bunker_source.py`: ordinary Bunker runtime overrides, transfer rules and exact source-reference hashes; Python standard library only.
- `python Tools/test_ui_layout_assets.py`: original UI image dimensions, hashes, resource bars and manifest importability; Python standard library only.
- `python Tools/test_maproom_source.py`, `test_maproom_art.py`, `test_maproom_monsters.py` and `test_maproom_world.py`: original map rules, artwork, active monster values, deterministic world and provenance checks.
- `python Tools/OfflineValidation/run.py`: optional developer checks that compile the current simulation and execute native runtime test bodies through test-only adapters; requires Python and a C++17 compiler. This is not an Unreal build and is never required for normal project opening.

The offline source and asset tests are not substitutes for Unreal compilation, visual inspection, two-machine playtesting or a 100-player load test. Current evidence and remaining gates are recorded in `Docs/VALIDATION.md`.

## Use the plugin in another project

Copy `Plugins\BackyardMMO` intact into a **UE 5.8 C++ project**, regenerate/build its project files, then run the toolbar's **Setup All**. Setup assigns this plugin's game instance and default maps to make it the complete game flow. Use the included host project for the least integration work.

Original notices are preserved under `Plugins\BackyardMMO\Content\Data\Original`. See `Docs/ASSET_PIPELINE.md` and the original-source audit for provenance and the source archive's conflicting license labels.
