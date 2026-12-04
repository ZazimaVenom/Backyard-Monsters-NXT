# Creature Carnage source data and artwork

The event uses the ten authored Creature Carnage yards from the supplied source, in their original order. `Tools/prepare_creature_carnage.py` reads restricted TypeScript/Flash literals; it does not execute that code. Its retained originals under `Content/Data/Original/CreatureCarnage` make the narrow conversion reproducible without another source download.

| Stage | Original base ID | Buildings |
| --- | --- | --- |
| 1 | 906 | 12 |
| 2 | 907 | 15 |
| 3 | 908 | 27 |
| 4 | 909 | 37 |
| 5 | 910 | 16 |
| 6 | 911 | 27 |
| 7 | 912 | 79 |
| 8 | 913 | 21 |
| 9 | 914 | 43 |
| 10 | 915 | 89 |

All 366 building records preserve the original IDs, coordinates, attained levels and optional collector fields. An absent `l` means level one. Each layout contains exactly one Town Hall; the source objective is its destruction. Source resource balances and maximum fields are retained independently, as are collector `st`, `cP`, `pr` and `rCP` values. The original templates have no resident monster roster or Bunkers, so no defensive army has been invented. Every source yard uses seed zero. The established native projection converts the preserved negative source coordinates into the playable flat yard.

`creature-carnage-art.json` identifies nine existing source images: the event title, main illustration, original reward card, Vorg portrait, start/end cards and three promotional cards. Every image is already imported by the established asset manifest and matches the supplied file byte for byte. The native event window reuses the existing original bone frame and stone buttons. No art has been generated, redrawn, recolored or substituted. The existing Vorg atlas has 32 direction columns and three animation rows; its combat implementation is documented separately.

The original six-day duration, Town Hall 2–4 eligibility, Town Hall 5 unblock-only fallback, building requirements and 24-hour failed-yard repair interval are extracted and retained with source hashes. NXT's host-calendar timing and authoritative progress replace the original remote-service calendar and client-reported score. These are explicit hosting adaptations, not a claim that the old Flash service is running.

`python3 -m unittest discover -s Tools -p test_creature_carnage_source.py -v` verifies source re-extraction, all retained hashes, complete layouts, catalog level support, original resource/collector records, absent defenders, import coverage, reward artwork and pipeline registration. Native UE5.8 rendering and Flash pixel comparison have not been executed in this environment.
