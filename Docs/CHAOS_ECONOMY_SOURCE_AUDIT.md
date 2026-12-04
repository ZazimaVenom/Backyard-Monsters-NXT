# Chaos economy and Inferno store source audit

The authored rules are extracted from the supplied Flash source, retained with provenance under `Content/Data/Original/Chaos` and `Original/Store`. `Tools/prepare_chaos_rules.py` and `prepare_store_products.py` read literals and source expressions without executing Flash. Generated `chaos-rules.json` preserves raw floating-point prices as well as the integer material debit.

## Buildings and currency

Chaos Factory (133) and Chaos Lab (134) belong in the surface backyard. Both spend the owner's separate Inferno resources. Original `BASE.isInfernoBuilding`, `BFOUNDATION` construction/upgrade, and `SiegeFactory`/`SiegeLab` charge paths select the Inferno wallet. No surface resource substitution is used.

The original requirement sentinel 999 means Under Hall level, through `INFERNOQUAKETOWER.UNDERHALL_ID`, `BUILDING14.UNDERHALL_LEVEL` and `GLOBAL.StatGet`. It does not mean an unimplemented building. Original quantities are indexed by Under Hall level, and each building is limited to one after Inferno unlock. The Factory additionally requires a completed Chaos Lab. Research requires Lab level at least the next weapon level.

| Building | Levels | Initial Bones | Initial Coal | Initial seconds | Initial HP |
|---|---:|---:|---:|---:|---:|
| Chaos Factory | 1 | 1,500,000 | 1,500,000 | 86,400 | 10,000 |
| Chaos Lab | 10 | 600,000 | 600,000 | 43,200 | 10,000 |

`YARD_PROPS.as` contains all ten Lab construction levels. Every level has a 3,600-second full repair time. `SiegeBuilding.as` supplies the actual 100-pixel collision square; the nominal catalog image size of 90 pixels is not the collision footprint. Generic construction, cancellation, upgrades and building speedups share the established worker lifecycle, with material debit/refund explicitly routed to Inferno and Shiny paid from the primary account.

## Research, production and stock

The three original weapons are Marilyn Monstroe (`decoy`), Candy Jars (`jars`) and Loot-O-Tron 5000 (`vacuum`). Each begins locked at level zero and has ten research levels. Factory and Lab have independent single-job slots. The Factory can produce or hold only one completed weapon across all types.

Original completion carries no XP award. Research survives recycling the Lab. A stocked weapon uses its current researched level when launched; combat snapshots the level at launch. Building recycling or upgrading is blocked by its active Chaos job, and Factory recycling is also blocked by stored stock.

The start/open threshold is 50% health. Paid job time pauses only while destroyed, and resumes when repair starts even below 50% health. This distinction follows `SiegeBuilding.Tick` and `BFOUNDATION.Repair`; applying the usual 50% production threshold would change the game. Weapon jobs do not consume a worker and do not inherit Sharper Tools or the monster research multiplier.

Original `BASE.Charge` floors each material independently. Shiny conversion uses the raw source total: `ceil(pow(sqrt(rawTotal / 2), 0.75))`. Time conversion is zero through 300 seconds, otherwise the smaller of `ceil(seconds * 20 / 3600)` and `floor(sqrt(seconds * 0.8))`, using the source integer-second argument. Full instant purchase costs the full raw material equivalent plus time. Buying missing materials costs only missing resources and retains the normal timer. Finish Now purchases only the remaining time.

Cancellation returns 100% of the recorded material debit, capped by current Inferno storage, and never refunds Shiny. Recording paid amounts deliberately closes an original exploit where concurrent research could increase the refund for an older Factory job. Prices, capacity, selected building, job identity, target level and monotonic revision are recomputed/validated by the host before any mutation.

The existing Unreal `.sav` world serializer carries the optional Chaos extension. Existing saves without it receive no free research or stock. New records validate bounded source levels, original paid costs/durations, owning buildings, stock uniqueness and the completed Inferno prerequisite. Private job data is exposed only to its owner. Beginner rivals cannot enter this progression; ordinary rivals use the same paid runtime operations.

## Inferno store

Original `STORE.as:210` supplies the Inferno grouping. The current Map Room 3 branch contains PRO1/2/3 and TODI, excluding EXHI. Supported Inferno purchases retain original resource bundles BR11I–BR43I, five ENLI tiers, BIP, HODI/HOD2I/HOD3I, FIX and the permitted protection/tower products. Surface BEW, POD, BST and monster combat boosts are not accepted in Inferno. Source `MUSHROOMS.Setup` creates mushrooms only in the surface main yard.

`STORE.ShowB` explicitly bypasses the General Store building/health gate when `!BASE.isMainYard`; `BASE.isMainYard` excludes Inferno. The Inferno shop and FIX therefore do not require a General Store building. Surface access retains its existing prerequisite.

| Product | Original price | Original effect |
|---|---:|---|
| HODI | 30 | Incubators run at 4× for 1 hour |
| HOD2I | 50 | Incubators run at 6× for 1 hour |
| HOD3I | 100 | Incubators run at 10× for 1 hour |
| TODI | 600 | Tower damage +25% for 24 hours |
| ENLI | 50, 100, 150, 200, 250 | Five successive yard expansions |
| BIP | 50 through 500, step 50 | Current owned yard storage +10% per tier |

Packing and expansion purchases are per-yard. The owner's primary Shiny wallet is projected only for an authorized secondary-yard operation and committed back; the secondary saved balance remains zero. Original resource-bundle availability uses strict `balance + capacity * fraction < capacity`; prices and XP use unrounded quantity, the resource grant uses its ceiling, and capacity is checked again when buying. Unlocked owners can also buy Inferno material bundles from their surface store.

Store metadata now contains 43 products using 41 unmodified original SWF-exported icon images. Every existing 25-product surface entry and prior rule block is unchanged. New entries resolve original Inferno resource names, Incubator labels, Tower Overdrive description and artwork frame labels, with SHA-256 provenance. Native test bodies cover economy, replay, routing, repair, domain isolation and construction. Python source tests cover retained-source reproducibility and source drift; portable execution is not an Unreal UHT/UBT or Windows packaging build.
