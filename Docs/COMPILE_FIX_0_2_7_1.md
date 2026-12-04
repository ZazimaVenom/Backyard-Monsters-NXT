# Compile correction 0.2.7.1

The supplied UE 5.8.4 Windows build log contains one blocking diagnostic: `BYMBoard.cpp:365`, C4458, because the Lab animation function's local `Layers` hides inherited `AActor::Layers`.

The local variable and its five references are renamed to `LabAnimationLayers`. Animation logic, assets, UI, game data, saves, bots, networking and performance settings are unchanged. The plugin, project and compiled version labels now identify 0.2.7.1.

## Verification

- The exact delivered 0.2.7 archive was restored and verified by SHA-256 before editing.
- A byte comparison proves the Board change consists only of the six identifier substitutions. Every other runtime/editor/test source file is unchanged except the compiled version label. All game data and all 6,564 source assets are byte-identical.
- The Board checker now models inherited `AActor::Layers`. The corrected actual method compiles under `-Wshadow -Werror`; restoring the old local name must fail compilation. The former incomplete base stub is also checked as the positive control explaining why the original check missed this error.
- All 1,081 actual Board presentation assertions and nine existing wiring/negative-control checks pass.
- The game/editor texture-readiness checks pass 24 assertions. Direct module-dependency checks pass. Source/asset validation passes 67,796 checks.

The prior 0.2.7 complete simulation, network and data-preparation results are retained as baseline evidence, not represented as new runs. They are not needed to establish a behavior-neutral local rename. Their hashes can differ where the compiled version label changed; the new focused receipts record current source hashes.

The supplied Windows log shows UHT and the other listed translation units compiling, but the overall build failed before completion. The two `FSlateFontInfo` deprecation warnings are nonblocking and unchanged. Unreal Engine is unavailable here, so the corrected full Windows build, final linking and rendered playtest have not been run.

## Opening the update

Extract the complete `BackyardMonstersNXT-v0.2.7.1` folder and open `BackyardMonstersNXT.uproject` normally. To retain an existing host's progress, stop that host and copy its complete `Saved` folder into the new project. Rebuild host and clients from the same source. No setup script is required.
