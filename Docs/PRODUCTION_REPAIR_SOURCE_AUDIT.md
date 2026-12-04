# Production Overdrive and instant repair: source audit

Audited against the supplied original Flash/client source for the 0.2.6 milestone. Source paths below are relative to that source tree. The retained copies are under `Plugins/BackyardMMO/Content/Data/Original/Store` where included by the preparation pipeline. This document records rules and deliberate host adaptations; it is not an Unreal test result.

## Production Overdrive (`POD`)

`server/src/game-data/store/storeItems.ts:983–990` specifies **200 Shiny**, **43,200 seconds (12 hours)** and double harvester production. `client/scripts/STORE.as:2413–2417` resolves the active purchase into a multiplier of two.

The effect changes **the amount awarded by each completed production batch**, not the time between batches. `BRESOURCE.as:424–433` multiplies `productionValue`; `Produce` adds that value and clamps to the collector's capacity. Damage-related countdown behavior, existing fractional progress, collector capacity and collection remain their separate rules. `BFOUNDATION.as:1499–1507` doubles the collector animation's frame advance. `BASE.as:4805–4809` doubles the displayed production rates, and `BASE.as:5463–5468` applies the multiplier to GIP/empire resources as well.

The selected-resource-building shortcut is `STORE.ShowB(3,1,["POD"])` in `BUILDINGINFO.as:617`. The original Speed Ups grouping places POD after the four construction speedups and before FIX and the Hatchery Overdrive tiers (`STORE.as:206`).

The original has a boundary-order discrepancy. During ordinary online `GLOBAL.Tick`, buildings tick at line1119 before `STORE.ProcessPurchases` at line1133. A batch completing exactly at the expiry timestamp can therefore use the previous multiplier, because `BRESOURCE.productionValue` checks `expiry >= timestamp`. `ProcessPurchases` then clears the multiplier using a strict `expiry > timestamp` condition. Offline catch-up calls purchase processing before building ticks (`BASE.as:1912–1921`).

NXT normalizes these two source paths into one deterministic host rule: the final batch ending exactly at expiry receives the previous boost, following batches do not, and current active/rebuy status becomes inactive at the expiry timestamp. The same segmented calculation is used online and during catch-up. Continuous empire-income integration uses the actual overlap with the active interval, where the single endpoint has no measurable duration. Advancing the yard to purchase time prevents retroactive boosts.

## Repair all buildings now (`FIX`)

The source item record's placeholder price is replaced by `STORE.CalcCost` at lines383–396. Let `N` be the number of **actively repairing** buildings. Among those, take only buildings whose integer remaining repair time is **greater than 300 seconds**. Let `L` be their count and `T` the sum of those remaining times. The exact price is:

`GetTimeCost(T, true) + 10 * L`

`GetTimeCost` (`STORE.as:162–170`) returns zero for at most300 seconds, otherwise `min(ceil(T * 20 / 3600), floor(sqrt(T * 0.8)))`. The fee uses the **sum**, not the longest repair. Active repairs with300 seconds or less do not add time or the10-Shiny fee. If every active repair is short, FIX is free. Eligibility requires at least one active repair (`STORE.as:1094–1098`, `1669–1673`).

Remaining time uses integer truncation, not rounding up. `_repairTime` is an integer (`BFOUNDATION.as:194`); its update uses the deficit divided by `ceil(maxHealth / min(3600, sourceRepairTime))` (`2859–2864`). The estimated helper at816–826 also truncates. Consequently300.99 seconds is quoted as300 under the original integer-time rule. Existing NXT administrative timing multipliers continue to govern the actual repair clock.

The purchase then restores **all damaged buildings**, including damaged buildings that were not repairing (`STORE.BuyB:2149–2157`). It calls `Repaired`, which clears the repair flag, restores maximum health and refreshes Housing/UI (`BFOUNDATION.as:2026–2034`). It does not finish construction or upgrades, spend resources, refund paid queues, release construction workers, or award construction XP. Existing work resumes under its normal rules after health is restored.

### Access when the Store is damaged

The FIX shortcut calls `STORE.ShowB(3,1,["FIX"],true)` (`STORE.as:833–834`). The force argument bypasses the Store's operational-health gate but still requires an existing main-yard Store object (`ShowB:610–614`). `BUILDING12` creates that object only after completed construction or loading an already constructed Store. A completed damaged or destroyed Store can therefore access FIX; a missing or unfinished Store cannot. Other purchases retain their ordinary Store eligibility.

### Starting repairs and the source pricing quirk

The post-load damaged-yard popup's Repair Now action starts every idle damaged building repairing before opening FIX (`BASE.as:2084–2099`). The equivalent post-defense action does the same (`ATTACK.as:1078–1090`). Their free Start Repairs counterparts also start all damaged buildings.

However, the source also exposes a direct Repair All shortcut when the selected building is already repairing and at least two buildings are damaged (`BUILDINGINFO.as:100–108`). That shortcut opens FIX without starting the other repairs (`530–531`). `WMIROUNDCOMPLETE.RepairAllClicked:253` also opens it directly. Therefore the supplied source can quote one short active repair for zero Shiny and heal other idle damage. This is a source quirk, not a reason to silently replace the original price with a new all-damage fee. NXT retains the distinction between starting ordinary repairs and purchasing FIX, and documents the active-repair price versus the all-damage effect.

## Original artwork and host adaptations

The original SWF's `store_icon_CLIP` symbol476 resolves POD frame40 and FIX frame2 to the same middle-layer shape366 at depth2. Both use the already retained `source_client/shapes/366.png`. The shared icon is source-derived; no replacement image is invented.

Purchases remain server-authoritative. Host quotes, maximum accepted cost, purchase revisions, repeat rejection, ownership checks, invasion restrictions and saved absolute expiry protect the native client/server implementation. These are NXT transport/authority adaptations to source client-side actions. They do not add an account service or change established account/world-save formats. Rival purchasing remains a separately documented bounded NXT policy using the same host commands.

Monster Lab remains separate work. Its ten powers require actual hit/death callbacks, invisibility/targetability, poison, blink, offensive projectile impacts and saved combat state; exposing research without those effects would not complete that feature.
