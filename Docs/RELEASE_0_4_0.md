# Backyard Monsters NXT 0.4.0 • Planet Map Room

The surface **Map Room** now fills the game viewport. The map follows the wide green horizon, upper-left sunrise and upright settlements in the [supplied thumbnail](https://i.ytimg.com/vi/Tb2w3ogQIw4/hqdefault.jpg). Open it from the yard dock or the Map Room building. Town Hall 6 and a completed level 2 Map Room at half health or better are still required. The Inferno shortcut continues to open its own neighbour map.

![Software rendering of the new planet canvas with a test home and nearby outposts](Planet-Map-Overview.png)

*Preview from the map widget’s drawing commands using a test world and a software renderer. The home and its shield are test data. The surrounding HUD and Unreal’s GPU renderer are outside this preview.*

## Running the source on Windows

1. Back up the working project and host saves. Extract this release to a fresh short path such as `C:\BYM\NXT040`. Leave the bundled plugin and SourceAssets directory together.
2. Open `BackyardMonstersNXT.uproject` with UE 5.8 and rebuild the modules. Alternatively, run `Setup-and-Open.cmd` for the included build and import workflow. The first import can take several minutes. Avoid copying Binaries, Intermediate or stale generated content into the clean build.
3. Rebuild the host and clients from the same release. The project keeps the existing account and world formats, configured 5,000 rivals and 60 FPS target. A project opened in a fresh directory may need your backed-up saves in the corresponding save location.
4. Start Host & Play, sign in and open the surface Map Room. A locked account displays its host-provided requirements. No additional services or downloads are needed for map content.

## Controls

| Action | Input |
| --- | --- |
| Move the map | Drag with left, middle or right mouse. Arrow keys and WASD also work while the map has focus. |
| Zoom | Wheel over the terrain to keep a location under the pointer where possible. The toolbar and +/- keys zoom at the center. Eight stops run from 65% to 225%. |
| Inspect a hex | Left-click. The gold outline follows the selected hex. Click a site to reopen the hidden details panel. |
| Navigate | Use Home or Find Base, enter X and Y and press Enter or Jump, or choose an owned site or bookmark. |
| Explore | Toggle Hide panel for the widest view. Select the star to save or remove a site. |
| Manage a yard | Scout another yard or enter your own, check the host quote, and use the available territory actions. |
| Leave | Escape closes the map or backs out of a map confirmation. Enter Base takes you home. |

## Gameplay and original assets

- The planet projects the live neighbourhood from the existing bounded world. Dragging brings adjacent areas onto the hemisphere. Coordinates, neighbours, distances and territory ownership remain in the original map system. No duplicate cells appear across an artificial wrap seam. A distant jump can briefly show grass while its region arrives. The extreme rim and space have no clickable targets.
- The source’s 104 × 68 hex artwork, 50-pixel row stride and 52-pixel odd-row offset drive map placement. The same projection is inverted for picking and cursor zoom. The imported grass texture conforms to a curved mesh. Clovers, tree canopies, relationship glows and range outlines follow the surface. Buildings retain their source offsets, upright profiles, damage strips, directional fortifications, lights, shields and stronghold animation sheets.
- Stars move with the camera. The light over the horizon shifts, a flare breathes, shadows drift over the grass, tower beacons glint, and fireflies move above patches of vegetation. The camera stays still while you choose a target. The planet treatment and lighting are new native Slate effects.
- The panel keeps bookmarks, paged territory, scouting, entry, repair, abandon, random relocation and attacks. It includes distance, production, storage, shield and recovery information when supplied by the host. Selecting a different site disables actions until matching details arrive. Map confirmations retain the current view, including the separate protection warning.
- The client requests at most 31 × 31 cells. Drawing records are smaller than full site descriptions. Selected sites, territory pages and bookmarks retain their detailed host data. Remote map requests coalesce while earlier data is in flight. Coordinates follow the host’s expanded width.
- The existing capture, travel cost, defensive yard, battle, save, rank and progression rules are documented in [Map Room 3](MAP_ROOM.md). The original ActionScript and data already bundled with this project remain the reference for those rules and the artwork. The project continues to include its source notices. This update leaves social services, individual-monster healing and other documented parity gaps open.

## Windows verification checklist

Use `Run-Unreal-Tests.cmd` for the engine automation suite, then test the rendered client separately. The automation command uses NullRHI.

1. Resize the window at several DPI settings. Confirm that both bars are reachable, the panel can collapse and the map fills the freed space. Check a locked account as well as an eligible one.
2. Drag rapidly in each direction and zoom while hovering a visible outpost. Click some odd-row and even-row neighbours. Check the coordinate readout, selected outline and panel. Test the first and last valid columns of an expanded world.
3. Use Home, a bookmark, an owned site and a tribe quest to navigate. Check names, levels, range outlines, shield art, damaged sites and regeneration timers.
4. Scout and return. Review a paid attack and cancel it, then verify the separate shield warning if applicable. Check that the underlying yard receives no input while the map is open. Confirm that a selected site cannot inherit another site’s quote on a slow connection.
5. With disposable test saves, check capture, repair, abandonment and relocation. Reload the host and compare bookmarks, inventory and territory. Test a remote client and re-open Inferno to verify its separate view.
6. Package for Windows and inspect the cooked grass, fonts, sprite sheets and horizon. Measure frame time during sustained dragging and zooming on target hardware.

The existing surface catalog has no usable building art for IDs 112, 122, 123, 124, 125, 126, 128 and 130. All original source assets are preserved. See [validation](VALIDATION.md) for executed checks and outstanding native verification.
