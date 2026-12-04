# Original Yard Planner presentation evidence

This release uses the old Yard Planner selected by the supplied source's default `PLANNER._useOldPlanner = true`. It is building **10**. The later `BasePlanner` editor, storage system and saved-layout subscription slots are a different source implementation and are not claimed here. Monster Lab is building **116** and is unrelated to this planner.

`Plugins/BackyardMMO/Content/Data/planner-rules.json` records the exact original English labels, five tutorial passages, map window `(35,65,565,425)`, zoom steps `0.3,0.75,1.2`, five-pixel move snapping and ten-pixel map-panning snapping. These are presentation/source facts; native host code independently enforces movement and building permissions. Local data cannot grant a move, expansion or purchase.

`planner-art.json` retains decoded display-list, shape bounds, text and font records from the original `client/scripts/_assets/assets.swf`. It provides 144 building/level glyph mappings for all 140 catalog building types, including the five separate wall levels. These mappings do not enable unsupported buildings. Ordinary buildings use `plannerBuildingSquare` sprite2626 frame equal to their type; wall17 uses frames201–205. Source frame27 is genuinely empty and is recorded as such rather than receiving invented artwork. The complete205-frame timeline remains in the evidence.

All37 referenced images were already supplied and imported in earlier releases. Every referenced file is checked byte-for-byte against its original export. No source artwork is modified, repainted, recolored or added. Original button shape8 was previously deduplicated to `source_client/shapes/3032.png`; preparation verifies that its bytes are identical to original shape8 before using that retained alias.

| Element | Original SWF shape(s) | Use |
|---|---|---|
| Building footprint symbols | 2595,2600–2625 | Native overhead planner glyphs, scaled to collision footprints |
| Wall levels1–5 | 2621–2625 | Distinct original wall glyphs |
| Invalid-placement overlay | 2596 | Original blocked footprint treatment |
| Hover overlay | 2598 | Original selection/highlight artwork |
| Work lock | 2627 | Original locked-building marker |
| Tower range | 2851 | Original red range-ring artwork |
| Popup frame | 1 | Original frame reused by the native panel |
| Button | 8, retained byte-identical alias3032 | Original button background |
| Map base and yard fill | 1998,1999 | Transparent outline and opaque white yard with grey boundary |
| Map center, name background, viewport outline | 2006,2008,2010 | Original layout decorations |

The original popup places Zoom Out at `(610,65)`, Zoom In at `(610,100)`, Show/Hide Tower Ranges at `(610,150)` and Expand Yard at `(610,185)`. Source next-expansion opacity is0.5. The map and expansion display-list entries have no color transforms: shape1999 is an opaque white yard and shape1 is the surrounding paper color `(237,229,194)`. Title text is original Groboldov font31 at20pixels, white; the building-name tooltip uses Verdana font36 at10pixels, white. `plannerBuilding.as` sizes symbols to the building's first source collision footprint and places tower rings at the footprint center with diameter twice the tower's source range. This is the original planner's flat overhead diagram, not the isometric building rendering used in the live yard.

The native UI may scale or rearrange the popup to fit modern viewports and uses host-confirmed move results. Its native help/close behavior and operational status text are adaptations, not additional original Flash artwork. The recorded source layout, timeline and text records distinguish exact source evidence from native layout behavior. Actual Unreal rendering, clipping, DPI, input and packaged asset loading still require validation in Unreal; `engineRenderingVerified` remains false in the extraction report.

Original ActionScript and localization references are retained under `Content/Data/Original/Planner`, with SHA256 hashes in `planner-art.json`. The original SWF hash and relevant decoded records are retained without shipping another duplicate Flash binary. The normal runtime uses prepared JSON and imported native textures; it does not execute Flash or require Python.

Reproduce the preparation, optionally, with:

```text
python Tools/prepare_planner.py --source /path/to/backyard-monsters-refitted
```

The complete `prepare_assets.py` pipeline also invokes it. Nine focused Python checks cover independent SWF reconstruction, original localization and geometry, all catalog-to-timeline mappings, wall levels, overlays, byte-identical images/import-manifest coverage, retained source hashes, deterministic preparation and zero SourceAssets writes. These checks validate extraction and provenance, not an Unreal Editor render.
