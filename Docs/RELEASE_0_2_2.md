# Backyard Monsters NXT — Monster Management and Healing

Version **0.2.2**, built on the user-confirmed playable 0.2.1.1 baseline.

## Added

- **Hatchery Control Center:** original construction costs and prerequisites; seven FIFO groups of up to twenty monsters each; automatic dispatch to idle Hatcheries; individual production progress, cancellation and refunds; source-priced Shiny Finish Now for output that fits Housing.
- **Monster Juicer:** original three-level building, ready-army selection and 60/80/100-percent researched Goo returns. Monsters travel to the machine and credit Goo only upon arrival. Pending trips survive saves, and Bunker stock uses a separate confirmed action.
- **Zafreeti:** original Locker unlock and Academy progression now lead to a playable flying healer. Allied target selection, pursuit, healing projectiles, health limits and withdrawal are host-controlled.
- **Native management screens:** original artwork and established Slate frames, clear queue/roster states, live prices, confirmations and authoritative rejection reasons.
- **Original presentation:** Juicer animation, sound and source giblets; visible monster journeys; Zafreeti directional sprites, hover, shadow and healing effects.

## Retained

The shared Host & Play/Join executable, host-only Unreal `.sav` storage, existing accounts and progress, rival bots and world map, low-bandwidth updates and automatic 60 FPS defaults all remain. This is the complete project/plugin/source-assets package. Open the normal `.uproject`; no launcher or setup script is required.

Existing world schemas remain readable. New pending work is stored inside the host's existing world-save payload. Rebuild host and clients from the same current source. New artwork is detected by the existing automatic fixed-folder importer and receives the same final color-texture defaults.

## Validation scope

`VALIDATION.md` contains the actual final checks and counts. Native source tests and source-pixel checks are included alongside a transport benchmark exercising HCC production and 200 Juicer journeys. Independent review corrections are recorded in `REVIEW_0_2_2.md`.

Unreal Engine is not installed in the preparation environment. Windows UHT/UBT compilation, cooking, material/Slate rendering and packaged multiplayer execution of this version are not claimed. The full original game is still being recreated: Champions, Inferno, Monster Lab, advanced weapons, missions and other original systems remain separate work. See `STATUS.md` for the current boundary.
