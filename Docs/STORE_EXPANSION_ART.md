# General Store source data and original artwork

Version 0.2.5 adds local presentation metadata for the original ordinary-overworld
resource top-ups and Hatchery Overdrive products. The existing `store-rules.json`
remains schema 1; its previous worker, decoration, mushroom, expansion, packing,
and speed-up fields keep their values. New fields are `products`,
`resourceBundleRules`, `hatcheryOverdriveRules`, and `storeProductArt`.

Version 0.2.6 retains those fifteen product rows exactly and adds **Production
Overdrive (`POD`)** and **Repair All Buildings (`FIX`)**, plus
`productionOverdriveRules` and `instantRepairRules`. Earlier rule values and
art records remain unchanged. The current catalog contains seventeen products
using sixteen distinct original images.

## Original sources and reproducible extraction

`Tools/prepare_store_rules.py` calls `Tools/prepare_store_products.py`. Both read
source data without executing ActionScript or Flash. To reproduce the rules:

```text
python Tools/prepare_store_rules.py --source Plugins/BackyardMMO/Content/Data/Original/Store
```

The retained source tree includes the original `STORE.as`, `STOREPOPUP.as`,
`STOREITEM.as`, `store_icon_CLIP.as`, `BUILDING13.as`, `BRESOURCE.as`, `GLOBAL.as`,
`storeItems.ts`, English localization, original exported icon PNGs, and original
`assets.swf`. `Original/Store/provenance.json` records their lengths and SHA-256
hashes. The SWF is reference data for preparation only; the game does not execute
it. Existing imported textures continue to supply the runtime art.

The parser reads SWF `SymbolClass`, sprite timelines, frame labels, placements,
and shape identities. It resolves the `store_icon_CLIP` symbol, ID 476, to the
actual product-specific shape at display depth 2. `STORE.Switch` selects this
same label on each item's `mcIcon`. The native card supplies the surrounding
frame; each product uses the original square illustration unchanged.

| Product | Original frame | Retained texture under `SourceAssets/` |
|---|---:|---|
| BR11 — Twigs 10% | 10 | `source_client/shapes/381.png` |
| BR12 — Twigs 50% | 11 | `source_client/shapes/383.png` |
| BR13 — Fill Twigs | 12 | `source_client/shapes/385.png` |
| BR21 — Pebbles 10% | 13 | `source_client/shapes/387.png` |
| BR22 — Pebbles 50% | 14 | `source_client/shapes/389.png` |
| BR23 — Fill Pebbles | 15 | `source_client/shapes/391.png` |
| BR31 — Putty 10% | 16 | `source_client/shapes/393.png` |
| BR32 — Putty 50% | 17 | `source_client/shapes/395.png` |
| BR33 — Fill Putty | 18 | `source_client/shapes/397.png` |
| BR41 — Goo 10% | 19 | `source_client/shapes/399.png` |
| BR42 — Goo 50% | 20 | `source_client/shapes/401.png` |
| BR43 — Fill Goo | 21 | `source_client/shapes/403.png` |
| HOD — Hatchery Overdrive Stage 1 | 23 | `source_client/shapes/405.png` |
| HOD2 — Hatchery Overdrive Stage 2 | 24 | `source_client/shapes/407.png` |
| HOD3 — Hatchery Overdrive Stage 3 | 25 | `source_client/shapes/409.png` |
| POD — Production Overdrive | 40 | `source_client/shapes/366.png` |
| FIX — Repair All Buildings | 2 | `source_client/shapes/366.png` |

POD and FIX resolve to the same original hammer/pick image. This is the actual
middle layer selected by both labels in the supplied Flash timeline, not a
replacement or a guessed icon. Their different frame numbers are retained in
the metadata and verified separately.

Every texture is the already imported 71 × 71 PNG exported from the original
70-pixel Flash bounds. Preparation verifies byte equality with the supplied
original. `storeProductArt.inputs` records individual hashes and sizes; tests
also compare these hashes with the existing asset manifest. This feature does
not regenerate, resize, recolor, replace, or add any `SourceAssets` files.

## Metadata contract and localization

`products` contains twelve resource rows followed by three Hatchery Overdrive
rows, then Production Overdrive and Repair All Buildings. Row order preserves
the earlier data; each row's original category order is explicit.
Each has `code`, `kind`, `name`, `description`, `texture`, `category`,
`categoryIndex`, `order`, and `sourceIcon`. Source categories are `Resources`
(index 1) and `Speed-Ups` (index 2). Resource ordering is Twigs, Pebbles, Putty,
Goo, with 10%, 50%, and Fill for each resource. Overdrives retain source positions
6, 7, and 8 within the Speed-Ups category. POD and FIX have source positions
4 and 5, before the Hatchery Overdrive stages.

Resource rows also provide `nameTemplate`, `descriptionTemplate`,
`noRoomDescription`, `resource` (zero-based), `resourceName`, `resourceNameKey`,
`mode`, and `fraction`. Original `str_top_*` messages supply the templates.
The resource name is already localized; `{quantity}` and `{total}` represent
the authoritative quoted grant and resulting resource balance. Native UI
formats these values with its usual number formatter. Static `name` and
`description` are readable fallbacks when no live quote is available. They do
not replace a dynamic quote's authoritative amount or price.

The original `storeItems.ts` resource values are placeholders. They are
deliberately not copied as fixed resource prices: `STORE.Setup` recalculates
them using the current capacity and stored resource amount.

Overdrive names/descriptions come from the exact `str_code_hod*_title2` and
`str_code_hod*_body2` localization keys used by the original store. Their
durations/prices come from `storeItems.ts`, and their multipliers come from
`STORE.ProcessPurchases`:

| Product | Shiny | Production speed | Duration |
|---|---:|---:|---:|
| HOD | 30 | 4× | 3,600 seconds |
| HOD2 | 50 | 6× | 3,600 seconds |
| HOD3 | 100 | 10× | 3,600 seconds |

POD uses `store_pod_title` and `store_pod_desc` from the exact source localization
calls. Its source price is **200 Shiny**, duration **43,200 seconds**, and effect
multiplier **2**. The title and description retain the original wording.

FIX uses `str_repairbdgs` and `desc_repairbdgs`; the latter is retained as a
`descriptionTemplate` with `{count}` for the host's **active repair count**
(`repairCount`). That is distinct from every damaged building the purchase will
heal (`damagedCount`). The original TypeScript price `[1]` is a placeholder and
is deliberately not exposed as a fixed price. The host supplies the live quote.

Immutable artwork and prose stay in the client package. This metadata must
never override the server quote's price, quantity, capacity, XP, revision,
availability, remaining boost time, or purchase result.

## Source rules and explicit boundary

For 10% and 50% top-ups, the original checks
`current + capacity * fraction < capacity` with a strict inequality. Fill is
available when capacity exceeds the current amount. Prices use
`ceil(pow(sqrt(rawQuantity / 2), 0.75))`; the granted resource is
`ceil(rawQuantity)` and XP is `ceil(rawQuantity * 0.3)`. Price and XP use the
raw quantity before the resource grant is rounded. Tests reject source drift
in the price, rounding, prerequisite, and strict-capacity expressions.

All Hatcheries share the strongest active Overdrive: Stage 3, then Stage 2,
then Stage 1. Multipliers do not stack. The source uses a single non-incrementing
purchase per tier and requires a Hatchery. `BUILDING13` deducts accelerated work
from production countdowns. The source deletes an expired purchase only when
its end time is less than the current time, while its effect is already zero
at equality. NXT expires the record at equality; this explicit boundary
adaptation is recorded in `hatcheryOverdriveRules`.

Production Overdrive doubles each completed collector batch, subject to normal
collector capacity; it does not divide the collector's production countdown.
`BRESOURCE.productionValue`, `BFOUNDATION.AnimFrame`, and
`BASE.getEmpireResources` also establish doubled source animation cadence,
displayed resource rates, and empire income. Preparation checks all these source
expressions and the strict active-expiry gate in `STORE.ProcessPurchases`.

Repair All's quote counts currently repairing buildings. It sums only repair
times **greater than 300 seconds**, then adds **10 Shiny per such long repair**
to `GetTimeCost(sum)`. At purchase, the original `BuyB("FIX")` restores every
damaged `BFOUNDATION` to maximum health and calls `Repaired()`. Preparation checks
the distinction between quote targets and effect targets, and rejects drift in
the free threshold, surcharge and completion calls.

This catalog is scoped to ordinary home-yard resource bundles and Hatchery
Overdrive, Production Overdrive and Repair All Buildings. Inferno products,
subscriptions, external payment flows and event products remain outside this
addition.

## Validation

```text
cd Tools
python -m unittest test_store_expansion_source test_workers_store_source -v
```

These checks cover reproducible extraction, original file hashes, existing
manifest compatibility, resource order, localization, original multiplier and
price tables, rejection of changed formula/gate expressions, missing SWF
labels, truncated SWF input, and invalid item literals. They validate source
preparation and provenance; native simulation tests and Unreal packaging/UI
checks cover separate runtime and engine behavior.

The 0.2.6 preparation adds four source tests for POD/FIX prices and localization,
batch/animation/empire semantics, dynamic repair quotes, shared original artwork,
missing new labels and nine source-expression mutation controls. The focused
Store preparation/provenance suite contains 25 tests.
