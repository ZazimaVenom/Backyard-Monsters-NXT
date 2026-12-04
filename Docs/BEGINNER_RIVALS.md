# Permanent beginner rivals

## Host configuration

`UBYMSettings::BeginnerRivalPercent` is an integer percentage, default **15**, exposed under Project Settings → Plugins → Backyard Monsters NXT → Rivals. Values are clamped to 0–100. The configured active bot count, not the number currently being viewed or the number of human accounts, determines the quota. Dormant saved bots outside the active cap do not inflate it.

| Active bot count | Default beginner quota |
| ---: | ---: |
| 0 | 0 |
| 1 | 1 |
| 7 | 2 |
| 20 | 3 |
| 100 | 15 |
| 1,000 | 150 |

Whole bots round upward. Selected identities are spread deterministically across the sorted active bot prefix. Increasing the population preserves the earlier selections at the same percentage. Changing the percentage may change membership; removing a bot from the beginner cohort allows its normal behavior to resume. There is no periodic reroll.

## Permanent starter profile

The beginner yard uses the same eleven original starter structure types as an ordinary new bot, with a deterministic varied placement: Town Hall (14), Housing (15), Flinger (5), Storage Silo (6), Hatchery (13), Monster Locker (8), Twig Snapper (1), Pebble Shiner (2), Putty Squisher (3), Goo Factory (4), and Cannon Tower (20). Every completed level remains one. Original source valuation gives these buildings **3,087 base XP**, which corresponds to **player level 2**. Collection and raid rewards do not add earned XP for this cohort.

The only unlocked and trained creature is **level-one Pokey (C1)**. Normal Housing and Flinger capacity is 250 housing, allowing **25 Pokeys** at ten housing each. Training uses the ordinary Goo cost and Hatchery queue. Raiding waits for the ordinary ten-Pokey readiness threshold; deployment, losses, shields, loot and RP use the normal host rules. Bot-selected targets remain early-game yards (Town Hall at most 2), outside advanced Map Room participation.

Beginner behavior is deliberately bounded to gathering, ordinary repairs, paid Pokey training and ordinary raids. It does not buy upgrades, spend Shiny, claim mission gifts, research/unlock monsters, build advanced structures, acquire Lab powers, use Catapults/Bunkers or capture territories. Host command validation enforces that restriction as well as the AI branch.

## Migration and persistence

The active role is derived from host settings and sorted bot identities; clients cannot choose it. `beginnerVersion: 1` is an optional validated marker in existing bot/world persistence. Older saves remain readable. Public yard/ranking responses identify a bot as a beginner only once its selected yard has actually been normalized.

A selected progressed bot receives a fresh, varied starter layout. Its ID, name, RP, wins/losses, shield, Shiny and log survive. Resource wallets are limited to starter storage, and existing ready Pokeys are retained only within starter capacity. Advanced buildings, armies, research, pending upgrades, boosts and mission-granted stock are removed consistently. Migration never grants a free replacement army.

An active invasion involving its home or owned territory delays conversion until the battle is over. Migration clears its advanced-map participation and releases only its owned non-home sites using normal ownership reindexing. It does not remove the home sector or other owners' cells/bookmarks. Human yards and nonselected rival profiles do not pass through this conversion.

A normalized beginner yard is not rebuilt on every startup. Its collected resources, damage, repairs, paid Pokey queues, protection, rank and battle history survive ordinary saves and restarts. A bot that leaves the cohort, progresses normally and later becomes selected again is normalized again.

## Finding opponents

Open **Rankings → Beginner rivals**. Filtering happens on the host before pagination, with at most 50 rows in a response. Rows retain the global RP rank and show the player level, Town Hall and beginner designation. **Scout** uses the existing yard-view command, then the normal Attack flow. Normal protection can temporarily prevent attacking an individual beginner rival.

The same compressed ranking stream remains in use. A late response for All rivals cannot replace the Beginner rivals page, and an empty cohort shows an explicit message. The host and all clients must be rebuilt from the same 0.2.9 source because the request RPC includes its filter.

## Validation boundary

This is an intentional NXT server-accessibility rule, separate from the original Flash game's rules. See `VALIDATION.md` for executed production-C++ and UI-command checks. Native UE5.8 Windows compilation, generated reflection, live Slate rendering, packaging and network play have not been run in this preparation environment.
