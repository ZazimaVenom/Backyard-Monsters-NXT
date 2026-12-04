# Backyard Monsters NXT 0.3.9.2 — UE5.8.4 compile correction

Fixed all eight fatal compiler diagnostics reported for v0.3.9.1. Four account-admission test registrations used `EAutomationTestFlags::ApplicationContextMask`, which the supplied UE5.8.4 compiler rejected. They now use the supported `EditorContext | EngineFilter` flags already used by the rest of the project.

The optional portable automation macro now evaluates its flags argument during compilation instead of discarding it. A focused regression compiles the actual registration expressions and rejects the original invalid declarations.

This correction retains the complete 0.3.9.1 large-world fix, all four admission test bodies, all original assets, the 5,000-rival project configuration and support for the configured 10,000-bot maximum. Gameplay logic, map expansion, save formats, host account `.sav` storage and existing progress are unchanged.

The supplied Windows log shows that the updated simulation, controller, HUD and world-map translation units compiled; the overall build stopped because of these test registrations. Native Unreal/Windows rebuilding was not available in the preparation environment. Current focused results are recorded in `Docs/VALIDATION.md`.

Extract the complete `BackyardMonstersNXT-v0.3.9.2` source and open `BackyardMonstersNXT.uproject` normally. Keep/back up the existing host's complete `Saved` folder. Rebuild/package host and clients from this version; no setup script or save reset is required.
