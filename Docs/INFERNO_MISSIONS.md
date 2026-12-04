# Inferno missions — original source progression

This increment adds the 31 reachable quests from the supplied `INFERNO_QUESTS.as` to the owned Inferno yard. The existing 58 surface missions retain their definitions, artwork, rewards and saved progress. Inferno progress is separate: the authenticated host routes each claim to the player's own secondary yard, and Inferno construction, Strongbox unlocks, collector records, resources, army and XP stay in that realm.

The original list contains 38 records. Seven cannot become visible because their prerequisite chain refers to IDs absent from the original catalog. NXT does not invent those IDs, auto-claim them, or silently remove prerequisites. The complete exclusion graph remains in `inferno-mission-provenance.json`.

## Original rules and authority

- `QUESTS.as:128–134,1584–1585,1679–1680` chooses a separate Inferno catalog for the active yard.
- `QUESTS.as:1599–1663` checks attained building and completed unlock evidence, retains maximum counters and latches completed state1. A started Strongbox unlock is not a completed unlock. Rule readiness may latch before the prerequisite is claimed.
- `UI_MISSIONMENU.as:322–399` requires prerequisite state2 (collected) for visibility and sorts ready entries before pending entries using source order. NXT enforces this same visibility rule again on the host when collecting.
- `QUESTS.as:1735–1824` checks state1, funds resources through `BASE.Fund(type, amount, true)`, stores monster rewards in Housing and marks state2 once. `BASE.as:4485–4510` explicitly permits quest rewards above storage capacity. The native numerical wallet safety bound remains enforced atomically.
- XP is `ceil((nominal resource total + nominal monster count × current researched cResource) / 50)`. The Inferno `cResource` is Magma. Partial claims still use the full nominal original monster count for XP; a player explicitly confirms the exact accepted and permanently lost monsters. A stale Housing quote cannot commit. There is no RP or Shiny reward added to these quests.
- State and accepted monster grants are persisted inside the existing host-owned secondary world yard. Existing disconnected-yard/autosave behavior and account `.sav` storage remain unchanged. Repeated requests, host reloads, another player's yard, synthetic account identities and surface/Inferno cross-domain claims cannot repeat or redirect rewards.
- Existing completed Inferno buildings and genuine unlocked species are provable migration evidence. Missing historical single-collector records start at zero; no historical collection is invented. Collector progress uses the largest single attempted bank amount bounded by that collector's capacity, even if full storage accepts zero; Collect All never sums collectors into this record.
- Ordinary rivals can claim the same eligible quests during their existing paced progression. The protected beginner cohort never enters Inferno.

## Supported original objectives

Rewards below are Bones, Coal, Sulfur, Magma in that order. All have zero Shiny. `bNlvl` means highest attained completed level for Inferno building N. Source line numbers identify `INFERNO_QUESTS.as` records, retained byte-identically in `Content/Data/Original/InfernoMissions`.

| ID | Rule | Claimed prerequisite | Original reward | Source line |
|---|---|---|---|---:|
| IT1 | b21lvl ≥ 1 | — | [2000, 2000, 0, 0] | 8 |
| ICR3 | b128lvl ≥ 1 | — | [2000, 2000, 2000, 2000] | 28 |
| ICR2 | b13lvl ≥ 1 | — | [1000, 1000, 0, 1000] | 48 |
| IC3 | b1lvl ≥ 2, b2lvl ≥ 2, b3lvl ≥ 2, b4lvl ≥ 2 | — | [8000, 8000, 8000, 8000] | 68 |
| IT2 | b130lvl ≥ 1 | — | [2000, 2000, 0, 0] | 88 |
| IC13 | b14lvl ≥ 2 | — | [4000, 4000, 0, 500] | 108 |
| ICR1 | b8lvl ≥ 1 | IC13 | [1000, 1000, 5000, 0] | 129 |
| IUC2 | Completed unlock IC2 | ICR1 | 10 × IC2 | 150 |
| IUC3 | Completed unlock IC3 | IUC2 | 10 × IC3 | 169 |
| IC9 | b1lvl ≥ 3 | — | [10000, 0, 0, 0] | 187 |
| IC10 | b2lvl ≥ 3 | — | [0, 10000, 0, 0] | 207 |
| IC11 | b3lvl ≥ 3 | — | [0, 0, 2500, 0] | 227 |
| IC12 | b4lvl ≥ 3 | — | [0, 0, 0, 2000] | 247 |
| IBK1 | singleclickbank ≥ 1000 | — | [1000, 1000, 1000, 1000] | 288 |
| IC4 | b1lvl ≥ 4 | IC9 | [20000, 0, 0, 0] | 304 |
| IC5 | b2lvl ≥ 4 | IC10 | [0, 20000, 0, 0] | 325 |
| IC6 | b3lvl ≥ 4 | IC11 | [0, 0, 10000, 0] | 346 |
| IC7 | b4lvl ≥ 4 | IC12 | [0, 0, 0, 10000] | 367 |
| IC14 | b14lvl ≥ 3 | IC13 | [5000, 5000, 2500, 2500] | 409 |
| IC17 | b26lvl ≥ 1 | — | [0, 0, 5000, 0] | 471 |
| IUC5 | Completed unlock IC5 | IC14 | 2 × IC4 | 491 |
| IUC6 | Completed unlock IC6 | IUC5 | 15 × IC6 | 510 |
| IT3 | b132lvl ≥ 1 | — | [30000, 20000, 20000, 20000] | 528 |
| IQT1 | b129lvl ≥ 1 | — | [30000, 20000, 20000, 20000] | 548 |
| IBK2 | singleclickbank ≥ 20000 | IBK1 | [2000, 2000, 2000, 2000] | 569 |
| IC15 | b14lvl ≥ 4 | IC14 | 20 × IC4 | 585 |
| IUT3 | b132lvl ≥ 3 | IT3 | [60000, 40000, 40000, 40000] | 646 |
| IQT3 | b129lvl ≥ 3 | IQT1 | [60000, 40000, 40000, 40000] | 667 |
| IC16 | b14lvl ≥ 5 | IC14 | 5 × IC7 | 688 |
| IBK3 | singleclickbank ≥ 100000 | IBK2 | [10000, 10000, 10000, 10000] | 730 |
| IBK4 | singleclickbank ≥ 500000 | IBK3 | [50000, 50000, 50000, 50000] | 746 |

## Preserved source inconsistencies

`IUC5` (source lines488–504) is named “Unlock Valgos” but checks `UNLOCK: IC5` (Balthazar) and grants two `IC4` (Valgos). NXT preserves the actual original rule and reward; native details clarify the required Balthazar unlock separately so the player is not misled by the source title. The gift does not unlock Valgos in the Strongbox. Accepted gift proof allows those exact owned creatures to persist and fight without permitting further training of the locked species.

`IC16` depends directly on `IC14`, not `IC15`; this original dependency remains unchanged.

The unavailable source graph is:

| Excluded records | Missing original prerequisite |
|---|---|
| IS2, IS3, IS4, IS5 | IS1 |
| IUC10, IUC11 | IUC9 |
| IUC12 | IUC13 |

## Original artwork and reproducibility

`Tools/prepare_inferno_missions.py` reads restricted source literals and exact localization calls, never executes Flash source, and independently exports `inferno-missions-rules.json`, `inferno-mission-provenance.json` and `inferno-mission-art.json`. The normal asset preparation pipeline invokes it after Inferno building art is available. Every additional texture is registered in the editor import manifest.

Supplied quest popup artwork is used unchanged. Missing named Inferno icons or illustrations are explicitly marked as alternatives in the art manifest. Building alternatives reuse the existing source-pixel composites; four monster alternatives are unscaled first-frame crops of the original Zagnoid, Malphus, Valgos and Grokus atlases. No original image is overwritten, and no fabricated replacement illustration is introduced. The native dock can reuse the original Inferno skin and reward icons already shipped from the source SWF.

## Validation scope

`Tools/test_inferno_missions.py` independently compares all31 supported records against a JSON decode of the original38-record literal, checks the entire missing-prerequisite closure, exact rewards/localization/ordering, byte hashes and source-pixel artwork, and confirms import manifest coverage. Existing surface mission source and art tests continue to run unchanged.

`BYMInfernoMissionTests.cpp` exercises actual simulation commands and host save reloads: domain/ownership/private-state boundaries; over-capacity reward and Inferno-only XP; replay and numerical limits; claimed prerequisites and real timed Strongbox completion; the original IC5→IC4 gift and locked-stock bounds; partial/stale Housing consent with full nominal XP; single-collector attempts versus Collect All; and corrupted cross-domain, missing-evidence or unreachable mission saves.

These portable/source checks do not substitute for an Unreal Engine5.8 build, Windows cook/package, rendered native UI inspection, or live host/client playtesting. See the release validation report for checks actually executed.
