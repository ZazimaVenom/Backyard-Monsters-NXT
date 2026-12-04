# Backyard Monsters NXT 0.3.7 — Inferno neighbour map and monster combat

This update continues from the user-tested 0.3.6.1 baseline. It makes the retained post-Descent Inferno camps playable, adds raids between owned Inferno yards, and implements the active original behaviors of IC1–IC8. The full source project, plugin, original assets and previous gameplay systems remain included.

## Where to find the update

After unlocking your own Inferno yard, open **Menu → Inferno Cavern → Open Inferno Map Room**. The bottom **Map Room** button also opens this map while viewing an Inferno yard. The surface Map Room continues to open its existing territory map.

The existing unlock route is unchanged: **Town Hall 5**, five Cavern emergence stages at least twelve hours apart, then thirteen authored Moloch Descent camps. Destroy each camp's actual Under Hall to advance. The final Descent victory creates the original starter Inferno yard; this update does not grant a free unlock to an old save.

Use **Map View** or **List View**, select a target, then **Scout** or **Attack!**. The list has seven rows per page, sortable neighbour information and visible availability/protection reasons. Last seen uses activity actually observed by the host; unknown older history remains a dash. The map uses the original background, pins, portraits, nameplates and minimap. Dragging and the minimap move within bounded terrain, so scrolling cannot expose empty black borders. Scouting does not start an invasion.

## Seven personal Moloch camps

Each unlocked account sees seven personal camps chosen from the original twenty-one post-Descent layouts:

| Inferno level | Original templates |
| --- | --- |
| 1–10 | 214–220 |
| 11–20 | 221–227 |
| 21 and above | 228–234 |

The displayed camp levels follow the source offsets; their authored buildings are not inflated to match those labels. Your personal camp instances cannot be inspected or invaded by another account using their IDs.

Destroy the **Under Hall** to defeat a camp. A defeated camp rebuilds after the original one-hour interval; the host requires strictly more than 3,600 seconds. Failed raids retain their damage, remaining defenders and remaining resources. Loot already collected stays yours when you retreat. These wild raids award **no RP** and do not grant a defending player shield.

Camp generations prevent an old attack confirmation from silently starting a raid against a newly rebuilt camp. Only the seven current-band entries appear on the map; saved changes to earlier bands are retained.

## Inferno neighbours and PvP

Players and ordinary progressed bots with owned Inferno yards can appear as neighbours. Source rules govern matching levels, periodic refresh, recent-opponent links, retaliation and repeated-attack exclusions. Target eligibility is checked again by the host when scouting or attacking; stale map information cannot bypass a shield or neighbour restriction.

Inferno raids deploy the account's actual **Inferno army**. Its Bone, Coal, Sulfur and Magma wallet, army, experience and damage protection remain separate from the surface yard. **Shiny, RP, wins and losses belong to the primary account**; an Inferno yard does not create another ladder entry. PvP uses the existing configurable NXT RP awards and per-yard shield policy, with one hour of damage protection by default.

The native attack controls show the Inferno roster and preserve explicit shield-loss confirmation. Results use the correct resources, distinguish personal-camp rebuilding from PvP protection, and return to the player's owned Inferno yard. Defender results label the recorded amount **Enemy loot**, because the original loot bonuses and attacker storage limits can make credited loot differ from the defender's exact resource loss.

These are neighbour raids, not surface-map territory captures: there are no Inferno outpost, Stronghold capture or relocation controls in this update.

## Original Inferno monster behavior

The implementation follows the active original roster rather than the disabled rebalanced classes. Existing unlocks, research levels, training costs and source assets remain in use.

| Monster | Implemented behavior |
| --- | --- |
| Spurtz | Ground attacker with the original Burn death mark; the mark causes no damage. |
| Zagnoid | Prefers defenses and deals the source doubled melee damage to tower-class buildings. |
| Malphus | Resource hunter with stronger per-hit looting and the original wall-jump timing. It remains a ground target. |
| Valgos | Burrows toward walls, emerges to attack, and deals doubled wall damage. |
| Balthazar | Hunts defending monsters and occupied Bunkers/Compounds, bites monsters for triple damage, and uses low flight/orbit movement. Its source flags allow both ground and air attacks to hit it. |
| Grokus | Ground resource hunter with stronger per-hit looting. No jump, poison or ranged power is invented. |
| Sabnox | Fires a real homing Magma projectile and captures doubled damage when firing at a tower. |
| King Wormzer | Burrows and emerges. Its original building-only pulse applies in the pre-MR3 branch; entering the Inferno map does not restore that pulse after the primary account has entered Map Room 3. |

Inferno training now follows the primary account’s actual Map Room mode: after entering MR3, the original threefold Magma cost and training time apply. Already queued monsters retain their captured paid price and cancellation refund across the change and host restarts.

Valgos and King Wormzer now recognize arrival at all four original approach positions. This prevents a burrower from reaching a valid side of a building and then standing still because of an ordinary melee-range check. Active saved waypoints are validated against the original geometry.

The host owns movement, targeting, damage, projectiles and ability state. Supported behavior also applies to dispatched Compound defenders. Original sprites and effects show wall jumps, underground hiding/emergence, flight, shadows, Magma projectiles and death marks. Direction-only source sheets remain direction-only; missing attack strips are not fabricated.

Surface ordinary monsters invading Inferno, including Descent, take the original **10 HP every 60/72 seconds**—approximately every 0.83 seconds. Inferno monsters are exempt. This source behavior belongs to ordinary monsters, not champions.

## Rival participation

Ordinary rivals earn Inferno access and use the same paid building, unlock, research and training rules as players. Their training choices account for existing and queued housing to build varied legal IC armies. Rotating troop selection spends actual trained stock rather than repeatedly favoring the first species. Progression, construction, upgrades and raids share a bounded decision schedule; mission claims keep their priority.

The permanent beginner cohort—15% by default—remains excluded from advanced Inferno progression. It retains the existing low-level Pokey role. No free army, research level or building is granted to make an ordinary rival appear progressed.

## Source fidelity and native adaptations

The source audits identify the exact supplied files and formulas: [Inferno map](INFERNO_MAP_SOURCE_AUDIT.md), [monster combat](INFERNO_MONSTER_SOURCE_AUDIT.md), [original artwork and presentation](INFERNO_FRONTIER_ART.md), and [rival behavior](INFERNO_BOTS.md).

NXT deliberately retains its host-and-play account model, configured per-yard shields, online-attack policy and primary-account RP. Inferno PvP retains NXT's existing victory rule; personal camps use the original Under Hall objective. Native account IDs replace social-network IDs, neighbour placement is deterministic, and original placeholder portraits replace external profile photos. Friends, truces and messages are not simulated with invented data.

The native map uses the existing original-art bone frame instead of the old Flash map shell. The bounded host simulation and collision-grid pathfinder can choose different routes from Flash's weighted pathfinder. Saved random movement choices, bounded effect pools and local cleanup are native adaptations. Exact Flash rasterization, filters, every animation cue and full game-system parity are not claimed.

## Full source, saves and performance defaults

Extract the complete **BackyardMonstersNXT-v0.3.7** folder and open **BackyardMonstersNXT.uproject** normally. Rebuild the host and clients from the same version. The plugin automatically imports from its bundled `Plugins/BackyardMMO/SourceAssets` folder; no asset directory selection or setup script is required. The final Default/sRGB texture pass and existing generated-map workflow are retained.

For an existing host, stop it and copy its complete `Saved` folder into the new project, keeping the previous copy. Do not copy old `Binaries` or `Intermediate` folders. Native account `.sav` files and the existing host world/bot save path remain authoritative. Optional world-state fields retain camp damage, generations, neighbours, directed history and active Inferno battles. No external account service, database or cryptography dependency is added.

The automatic **60 FPS** preset, compressed/delta state channels and established update intervals remain. Full Inferno map lists are requested only while needed; ordinary yard snapshots do not continuously carry the neighbour map. Camp previews use a bounded cache and preserve sparse saved state when unloaded. No new measured bandwidth, FPS or 100-player load claim is made.

## Validation boundary

See [VALIDATION.md](VALIDATION.md) for final executed checks and [DELIVERY_INTEGRITY.json](DELIVERY_INTEGRITY.json) for the delivered source record. Portable checks compile production simulation and selected UI/presentation helpers through explicit Unreal service adapters; native editor fixtures are also supplied.

**UE5.8 compilation, UHT/UBT, Windows cooking/packaging, native Slate rendering and live multiplayer playtests have not been run in the preparation environment.** Portable checks do not certify those engine results. Remaining original modes, events, social systems, tutorials, other special combat rules and complete visual parity are tracked in [STATUS.md](STATUS.md).
