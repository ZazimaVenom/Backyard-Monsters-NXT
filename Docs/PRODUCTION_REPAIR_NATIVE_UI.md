# Production Overdrive and yard repairs in the native UI

General Store → Speed Ups keeps the existing building-work page and now labels its second page **Boosts & Repairs**. This page follows the original source grouping: Production Overdrive (`POD`), Repair All Buildings (`FIX`), then Hatchery Overdrive stages 1–3. Both new products use their original localized names, descriptions and the source hammer icon at `source_client/shapes/366.png`.

Production Overdrive shows the host's 200-Shiny price, twofold harvest effect and twelve-hour duration. The owner sees its active countdown in the store and in collector details, which also have a direct store shortcut. The existing collector status continues to show the host's actual batch amount and normal cycle duration. The bonus doubles completed harvest batches and owned territory income; it does not halve the collector countdown.

Repair All Buildings shows two distinct host counts: repairs already in progress, which the original pricing uses, and all damaged buildings affected by the instant purchase. Its original description substitutes the active-repair count; the confirmation explicitly discloses the complete affected count. It also explains that construction and upgrades retain their remaining work.

The paid repair action freezes the host's purchase revision, maximum Shiny, repair identity, maximum missing health and affected count. A larger price/damage/count or changed building/job identity disables confirmation. A cheaper offer with less damage and the same identity remains acceptable. The host checks every field again before spending Shiny. A damaged General Store does not replace the repair product's own eligibility with the ordinary store gate.

**Start all repairs (free)** is a separate action on the repair store page and in damaged-yard building details. It starts ordinary gradual repairs through the host's `repairAll` command; it does not buy instant repair, spend Shiny, finish upgrades or require a General Store. Its availability comes from `home.shop.canStartAllRepairs`. The instant purchase remains a separate review and confirmation.

All new product artwork keeps the existing fixed 72 × 73 store frame. Explanations use explicit text widths, the lists/details scroll, and confirmation actions remain outside the scroll area. Existing resource ordering, Hatchery shortcuts, construction cards and Planner navigation are retained.

## Native test coverage

`BackyardMMO.UI.ProductionOverdriveAndYardRepair` creates an actual host snapshot, passes it through the production controller's local metadata enrichment and uses the real widget builders. It checks original labels/icons and order, confirmation geometry over four viewports and three DPI settings, actual purchase payloads accepted by the simulation, changed repair identity/damage, smaller quotes, pending/cancel behavior, the production clock/shortcut and free repair without Shiny spending. The existing Store test is updated for the five-product boosts/repairs page.

These native Slate tests are included but have not been executed here because Unreal Engine is unavailable. Portable extracted-helper checks and source validation are separate evidence; they do not establish native rendering, UHT/UBT compatibility or Windows packaging.
