# Champions — Backyard Monsters NXT 0.3.3

This update implements the normal Map Room 3 Champion Cage and Champion Chamber
loop for **Gorgo, Drull and Fomor**, with all six evolution stages. The original
source, stat arrays, diets, portraits and directional animation sheets drive the
implementation. `CHAMPIONS_SOURCE_AUDIT.md` records the original rules and explicit
adaptations. Korath and Krallen are visible as event-locked source entries; their
separate acquisition events/game modes are not implemented by this update.

## Finding and using champions

Open **Buildings → Defensive**. Champion Cage and Champion Chamber remain visible
while locked. Both require Town Hall 4; the Chamber also requires a completed Cage.
The original construction costs and worker timer apply. Select the completed
building and choose **Open Champion Cage** or **Open Champion Chamber**.

Raise Gorgo, Drull or Fomor for free at level 1. Only one may be active at a time.
The Cage screen shows the selected champion's current stats, feeding deadline,
evolution progress, original art and available host-quoted actions. Ordinary
feeding consumes the exact required trained monsters from Housing. It cannot
consume unfinished hatchery output or invent food. The source's Shiny feeding,
instant evolution and instant healing are separate actions with confirmation.

Feed every 23 hours. Evolution needs 3, 6, 9, 12 and 15 feeds across levels 1–5.
Level 6 gains up to three food-bonus tiers. Hunger and starvation are processed by
the host clock; closing the game does not reset them. Health recovers in source
five-second steps outside battle, and injury persists after invasions.

Names have a 12-character limit; an empty name restores the species name. Freeze a
fully healed, fed champion in the Chamber to raise another species. Freezing pauses
its feeding clock and preserves progression; thawing requires a fully repaired
Chamber and an empty active slot. Frozen champions remain safe when the Chamber
is damaged. Permanent release uses the Monster Juicer requirement and gives no
invented resource refund; the UI confirms the loss before submitting it.

## Invading and defending

During your invasion, use the champion entry in the deployment panel and click a
highlighted outer-yard cell. Escape cancels placement. The host validates the
unique individual, current battle, ownership, injury and deployment limit. A stale
selection cannot deploy a replacement champion or carry into another invasion.
The champion is separate from the ordinary army count and cannot be trained or
copied as a regular monster. Once deployed, its control offers individual retreat:
it walks back while the invasion continues and cannot be redeployed in that same
battle. It remains vulnerable during its return.

Gorgo and Drull use their source melee stats and timing. Fomor attacks with the
original fireball, begins on the ground and gains flight at level 3. Its nearby
allies receive the source movement/attack-rate and armor bonuses. The host applies
these effects alongside the existing Lab, Bunker, trap, tower and Railgun rules.
An active home champion defends its owner's yard; the inspected rival's champion
is displayed in that rival's Cage. A champion at zero health is injured, not
removed from ownership. Frozen individuals do not join attacks or defense.

The Cage's resident is separate from the existing 50 ordinary visible residents.
Its original 16-facing sheets use per-level animation rows and pivots. Fomor's
Flash glow is approximated with original-texture outline samples, capped at eight
visible recipients and 64 extra quads per displayed battle; all eligible allies
still receive the gameplay buff. These effects are local and do not add per-frame
sprite data to the network. Native GPU performance has not been measured here. The original 0.3.3 release
omitted food-sacrifice walkers and Chamber travel. Update **0.3.4** adds those
journeys plus Juicer release, documented in `CHAMPION_LIFECYCLE_PRESENTATION.md`.
The source audit also corrects the earlier broad audio omission: raise, evolve,
feed, freeze and thaw have no direct sound calls. See `CHAMPIONS_PRESENTATION.md`
for retained rendering limitations.

## Rivals, saves and upgrade

Progressed ordinary rivals buy the buildings, raise one of the three species,
train and consume their feeding diets and deploy through the same host command
rules. They receive no free feeding resources or accelerated champion deadlines.
The permanent beginner-rival cohort remains restricted to its established starter
and Pokey behavior.

Champion ownership, progression, health, deadlines, frozen state and relevant
battle state are stored with the existing host world/yard data. Older worlds
without the optional champion state load without resetting accounts, bots or
yards. Native account `.sav` files and the established separate world save format
remain unchanged. Existing logout retention and autosave behavior remain in use.

Stop the old host, keep a backup of its complete `Saved` folder, extract the full
new source and copy that `Saved` folder if moving locations. Open
`BackyardMonstersNXT.uproject` normally and rebuild both host and clients from this
version. The existing in-editor automatic asset preparation handles the bundled
catalog revision and added open-Cage composite; no external setup script is
required.

## Validation boundaries

`VALIDATION.md` and the included receipts distinguish executed portable tests from
native Unreal acceptance. The new code has source, host simulation, codec,
controller, UI-helper and presentation checks. Included native editor fixtures
cover champion UI and presentation, but Unreal Engine is unavailable here. UE5.8
Windows/UHT/UBT compilation, Slate rendering, cooking/packaging and actual
multiplayer play remain unexecuted target-engine checks.

On the target engine, check both a fresh and existing host, Cage/Chamber building
cards and all actions, short/high-DPI UI layouts, feeding across logout/restart,
freezing and thawing, the original sprite frames at every level, Fomor's flight
transition and aura cleanup, separate attacker/defender clients, and a saved
invasion restart. Retain the existing Menu → Exit Game and Server Admin checks.
