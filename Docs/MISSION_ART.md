# Original mission presentation and artwork

The active source is `UI_MISSIONMENU`, `MISSIONS_ITEM` and `MISSIONS_INFO`; the older grouped `QUESTSPOPUP` is not the normal compact home HUD. `mission-art.json` records the parsed original `assets.swf` shape placements, sprite states and text formatting, and every chosen image's dimensions, original relative path and SHA-256. The preparation tool only resolves existing assets; it neither paints nor changes image files.

The compact source panel is 380 pixels wide and nominally 208 high, anchored at the screen's right edge and 30 pixels above the bottom. Rows have a 32-pixel height and 2-pixel separation. The script's row width property is 340 but its exported background is 350 source pixels wide. Four rows show beside a single pinned priority; without a priority the source shows five. All ready entries sort first, then at most ten ordinary pending entries. The source uses alternating `on1`/`off1` row backgrounds; ready rows add a left icon cover and green check. A pending priority uses the gold `shiny1` background. These distinct states are not interchangeable.

| Role | Original exported texture | Source geometry |
| --- | --- | --- |
| Header | source_client/shapes/1926.png | 380 × 30 source pixels; live title/control overlays |
| Side border | source_client/shapes/1919.png | 380 × 276; original panel changes height |
| Footer | source_client/shapes/1945.png | 380 × 42 |
| Canvas | source_client/shapes/1912.png | 350 × 240, with glare1914 and outline1916 |
| Alternating rows | source_client/shapes/1911.png and2567.png | 350 × 32 |
| Priority | source_client/shapes/2569.png | 350 × 32 |
| Ready mark | source_client/shapes/2574.png plus134.png | 40 × 32 cover; check scaled1.5 at(4.9,4) |
| Header controls | source_client/shapes/1930.png,1931.png,1935.png–1938.png | Original arrows/toggle states |
| Detail frame | source_client/shapes/1.png | Source frame_CLIP sprite2; original detail scales it to about340 × 410 |
| Resource rewards | source_client/shapes/2026.png,2029.png–2032.png | Original icon_costs_short sprite2039 frames1–5 |

The original title is Groboldov bold16 in white. Row name is Verdana bold11 and description Verdana11, both #333333, at(42,2)/(42,15.5). Detail description is Verdana12, hint and reward labels Verdana11. All original font files are already bundled. The original detail popup uses five small reward boxes, or a monster reward portrait; completed state clears the hint and enables Collect. Exact bounds, origins and font IDs are retained in the machine-readable source trace.

The native implementation may enlarge the detail frame and bound long text with scrolling to fit varying desktop DPI/viewport sizes. That is an explicit layout adaptation using the same original frame artwork, not proof of pixel-identical native rendering. Native Slate/rendering validation still requires Unreal.

## Explicit missing-file alternatives

The supplied source names many mission images that it does not contain. The 54 supported missions have47 icon usages and14 illustration usages requiring available original alternatives. The table groups repeated uses. Every other requested image resolves to its exact original file. No absent named original is invented, and these substitutions are recorded separately from exact matches.

| Missing requested image | Available original alternative | Missions |
| --- | --- | --- |
| missionicon/icon_B1-L3.png | buildingthumbs/1.3.png | C9, C4 |
| missionicon/icon_B2-L3.png | buildingthumbs/2.3.png | C10, C5 |
| missionicon/icon_B3-L3.png | buildingthumbs/3.3.png | C11, C6 |
| missionicon/icon_B4-L3.png | buildingthumbs/4.3.png | C12, C7 |
| missionicon/icon_C10.png | monsters/C10-portrait.jpg | UC10 |
| missionicon/icon_C11.png | monsters/C11-portrait.jpg | UC11 |
| missionicon/icon_C12.png | monsters/C12-portrait.jpg | UC12 |
| missionicon/icon_C13.png | monsters/C13-portrait.jpg | UC13 |
| missionicon/icon_C2.png | monsters/C2-portrait.jpg | UC2 |
| missionicon/icon_C3.png | monsters/C3-portrait.jpg | UC3 |
| missionicon/icon_C4.png | monsters/C4-portrait.jpg | UC4 |
| missionicon/icon_C5.png | monsters/C5-portrait.jpg | UC5 |
| missionicon/icon_C6.png | monsters/C6-portrait.jpg | UC6 |
| missionicon/icon_C7.png | monsters/C7-portrait.jpg | UC7 |
| missionicon/icon_C8.png | monsters/C8-portrait.jpg | UC8 |
| missionicon/icon_C9.png | monsters/C9-portrait.jpg | UC9 |
| missionicon/icon_TH-L2.png | buildingthumbs/14.2.png | C13 |
| missionicon/icon_TH-L3.png | buildingthumbs/14.3.png | C14 |
| missionicon/icon_TH-L4.png | buildingthumbs/14.4.png | C15 |
| missionicon/icon_TH-L5.png | buildingthumbs/14.5.png | C16 |
| missionicon/icon_burger.png | popups/burger.png | M3 |
| missionicon/icon_cannon.png | buildingthumbs/20.png | T2 |
| missionicon/icon_gatherer.png | popups/gatherer.v2.png | BK1 |
| missionicon/icon_hatchery.png | buildingthumbs/13.1.png | CR2 |
| missionicon/icon_magarita.png | popups/margarita.png | BL4 |
| missionicon/icon_monsterlocker.png | buildingthumbs/8.1.png | CR1 |
| missionicon/icon_monstershake.png | popups/monstershake.v2.png | BL3 |
| missionicon/icon_mushroombling.png | popups/mushroombling.png | M5 |
| missionicon/icon_mushroombooty.png | popups/goldmushroom.png | M4 |
| missionicon/icon_mushroompizza.png | popups/mushroomsoup.png | M2 |
| missionicon/icon_mushroomsoup.png | popups/mushroomsoup.png | M1 |
| missionicon/icon_nextlevel.png | popups/nextlevel2.v2.png | C3 |
| missionicon/icon_slotmachine.png | popups/slotmachine.png | M6 |
| missionicon/icon_smoothie.png | popups/smoothie.v2.png | BL2 |
| missionicon/icon_storage.png | buildingthumbs/6.png | S1, S2, S3, S4, S5 |
| missionicon/icon_tesla.png | buildingthumbs/25.png | T3 |
| missionicon/icon_trenchcoat.png | popups/trenchcoat.v2.png | BK2 |
| missionicon/icon_wallstreet.png | popups/wallstreet.v2.png | BK3 |
| popups/building-cannon.v2.png | popups/building-cannon.png | T2 |
| popups/building-goo-L3.png | buildingthumbs/4.3.png | C7 |
| popups/building-goo-L3.v2.png | buildingthumbs/4.3.png | C12 |
| popups/building-pebbles-L3.v2.png | buildingthumbs/2.3.png | C10, C5 |
| popups/building-putty-L3.png | buildingthumbs/3.3.png | C6 |
| popups/building-putty-L3.v2.png | buildingthumbs/3.3.png | C11 |
| popups/building-sniper.png | buildingthumbs/21.png | T1 |
| popups/building-tesla.png | buildingthumbs/25.png | T3 |
| popups/building-townhall-L3.v4.png | popups/building-townhall-L3.v2.png | C14 |
| popups/building-twig-L3.png | buildingthumbs/1.3.png | C9, C4 |
| popups/mushroombooty.png | popups/goldmushroom.png | M4 |
| popups/mushroompizza.png | popups/mushroomsoup.png | M2 |

## Checks

`Tools/test_mission_art.py` checks full54-ID coverage, explicit fallback state, chosen-image hashes/dimensions/import-manifest membership, exact source sprite/frame relationships, text styles and resource widget states. With the original source tree present, it independently reparses the original SWF, verifies source-reference hashes and reruns preparation while confirming that every SourceAssets file remains byte-identical. These are source/pixel checks; they do not execute Unreal rendering.

Version 0.2.8 adds C51 with the original `popups/building-catapult.png` illustration. The named `missionicon/icon_catapult.png` is absent from the supplied source; its icon explicitly uses the existing original `buildingthumbs/51.1.png`. The manifest records this fallback instead of claiming a missing source icon was supplied.
