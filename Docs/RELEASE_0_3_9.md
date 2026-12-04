# Backyard Monsters NXT 0.3.9

This update continues from the user-tested 0.3.8 full source. It adds the first playable original calendar event, Creature Carnage, the event's operational Vorg reward, and nine original Chaos weapon quests. This remains an ongoing recreation; it is not version 1.0 or a claim of complete original-game parity.

## Creature Carnage

Open **Menu → Events** in your main backyard. The event uses all ten supplied original yards, IDs 906–915, with their 366 authored buildings, original coordinates, levels and resources. These source layouts do not contain defending monster armies; none has been invented. Scout the next yard, confirm the invasion and deploy your own trained army. Destroy its **Town Hall** to advance. Ordinary half-yard destruction does not clear an event stage. The ten victories unlock **Vorg** once, permanently.

The original entry range is **Town Hall 2–4**, with a completed Map Room, Flinger, Housing and trained monsters for attacks. Town Hall 5+ accounts have the original paid Monster Locker route to Vorg instead of receiving a free event completion. An enrolled player can finish the current run after upgrading; after expiry the paid fallback remains available. This prevents the original enrollment condition from permanently stranding a progressing account. Existing learned Vorg levels are retained when loading older host worlds.

The host validates personal yard ownership, stage order, run identity, yard generation, army availability, damage protection consent and event time. Failed attacks retain damage for 24 hours. Loot already taken does not regenerate during repairs. Progress and rewards stay in the existing host world save, with live battle state surviving reload. Event victories award no RP. Ordinary eligible rival bots use the same rules and their own trained armies; the permanent beginner cohort remains excluded.

## Host calendar

The default schedule is **Monday 00:00 through Sunday 00:00 in the host PC's local timezone**, followed by the next-run countdown. The actual host system date and time determine the run. Joining players' clock and timezone settings have no authority. This adapts the supplied refitted weekly UTC calendar to the host-local calendar requested for NXT.

**Project Settings → Plugins → Backyard Monsters NXT → Calendar events** exposes enable/disable, starting weekday, starting hour and duration in calendar days. Restart the host after changing these settings. Daylight-saving transitions retain the configured local opening hour; they can change the elapsed duration by an hour. If a configured local hour is skipped or repeated, the host operating system resolves that civil time.

At the ending boundary, the host closes active event battles and rejects new event actions. A finished run cannot be reopened for another reward by moving the host clock backwards. Moving to a newer weekly run resets unfinished stages, while earned unlocks remain. The native Events screen shows host-local opening/closing dates and a countdown based on the latest host timestamp.

## Vorg

Vorg uses the supplied active original healing class, original sprites, flying altitude and ground shadow. It heals eligible injured allies using its ten-tick cadence and homing healing projectiles; it does not attack enemy buildings with a negative damage value. Healing targets, in-flight projectiles, cooldowns and withdrawal are saved by the host. Its event availability, paid Locker fallback, Academy research, hatching, Housing cost and original Bunker exclusion are enforced by the normal host command rules. See [VORG.md](VORG.md).

## Chaos weapon quests

The nine original **SW4–SW12** quests reward research levels **1, 5 and 10** for Marilyn Monstroe, Loot-O-Tron 5000 and Candy Jars. Each grants one ready weapon at its **current researched level**, with the original prerequisites and zero XP/resource reward. The existing Chaos Factory must have an empty stock slot and no production job. Claims cannot replace a stocked weapon, consume a second reward on replay, or bypass the host's ownership and battle checks. Native quest details show the reward, blocking reason and shortcuts to the Lab or Factory. See [CHAOS_MISSIONS.md](CHAOS_MISSIONS.md).

The supported catalog now contains **67 surface quests and 31 Inferno quests**. Previous surface and Inferno quest data remain intact; the new nine records are separate source-derived additions.

## Updating and validation

This is the complete project, plugin and bundled original SourceAssets. **Back up the existing `Saved` folder**, close the editor/game, and update the full source. Open **BackyardMonstersNXT.uproject** normally and rebuild the host and joining clients together. No special launcher or setup command is required.

Account `.sav` files, the existing separate world/bot saves, host-and-play connection, hourly autosaves, 1,000 rival default, 15% beginner default, 100-player cap default, one-hour shields, compressed/delta state and automatic 60 FPS preset remain. New event records and Chaos quest states are not backward-compatible gameplay state: use the pre-update `Saved` backup if rolling back to 0.3.8.

See [VALIDATION.md](VALIDATION.md) for the final executed checks and exact limits. UE5.8 Windows compilation, UHT/UBT, cooking, native rendering and live packaged multiplayer require the engine and are not certified by portable checks. Other original events, event champions and full original-game parity remain future work; no additional event is presented as implemented by this release.
