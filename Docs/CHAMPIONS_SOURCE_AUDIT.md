# Champion source audit — Backyard Monsters NXT v0.3.3

This audit describes the supplied `backyard-monsters-refitted` source and the
source-derived data prepared for NXT. It is not a claim that the complete Flash
game, its events, or Unreal runtime behavior has been validated. The authoritative
active rules for this update are the source's **Map Room 3** rules.

## Source and scope

`Plugins/BackyardMMO/Content/Data/champions-rules.json` contains all five Champion
definitions, exact stat arrays, MR3 diets, separately retained older-world diets,
prices, building requirements, lifecycle contracts, source labels and source-file
hashes. Original source bytes are retained under `Content/Data/Original/Champions`.
The existing retained `Original/Store/client/scripts/_assets/assets.swf` supplies
the original projectile symbol trace. No original image has been rewritten.

| Champion | Source class | Evolution / art | Acquisition in this update |
| --- | --- | --- | --- |
| Gorgo, G1 | Basic | Six levels | Ordinary free Cage raising |
| Drull, G2 | Basic | Six levels | Ordinary free Cage raising |
| Fomor, G3 | Basic | Six levels; flies from level 3 | Ordinary free Cage raising |
| Korath, G4 | Basic, initial power level 0 | Six evolution levels; separate event powers | Locked; source event rewards and Inferno feeding dependencies are not implemented |
| Krallen, G5 | Special, initial power level 0 | Five stat levels, three power-level atlases | Locked; requires the separate King of the Hill system |

`CHAMPIONCAGE.CanTrainGuardian` (line 459) requires a basic Champion with a positive
power level. This makes G1–G3 the ordinary starting choices. Korath cannot be
invented as a Town Hall unlock: the active refitted server grants its reward at
Monster Madness scores 42,000,000 / 94,500,000 / 160,125,000, corresponding to
Korath / Breath of Fire / Fists of Doom. `WrathOfTheChampion.doesQualify` explicitly
excludes MR3. Krallen's Cage popup is a separate KOTH page, with goal markers
1,000,000,000 / 1,500,000,000 / 2,000,000. Those values are retained as source
evidence, not implemented as new farming or Shiny unlock routes.

The client lifecycle is the complete source for feeding, selection, freezing and
UI eligibility. The refitted server `championStats.ts` corroborates health and
combat stats but does not define the full diet/lifecycle. Its `ChampionSchema.ts`
and defender `championHandler.ts` demonstrate persisted fields and ensure an
attacker's report cannot increase a defender's health. NXT must make all those
actions authoritative on the host instead of trusting Flash-style client saves.

## Building and ownership rules

| Building | Cost: Twigs / Pebbles / Putty / Goo | Time | Prerequisites | Health |
| --- | --- | --- | --- | --- |
| Champion Cage, 114 | 500,000 / 500,000 / 250,000 / 0 | 86,400 s | Town Hall 4 | 10,000; source damage override is invulnerable |
| Champion Chamber, 119 | 500,000 / 500,000 / 250,000 / 0 | 86,400 s | Town Hall 4 and Cage 1 | 16,000 |

Both have one building level and a quantity limit of one from Town Hall 4 onward.
Those catalog costs and requirements were already correct in v0.3.2 and remain
unchanged. Source footprints are 160×160 and 100×100 Cartesian pixels respectively.

`CHAMPIONSELECTPOPUP.RaiseGuard` (72) and `CHAMPIONCAGE.SpawnGuardian` (620) raise a
level-one Champion for no resource/Shiny fee and without a hatching timer. It starts
at full health, zero feed progress, zero bonus, and a first feeding due 23 hours
later. There is one active **basic** Champion, and no duplicate owned type. Freezing
one basic Champion permits raising a different type. There is no source
Chamber-level slot capacity; storage is constrained by unique Champion types.
Krallen's special-class coexistence is distinct from this ordinary ownership rule.

## Feeding, evolution and maximum-level bonuses

`CHAMPIONCAGE._guardians` is the active MR3 literal. `setFeedProps` changes diets
only outside MR3. In particular, Drull's MR3 fourth diet is **5 Bandito and 18 Fang**;
the older-world diet is 10 Bandito and 15 Fang. It must not be silently substituted.

| Current evolution level | Feeds required to evolve | Feed interval |
| --- | --- | --- |
| 1 | 3 | 82,800 s (23 hours) |
| 2 | 6 | 82,800 s |
| 3 | 9 | 82,800 s |
| 4 | 12 | 82,800 s |
| 5 | 15 | 82,800 s |

`CHAMPIONCAGE.FeedGuardian` (683) consumes the required healthy, housed trained
monsters immediately and atomically. The walkers approaching the Cage are
presentation; they do not defer the economic transaction. Evolution resets feed
progress, resets the feeding deadline, changes stats/art and restores full health
(`ChampionBase.levelSet`, 731).

When hungry, paying the current level's `feedShiny` replaces one monster feed.
While waiting, the original UI offers **instant evolution**, priced as
`2 × feedShiny × remaining feeds`, instead of allowing the paid one-feed action.
This comes from the actual popup handlers (`EvolveClickB`, 1230; `InstantClick`,
1247). The literal `evolveShiny` array is retained but does not control this button.

Level six has three daily bonus tiers rather than further evolution. Each feeding
raises the tier up to three. Once hungry at tier three, a normal or paid feeding
maintains the bonus and renews its timer. An early paid bonus costs twice its normal
Shiny price; early feeding at tier three is disabled. The source `bonusFeedTime`
literal says 24 hours, but the active `FeedGuardian` code resets `feedTime`, which
is **23 hours**. On a bonus feed it adds the new tier's full bonus-health value and
clamps to the new maximum; it does not add only the difference between tiers.

After a feeding deadline plus the 86,400-second starvation grace, ordinary
Champions lose feed progress or one level-six food bonus; evolution never drops.
The legacy client has session-only `_warnStarve` flags and inconsistent catch-up
handling. In `BASE.ProcessC`, unrelated building deadlines determine the elapsed
seconds passed to Champion ticks: pre-level-six progress loses at most one feed
per loaded instance, whereas level-six bonus decay can subtract that entire
elapsed-seconds count. NXT deliberately uses an explicit host policy: **one loss
per observed expired deadline, then the next feeding deadline becomes host time
plus 23 hours**. Server downtime does not trigger a batch of multiple losses.
Continued hosting can trigger subsequent losses at their new deadlines; client
session flags cannot grant permanent starvation immunity. Feeding becomes ready
strictly after its deadline, while equality still permits freezing, as in the
original UI.

## Health, names, freezing and release

`ChampionBase.tickBPen` (1044) heals by `int(maxHealth × 5 / healSeconds)` each
five-second healing interval. Ordinary evolution healing times are 3,600 / 7,200 /
14,400 / 28,800 / 57,600 / 115,200 seconds. Paid healing quotes the missing-health
fraction of that time using `STORE.GetTimeCost(seconds, false)`: the ordinary
five-minute free speed-up waiver **does not apply**. The price is the smaller of
`ceil(seconds × 20 / 3600)` and `int(sqrt(seconds × 0.8))`, after converting the
missing-health time to an integer. Full healing charges once and fills current
maximum health. Health zero means injured/retreated, not a deleted owned Champion.

`CHAMPIONNAMEPOPUP.Accept` (26) permits at most 12 characters. An empty name becomes
the original Champion name. Native text should also be safe for its UI and logs.

`CHAMPIONCHAMBER.FreezeGuardian` (103) requires a full-health active basic Champion
whose feed deadline is not earlier than now. It stores the *remaining* feed time
and marks the Champion frozen. `ThawGuardian` (143) requires a fully repaired
Chamber and no active basic Champion. It restores the remaining timer relative to
now and retains level, health, feed progress, food bonus, event power and name.
Frozen Champions do not starve and remain safe even if the Chamber is destroyed.
Neither action charges resources or Shiny. A Chamber containing frozen Champions
cannot be recycled; the Cage likewise cannot be recycled with an owned active
Champion.

The source removal action is **juicing**, entered through Monster Juicer building
9 (`BUILDINGINFO.Special` → `CHAMPIONCAGE.ShowJuice` → `changeModeJuice`). It is a
permanent loss of that Champion's progression. `BUILDING9.BlendGuardian` triggers
the blending presentation but the guardian branch does not create resource
packages. NXT must not invent a Champion Goo refund. A plain “release” affordance,
if used by the native UI, must clearly disclose the permanent loss and preserve
the required Juicer gate.

Persisted source fields are type, health, evolution level, feed deadline, feed
count, food bonus, event power, custom name and status. Normal/frozen/juiced statuses
are 0/1/2. These belong in the existing host world state alongside the yard and
bot data. The baseline's separate host world save format remains unchanged;
account files continue using Unreal `.sav`. Champion state is not stored in
client-owned account files or an external service, and this update does not
migrate the world/bot save format.

## Combat and original presentation

The active simulation clock is 72 Hz. Ordinary Champion attack delay is 56 ticks,
with the literal cooldown boundary making repeat attacks take **57** calls. Fomor
uses 8/9 ticks. Raw movement speed is divided by two in the constructor and by two
again during movement, so it is `rawSpeed × 72 / 4` source pixels per second before
mode modifiers. Defense applies a 1.5 movement multiplier.

For Gorgo and Drull's direct attacks, the Champion loot modifier of 1.5 adds to
MonsterBase's base 0.5 multiplier, yielding 2. Fomor's projectile instead passes a
`DummyTarget` to `BFOUNDATION.modifyHealth`, so that impact uses the default
multiplier of 1. Source harvesting occurs only when the hit leaves the building
alive. Resource harvesters debit their stored production; storage buildings choose
a nonempty resource bank and credit 90% in the active MR3 normal-attack branch.
Native per-hit harvesting follows those distinctions while retaining NXT's storage
cap. The existing victory-only `InvasionLootFraction` uses the remaining bank;
previously harvested resources are history, never a second payout. The legacy
under-level-20 loot boost and resource overflow policy are not introduced here.

Original healing projectiles apply only 10% of their healing to a G-prefixed
Champion. Voluntary withdrawal keeps the Champion targetable while walking back;
only its completed retreat removes it from target selection.

Fomor's 250-pixel aura excludes itself, includes friendly ground/flying/invisible
monsters, checks every 30 ticks, and does not stack with itself. The level's buff
plus food bonus determines speed/attack-rate factor `1 + 2 × buff` and incoming
damage factor `(1 - buff)`, compounded with other armor. Its original projectile
is **FIREBALL_CLIP frame 3**, verified from SWF sprite 2550 to shape 2549 with an
identity transform. The existing original `source_client/shapes/2549.png` is used
unchanged, with source pivot 4.5/4.5. It is not the ordinary frame-one fireball or
frame-two healing ball. Fomor's original recipient glow is recorded separately.

`champions-art.json` maps all 27 original Champion atlases to complete cells:
16 facing columns, state rows and no padding. Champion facing subtracts 45 degrees;
each animation step takes eight 72-Hz ticks, giving 9 frames/second. Per-level
pivots come from the Champion offset arrays rather than generic monster pivots.
Stats portraits, evolution portraits and stock icons use existing source files.
The evolution panel uses `monsters/Gx_Ln-150.png` for the current stage and
`monsters/Gx_L(n+1)-150G.png` for its next-stage silhouette, exactly as the source
Cage popup requests them.

The original Korath level-three attack asks for row 18 in an 18-row atlas. Native
sampling holds valid row 17 for that final step and explicitly records the source
sequence `[9…18]`; it never reads missing pixels. No attack or death frames are
invented. Krallen art is indexed by its separate power level, not by its five stat
levels. Both remain event-locked in gameplay.

The open Cage composite is the only new image. It combines the original unscaled
`top.1.v2.png` at (-129,-13) and `shadow.1.jpg` at (-132,10), converting the source
multiply shadow to black alpha. The existing closed Cage and Chamber composites
are preserved. Texture metadata requests ordinary color defaults, sRGB and no
normal-map detection; custom depth belongs to rendered components.

## Reproduction and checks

The normal game/project opening workflow is unchanged. These commands are for
developers reproducing the prepared data, not a required launch procedure:

```text
python Tools/prepare_champions.py
python -m unittest discover -s Tools -p test_champions.py -v
```

The default preparation reads retained sources. `--source` accepts the original
repository. The main `prepare_assets.py` pipeline also calls this stage.

Offline tests cover exact MR3 diets, event locks, original stats and prices,
building gates, ownership/freeze contracts, all atlas sampling bounds, the
source-specific malformed Korath row, the third-frame Fomor projectile, every
referenced source/media hash, source-mode mutation rejection, and a fresh
rebuild from retained source bytes. Unreal compile, packaged Windows execution,
multiplayer authority, battle outcomes and native UI layout require the separate
project validation results; these Python checks cannot substitute for them.
