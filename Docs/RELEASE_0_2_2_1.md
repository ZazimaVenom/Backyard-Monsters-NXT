# Backyard Monsters NXT 0.2.2.1 — construction discovery verification

The reported screenshot contains eight cards in Buildings → Buildings, omitting Monster Juicer and Hatchery Control Center. The current source's fresh-host snapshot, actual client enrichment and actual construction-menu selection produce ten cards: Flinger, Monster Locker, Monster Juicer, Map Room, General Store, Hatchery, Town Hall, Housing, Hatchery Control Center and Monster Academy.

## What changed

- The full archive now extracts into its own `BackyardMonstersNXT-v0.2.2.1` folder. It contains no compiled Binaries or Intermediate directories, so it does not merge into an existing project's older compiled module when extracted beside that project.
- A version identifier is compiled into the runtime. The sign-in footer shows the client version; the in-game Menu shows both client and host versions. This identifies executing code independently of edited `.uplugin` metadata.
- A regression now executes the real fresh-account snapshot, the exact controller enrichment body and the exact construction selection/page logic. A native Unreal integration test also instantiates the actual controller and Slate construction screen.
- Original build gates, accounts, saves, bots, graphics, bandwidth transport and management/healing behavior are retained. No gameplay menu allowlist was changed: both building IDs were already present in the delivered source.

## Verified behavior

The focused offline test passed 34 assertions against frozen inputs. Monster Juicer appears and is buildable for the default starter yard; HCC appears while locked, with the authoritative prerequisite reason. Removing only the host's advertised types 9 and 16 reproduces exactly the eight-card list in the screenshot. This establishes a possible explanation, not proof of which binary/data was loaded on the user's PC.

Juicer requires Town Hall 1 and Housing 1, with 1,000 each Twigs, Pebbles and Putty. HCC requires Town Hall 3 and three level-2 Hatcheries, with 4,000,000 each Twigs, Pebbles and Putty. Locked prerequisites must not hide its card.

The transport/controller regressions also pass: 425 exact gameplay-snapshot comparisons, six codec/stream test bodies with 238 assertions, and 71 controller assertions. Source/asset integrity passes 67,074 checks. The preceding 0.2.2 complete simulation run (138 bodies/176,350 assertions) remains historical evidence for its recorded inputs; this focused revision did not rerun that entire suite. No original asset bytes changed.

## Open normally

Close the running editor/game, extract this full archive into its own versioned folder, and open `BackyardMonstersNXT.uproject` there normally. Allow Unreal to rebuild the modules. The archive contains no host account data. To keep an existing local host world, copy its complete `Saved` directory into the corresponding project location after the old host is fully stopped; keep the original as a backup. Never distribute that folder to clients.

The native Windows Unreal build, visual Slate layout and packaged execution cannot be run in this environment. The engine integration test is included but unexecuted; the offline discovery result is not a claim of native rendering validation.
