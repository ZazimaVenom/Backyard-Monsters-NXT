# UE5.8 editor link correction — 0.2.4.1

The supplied `Log.txt` comes from UE5.8.4 / Win64 Development Editor. Its only blocking diagnostics are two LNK2019 errors for `EKeys::LeftMouseButton` and `EKeys::Escape`, originating in `BYMUILayoutTests.cpp.obj`, followed by LNK1120 reporting those same two unresolved externals.

## Correction

`Plugins/BackyardMMO/Source/BackyardMMOEditor/BackyardMMOEditor.Build.cs` now lists **InputCore** in `PrivateDependencyModuleNames`. The editor-owned Planner test directly uses those exported key globals. Including `InputCoreTypes.h` provided declarations but did not link the editor DLL to their owning module. The runtime module already declared InputCore; that did not supply this editor module's direct link dependency.

No tests were disabled, no key definitions were copied into the project, and no gameplay, presentation, assets or save logic changed. Version metadata and the compiled client/host version stamp identify the correction as 0.2.4.1. The full archive uses its own versioned root folder.

## Evidence and validation limits

The supplied log records successful UHT generation and C++ compilation, including the new Planner widget and editor UI test, before the editor DLL link failed. The runtime and host-project DLL link steps completed. The two `FSlateFontInfo` C4996 messages are deprecation warnings and were not the build blockers; their working UI font code is unchanged.

The focused module-dependency checker scans actual module sources and actual Build.cs dependency lists. It rejects the previous missing-InputCore configuration and comments/include-path/dynamic-load mentions that do not establish a link dependency. Its recorded report is `Tools/OfflineValidation/module-dependency-results.json`. Current source/asset checks and construction discovery are recorded separately; prior 0.2.4 full gameplay results retain their original source hashes and are identified as retained evidence.

Unreal Engine and the Windows toolchain are unavailable in this environment, so the corrected editor DLL has not been linked here. The supplied failed build is evidence about the previous build's successful stages, not a claimed successful rebuild of this correction.

## Open normally

Extract the complete archive into **BackyardMonstersNXT-v0.2.4.1** and open **BackyardMonstersNXT.uproject** normally to rebuild. Preserve an existing host's complete **Saved** folder after stopping it. Keep old compiled Binaries and Intermediate directories out of this fresh source folder. No setup command or alternate launcher is required.
