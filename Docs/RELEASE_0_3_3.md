# Backyard Monsters NXT 0.3.3 — Champions

Raise a champion, develop it through six evolution stages, and bring it into your invasions. This full source update continues from the tested World Server administration build and adds the original Champion Cage and Champion Chamber systems for **Gorgo, Drull and Fomor**.

- **Raise and develop your champion:** original feeding diets, feeding deadlines, evolution requirements, level-six food bonuses, healing and Shiny options. Names, progress and injuries belong to the host's saved champion record.
- **Manage your roster:** one active champion, with other species preserved in the Chamber. Native screens provide original portraits, evolution artwork, stats, timers and reviewed actions for naming, feeding, healing, freezing, thawing and juicing.
- **Invade and defend:** deploy your individual champion separately from ordinary troops, or withdraw it while the invasion continues. Home champions defend their owners. Gorgo and Drull fight in melee; Fomor gains flight at level three and strengthens nearby allies.
- **See the original artwork in action:** level-specific sprites, directional movement and attack animations, a champion wandering inside its Cage, and Fomor's original projectile. Champions do not consume any of the 50 ordinary yard-resident slots.
- **Compete with rival champions:** progressed bots use the same building, feeding and deployment rules. The established beginner-rival cohort retains its starter/Pokey behavior.

Existing host administration, native account `.sav` storage, world/bot persistence, optimized network transport and automatic 60 FPS defaults remain included. Open the `.uproject` normally and rebuild host and clients from the complete source. See `CHAMPIONS.md` for use and upgrade instructions.

Korath and Krallen remain visible but event-locked; their separate acquisition events are outside this update. Some Flash presentation details remain unfinished, including feeding-sacrifice walkers, detailed freeze/thaw travel and champion-specific audio. Fomor's glow is a bounded native approximation; its gameplay buff applies to every eligible ally. See `CHAMPIONS_PRESENTATION.md` for the exact visual scope.

All 29 final checks passed, including 290 portable production-C++ test bodies / 279,160 assertions, 203 Python preparation tests, the new champion UI/controller/presentation checks and 1,961 exact gameplay snapshot comparisons. `VALIDATION.md` records the evidence and limits.
Unreal Engine was unavailable in the development environment. Native UE5.8 compilation, Windows packaging, rendered UI/art checks, GPU performance and live multiplayer still require target-engine validation; portable test results must not be presented as those checks.
