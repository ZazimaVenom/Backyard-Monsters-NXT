# Independent source review — 0.2.2

Review date: 2026-12-02. This record covers a read-only implementation review; the release's executed checks and their results are recorded separately.

## Scope

Reviewed the Hatchery Control Center and Monster Juicer authority, save extension, command/snapshot contracts, native Slate dialogs, Board presentation, and C15 Zafreeti healing. Implementation files include `BYMSimulationMonsterManagement*.inl`, `BYMSimulationHealing.inl`, their integrations in `BYMSimulation.cpp`, `BYMHUD.cpp`, `BYMBoard.cpp/.h`, `BYMBuildingAnimation.cpp/.h`, and the new management, healing, presentation, and layout tests.

Compared behavior with the supplied original `BUILDING16.as`, `HATCHERYCCPOPUP.as`, `BUILDING9.as`, `HOUSINGPOPUP.as`, `CreepBase.as`, `Zafreeti.as`, `FIREBALL.as`, and `MonsterBase.as`. Existing project coordinate, movement, housing, combat, and `.sav` infrastructure are assumptions of this increment. This is not a claim that every original game feature is implemented.

## Findings fixed and re-reviewed

| Finding | Reviewed correction |
| --- | --- |
| Juicer “all” selection could exceed the host's command bound. | The host now reports `maxJuiceCount` within the 1,000 pending-monster bound. The UI selects that count, labels partial batches “Juice N”, and validates the current roster, level, conversion quote, and maximum before confirmation. |
| Private home summaries duplicated the viewed yard's Juicer actor data. | `juicerJourneys`, `juicerEffects`, and `juicerActivity` are removed from `snapshot.home`; Board consumes the viewed `snapshot.yard`. Private management summaries remain available. |
| Flying healing recipients lost their bobbing phase when a battle was reloaded. | The host saves and validates the support frame and advances it on the same source healing clock. A moving-flyer save/reload test compares health, phase, projectile count, and projectile position/velocity/frame. |
| New native tests retained references into temporary JSON arrays. | Management and healing test helpers return arrays by value, preserving the shared element owners across temporary snapshots and range-for loops. |

## Additional finding fixed and re-reviewed

Root/presentation review identified coincident Juicer actors: creatures in a batch shared the same origin and route, making several reserved monsters appear as one sprite. The final change assigns per-creature positions within the Housing/Bunker's placement area, using a batch seed and deterministic distribution. Each creature's exact route and source-speed duration are persisted. Ground creatures join the common route from their own origin; flying creatures take a direct route and retain the landing interval. This is an adaptation for the project's count-based owned roster, which does not store an authoritative idle position for every creature.

Re-reviewed route bounds, final-machine endpoint, positive duration, save restoration, and mutation order: all journeys are prepared before any roster debit. Updated tests check distinct origins/arrival clocks and wait for the latest arrival when verifying full payout and reload behavior. No new concrete blocker was found. Execution results belong to the separate validation report.

## Reviewed invariants and limits

- Training purchase, cancellation, instant-finish quotes, monster reservation, and Goo payout remain host mutations. Pending journeys remove creatures from the deployable army immediately; arrival credits Goo within current storage and removes the journey in the same update. Existing paid queues and optional older save extensions are retained by the established migration paths.
- HCC groups, pending journeys, healing projectiles, public journey actors, and presentation effect pools have explicit bounds. HCC finish requests carry queue identities and a maximum approved price. Juicer confirmations carry expected owned counts and machine level.
- Healing uses allied eligibility, source target/range/cooldown rules, capped health, and saved projectile state. It does not turn C15's negative source damage into enemy damage. A fully retreated healer is excluded from targeting and live-wave counts and does not manufacture a replacement in Housing.
- Board retains its timing origin for identical snapshots, grows the effect pool outside its traversal, and removes the separate C15 ground shadow with its body. No additional concrete blocker was found in the reviewed UI/snapshot contracts or the new numeric/JSON/Slate code patterns.

Native Unreal Build Tool compilation, Unreal automation, Slate layout execution, GPU rendering, and multiplayer performance were **not executed by this review**. Static review and offline adapters cannot certify UE5.8 compilation, final visual parity, or 100-player capacity. Refer to the release validation records for the exact executed test scope.
