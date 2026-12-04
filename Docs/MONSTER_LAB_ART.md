# Monster Lab research data and original interface artwork

The Lab preparation reads the supplied `MONSTERLAB.as` literal table and retains its ten ordinary overworld powers in the popup's original numeric order: Bolt, Fink, Bandito, Fang, Eye-ra, Brain, Project X, Wormzer, Teratorn and D.A.V.E. Each power has three research levels. `lab-rules.json` contains the original Putty costs, research durations, Lab-level requirements, monster-training requirements and localized names/descriptions. The parser does not execute ActionScript.

The original research prerequisite requires a completed Locker unlock, Lab level at least the target ability level and monster training level at least one greater than the target ability level. Instant ability purchase has its original full-time-plus-Putty Shiny formula, while finishing a paid active job uses remaining time through SP4. These are recorded separately. Host commands independently validate ownership, current progression, activity, price and purchase consent; presentation metadata does not authorize a transaction.

The `sourceEffect` arrays and `abilityLabel` strings preserve the original popup's display data. They are explicitly **not executable combat rules**. Some source UI values differ from the active creep classes, notably Bandito, Brain and Project X. Combat must follow the audited active classes; neither local metadata enrichment nor this preparation tool may change combat behavior from those UI arrays. Unused Octo-ooze/Fission localization does not create an eleventh power.

`lab-art.json` references all **30 original Lab portraits**: each of the ten powers has the exact source `popups/C*-LAB-150.png` detail picture, `-75.jpg` status picture and `-50.jpg` list picture. Bandito's original small image is **48 × 50**, so it must retain its aspect ratio inside the list's 50 × 50 picture area. The other small images are 50 × 50; detail/status images are 150 × 150 and 75 × 75. No image is painted, rescaled or substituted by this tool.

The original SWF resolves `MONSTERLABPOPUP_CLIP` to symbol **1731** and `MONSTERLABITEM_CLIP` to **2527**. The retained evidence includes both popup frames, the row display list, named child placements, source text bounds and font parameters, original progress-bar frames and normal button frames. The list uses a 60-pixel row pitch, a 50-pixel image at `(5, 5)`, a label at `(57.5, 7)` and a scrollbar at source x=190. These provide native layout references; they do not claim identical Unreal rendering.

| Role | Original SWF shape | Retained texture |
| --- | --- | --- |
| Popup frame | 1 | `source_client/shapes/1.png` |
| Normal button | 8 | `source_client/shapes/3032.png` (the existing byte-identical deduplicated alias) |
| Detail panel | 1710 | `source_client/shapes/1710.png` |
| List border | 1718 | `source_client/shapes/1718.png` |
| List row | 2521 / 2524 | Original row background and outline |
| Small picture frame | 2525 | `source_client/shapes/2525.png` |
| Detail/status picture frames | 241 / 1721 | Original 150/75-pixel borders |
| Level badge | 2143 | `source_client/shapes/2143.png` |
| Progress track / fill / next level | 1346 / 1577 / 1433 | Original progress-bar shapes |

All **43 referenced images** were already retained and imported by the prior release. `inputs` records each source path, SHA-256 and actual pixel dimensions. Relevant original scripts and English localization are retained under `Content/Data/Original/Lab`; the complete original SWF is already retained under `Original/Store/client/scripts/_assets/assets.swf`. Every displayed source record can be reconstructed from these retained inputs. The preparation writes only the new Lab data and retained source references, leaving every `SourceAssets` file untouched.

The existing building catalog already contains Lab type **116**, its three original cost/prerequisite levels, ordinary quantity limits, thumbnail, all static/damaged/destroyed images and the three original research-animation layers. Runtime enablement and animation presentation are separate integration work; this data tool does not modify the existing building catalog.

Reproduce this preparation with:

```sh
python Tools/prepare_monster_lab.py --source /path/to/backyard-monsters-refitted
python -m unittest discover -s Tools -p test_monster_lab_source.py -v
```

Sixteen source/provenance tests cover all thirty prices/durations, progression requirements, separate instant/active-job pricing metadata, original localization, actual SWF symbol/display-list reconstruction, imported texture presence, original pixel bytes and the non-square Bandito picture. Required negative controls reject a changed monster-level prerequisite and nonpositive research cost. Repeated preparation is deterministic and leaves source assets unchanged. These checks do not execute Unreal, native widget geometry, rendering, research or combat; those require their own host and target-engine validation.
