# Backyard Monsters NXT 0.4.3 • Rival growth and invasion endings

## Install on Windows

1. Close the editor, host and clients. Back up the project, including both `Saved/BackyardMMO` and `Saved/SaveGames`.
2. **Updating 0.4.2** — Extract the update into the folder that contains `BackyardMonstersNXT.uproject`. Merge the folders and replace matching files. The update leaves your Config, Saved, Content and SourceAssets folders alone.
3. **Fresh installation or older version** — Use the full source archive in a new short path such as `C:\BYM\NXT043`. If you want to carry over progress, copy both backed-up save folders into the new project's Saved folder while the server is stopped.
4. Run `Setup-and-Open.cmd`. Rebuild the host and clients together. If you play packaged builds, run `Package-Windows.cmd` and distribute the rebuilt game. Confirm that the game shows **Client 0.4.3 | Host 0.4.3**. The small update preserves the existing ProjectVersion field in DefaultGame.ini along with your other settings.

Continue your existing world. There is no reset, save conversion or command to activate the changes.

## Watch your rivals grow

Regular rivals use an available worker to build or upgrade while the army can still train, research or raid. New rivals can afford a General Store on their first turn with the default starting supplies. Then look for upgraded collectors, a Sniper Tower, a Map Room, more storage and extra Hatcheries. Rivals expand as their Town Hall unlocks more structures. Their exact choices depend on resources, space, damage and ongoing jobs.

Rivals pay the same prices, satisfy the same prerequisites and wait for the same construction and research timers as players. They bank resources, start free repairs across damaged buildings and account for training orders that already need Housing. A busy Hatchery or a ready army no longer takes every chance to start building. Specialized decisions cover traps, advanced defenses, champions, the World Map, Inferno and events. This release changes how the AI prioritizes productive actions. It does not script every optional choice a player could make.

Existing rivals keep their structures, jobs, resources, army, shields and progression. A poor or damaged rival can take longer than a fresh one to visibly expand. Look at the same regular yard twice on a running host. A store foundation, a new tower or an extra collector is evidence of growth. Beginner rivals keep their restricted starter buildings and level-one Pokeys.

## Finish a defense

- A spent rival wave can now withdraw even if it has an unused reserve or unfired Catapult ammunition. A lone healer cannot hold your backyard open. The host checks this during combat, with up to two seconds of inactivity for a spent wave once outstanding attacks clear.
- A rival that cannot deploy cancels after five seconds without granting a win, RP or a shield. Live fighters get fifteen seconds without meaningful movement or a strike to recover before withdrawal. Actual movement and attacks keep the fight going.
- Pending offensive projectiles, launched bombardments and active timed Chaos effects can finish. The normal objective check runs first. A contested withdrawal uses the ordinary defense result, shield, ranking and battle-report rules. Reloading an ongoing battle starts a fresh inactivity check.
- When **you** attack, you still have the usual time to place another wave or use a reserve. Scripted Cavern emergence defenses keep their own timing.

## Check the update

On a running host, scout several regular rivals, defend a raid and check the report after your last attacker falls. Try a second wave on your own attack and reopen your save. The existing `Run-Unreal-Tests.cmd` runs the editor tests on a configured Windows machine. Use `BYMFrameStats` to check frame timing on your PC.

[Measured results and limitations](VALIDATION.md) · [Repeat the portable tests](../Tools/OfflineValidation/README.md)
