# Backyard Monsters NXT 0.3.5 — Store warfare and research speedups

This full-source update continues from the user-tested 0.3.4 champion presentation and administration build. It adds a connected set of original Store, combat and research features. It does not add a new building family or claim the remaining original game is finished.

## Where to find the additions

Open **Menu → General Store**. The original **Combat** category contains the three protection products and four combat boosts. **Construction** contains Sharper Tools. Select the Monster Locker or a Monster Academy with a running unlock/research job to see the job's original speedup choices. Selecting a different Academy targets that Academy's own job.

| Product | Shiny | Duration | Implemented effect |
| --- | ---: | --- | --- |
| Daily Protection | 32 | 24 hours | Extends current yard protection |
| Weekly Protection | 250 | 7 days | Extends current yard protection |
| Ultimate Protection | 1,100 | 28 days | Extends current yard protection |
| Monster Dust | 500 | 23 hours 30 minutes | Monster damage and signed Zafreeti healing × 1.25 |
| Beast Mode | 500 | 24 hours | 30% less incoming monster damage, compounded with existing armour |
| Hyper Speed | 500 | 24 hours | Movement and attack rate × 1.5 |
| Tower Overdrive | 600 | 24 hours | Eligible original tower damage × 1.25 |
| Sharper Tools | 225 | 7 days | 20% head start for new construction and upgrades |

Monster Dust's supplied server timer is 84,600 seconds, despite conflicting old descriptions. The UI displays its actual duration. All prices and original Store icon mappings come from the supplied source. See `STORE_WARFARE_SOURCE_AUDIT.md` for the exact branch, source references, tower eligibility and documented source corrections.

## Play and persistence

The host checks the account, prerequisites, current price, revision and expiry before debiting Shiny. Replaying a purchase cannot pay or grant twice. Each timed product has one active purchase; different protection products extend the existing shield. Saved timers use absolute server time, so a restart does not reset their duration. These fields extend the existing host world state; native account `.sav` and the separate world/bot save arrangement remain unchanged.

Protection is consumed only by a successful hostile action in NXT. A native original-frame warning covers both invasion entry routes, normal troop deployment, champion deployment and Catapult fire. Scouting, cancelling, a stale quote or rejected placement does not spend the shield. The host also checks consent, including changed protection deadlines, and clears the matching Map Room home-yard shield when an attack actually starts. Independent outpost shields are not cleared. The configured post-invasion damage-protection duration remains unchanged.

Monster boosts apply to the actual attacking/defending owner, including champions, defending garrisons and owned territory. A protected bot resuming an older saved battle supplies its own consent through the same host action checks, rather than waiting for a human-only prompt. Timers are sampled during combat; expired effects do not remain permanently attached to a monster. Already-fired projectiles retain the damage of that shot, and scheduled attack cooldowns are not reset for a free attack when a boost starts or ends. Sharper Tools affects newly started work, not jobs already running, repairs, research, hatching or mushroom clearing.

Ordinary rivals can spend their earned Shiny on bounded purchases. They retain a 250-Shiny reserve; only a small stable cohort buys short protection after a loss, without repeatedly extending existing shields. The permanent beginner cohort cannot buy these boosts. Converting a previously progressed rival removes its active boosts; long identifiable purchased shielding is cleared while short protection indistinguishable from the configured raid shield is retained.

## Locker and Academy speedups

- **SP1:** free completion within the original five-minute threshold.
- **SP2:** one-hour reduction for 20 Shiny, when at least one hour remains.
- **SP3:** two-hour reduction for 40 Shiny, when at least two hours remain.
- **SP4:** Finish Now using the existing source-derived time-cost curve.

Locker completion resolves immediately. Academy Finish Now retains the original one-second completion delay. Each job has its own saved identity and quote revision, so a quote cannot apply to a cancelled/replaced job or another Academy. Speedup purchases add no extra XP. Cancellation follows the original Putty refund and does not refund Shiny already spent on a speedup. Existing repair/construction/upgrade work takes selection priority; this update does not implement a new individual-repair SP family or a per-building fortification job. The original deadline-based research jobs continue while their building is damaged or performing other work.

## Original presentation and bounded cost

The eight additions reuse the original Store product shapes. Sharper Tools selects the original yellow worker HUD icon and worker atlas row. Monster effects use the original yellow/blue/red OR-combined colours and the same current monster atlas frame. Native offset samples approximate the old Flash blur filter; they are not claimed to be pixel-identical Flash rendering.

Store glow and Fomor Enrage share the existing maximum of eight visible recipients / 64 sample quads, prioritising Enrage recipients. Every server-side effect still applies to the entire eligible army. Sprite frames, hats and glow samples are local presentation; the server sends compact status fields through the existing compressed/delta stream. Static catalog text and art stay client-local. Network rates and the automatic 60 FPS preset are retained.

## Source package and validation

The complete project, plugin, original assets, source references, preparation tools, regression checks and previous features are included. Open **BackyardMonstersNXT.uproject** normally. Stop an existing host before copying its complete `Saved` folder into the new project, and rebuild host and clients from the same version. Generated engine binaries are not included.

See current `VALIDATION.md` and `DELIVERY_INTEGRITY.json` for executed checks and exact source/asset preservation. Unreal Engine is unavailable in the preparation environment: Windows UE5.8 compilation, UHT/UBT, native Slate rendering, cooking/packaging and live host/client play have not been executed here. Portable C++ tests use actual production methods with explicit Unreal API substitutes and are not a replacement for those engine checks.

On the target engine, check the Store at short/high-DPI viewports, all eight purchases and expiry labels, yellow hats, mixed boosted armies and both shielded invasion routes. Test Locker and two separate Academy jobs, cancel/restart a job while its confirmation is open, restart an active boost, and confirm the beginner cohort stays weak. Previous champion journeys, grant commands, Exit Game and normal account login should remain available.

Event champions, Inferno progression, per-building fortification jobs, promotional/subscription inventory and remaining specialist mechanics are still outside this update. Original source definitions alone are not represented as completed gameplay.
