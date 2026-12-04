# Yard Planner — source implementation 0.2.4

The Yard Planner is original **building 10**, a single-level structure available from Town Hall 3. The source catalogue supplies its 250,000 Twigs + 250,000 Pebbles price, twelve-hour construction time, 16,000 health, one-per-yard cap, original thumbnail and normal/damaged/destroyed artwork. Construction remains subject to the existing worker, resource, placement and building-limit rules. The configured construction multiplier still applies.

## Original behavior and native adaptation

`PLANNER.as`, `PLANNERPOPUP.as` and `plannerBuilding.as` implement the old source planner selected by `PLANNER._useOldPlanner = true`. It is an overhead footprint plan with selectable buildings, click-to-pick-up and click-to-place movement, obstruction feedback, zoom, panning, defense-range visibility and an expansion-shop shortcut. Each accepted placement immediately changes the yard. The old planner does not have saved layout slots, layout purchases, a whole-yard commit transaction or an inventory of stored buildings; none is invented here.

`BUILDINGINFO.as` exposes the action for completed, fully healthy building 10. Host access follows that rule. Original source `BUILDING10.as` supplies the source structure's art and physical footprint. Original button labels and the available source assets are reused by the native client presentation; see the native planner documentation for exact UI artwork and geometry coverage.

The NXT host retains its existing integer-cell construction grid and placement footprints. One NXT cell corresponds to 20 source ground pixels; the old Flash planner snaps in five-pixel increments. In particular the current catalogue placement size for building 10 is 120 pixels / six cells, while its original combat collision square is 100 pixels. The native planner previews the actual host placement footprint, so green placement feedback agrees with server collision rather than promising a smaller footprint that the host rejects. Porting every building to fractional placement and the source's complete irregular building-blocker model is separate work.

The host also preserves the existing stricter movement rules: a target must have finished construction/upgrading, be fully repaired and not have an active Juicer arrival reservation. Mushrooms are obstacles with their original 30-pixel footprint and cannot be moved. These restrictions preserve working production, paid work, monster journeys and collision behavior. They are not a claim that every old Flash movement exception is ported.

## Authority, saves and network

The native screen sends only `plannerMove` with the owned building ID, integer destination and the integer `expectedX` / `expectedY` position at selection. The authenticated host independently verifies:

- A completed, fully healthy Yard Planner belongs to the player's home yard.
- The player is not attacking or defending in an active battle.
- The target belongs to that same home yard and is movable.
- Its current position still matches the selected position; a stale drag cannot overwrite an intervening accepted move.
- Coordinates are numeric, finite, integer and in bounds before conversion, and the complete footprint clears the yard border, buildings and mushrooms.

No client-supplied whole-yard data, resource values, building health, range or levels are accepted. An accepted move changes only the existing authoritative building position. Invalid moves leave it unchanged. A repeated request using the old position fails after a successful relocation. The ordinary existing `move` command retains its prior behavior and does not require a planner.

`home.planner` contains derived availability, a rejection reason, the ready planner's building ID and the authoritative bounds of the next yard expansion. The optional `nextBounds` object uses the same source-pixel rounding and centered origin as the host purchase; it is omitted after the sixth expansion. It is sent to the authenticated home owner; public viewed-yard data does not contain this management object. The native screen additionally requires that the player is viewing their own home yard. The planner does not introduce a new save subsystem or client save. Existing host `world.json` building positions are saved by the normal hourly host save and retained in memory on logout, just as other building changes are. Existing account `.sav` handling is untouched.

The planner's art, labels and static tower ranges are local catalogue/presentation data. Moving a building uses the existing compressed snapshot updates. There is no per-frame drag replication; the preview remains local until placement is requested.

## Rivals and compatibility

Rival bots may construct building 10 through the same source cost, Town Hall, quantity and worker validator. It is appended to their construction priorities, preserving their existing economy and defense priorities. Bots retain their existing layout policy and ordinary server-authorized movement; they do not simulate opening a human planning window or acquire free structures.

Existing schema-5 worlds require no migration or added field. A world without a Yard Planner loads with the action locked until the player constructs it. Existing buildings, quests, armies, research, workers, HCC/Juicer state, map territories and account storage remain under their existing systems. The planner currently manages the home yard; Inferno and map-site planning remain separate work.

## Validation

`Private/Tests/BYMYardPlannerTests.cpp` exercises actual simulation entry points for source discovery and prerequisites; normal moving without the planner; real construction price, duration and quantity; ownership, stale requests and malformed coordinates; placement borders and collisions; planner and target health gates; actual attack/defense locks; moving the planner itself; private/public snapshot separation; existing-world save/reload; and all six expansion previews against actual host shop purchases, including the absence of a further border at the maximum.

The separate construction/planner discovery checks cover the complete host catalogue → controller enrichment → construction pagination / native command path. Offline tests use explicit non-Unreal adapters and are not an Unreal UHT/UBT build, Windows package test, rendered Slate inspection or two-PC gameplay run. See the current `VALIDATION.md` for recorded results and the engine checks still required.
