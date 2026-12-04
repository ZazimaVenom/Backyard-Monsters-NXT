# Champion lifecycle presentation — source contract for v0.3.4

This update follows the ordinary Gorgo, Drull and Fomor lifecycle introduced in
v0.3.3. It fills presentation gaps around successful monster feeding, freezing,
thawing and permanent Juicer release. These journeys illustrate an already
accepted host transaction. They must never debit monsters twice, grant an extra
feed, defer freezing until a client animation finishes, or refund a released
Champion when a view is closed.

The original art and audio are already included. No new creature image or
invented sound is required. All original media remains unchanged.
`Content/Data/champions-art.json` now includes a `lifecycle` section derived from
and checked against the retained Flash sources. The extraction stage also retains
`CreepBase.as`, `GIBLETS.as` and `GIBLET.as` alongside the existing Champion source
files. The additional records are source evidence, not executable Flash scripts.

## Feeding and sacrifice

`CHAMPIONCAGE.FeedGuardian` (683–872) removes the complete required diet from the
healthy housed monster inventory and advances feed/evolution state immediately.
It first redirects matching existing resident creatures through
`MonsterBase.changeModeFeed` (770–775). Missing visible creatures are spawned near
a Housing building at source isometric offsets `x=-60…75`, `y=65…115`. This matters
because the original inventory can exceed the visible resident population; NXT
likewise must not interpret the 50-resident presentation limit as a feeding limit.

A food creature targets the current Champion position. `MonsterBase.WaypointTo`
(1173–1187) uses its wall-bypassing path mode for feeding. The general ground-path
obstacle handling still applies; this does not mean every route should cut through
building artwork. The creature uses its ordinary walking/flying atlas and source
speed. The constructor divides raw speed by two and `CreepBase.move` (1449–1476)
divides it by two again. Feeding does **not** receive the Juicer/Housing 1.5 speed
multiplier. At 72 simulation ticks per second, the rate is
`rawSpeed × 18` source isometric pixels/second.

At its destination, `CreepBase.tickBDeathRun` (1289–1291) creates
`GIBLETS.Create(position, 0.8, 100, goo/400, 36)` and removes the food sprite.
The arguments describe scale, random throw distance, particle count and throw
height. `GIBLET.Arrived` plays the existing `splat5` sound as particles land.
There is no explicit feeding roar or invented eating animation. Paid feeding and
instant evolution consume no housed monsters and therefore create no food walkers.

## Freezing and thawing

`CHAMPIONCHAMBER.FreezeGuardian` (103–139) immediately exports the Champion,
converts its feeding deadline to remaining time, marks it frozen and clears the
active Champion reference. A separate creature instance changes to the `freeze`
behavior and walks to the Chamber's source 80×80 target rectangle.
`ChampionBase.tickBFreeze` (1001–1006) removes that travelling instance at arrival.
There is no source freeze timer, ice particle effect or direct freezing sound.

`CHAMPIONCHAMBER.ThawGuardian` (143–225) immediately restores active ownership and
the feeding deadline, then spawns the Champion at Chamber isometric `(x,y+80)`.
It changes to the `cage` return behavior and eventually rejoins normal Cage
wandering. A flying Champion lands over **1.2 seconds**, using `Sine.easeOut`,
when `ChampionBase.tickBCage` (1112–1138) reaches its return target.

There is an original waypoint quirk: `ChampionBase.changeModeCage` (295–303)
builds a `(house.x+50,house.y+60)` doorway from the previous `_house` before
assigning the Cage. Thaw passes the Chamber as that previous house; `tickBCage`
then points the pen walker toward `CHAMPIONCAGE.PointInCage`. A direct native
Chamber-to-Cage route is an intentional correction of this intermediate waypoint,
not a claim to reproduce that Flash detour exactly. The source offset and this
quirk are both retained in the descriptor.

Champion travel speed differs from ordinary Cage wandering. The same two source
speed divisions apply, followed by a 1.5 multiplier for `cage`, `freeze` and
`juice` (`ChampionBase.move`, 1374–1389). The resulting journey speed is
`rawSpeed × 27` source isometric pixels/second; pen wandering uses `rawSpeed × 9`.
The current evolution stage and food bonus determine raw speed.

## Permanent Juicer release

`ChampionBase.changeModeJuice` (252–286) marks the Champion juiced and removes its
active reference before travelling. The Juicer destination uses the source
80×80 rectangle and the wall-bypassing route mode. A grounded flying Champion
first takes off to 108 source pixels over **2 seconds**, using `Sine.easeIn`.
Its movement is held while altitude is below the source threshold. At the Juicer,
`tickBJuice` (965–999) lands a flyer over **0.9 seconds**, using `Sine.easeOut`,
then invokes `BUILDING9.BlendGuardian`.

`BUILDING9.BlendGuardian` (70–73) adds blending activity and selects its guardian
branch. It makes **no resource grant**. `TickFast` plays the existing `juice`
sound at cycle frame 1 and runs the ordinary machine animation; at frame 15,
`AnimFrame` uses larger Champion giblets: scale 2, throw distance 1000 and a
source count capped at 70 before the Juicer-level 1/1.2/1.4 multiplier.
The existing `splat5` landing cue applies to these particles too. The source's
`100 * 10 ^ level / 2` expression uses ActionScript bitwise XOR, not exponentiation;
it is retained as provenance and must not become a new reward formula.

## Native route adaptation

The Board uses the existing bounded NXT cell route planner with the original
building collision footprints converted to the native grid. Walls and traps do
not add journey route costs. Other occupied cells carry the existing higher cost;
this planner can still cross them when that is the selected route, so this is not
an exact port of Flash `PATHING` or a claim of strict collision-free movement.
Routes are retimed to the source creature speed, with worker acceleration and
worker hops removed. The same local reconstruction is used for these cosmetic
journeys; the host does not stream per-frame path positions.

## Audio findings

The v0.3.3 presentation notes referred broadly to missing Champion-specific
raising/evolution/feeding audio. Inspection of the supplied source narrows that
statement: the raise, evolution, feed, freeze and thaw methods have **no direct
sound calls**. `CHAMPIONNAMEPOPUP` (17) plays the generic `levelup` sound when its
naming popup opens. `ChampionBase.tickBAttack` plays a random `monsterland1`–`3`
when zero health triggers retreat (784), and `hit4` at source volume 0.1–0.2 on
attacks (812). These are separate events, not permission to add new audio to every
lifecycle change. The prepared descriptor explicitly stores absent direct cues
as null and rejects new unreviewed sound calls during extraction.

## Authority, replay and validation boundaries

The host owns feeding costs, evolution, frozen status, permanent removal and
save state. Visual interpolation belongs to the local Board. View changes,
reconnecting, delayed/repeated snapshots or animation interruptions must not
repeat a transaction. Completed history should not replay as a new feed or
Juicer effect when returning to the yard. A later action on the same individual
must supersede its earlier cosmetic journey so freeze/thaw/deploy cannot create
two visible copies.

Source extraction tests validate exact movement factors and transition timings,
the distinction between monster and paid feeding, original particle parameters,
the lack of invented direct audio, retained-file hashes and reproducibility.
Required source mutation tests reject an altered journey multiplier, a missing
sacrifice call and an invented direct freeze sound. Actual production Board and
runtime checks are described in this release's validation record.

Portable checks do not establish Unreal 5.8 compilation, imported-asset rendering,
Windows packaging, perceived animation quality or multiplayer behavior. Those
checks still require the target engine and a host/client session.

## Native presentation limits and scene handling

The implemented host history is limited to 16 notifications per yard and a
120-second window. It is supplied only to the account viewing its own peaceful
home yard; it is not saved, broadcast on the ladder or shown in a rival view.
A fresh view quietly establishes a baseline. New notifications have unique IDs,
and repeated or older snapshots do not restart an admitted journey. Switching
yards, entering a battle or losing the required structure clears local visuals.
A later freeze/thaw/release supersedes the same individual's previous journey;
a newly raised individual of the same species has a different identity.

The Board limits active food walkers to 64 and total lifecycle journeys to 72,
with a 305-second cleanup bound. Normal source diets for the three supported
champions fit within this food budget; it is separate from the existing cap of
50 ordinary yard residents. Food uses its source Goo-based integer giblet count,
so inexpensive food can legitimately produce zero pieces. Effects share the
existing 128-slot local pool and the original early giblet admission threshold.
Delayed snapshots skip effects whose arrival has already passed instead of
replaying old sound bursts. The Juicer preserves the latest ordinary/champion
machine phase between releases.

These are local presentation limits, not resource or inventory limits. Trained
food is consumed once by the host regardless of rendering, disconnection or
interrupted animation. Source flight timing is retained while conflicting legacy
Flash offset tweens are reconciled into one native offset; this is not a promise
of frame-identical rendering before target-engine comparison.
