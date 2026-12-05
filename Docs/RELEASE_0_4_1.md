# Backyard Monsters NXT 0.4.1 • Frame pacing

This update targets the recurring pause while scrolling and the heavier hitch during invasions reported on 0.4.0. The original 60 FPS cap, 5,000 rivals, two-second yard snapshots, 200 ms battle snapshots and 100 ms combat steps remain in place. The planet map, original artwork, progression and save schema are unchanged.

## Install on Windows

Back up the working project, including Saved, and close the editor and any running host or client. Rebuild every host and client on the same release.

**Existing 0.4.0 project** — Use the small update ZIP. Extract its contents beside BackyardMonstersNXT.uproject so the Plugins folder merges with the existing Plugins folder. Allow replacement of the supplied files. Run Setup-and-Open.cmd. The update includes the changed source, plugin descriptor, documentation, test tools and validation records. It leaves your assets, Config and Saved directories alone. The plugin and compiled version will read 0.4.1. To match the full archive’s project metadata, change only the ProjectVersion line in Config/DefaultGame.ini to ProjectVersion=0.4.1-source-preview. No settings changes are needed for the fix.

**Fresh checkout** — Extract the full ZIP into a short directory such as `C:\BYM\NXT041` and run Setup-and-Open.cmd. The initial asset import can take time. Keep your old project as a backup and restore a copy of your saves in the equivalent location before testing existing progress. Avoid bringing old compiled modules or Intermediate directories into the fresh checkout.

## Measuring on your PC

1. Use a Development build or Play In Editor with the console available. Enter a yard and allow the first load to settle. Run `stat unit` to see the game thread and rendering times.
2. Open the Unreal console, enter `BYMFrameStats` and close the console. Pan around the same yard for 30 seconds. Enter `BYMFrameStats` again. The result appears in the status message and the Unreal log under BYMFrameStats. A capture stops automatically after 3,600 intervals.
3. Repeat during an active invasion, including deployment and a large group moving together. Try both mouse dragging and keyboard movement. Compare with the quiet yard. Finally test the planet map, jumping to a base, changing yards and returning home.
4. Check the worst frame, p95, p99 and intervals longer than 33.33 ms. At 60 FPS each frame has 16.67 ms. The p95 is the time at or below which 95% of the samples fell. A smooth average can hide occasional stalls. Peak host refresh includes scheduled local state creation and its synchronous board update. It excludes simulation ticks, command-triggered updates, Slate painting and GPU work.
5. If a pause remains, note its time, whether the game was hosting or joined, the unit count and the two BYMFrameStats lines in Saved/Logs. Keep the game focused during captures. Pausing, alt-tabbing and opening the console can influence the measured intervals.

This command measures wall time between local controller ticks. It stores no account data and does no per-frame file writes. It is idle until requested.

## What changed

- The local host passes a fresh, sanitized yard object to the controller. It adds local artwork once and shares the result with the board and HUD. Retained combat and log entries are copied where needed to protect the authoritative world. Remote clients still receive bounded network messages, with the usual ordering and transition safeguards.
- The host skips private building rows that the home summary used to discard. Recycle quotes reuse capacity totals when removing the building cannot change capacity. Commands still check costs against live state.
- Local player input runs every game frame. Remote service timing stays unchanged. The HUD now keeps deployment buttons in place when only troop counts or damage change and avoids repeatedly sorting workers and formatting unchanged labels.
- Ground units needing the same route can reuse it within a combat step. Destroying a building invalidates the relevant occupancy data. Different wall-jumping, target, range, cell and movement rules remain separate. Each unit retains its own initial collision check.
- The board preserves the walking animation across incoming movement samples, skips unchanged sprite material and mesh writes, and avoids searching for missing effects on every unbuffed unit. Scrolling without a placement preview no longer copies every sprite key to clear an empty hover state.

## Measurements

These are CPU milliseconds for individual tasks in portable C++ tests with substitute Unreal APIs. Each row is independent. The numbers do not measure complete frames and should not be added together.

| Work measured | 0.4.0 | 0.4.1 |
| --- | ---: | ---: |
| Create a usable host yard view, median | 6.84 ms | 1.54 ms |
| Create a usable host invasion view, median | 5.32 ms | 1.18 ms |
| Prepare local yard display data, median | 42.68 ms | 3.96 ms |
| Prepare local invasion display data, median | 39.39 ms | 3.74 ms |
| 100-Pokey simulation step on a 50 × 40 yard, p95 | 3.23 ms | 0.32 ms |
| 100-Pokey simulation step on a 125 × 100 yard, p95 | 28.77 ms | 0.77 ms |

The 5,000-rival host test compared 20 normal yard views and 200 active invasion views with ten deployed Pokeys. All 220 contained equivalent gameplay data after accounting for the version and JSON field order. The presentation benchmark replayed the same 220 inputs through both versions of the controller’s enrichment code and reproduced the earlier consumer reads. All enriched results matched. A separate synthetic 100-Pokey workload isolated pathfinding with no bots and compared 600 saved states across two yard sizes. They matched exactly.

In a separate 200-unit board test with 60 samples and five unchanged pushes, the old implementation tried to remove 192,120 absent sprites or shadows, copied 12,000 hover keys and sent 13,000 unnecessary UV updates. The new test counted zero of those redundant operations. Sprite changes and effect expiry were checked separately.

**Limits** — Some individual test intervals still exceeded 16.67 ms. Native Windows UE 5.8 compilation, actual frame rate, GPU rendering, asset streaming, audio, large multiplayer loads and autosave hitches require testing on the target PC. This update keeps the existing synchronous save workflow. See [validation](VALIDATION.md) and the [portable test guide](../Tools/OfflineValidation/README.md).
