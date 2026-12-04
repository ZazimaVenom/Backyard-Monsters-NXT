# Creature Carnage — v0.3.9

Creature Carnage is the first playable original calendar event in NXT. Open **Menu → Events**. The native window uses the supplied original Creature Carnage logo, promotional/reward illustrations, Vorg portrait and existing original frame/buttons. Ten sequential personal enemy yards use the exact authored layouts from the supplied `creatureCarnage.ts`: source bases **906–915**, containing **366 original building placements**. They are not generated rival layouts and do not become ranked accounts or capturable World Map territories.

## Host calendar

The host PC's operating-system date, time and local timezone determine the run. Defaults are **Monday 00:00 through Sunday 00:00**, six local calendar days; the remaining day shows the next start. Project Settings → Plugins → Backyard Monsters NXT → Calendar events exposes enable, weekday, hour and duration. Local calendar arithmetic keeps opening times stable across daylight-saving changes. There is no Internet clock, service account, client clock, elapsed-playtime schedule, or real-money service.

The opening boundary is inclusive; the closing boundary is exclusive. This explicit NXT boundary convention prevents a final extra frame from granting a reward. At the closing time, existing event battles end even on a zero-delta simulation tick. Starting, scouting, deploying and settlement all use host checks. Turning the host clock backwards cannot reset a previously observed newer run or reopen an observed closed run. Permanent earned rewards never reset. Existing general world-save timestamp validation remains in force; moving the system clock backwards by more than its accepted window can still cause the existing world loader to refuse that future-dated save. Restore the correct host time rather than deleting the saved world.

The supplied Refitted source weekly calendar was UTC-based. Scheduling these original events in the **host's local calendar** is the user's requested NXT adaptation, not a claim that this was the original Flash scheduling service. Changing or disabling a run while an attempt is active ends that attempt. A closed run stays closed for that owner until a genuinely newer configured run.

## Participation, battles and reward

- Town Hall **2–4** automatically enrols when the active event is offered to the owned main yard. Scouting/attacking the next original yard is personal to that authenticated account. Invasion requires a working **Map Room (11), Flinger (5), Housing (15)** and a trained army, matching `YardCrawl.pressedActionButton`.
- Destroy the current **Town Hall** to advance. Destroying half the other buildings does not win an event stage. All ten stages must be completed in the same run. Event attacks use the original pre-MR3 `wmattack` branch without changing the account's permanent World Map membership.
- Each invasion uses the player's actual paid army, Flinger limit, available combat slots, source building defenses and existing five-minute invasion countdown. Deployment needs the same explicit current-shield consent as other attacks. Merely scouting or starting does not remove reserve monsters or grant progress. Rival bots use the same command gate and paid stocks on a bounded decision cadence; the permanent beginner cohort remains excluded.
- Damage is retained between attempts. After **24 hours from the first attack**, an uncleared yard restores original building health and increments its quote generation. The server rejects stale selections. Depleted collector and bank loot stays depleted across repair, closing a source persistence loophole that otherwise permits repeat resource farming.
- Source collector/storage hit and destruction loot is credited to the surface wallet within storage capacity, including the source level bonus and old-world-map storage-hit divisor. Fatal hits cannot also receive a surviving-hit payout. Earned loot survives retreat; event battles award **no RP or PvP wins/losses**. Combat XP and actual accepted loot XP use the existing source rules; no special event XP/Shiny reward is invented.
- The tenth genuine Town Hall destruction permanently unblocks and **unlocks Vorg (C16) at level 1** if it was not already learned. It does not grant free trained Vorg units, Shiny, resource bundles or repeated unlock rewards. Vorg is then available through the normal earned training/research rules and its original healing behavior.

Two explicit NXT progression accommodations avoid stranding players under a repeating host calendar: an already enrolled player may finish that run after upgrading past Town Hall 4; after that unfinished run expires, Town Hall 5+ keeps paid Monster Locker access to Vorg. The original never-offered Town Hall 5+ unblock-only fallback is retained. An unblock is **not** a free unlock: the player must pay the normal Locker cost. Existing historical saves with an already learned C16 level retain that learned proof; this does not bypass new event completion checks.

## Persistence and privacy

Event progress and sparse personal-camp state are stored in the existing host world save under `events`, independently of native account `.sav` records. The save retains run identity, closure, sequential completion, remaining stock, original camp damage, repair generations and permanent reward proof. Active battles retain their event/run/stage association and loot ledger. Validation rejects missing/foreign camp identities, malformed numbers, impossible completion claims, reward claims without ten destroyed Town Hall records and mismatched live battle generations.

Clients receive their own compact event summary and stage offers through the existing compressed delta state. Original layout definitions, account data and all other owners' event progress are not sent. Personal camp caches are bounded by the existing player-cap budget plus active/recent battle pins. Source templates and static event artwork are loaded locally. The normal full-source asset importer is retained; no separate event download is required.

This release implements **Creature Carnage**, not Monster Blitzkrieg, Brukkarg War, Monster Madness, King of the Hill, Hell Raisers or a complete historical event catalogue. Their remaining mechanics and rewards are separate work. Portable native test bodies cover production simulation, not UE5.8 rendering or Windows packaging; consult `VALIDATION.md` for the executed checks and limits.

## Supplied source references

- `client/scripts/com/monsters/replayableEvents/yardCrawl/battletoads/Battletoads.as`: qualification, six-day duration, ten-yard objective, Vorg unlock and TH5 fallback.
- `client/scripts/com/monsters/replayableEvents/yardCrawl/YardCrawl.as`: sequential base selection, Map Room/Flinger/Housing/army requirements and pre-MR3 attack mode.
- `client/scripts/com/monsters/rewarding/rewards/vorg/UnlockVorgReward.as` and `UnblockVorgReward.as`: earned unlock versus paid availability.
- `server/src/game-data/tribes/events/creatureCarnage.ts` and `eventBaseDefaults.ts`: exact authored layouts, starting bank/collector stocks and empty original defending army.
- `server/src/services/events/replayable/eventBases.ts`: Town Hall victory and 24-hour repair window.
- `BFOUNDATION.as`, `BRESOURCE.as`, `BSTORAGE.as` and `ATTACK.as`: source hit/destruction loot and original loot XP.
- `server/src/config/EventCalendarConfig.ts`: weekly six-day source recurrence, adapted to the user's host-local schedule requirement.
