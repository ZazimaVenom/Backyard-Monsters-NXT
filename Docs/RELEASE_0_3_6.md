# Backyard Monsters NXT 0.3.6 — Inferno, Chaos and tribe quests

This full-source update adds the original Inferno progression needed by the Chaos Factory and Chaos Lab, three functional Chaos weapons, and four wild-monster tribe missions. It continues from the user-tested 0.3.5 baseline and retains its champions, workers, administration, quests, performance defaults and host-owned saves.

The implemented scope and remaining work are recorded below. Current executed checks and engine-test limits are in [VALIDATION.md](VALIDATION.md); overall progress is in [STATUS.md](STATUS.md).

## Where to find the additions

| Addition | Access |
| --- | --- |
| Inferno Cavern | **Menu → Inferno Cavern**, or select the Cavern in the surface yard. Town Hall level 5 begins progression. |
| Moloch's Descent | The Cavern panel, after all five emergence stages. Scout and invade the next of thirteen original camps. |
| Owned Inferno yard | **Enter Inferno** after clearing the final Descent camp; **Return to backyard** returns to the surface account yard. |
| Chaos Lab and Chaos Factory | **Buildings → Buildings → page 2**, in the surface backyard. Both require the unlocked Under Hall; Factory also requires the Lab. Locked cards remain visible with their requirements. |
| Chaos research and production | Select the completed Lab or Factory. The native two-tab panel contains Marilyn Monstroe, Candy Jars and Loot-O-Tron 5000. |
| Chaos launch | The stocked weapon appears in the surface invasion controls. Select its ground target where required. |
| Tribe missions | Quests: **Junior Destroyer**, **Novice Destroyer**, **Savage Destroyer** and **Dread Destroyer**. **Find tribe on map** selects a genuine existing camp. |

## Inferno progression and owned economy

The original unlock begins at Town Hall 5. Five Cavern emergence stages are separated by at least twelve hours. A due stage advances when the player accepts the native warning; its original monster groups then attack the backyard through the host battle system. The first reveal follows the source exception for a ruined yard: it advances without spawning a wave when aggregate health is at most 10%. Later stages require the yard to be repaired above that threshold. Losing a defense does not erase an already acknowledged emergence stage.

Moloch's thirteen Descent camps use the supplied original building layouts and armies. They must be challenged in order. Destroying the actual enemy Under Hall advances the stage; merely reaching a generic damage percentage does not. Damage from a failed attempt is retained. The final victory creates the original starter Inferno yard: Under Hall level 1, Bone and Coal harvesters at level 1, and two level-3 Silos, with the supplied starter resource amounts. It does not grant the defeated camp as a fully developed player base.

The complete source route and original starter values are recorded in [INFERNO_SOURCE_AUDIT.md](INFERNO_SOURCE_AUDIT.md).

The owned Inferno yard has its own Bone, Coal, Sulfur and Magma balances, storage, buildings, jobs, packing upgrades, trained army and monster progression. Its Incubators and progression buildings support IC1–IC8 through source costs and requirements. It has one worker. Inferno Compounds assign and release existing trained residents to defend; casualties and lost housing affect that actual army. Quake, Cannon and Magma defenses have host-owned attack clocks and delayed impacts, with original artwork used for their visible states.

Shiny, login identity and ladder identity remain shared with the surface account. An Inferno yard is neither a second account nor an additional rival bot. Ordinary rivals can complete the same staged unlock and use the same paid construction/economy actions. The permanent beginner cohort remains at starter strength and cannot progress into Inferno or Chaos.

The Inferno Store follows its source product grouping: Inferno resource bundles, five More Yardage tiers, Improved Packing Skills, the three Incubator Overdrive tiers, repairs, supported protection products and Inferno Tower Overdrive. It does not require the surface General Store building. The source separates those purchases from surface worker hires, Production Overdrive, Sharper Tools and monster combat boosts. An unlocked owner can also buy Inferno material bundles from the surface Store. Quotes retain the destination wallet and current owned-yard context so changing yards cannot confirm an old purchase against another wallet.

## Chaos buildings, research and stock

Chaos Lab has ten building levels; Chaos Factory has one. Both are constructed in the **surface backyard** and spend the owner's real **Inferno resources**. The original Under Hall requirement is resolved against the owned Inferno yard, not against the surface Town Hall.

Each of the three weapons starts unresearched and has ten research levels, for thirty source research levels in total. The Lab and Factory each have one independent job slot. Production and research can therefore run alongside one another, but the Factory can produce or hold only **one completed weapon across all three types**.

The native panel uses the original tabs, weapon images, level stars, borders and Inferno resource icons. Available original sprite frames supply the preview animations. The host supplies the current levels, costs, stock, availability and job clocks. Actions include timed research/production, buying missing resources while retaining the timer, instant completion, Finish Now and cancellation. Confirmations retain the selected building, weapon, level, job identity, revision and maximum accepted price. Cancellation displays the actual material refund and any overflow lost to full storage; previously spent Shiny is not refunded.

Original job eligibility and pause rules are preserved: starting/opening requires 50% building health, while an already paid job pauses only while the building is destroyed and not being repaired. Weapon jobs do not take a construction worker. Prices preserve the supplied fractional source values for Shiny conversion and the source's integer material debits. See [CHAOS_ECONOMY_SOURCE_AUDIT.md](CHAOS_ECONOMY_SOURCE_AUDIT.md) for the formulas and construction rules.

## Chaos invasion effects

| Weapon | Implemented battle behavior |
| --- | --- |
| Marilyn Monstroe | Place on clear ground. After landing, she lures ordinary defending monsters and releases eligible Bunker occupants, then explodes using the researched damage, range and timer. Defending champions can take the blast but are not charmed. |
| Candy Jars | Place over eligible defense towers. Jars protect those buildings from incoming damage while their effects remain active. After landing, each tower's actual firing behavior breaks its own jar instead of damaging the attacking army; the breaking animation retains the source immunity tail. Bunkers and Stronghold cores are excluded. |
| Loot-O-Tron 5000 | Automatically targets a surviving Town Hall or Resource Outpost. The damageable hose siphons resources over time using the original level values and eligible tower responses. Territory caps, defender resources and attacker storage limit each transfer; victory does not credit the same loot again. |

One Chaos weapon can be used per invasion. The launch quotes the battle, stock identity, level and revision. Invalid placement, a replaced stock item, a stale quote or a rejected shield confirmation does not consume the weapon. Marilyn Monstroe and Candy Jars use a visible ground-target preview with the original projected footprint geometry; Loot-O-Tron needs no ground click. Escape cancels targeting.

Chaos is limited to surface yards, as in the original interface. The existing damage-protection warning also covers Chaos deployment, and the host checks the accepted shield deadline before a successful hostile action removes protection. Weapon effects, jar landing/break state, pending projectiles and loot accounting are persisted by the host so a save/reload cannot repeat a paid launch or duplicate its recorded transfers. Ordinary rivals select targets and spend their manufactured stock through the same command path.

Combat source values, intentional fixes and timing limits are detailed in [CHAOS_COMBAT_SOURCE_AUDIT.md](CHAOS_COMBAT_SOURCE_AUDIT.md). Original artwork, animation clocks and fallback limits are in [CHAOS_INFERNO_PRESENTATION.md](CHAOS_INFERNO_PRESENTATION.md).

## Four original tribe missions

The supported mission set now contains 58 entries. The four additions retain the original tribe identity, mission text, Town Hall objective, resource rewards and XP:

| Mission | Tribe |
| --- | --- |
| Junior Destroyer | Legionnaire |
| Novice Destroyer | Kozu |
| Savage Destroyer | Abunakki |
| Dread Destroyer | Dreadnaut |

**Find tribe on map** searches for a currently attackable matching wild camp near the player's home, then opens the existing Map Room with that camp selected. Scouting and invasion retain normal travel costs, ownership rules and regeneration restrictions. Destroying its Town Hall completes the relevant quest; the Map Room's separate 90% outpost-destruction requirement remains unchanged. Rewards use the established host claim flow and cannot be collected twice. Rivals can earn and claim the same objectives.

## NXT adaptations and limits

- The player acknowledges each due Cavern warning. Offline players are not silently attacked by a newly scheduled emergence. The original portal approach is positioned inside NXT's finite playable border.
- Progression uses the existing authoritative host battle system, account ownership and optional world-save extensions. Descent progress requires an actual Under Hall kill and does not create a second RP account. Old saves receive no free Inferno unlock, Chaos research or weapon stock.
- The four tribe objectives run against the existing original MR3 camp families. The search does not fabricate legacy low-level camps or reproduce the separate MR1/MR2 world-mode transitions.
- NXT validates eligible targets and caps resource transfers/refunds before spending. This closes source edge cases such as empty Jar targets, overflowing final siphon steps and refunds recalculated from later research levels. Stocked weapons still use their current researched level at launch, as in the source.
- Native Slate and flat Unreal sprite layers reproduce the available artwork and supported timing. The old preview-video path, complete Flash filter parity and every original animation/sound cue are not claimed. No missing Compound door animation is invented.
- The **twenty-one post-Descent Inferno camp templates are retained source data only**. The later Inferno territory/PvP map, complete Inferno monster special abilities, event champions and remaining event/social systems are not completed by this release. This is not a 100% recreation claim.

## Full source, existing saves and validation

The complete project, plugin, original assets, source references, preparation tools and regression fixtures are included. Extract the full **BackyardMonstersNXT-v0.3.6** folder and open **BackyardMonstersNXT.uproject** normally. The plugin continues to find its bundled `SourceAssets` automatically; no asset directory selection or setup script is required. Rebuild the host and every client from this same version.

To retain an existing host, stop it and copy its complete `Saved` folder into the new project. Native host account `.sav` storage and the existing world/bot save arrangement remain. New Inferno/Chaos fields are optional extensions in that world state, not a new account service or database. Hourly saving and logout retention continue to use the established host behavior.

The automatic **60 FPS** preset, low-cost rendering defaults, compressed/delta state channels and existing update intervals are retained. Source descriptions and artwork are enriched locally; the host sends gameplay state and bounded presentation events. No new measured bandwidth, FPS or player-load result is asserted for this update.

See [VALIDATION.md](VALIDATION.md) for the current executed checks and [DELIVERY_INTEGRITY.json](DELIVERY_INTEGRITY.json) for the final source/asset record. Portable checks exercise production C++ through explicit Unreal API adapters; they do not replace UHT/UBT, native Slate layout/rendering, Windows cooking/packaging or live host/client tests. Those engine checks have not been run in the preparation environment. Native automation fixtures are included for the target UE 5.8 environment.
