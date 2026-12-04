# Backyard Monsters NXT — Cumulative Changelog

**Updates after the automatic 60 FPS release: v0.2.2 through v0.3.9**

This changelog covers all 22 documented releases and hotfixes following **v0.2.1.1**, the automatic 60 FPS and optimized graphics update. The compressed/delta networking update was v0.2.1. Those performance improvements remain included throughout the releases below.

Backyard Monsters NXT remains an ongoing Unreal Engine 5.8 recreation using the supplied original game assets and source rules. The current version is **v0.3.9**.

## Major additions since the performance update

- Expanded yard management with the **Hatchery Control Center, Monster Juicer and Yard Planner**.
- Functional **Zafreeti and Vorg healers**, with original progression and host-controlled healing behavior.
- **98 supported original quests** in the current release: **67 surface quests and 31 Inferno quests**.
- **Monster Lab powers**, Catapult warfare, defensive traps and the eight-level Railgun.
- A permanent **beginner-rival cohort**, keeping starter opponents available on progressed servers.
- A built-in **host-only World Server administration window**, live player counter, moderation tools and account grants.
- **Gorgo, Drull and Fomor champions**, including feeding, evolution, combat, freezing and original-asset lifecycle presentation.
- Expanded **General Store purchases, protection, boosts, research speedups, repairs and building recycling**.
- The **Inferno unlock campaign, owned Inferno yards and economy, neighbour map, PvP and original monster abilities**.
- Functional **Chaos Factory/Lab systems**, all three Chaos weapons and their research-reward quests.
- **Creature Carnage**, the first implemented calendar event, scheduled using the host PC’s local date and time.

## Version-by-version changes

### v0.2.2 — Monster management and Zafreeti healing

- Added the original **Hatchery Control Center**, with seven FIFO groups of up to 20 monsters, automatic dispatch to idle Hatcheries, live production progress, cancellation/refunds and Shiny Finish Now for output that fits Housing.
- Added the three-level **Monster Juicer**, returning 60%, 80% or 100% of the researched Goo value. Selected monsters travel to the machine, and Goo is credited on arrival. Pending journeys survive saves; Bunker stock uses a separate confirmed action.
- Implemented **Zafreeti** as a flying healer through normal Locker unlocks and Academy research, including injured-ally selection, pursuit, healing projectiles, health limits and withdrawal.
- Added native management screens with original artwork, queue and army information, current prices, confirmations and host rejection messages.
- Added original Juicer animation, sound and giblets, plus Zafreeti directional sprites, hover, shadow and healing presentation.

### v0.2.2.1 — Construction discovery and visible build versions

- Added the compiled **client version** to the sign-in screen and **client/host versions** to the in-game menu, making the running build identifiable independently of plugin metadata.
- Changed full-source deliveries to distinct versioned folders without old compiled `Binaries` or `Intermediate` files.
- Verified the complete ten-card Buildings category through the actual host snapshot, client enrichment and construction-menu path, including Monster Juicer and the locked Hatchery Control Center.
- Added construction discovery and native screen regression coverage for both buildings, which first shipped in v0.2.2.

### v0.2.3 — Original quests and native Quests HUD

- Added **53 original missions**: 35 resource-reward missions, 14 monster-reward missions and four Juicer milestones.
- Added the native **Quests HUD** with original frames/artwork, ready quests first, a five-row list, scrolling, minimize/expand controls and quest details.
- Added progress tracking for completed buildings, mushroom clearing, collector records, monster unlocks and completed Juicer conversions.
- Added persistent ready states, claimed-prerequisite chains and host-owned, once-only reward collection.
- Implemented original resource rewards and nominal XP, including the quest exception allowing resources above ordinary Silo capacity. Quests do not award RP.
- Added explicit Housing-capacity and partial-monster-reward confirmation. Gifted locked monsters can be used without granting their normal research or Locker unlock.
- Added eligible rival-bot quest claims. Static descriptions and artwork load locally; private progress uses the existing compressed network stream.

### v0.2.4 — Yard Planner

- Added the original **Yard Planner**, requiring Town Hall 3, costing 250,000 Twigs and 250,000 Pebbles, with a default 12-hour build time and one-per-yard limit.
- Added the original default planner workflow: building footprint symbols, wall-level artwork, pick-up and placement previews, cancellation, tower-range overlays, building information and an Expand Yard shortcut.
- Added three original zoom steps and bounded panning.
- Moves validate ownership, available space, building condition, work and battle state. Stale previews cannot overwrite newer accepted moves; layouts persist in the host save.
- Expanded the general Buildings category to 11 cards across two pages. Rivals can construct the Planner through normal rules.
- Retained NXT’s established placement grid. This implements the original default planner, not the later layout-loadout system.

### v0.2.4.1 — Editor linking correction

- Fixed the reported UE5.8.4 editor link errors for mouse and Escape input by adding the editor module’s direct `InputCore` dependency.
- Strengthened module-dependency checks without removing tests or changing gameplay, assets or saves.

### v0.2.5 — Store expansion, Hatchery Overdrive and page-two UI repair

- Fixed stretched construction cards on sparse pages. Every page now reserves the same **five-column, two-row grid**, and individual images retain their proportions.
- Added all **12 original surface resource offers**: 10%, 50% and Fill purchases for Twigs, Pebbles, Putty and Goo.
- Added authoritative purchase quotes, Shiny/quantity confirmation, storage checks, original rounding/XP and protection against stale or repeated purchases.
- Added three **one-hour Hatchery Overdrive** stages: **4× for 30 Shiny, 6× for 50 Shiny and 10× for 100 Shiny**.
- Added Store and Hatchery/HCC shortcuts, active boost indicators and remaining timers. Only the strongest active stage applies; different stages retain their own expiry times.
- Training pauses for damage or full Housing while boost timers continue counting down. Expiry and offline catch-up persist across restarts. Ordinary rivals can buy boosts through the same paid rules with a reserved Shiny budget.

### v0.2.6 — Exit controls, Production Overdrive and yard repairs

- Fixed clipped in-game menu controls. Help text scrolls separately while Return to yard, General Store, Stop Host/Log out and **Exit Game** remain accessible.
- Kept local leave/exit controls available while network commands are pending.
- Added normal Unreal quitting with configured host-save handling. If the save fails, the host stays running and can retry; a remote client cannot shut down another player’s server.
- Added **Production Overdrive**: **200 Shiny for 12 hours**, doubling completed collector-batch output, empire resource income and collector animation advance.
- Added saved host-side boost expiry, active status and duplicate-purchase protection.
- Added **Start all repairs (free)** and confirmed **Repair All Buildings** instant repair using the original active-repair pricing rules.
- Repairs preserve paid building work, workers and training queues. They do not finish upgrades or award construction XP. A completed damaged/destroyed Store retains the original instant-repair access exception.

### v0.2.7 — Monster Lab and combat powers

- Added the three-level **Monster Lab**, visible while locked and requiring Town Hall 5, Monster Locker 3 and Monster Academy 2.
- Added its original-art research screen and **30 research ranks across ten powers**.
- Each power rank requires the corresponding Lab level and an unlocked monster trained at least one level higher. Lab building upgrades wait until active research finishes or is cancelled.
- Added timed Putty research, quoted Shiny instant research/Finish Now and cancellation with refund/overflow confirmation.
- Research persists through damage, invasions and downtime without occupying a construction worker or awarding construction XP.

| Monster | Lab power |
| --- | --- |
| Bolt | Teleportation |
| Fink | Claws |
| Bandito | Whirlwind |
| Fang | Venom |
| Eye-Ra | Airburst |
| Brain | Invisibility |
| Project X | Acid Spores |
| Wormzer | Splash Damage |
| Teratorn | Ricochet |
| D.A.V.E. | Rockets |

- Applied powers to actual combat, including eligible Bunker defenders using their owner’s research and rivals using paid research progression.
- Added durable projectiles, poison, visibility and captured damage across reloads. Corrected stale-coordinate Eye-Ra splash and obsolete projectiles targeting defenders that had returned to Bunkers.
- Added independently animated original Lab layers and available source effects for powered monsters.

### v0.2.7.1 — Lab animation compile correction

- Fixed the UE5.8.4 compile error caused by a Lab animation local variable conflicting with an inherited actor member.
- Preserved the animation logic and all existing features/assets, and strengthened the relevant compiler regression.

### v0.2.8 — Catapult warfare

- Added the **Catapult**, requiring Town Hall 3 and Flinger 1, with all **four original building levels**.
- Added all **11 original ammunition choices**: three Twig Missiles, four Pebble Bombs and four Putty Rage sizes, with original resource costs and level gates.
- Added an original-art ammunition panel, one-second preparation, readable targeting ellipse, precise ground targeting and cancellation without payment.
- Enforced **one launch per ammunition family per invasion** through the host’s payment, ownership and targeting checks.
- Implemented Twig/Pebble building bombardment and Putty movement/attack boosts with **20%, 40%, 70% or 90% incoming-damage reduction** for the corresponding source durations.
- Added original falling sprites, impacts and sounds reconstructed locally from compact launch data, including a correction to the Putty sprite-sheet row stride.
- Saved ammunition consumption, pending impacts and active effects so resumed battles do not charge or apply completed impacts twice.
- Added paid rival Catapult construction, upgrades and use.
- Enabled **Build a Catapult**, with its original 20,000-Twig reward, bringing the supported quest count to **54**.

### v0.2.9 — Permanent beginner rivals

- Added a configurable **15% beginner-rival cohort**: 150 starter opponents with the default 1,000 active bots. The quota rounds up for smaller nonzero populations.
- Beginner rivals gather resources, repair their yards and train/attack with **level-one Pokeys**, without advancing into higher-level buildings, armies or territory systems.
- Added **Rankings → Beginner rivals**, with scouting, Town Hall/player levels and retained global RP positions.
- Added stable selection and migration for progressed servers. Only selected rivals are normalized; their identities, RP, wins/losses, Shiny and protection are retained. Relevant active battles defer conversion.
- Preserved normalized starter damage, resources, repairs and paid training queues across restarts. Other rivals continue progressing normally.
- Exposed the percentage in Project Settings; zero disables the special cohort. This is an NXT feature intended to keep new-player opponents available.

### v0.3.0 — Booby Traps and Heavy Traps

- Added **Booby Trap** at Town Hall 2 and **Heavy Trap** at Town Hall 4, under Buildings → Defensive, with original costs, limits and construction timing.
- Implemented concealed locations, original trigger timing, blast falloff, heavy-species targeting and single-use consumption. Heavy Trap blasts can also damage nearby air units at half strength.
- Traps do not block movement or act as ordinary attack targets; unused enemy traps remain hidden from visitors/invaders.
- Added repeated placement, worker/fund/quantity handling and reliable Escape/Home cancellation.
- Added **Recycle trap** for completed unused traps, with a confirmed 50% resource refund and storage-overflow handling. Spent traps cannot be refunded.
- Added original destruction/scorch art and sound, saved detonation state and consumed-site records preventing spent traps from reappearing after reload.
- Ordinary rivals can build and replace traps; beginner rivals retain their restrictions.

### v0.3.1 — Railgun and captured-site repair fixes

- Added the original **Railgun** under Buildings → Defensive, with **eight levels** and Town Hall 5 access. Town Hall 5 allows two; Town Hall 6+ allows three.
- Integrated original costs, work times, workers, repairs, movement, cancellation and experience.
- Added host-controlled acquisition, aiming, arming and firing, with the source’s finite piercing beam and separate acquisition range.
- Applied original ground-target rules, health-scaled damage, supported Stronghold bonuses and Putty armor.
- Added original directional aiming layers, beam particles, trail and sound using compact firing events.
- Added paid rival construction/upgrades while retaining beginner restrictions.
- Fixed inactive captured Map Room sites to settle elapsed repair time when viewed, including after restart, without granting extra repairs during active raids.

### v0.3.2 — Built-in World Server administration

- Added **Menu → Server Admin**, available only to the authenticated local hosting player, using the original frame and button artwork.
- Added a **live human player counter/cap**, separate bot count, online roster, connection durations, uptime, account count, autosave status and login status.
- Added player/server/bot activity for connections, accepted actions, building/research/hatching completions, invasions, results, saves and moderation.
- Added filters, pause/follow/clear controls, command history and shortcuts. Pausing the activity feed does not pause the world, roster or player counter.
- Preserved command text during game updates and blocked accidental camera movement or placement while typing.
- Added account lookup, kick, permanent/timed bans, unban, announcements, manual saves, remote-login lock/unlock and save-before-shutdown.
- Persisted ban changes immediately in native account `.sav` records, with rollback if saving fails. Older account records remain readable.
- Kept admin access checked on the host and admin data out of ordinary remote-player snapshots. Bot-only activity is aggregated to limit feed flooding.

Core commands: `help`, `status`, `players`, `accounts`, `account`, `bans`, `kick`, `ban`, `tempban`, `unban`, `save`, `announce`, `lock`, `unlock` and `shutdown confirm`.

### v0.3.3 — Gorgo, Drull and Fomor champions

- Added functional **Champion Cage** and **Champion Chamber** under Buildings → Defensive, starting at Town Hall 4; the Chamber also requires a completed Cage.
- Added **Gorgo, Drull and Fomor**, each with **six evolution stages**, original stats, diets, portraits and directional artwork.
- Added one active champion, frozen storage, naming, feeding, evolution, healing, freezing/thawing and permanent Juicer release.
- Implemented feeding deadlines, starvation, level-six food bonuses and confirmed Shiny actions. Feeding uses actual trained monsters; champion health, injury and progression persist on the host.
- Added individual invasion deployment/withdrawal and home-yard defense without duplication or same-battle redeployment.
- Implemented Gorgo/Drull melee combat and Fomor’s projectile, ally buff and flight from level 3.
- Added champion movement inside the Cage, separate from the 50 ordinary yard-resident slots.
- Added paid champion progression and deployment for advanced rivals. Beginner rivals remain excluded.

### v0.3.4 — Champion lifecycle animations and host grants

- Added visible food-monster journeys and the original sacrifice effect when feeding a champion.
- Added Cage-to-Chamber travel when freezing, Chamber-to-Cage travel when thawing and travel/blending effects when releasing a champion through the Juicer.
- Kept these animations local, driven by compact successful-action notifications. Reconnects do not replay old ceremonies; the host commits costs and state once.
- Added six host-only grant commands for exact online or offline account names:

```text
giveshiny PlayerName 500
giveresource PlayerName twigs 1000
giveresources PlayerName 500
givemonster PlayerName C1 5
givexp PlayerName 100
giverp PlayerName 25
```

- `giveresources` grants the amount to **each** of the four surface resource banks.
- Added amount, storage, Housing and unlock checks, immediate save commits, rollback on save failure and activity logging. Grants do not create monster unlocks/research or become remote-player commands.

### v0.3.5 — Store warfare, research speedups and worker hats

Added these original General Store products:

| Product | Shiny | Duration | Effect |
| --- | ---: | --- | --- |
| Daily Protection | 32 | 24 hours | Extends yard protection |
| Weekly Protection | 250 | 7 days | Extends yard protection |
| Ultimate Protection | 1,100 | 28 days | Extends yard protection |
| Monster Dust | 500 | 23 hours 30 minutes | Monster damage and supported healing ×1.25 |
| Beast Mode | 500 | 24 hours | 30% less incoming monster damage |
| Hyper Speed | 500 | 24 hours | Movement and attack rate ×1.5 |
| Tower Overdrive | 600 | 24 hours | Eligible tower damage ×1.25 |
| Sharper Tools | 225 | 7 days | 20% head start on new construction/upgrades |

- Added host-owned prices, purchase revisions, saved expiry and replay protection. Effects apply to the correct owner’s eligible troops, champions, garrisons and territory.
- Added explicit shield-loss consent for hostile actions. Scouting, cancellation and rejected actions do not consume protection.
- Added bounded paid rival purchases; beginner rivals cannot buy these boosts.
- Added original Locker/Academy **SP1–SP4** speedups: free finish inside five minutes, one hour for 20 Shiny, two hours for 40 Shiny and source-priced Finish Now. The one-/two-hour options require at least that much time remaining.
- Kept Academy jobs independent and protected against stale or replaced-job confirmations, with correct cancellation/refund behavior. Locker completion is immediate; Academy Finish Now retains the original one-second completion delay.
- Added original boost artwork/colors and **visible yellow worker hats/HUD icons while Sharper Tools is active**. Visual effects remain local and bounded.

### v0.3.6 — Inferno, Chaos weapons and tribe quests

**Inferno progression and economy**

- Added **Menu → Inferno Cavern**, beginning at Town Hall 5.
- Added **five emergence stages**, separated by at least 12 hours, with acknowledged warnings and real defending battles against original monster groups. A newly due wave does not silently attack an offline player.
- Added all **13 original Moloch’s Descent camps**, with sequential progression and retained damage. Advancement requires destroying the actual Under Hall.
- Final victory creates the original starter Inferno yard: Under Hall 1, Bone Harvester 1, Coal Harvester 1 and two level-3 Silos.
- Added separate **Bone, Coal, Sulfur and Magma** resources, storage, buildings, work, packing upgrades, trained army and monster progression, with **one Inferno worker**. Login, Shiny and ladder identity remain shared with the main account.
- Added IC1–IC8 progression/training, Compounds using actual trained defenders and host-controlled Quake, Cannon and Magma defenses.
- Added the Inferno Store with resource bundles, five More Yardage tiers, packing, Incubator Overdrive, repairs and supported protection/tower boosts. Unlocked owners can also buy Inferno resources from the surface Store.

**Chaos Lab, Factory and weapons**

- Added the surface **Chaos Lab and Chaos Factory**, requiring an unlocked Under Hall; Factory also requires Lab. Their costs use the actual Inferno economy.
- Added ten Lab levels, the single-level Factory and **ten research levels for each of three weapons**. Lab research and Factory production are independent; Factory stock is limited to one completed weapon.
- Added native original-art research/production panels, timers, level/stock displays, previews, resource-purchase options, instant/Finish Now actions and cancellation/refund confirmation.
- Implemented **Marilyn Monstroe**: lure eligible defending monsters/Bunker occupants, then explode using researched values. Champions can take the blast but are not charmed.
- Implemented **Candy Jars**: protect eligible towers from incoming damage while their firing behavior breaks their own jars, including the original landing/break timing and immunity tail.
- Implemented **Loot-O-Tron 5000**: a damageable hose siphons real resources from a surviving Town Hall or Resource Outpost over time.
- Added one Chaos deployment per surface invasion, visible ground targeting where required, Escape cancellation, shield consent and persisted effects/loot without duplicate launches or payouts.
- Added eligible rival Inferno/Chaos progression through the same paid rules. Beginner rivals remain excluded.

**Tribe quests**

- Added **Junior Destroyer (Legionnaire), Novice Destroyer (Kozu), Savage Destroyer (Abunakki) and Dread Destroyer (Dreadnaut)**.
- Added **Find tribe on map** to select a genuine eligible MR3 camp. The quests require its Town Hall kill and retain original rewards and once-only claims.
- Raised the supported surface quest count to **58**. The separate Map Room outpost-capture threshold remains unchanged.

### v0.3.6.1 — Inferno/Chaos compile corrections

- Fixed a test-helper name collision with Unreal’s Chaos physics namespace.
- Fixed the Chaos preview brush callback’s return type while preserving brush lifetime and animation.
- Corrected checked format-string usage for Inferno resource products and completion messages.
- Added focused compiler regressions while preserving the complete Inferno/Chaos update, tests and original assets.

### v0.3.7 — Inferno neighbour map, PvP and monster abilities

- Added the playable **Inferno Map Room**, with native Map/List views, original backgrounds, pins, portraits and minimap, bounded panning, paging, scouting and attack controls.
- Added **seven personal Moloch camps per account**, selected from **21 original layouts in three level bands**. Camps are owner-private and require Under Hall destruction.
- Retained failed-raid damage, defenders and resources. Defeated camps rebuild after strictly more than one hour; old attack confirmations cannot target a new generation. Wild raids award no RP or player shield.
- Added **Inferno neighbour PvP** for eligible players and progressed bots, including matching, refresh, recent opponents, retaliation and repeated-attack rules.
- Used the account’s real Inferno army and separate Inferno resources, experience and protection, while retaining primary-account Shiny, RP and win/loss records.
- Added correct invasion rosters, shield consent, resource/result displays and return-to-owned-Inferno routing.
- Implemented the active original Inferno monster behavior:

| Monster | Behavior |
| --- | --- |
| Spurtz | Ground combat and original non-damaging Burn death mark |
| Zagnoid | Defense preference and doubled tower-class melee damage |
| Malphus | Resource hunting, stronger looting and wall jumps |
| Valgos | Burrowing, emergence and doubled wall damage |
| Balthazar | Defender/Bunker/Compound hunting, triple monster bites and low flight; both ground and air attacks can hit it |
| Grokus | Ground resource hunting and stronger looting |
| Sabnox | Homing Magma projectiles with captured tower-damage bonus |
| King Wormzer | Burrowing/emergence and the original map-mode-dependent building pulse |

- Applied original MR3 training rules: **3× Magma cost and 3× training time**, while preserving prices/refunds for already-paid queues.
- Fixed burrowers stopping at valid building approach positions. Added original jumping, underground, flight, shadow, projectile and death-mark presentation.
- Added original Inferno attrition for ordinary surface monsters: **10 HP every 60/72 seconds** (approximately 0.83 seconds). Inferno creatures and champions are outside this rule.
- Improved advanced rivals’ paid unlock/research, mixed armies, housing awareness and rotating deployment choices. Beginner rivals stay excluded.
- Kept map lists on demand and camp previews bounded. This map provides neighbour raids and personal camps, not Inferno outpost/Stronghold capture or relocation.

### v0.3.8 — Building recycling and Inferno quests

- Added **Recycle building** for supported completed structures in owned, peaceful surface and Inferno yards.
- Added original-art confirmation showing capped refunds and contents/resources that will be lost, with host revalidation before removal.
- Refunds return **half of cumulative attained construction/upgrade resource costs**, rounded down. Shiny is not refunded; Silo refunds use capacity before removal.
- Added safeguards for Housing/Compound capacity, research, stored champions, stocked Chaos weapons and pending Juicer deliveries.
- Disclosed Hatchery/HCC queue loss, Bunker garrison loss and uncollected production. Locker/Strongbox unlock cancellation refunds are handled separately; learned monsters/research remain learned.
- Routed Inferno and Chaos refunds to the correct Inferno wallet and prevented foreign removal or repeated refunds.
- Kept Town Hall, Under Hall and Cavern protected. Map Room recycling remains excluded; traps and unfinished work retain their separate recycle/cancel actions.
- Added **31 reachable original Inferno quests**, with original requirements/rewards, realm-specific progress, resource/XP handling, Housing consent and once-only saved claims.
- Made the Quests panel follow the owned realm being viewed. Eligible progressed rivals can earn and claim Inferno quests.
- Reused original quest artwork and added four IC portrait crops from original pixels. Seven source quests with absent prerequisite chains remain excluded.
- Corrected optional Windows automation selection to include both shipped test-name families.

### v0.3.9 — Creature Carnage, Vorg and Chaos weapon quests

**Creature Carnage and the host calendar**

- Added the first playable calendar event through **Menu → Events**: **10 original yards containing 366 authored buildings**, retaining their layouts, levels and resources.
- Added sequential scouting/invasion using the player’s actual army. Each stage requires a Town Hall kill; ten victories permanently unlock level-one **Vorg** once, without granting free trained stock.
- Preserved original **Town Hall 2–4 entry**, with completed Map Room, Flinger, Housing and trained troops. Town Hall 5+ retains the paid Locker route to Vorg.
- Allowed already-enrolled players to finish the current run after upgrading, with the paid fallback remaining available after expiry.
- Retained failed-attack damage for 24 hours without regenerating already-looted resources during repairs. Personal progress, rewards and active battles persist; event victories award no RP.
- Added eligible ordinary-rival participation while excluding the permanent beginner cohort.
- Scheduled events using the **host PC’s local date and time**, not the joining client’s clock. The default is **Monday 00:00 through Sunday 00:00**, followed by the next-run countdown.
- Added Project Settings for enablement, start weekday/hour and duration in calendar days. Host-local daylight-saving boundaries are respected; restart the host after changing these settings.
- Added original-art event UI, host-local dates/countdowns, expiry handling and protection against forged/stale/private-target requests and reopening a closed run by rolling the clock backward.

**Vorg**

- Added active original healing behavior, original sprites/flight/shadow, homing healing projectiles, research scaling, injured-ally targeting, anti-heal handling and retreat.
- Saved healing targets, cooldowns and projectiles across reloads.
- Integrated earned/paid availability with Locker unlocks, Academy research, Hatchery/HCC training, Housing, Juicer and ordinary rival training, while retaining the original Bunker exclusion.
- Extended learned-monster host grants to already-available, already-unlocked Vorg; the command does not create event entitlement.

**Chaos weapon quests**

- Added **nine original quests, SW4–SW12**, for research levels **1, 5 and 10** of Marilyn Monstroe, Loot-O-Tron 5000 and Candy Jars.
- The initial chains become available after collecting the **Town Hall level-five quest**. This prerequisite quest is separate from the Vorg monster unlock.
- Each reward grants one ready weapon at its **current researched level**, with no resource/Shiny cost and no XP. A completed, empty Factory with no production job is required.
- Added native progress/reward-level details, blocked reasons and Lab/Factory shortcuts, using original icons and source portraits.
- Added once-only reward persistence, stale-state checks, battle restrictions and eligible rival claims.
- Fixed immediate quest readiness after paid Chaos research completion.
- Brought the current supported total to **67 surface quests + 31 Inferno quests = 98**.

## Existing foundations retained

These systems were already present at the performance-update baseline and remain part of the current game:

- The same **Host & Play / Join game package**, native login/account creation and configurable host address.
- **Host-only native account `.sav` files**, with the established separate host world/bot saves. Accounts and world state have not been moved to an external service.
- Hourly autosaves by default, logout state retained in host memory, a default **100-player online cap**, **1,000 rival bots** and **one-hour post-invasion shields**. These defaults are configuration values, not a claim of a measured 100-player load test.
- The original-asset flat sprite world, terrain borders/camera limits, building and monster animation, up to 50 varied local yard residents, workers, mushrooms/Shiny, decorations, yard expansion and the existing surface Map Room/territory systems.
- Automatic fixed-folder SourceAssets importing, final Default/sRGB texture handling, existing Custom Depth setup and normal `.uproject` opening.
- The automatic **60 FPS preset** and compressed/delta network state. Later artwork and cosmetic effects remain client-local where supported; these updates do not introduce a new live bandwidth guarantee.

## Validation and recreation status

The v0.3.9 release passed **41 coordinated release checks**, including **426 portable production-C++ test bodies with 289,434 assertions and zero failures**, **293 Python tests**, **70,310 source checks** and **3,542 exact compressed-snapshot comparisons across 28 scenarios**. The host calendar also passed **1,365 assertions across five timezones**, including Australia/Sydney. All **6,703 SourceAssets remained byte-identical to v0.3.8**.

The project maintainer has reported v0.3.9 working in game. The portable checks above are separate from native Unreal/Windows build, cooking, rendering, socket and large-server load validation; those engine-level checks were not executed in the preparation environment.

The recreation is **not yet version 1.0 or complete original-game parity**. Creature Carnage is the implemented calendar event. Other events/seasonal systems, the Korath/Krallen acquisition events, remaining original missions, tutorial/achievements, social/alliance/mail/gift systems and some specialist gameplay/presentation details remain future work. Native visual adaptations and source differences are documented rather than presented as exact Flash rendering.

## Updating an existing host

1. Stop the host and back up the **entire `Saved` folder**, including the separate world/bot data, not only `SaveGames`.
2. Use the complete current source and open **`BackyardMonstersNXT.uproject` normally**. Rebuild the host and joining clients from the same version; do not carry old compiled `Binaries` or `Intermediate` folders into a fresh source folder.
3. Keep host save data private. If rolling back, restore the matching older `Saved` backup: older releases do not understand all later quest, event or moderation records.

Detailed per-release notes and source-rule explanations are included in `Docs/RELEASE_*.md` and `Docs/COMPILE_FIX_*.md`. Current boundaries and verification are recorded in [Docs/STATUS.md](Docs/STATUS.md), [Docs/VALIDATION.md](Docs/VALIDATION.md) and [Docs/DELIVERY_INTEGRITY.json](Docs/DELIVERY_INTEGRITY.json).
