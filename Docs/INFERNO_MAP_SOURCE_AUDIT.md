# Inferno neighbour map — 0.3.7

This update enables the supplied post-Descent Inferno map. It uses a neighbour map with personal Moloch camps and raids on other owned Inferno yards. It does not turn these camps into surface-map outposts or capturable territory.

## Retained source

`Tools/prepare_inferno_map_rules.py` extracts and records hashes for the supplied source under `Content/Data/Original/InfernoMap/`. Runtime rules are in `Content/Data/inferno-map-rules.json`; the 21 unchanged authored layouts remain in `inferno-rules.json:postDescentTemplates`.

| Behavior | Source |
| --- | --- |
| Three bands of seven personal camps, displayed levels and strict respawn | `server/src/services/maproom/inferno/createInfernoTribes.ts`, `scaledInfernoTribes.ts`, `server/src/enums/Tribes.ts` |
| Neighbour levels, refresh, recent-opponent retention and inactivity | `server/src/config/NeighbourConfig.ts`, `services/maproom/neighbours/{refreshNeighbours,findNeighbours,neighbours}.ts` |
| Attack permission, directed counts and retaliation | `services/maproom/{attackPermission,attackHistory}.ts`, `controllers/base/load/modes/infernoModeAttack.ts` |
| Original Map/List views, wild positions, pin states | `client/scripts/com/monsters/maproom_inferno/` |
| Partial-hit loot, destruction payouts and low-level bonus | `BFOUNDATION.as`, `BRESOURCE.as`, `BSTORAGE.as`, `ATTACK.as` |

## Camp and neighbour behavior

- Inferno levels 1–10 expose templates 214–220; 11–20 expose 221–227; 21+ expose 228–234. Their displayed level offsets are −2, −1, 0, 0, 0, +1, +3, clamped to one. Authored building levels are not inflated to the displayed level.
- Camps belong to the viewing primary account. Another account cannot raid or inspect those personal instances by sending their IDs. Seven map entries are cheap metadata; a complete yard is created only when scouted or invaded. Damage, remaining defenders and resources persist as sparse changes to the original template.
- A defeated camp rebuilds only strictly after 3,600 seconds. Its generation changes so an old raid confirmation cannot silently target a rebuilt camp. Victory requires destroying its Under Hall; destroying half its buildings does not complete the wild objective.
- Real neighbours require their own unlocked Inferno yard. New matching uses ±10 levels, retains ±13 levels, targets 40 links and trims toward a soft cap of 50. Recent opponents are retained for fourteen days. Inactive human accounts fall out after thirty days. Active bots participate normally.
- Neighbour refresh uses the original strict 30-minute interval when fewer than ten links exist, otherwise 24 hours. Directed history and reciprocal link timestamps persist on the host. A recent-opponent relationship is distinct from a retaliation credit; source retaliation credits have no expiry.
- Attacks more than seven levels downward require an owed retaliation, except when both sides are at least level 40. Attacking sufficiently far upward grants the other account a retaliation. Permission and source mode are captured when the host accepts the attack.
- Accepted attack starts count even when the player retreats without deployment, as in the supplied server. Ten attacks in either direction on the last attacking calendar day hide the pair in both directions for fourteen days. Calendar-day reset occurs on the next accepted attack using the host's local midnight. Stale direct IDs cannot bypass this exclusion.

## Account, economy and save authority

Raids are authenticated with the primary account. Deployment and retreat use its owned `inferno:<owner>` yard. IC reserves, Inferno resources, Inferno experience and Inferno protection stay in that secondary yard. RP, wins, losses, account activity, and battle history belong to the primary account. Shiny remains the existing single account wallet. Secondary yards and personal camps never add ladder accounts.

During a raid, native UI private `home`/`armyYardId` points to the owned Inferno army even while public `yard` shows a rival. Its ranking summary projects the primary account's RP and record. A surface raid cannot run concurrently with that account's Inferno invasion or defense; this includes owned surface territories. Existing parallel surface-defense behavior is unchanged.

The existing host world-save payload receives an optional `infernoMap` extension. Native account storage remains `SaveGames/BackyardMonstersNXT_Accounts.sav`; the established separate bots/world save mechanism is unchanged. It retains sparse personal camp changes, camp generations, reciprocal neighbour links, directed histories, inactivity/refresh clocks, and active-battle metadata. Validation rejects mismatched owners, wrong generations, cross-realm engagement, inconsistent links, malformed clocks, impossible resource/army increases, and corrupt active-battle records. Existing saves without this extension remain supported. Beginner-bot migration removes its advanced Inferno yard, personal camps and neighbour references after active combat settles.

## Loot

Ordinary surviving collector hits debit half the actual HP damage; source resource hunters use four times that relative pressure. Collector loot comes from stored production. Surviving Pod/Under Hall hits choose a positive defender bank, debit the pressure, award 90%, and apply the source additional one-fifth wild-camp reduction. Destruction uses its separate source payout: remaining collector stock, 10% for the Under Hall or 4% for a Pod, with original caps. The Magma destruction limiter applies only when the captured source mode is not MR3; source MapRoomManager may retain MR3 while an account visits Inferno.

Fatal strikes do not also award surviving-hit loot. Low-level bonuses use the attack-start level and capacity is checked on every credit. A full attacking store does not protect the defender's bank. The actual-credit ledger settles experience once and never creates a second end-of-battle resource payout. Source special creature hits and actual projectile impacts use this same host helper.

## Explicit native adaptations

- NXT retains its configured one-hour, independent per-yard damage protection and its tested host-and-play online attack policy. The supplied server's different protection duration and Inferno-online refusal are not silently introduced.
- PvP retains NXT's Town Hall/half-buildings victory policy and configurable primary-account RP. Wild camps have no PvP RP and use the Under Hall objective.
- Sparse damage from earlier camp bands is retained rather than regenerated when a level band changes, avoiding a free-reset exploit.
- Existing unlocked accounts register once with a fresh thirty-day activity window because older NXT saves have no Inferno neighbour activity record. Passive economy/autosave does not renew disconnected humans.
- Native account IDs replace the original numeric social-network/base IDs. Neighbour pin placement is deterministic for those native identities; authored wild positions and original map artwork are retained. No friends, truces, messages, or invented historical last-seen values are exposed. A connected human or active server bot reports a current host observation. Offline humans show a persisted timestamp only after the host has observed an actual Inferno interaction or connection/disconnection; migration grace alone remains unknown.
- Actual credited loot earns experience at settlement, so storage overflow cannot generate phantom loot experience.

Full neighbour lists are sent only on demand through the existing compressed response stream. Ordinary peaceful yard snapshots do not contain the map payload. This preserves the previous bandwidth work. Completed bot raids unload their full camp immediately after sparse state and terminal presentation are captured. Human idle previews use a least-recently-viewed cache sized from MaxPlayers (clamped to 16–256, default 100); active battles and their brief completion presentation are pinned. Eviction retains sparse damage and never changes ownership or saved resources.

## Validation boundary

Source and arithmetic checks cover loot truncation, MR3 Magma behavior, exact time boundaries, local-calendar rollover and DST. Native simulation tests exercise personal ownership, level bands, sparse persistence, strict respawn, stale generations, corrupt saves, neighbour history, exclusion, inactivity, actual deployment, account ranking and independent shields. These are developer checks against production simulation code through the shipped offline adapters. They are not an Unreal Editor session, UHT/UBT compile, Windows packaging, or a network load test; those checks still need an installed Unreal environment.
