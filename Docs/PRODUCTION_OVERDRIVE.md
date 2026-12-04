# Original Production Overdrive

The original General Store product `POD` costs **200 Shiny** and doubles resource production for **12 hours**. Its original icon, title and description are loaded from the retained Flash source data. The host controls purchase eligibility, charge, revision and absolute expiry; a client cannot choose the multiplier or duration. An active POD cannot be extended by another purchase.

## Source effect

`BRESOURCE.productionValue` doubles the amount credited by each completed collector batch. It does not shorten the running production countdown. This applies to all four main-yard collectors, respects their existing capacity, damage, upgrade and raid gates, and retains the project setting that controls base production time. Resources already stored are not doubled. A purchase settles elapsed production before activating the new effect.

`BASE.getEmpireResources` doubles the income from owned MR3 resource outposts. The native map income accumulator integrates the boosted portion of an elapsed interval separately, retaining fractional credit and existing ownership/storage limits. Losing or abandoning an outpost removes its future income even while POD remains active. The map's displayed production rate follows the current factor.

`BFOUNDATION.AnimFrame` advances the primary resource animation counter by two while boosted. The native renderer applies that increment to original collector frames only, preserves the source copy-before-increment order and resets overshoot to zero. This last rule matters for odd frame counts: modulo wrapping would show the wrong frame. The original slow display cadence when monsters are present, paused poses and repeated snapshot handling remain unchanged. All existing collector atlases have a single animated primary layer; no source art was regenerated.

## Time and persistence

An optional `productionExpiresAt` value is stored in the existing host world's `economy.storePurchases` extension. Previous saves default to no POD. Invalid types, negative times and impossible future expiry values refuse loading without replacing the source save. Account `.sav` storage and world schema are unchanged.

POD expires during offline catch-up, pauses, full collectors and host downtime. Long elapsed intervals split at its expiry, preserving the remaining collector countdown. No per-second offline loop or new network polling is added. The owner sees the absolute expiry in `home.shop.productionOverdrive`; public collector data contains only the visible batch/factor/animation step, not the private store purchase ledger.

The Flash source has an exact-boundary inconsistency. Ordinary `GLOBAL.Tick` advances collectors before `STORE.ProcessPurchases`, so a batch completing exactly at the expiry can still receive the doubled amount. Flash catch-up calls those operations in the reverse order. NXT uses the ordinary online ordering consistently: a batch completing exactly at expiry receives the boost, then all later work and the current shop status use normal production. Offline and split host ticks produce the same result rather than changing payouts depending on how catch-up was invoked.

## Rival participation

Rivals use the same priced `shopBuy` request as players. The bounded NXT policy considers POD once every 97 decisions, requires four productive collectors and low resource balances, and leaves at least 250 Shiny after paying. It cannot grant free income or reset an active expiry. This decision policy is an NXT rival adaptation; the original game did not contain these rival bots.

## Verification

`BYMProductionOverdriveTests.cpp` covers the actual purchase path, all four batch amounts and unchanged clocks, capacity caps, expiry ordering, tick partitioning, save/reload, damage and administrative pauses, legacy/corrupt saves, public privacy, MR3 income/ownership/fractional credit, rival purchases and original animation increments/wraps. `VALIDATION.md` records the final executed results.

The portable checks compile actual production C++ with explicit Unreal substitutes. Native Unreal compilation, Slate rendering, material playback and Windows packaging were not executed in this environment.
