# Backyard Monsters NXT 0.4.2 • Rival invasions

## Install on Windows

1. Stop the host and clients, close the editor and back up your project. Keep both `Saved/BackyardMMO` and `Saved/SaveGames`.
2. For a working 0.4.1 project, extract **Update-from-v0.4.1** beside `BackyardMonstersNXT.uproject` and allow replacement of the supplied files. The patch merges the Plugins, Tools and Docs folders. It leaves Config, Saved, content and artwork alone.
3. For a fresh installation or an older release, extract **Full-Source** into a short new path such as `C:\BYM\NXT042`. To test existing progress, copy both backed-up save folders into the new project's Saved folder while the host is stopped. Leave the old project intact.
4. Run `Setup-and-Open.cmd` and rebuild the editor, host and clients from the same release. Check the loaded game version is **0.4.2**. The patch leaves the project metadata in DefaultGame.ini at its previous value to preserve your settings. The compiled version and plugin descriptor identify the actual update.

No new world, account reset, console command or settings change is required.

## What changed

In 0.4.1 the host inspected four rivals per one-second simulation step. With 5,000 rivals a full pass took 1,250 seconds. Even a rival still waiting for its next decision used a slot. A ready army could only try a backyard attack on every third decision. Many rivals became ready together and could occupy all 32 battle slots in quick succession.

The host now uses the earliest saved decision deadlines. By default it processes up to four due rivals per host frame, with 60 seconds between a rival's turns. Restarts resume overdue turns in order, one turn per rival before waiting again. Lowering the active count preserves the dormant yards. The queue is rebuilt in memory and requires no save migration.

Once an army has at least 100 housing worth of trained troops, a rival can try a backyard invasion on an eligible turn. It considers an online player in rotation, then samples yards from the full roster. A five-minute delay between AI attacks on the same player applies during the host session even if the player gives up protection. This delay has no effect on player attacks. The ordinary defense shield still applies and is saved. A failed attempt to repair a building no longer consumes the whole decision. If a building blocks the first deployment point, the army tries the other edges.

Rivals still pay for troops, wait for training and use the same combat checks. Beginner rivals only use level-one Pokeys and target starter backyards through Town Hall 2. Regular rivals can target a Town Hall 3 backyard. Advanced yards retain the World Map rules, including the restriction on attacking an online player's main map base. Map travel costs, Inferno and event requirements still apply. There are no simulated wins or free RP grants.

To control the extra work, a rival can start a battle only while fewer than three total battles are active under the default settings. Player commands still use the full server limit. At a custom limit of two or three, one slot is reserved for a player. At a limit of one, rivals may use that single slot. Battles already in progress continue normally.

## Check it in game

- Leave an eligible, unshielded backyard open on a running host. Watch the host's rival activity and refresh Rankings. A fresh rival needs time to train. In the 5,000-rival portable test the first invasion arrived around three minutes. The timing and outcome depend on the yard, defenses, troop stock and available slots.
- After an invasion, check the battle report, roster, RP and shield. Separate bot battles should continue while your shield is active. Test a player attack while other yards are fighting.
- Stop the host normally, reopen your save and check your yard, army and rankings. Keep a backup until you are happy with the results.
- Use `BYMFrameStats` in the Unreal console before and after scrolling during a fight. The 60 FPS cap remains enabled. Actual frame pacing requires measurement on the target PC.

See [validation](VALIDATION.md) for the controlled comparison and remaining native checks.
