# UE5.8.4 compile correction — 0.3.6.1

The supplied `Log(2).txt` completed Unreal Header Tool, then reported 49 C++ error diagnostics in four files. They reduce to three independent causes. The source correction keeps the entire 0.3.6 feature update, gameplay rules, tests and original artwork.

| Cause | Correction |
| --- | --- |
| The `Chaos` test helper collides with Unreal's global physics namespace when the engine PCH is present. | Rename the fixture helper and all its calls to `ChaosView`. No tests or assertions are removed. |
| `MakeShared<FSlateBrush>` inferred with `auto` yields `TSharedRef`; its `Get()` returns a reference, but `SImage::Image_Lambda` requires a brush pointer. | Store the brush in an explicit `TSharedPtr<FSlateBrush>` and declare the callback result as `const FSlateBrush*`. Captured shared ownership retains the brush; the animation code is unchanged. |
| Conditional format expressions decay to pointers and cannot construct UE5.8's compile-time-checked format argument. | Use literal `TEXT("BR%d%d%s")` and `TEXT("%s: %s level %d.")` formats, moving the conditional suffix/prefix into arguments. Resource product identifiers and messages retain their exact previous output. |

The `SBox` closing-bracket/operator error and automation overload errors were downstream diagnostics from those causes. Three font-constructor deprecation warnings in the log were nonfatal and are unchanged.

## Executed checks

- Six actual fixture-consuming C++ test translation units compile with an explicit global `Chaos` namespace; restoring the original helper name must fail.
- The complete extracted preview callback passes 22 pointer, lifetime and animation assertions; restoring the original inferred brush type must fail compilation.
- Both actual format expressions pass 30 output checks covering 24 realm/resource/size product codes and six job messages. Each original conditional format must fail the strict literal-array check. All 183 production Printf calls were audited.
- The focused host run passes 17 production test bodies and 710 assertions. Chaos UI passes 708 assertions; Store discovery passes 2,083 assertions and 33 snapshot comparisons.
- Source validation passes 69,809 checks across all 6,674 source assets. Direct module dependencies and editor/game texture readiness checks pass.

These are portable C++/source checks with explicit Unreal substitutes. **UE5.8.4 Windows compilation, linking, cooking and live rendering were not run here.** The previous checks did not cover these three engine contracts closely enough; the new compiler rejection controls cover the reported failure modes without claiming a native build.

## Opening the corrected full project

Extract the full archive into a fresh `BackyardMonstersNXT-v0.3.6.1` folder and open `BackyardMonstersNXT.uproject` normally. Let Unreal rebuild the C++ modules. No setup script is required. For an existing host, stop it before moving its complete `Saved` folder; keep the previous copy. Do not copy old `Binaries` or `Intermediate` folders into this source package.

Accounts continue using native `.sav`; existing world/bot persistence, Inferno/Chaos/tribe progression, 15% beginner rivals, admin commands, networking and 60 FPS defaults are retained. All 6,674 source assets remain byte-identical to the preceding full archive. The in-game version labels identify 0.3.6.1.
