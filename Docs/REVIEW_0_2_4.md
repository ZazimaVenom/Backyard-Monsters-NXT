# Yard Planner independent source audit

The retained client defaults to the old planner (`PLANNER._useOldPlanner = true`). This is immediate individual rearrangement, not the newer planner's save slots or stored layouts.

## Source behavior

- `BUILDING10`: Yard Planner with a 100×100 source collision footprint. The catalog uses a 120-pixel construction size, Town Hall 3, one allowed, 250,000 Twigs and Pebbles, 43,200 seconds and 16,000 HP.
- `BUILDINGINFO`: selected-building access requires a completed, fully repaired Planner.
- `PLANNERPOPUP`: 565×425 map window; .3/.75/1.2 zoom; bounded panning; tower ranges; ENL purchase shortcut; current and next expansion borders.
- `plannerBuilding`: per-type squares; wall frame 200+level; hover name/level/job state; click to pick up and click to place; 5-pixel snapping; excludes mushrooms/immovable objects; locks construction, upgrades and fortification.
- `BFOUNDATION.StartMove/StopMoveB`: coordinate preview, collision check, invalid-move reversal and saved accepted coordinates.

## Integration review gates

1. Construction discovery has 11 cards with a reachable second page; actual build/selection opens the Planner.
2. Host availability and canonical MoveReason/Fits remain authoritative.
3. Existing 20-pixel integer grid and larger construction footprints remain compatible and documented.
4. Clear previews on close, battle, yard change and disconnect; rejection restores coordinates; prevent board input through the modal.
5. No new layout save format; existing world persistence and bot move validation remain.
6. Existing ENL purchase refreshes bounds; local artwork/range enrichment avoids network growth.
7. Original square, lock, blocked and range assets use a Cartesian map; range uses the attained building level.
8. Full-health, repair and reserved-Juicer restrictions are existing NXT move constraints, not exact old-planner behavior.

## Production review observations

Reviewed PlannerBuilding/PlannerReason and plannerMove authority: owned home building lookup, ready Planner, busy-yard guard, source class exclusions, stale expected-position guard and canonical movement/collision checks are correctly ordered. No new save schema is introduced.

Reviewed controller enrichment: host availability is retained except fail-closed missing artwork, source UI/artwork is local, current building level chooses range, and no art metadata is added to transmitted snapshots.

Review found and corrected an actual integration blocker: the canvas initially bound `Home()`, whose authoritative summary intentionally excludes buildings. It now binds `Yard()`, while the planner availability gate requires viewing home. The discovery validator now extracts the real binding and tests it against the actual host/controller snapshot.

Other corrected review findings:

- Next-expansion boundary and mushroom hover are now included.
- Pending interactions clear picked previews.
- Local SendCommand rejection now reports feedback instead of leaving a permanent “Moving building…” message.
- Authentication loss closes the modal and releases canvas state.

Reviewed painting and input: coordinates use the source Cartesian map, range radius uses the current level's source range and current zoom, snapshots remain immutable during previews, pointer and wheel events are handled, and the shared camera modal guard blocks underlying world controls. Source artwork is resolved locally. The new Slate calls match established project patterns; actual UE build/render validation remains unavailable here.

Focused simulation execution recorded 6 actual native test bodies, 105 assertions and zero failures (`work/planner-core-focused-final.txt`). Reviewed the added native Slate automation: it constructs the real Planner, uses an actual controller-enriched snapshot, explicitly checks that home lacks the building list, and operates on a real collector. The editor module reaches private widget behavior through an exported runtime fixture wrapper, avoiding cross-module private-symbol linkage.

No remaining production blocker was found in the reviewed files. Full-suite/discovery reruns and report hashes are owned by the root/validation agents; native Slate execution, UHT/UBT and Windows cooking remain unrun here.

The final source guard also identified a new automatic-wrapping label that would reintroduce the previous desired-size feedback risk. It now uses an explicit wrap width with automatic wrapping disabled. The guard was preserved, and the full source/asset check passed after the correction.

The attack-transition branch now uses the same ClosePopup cleanup as other planner exits, explicitly cancelling a carried preview and clearing the expansion-return context before battle UI takes over.
