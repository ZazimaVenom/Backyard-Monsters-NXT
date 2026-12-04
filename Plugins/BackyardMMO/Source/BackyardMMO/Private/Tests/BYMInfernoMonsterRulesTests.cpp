#include "BYMInfernoMonsterRules.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include <limits>

namespace BYMInfernoMonsterRulesTests
{
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMInfernoMonsterSourceRulesTest, "BackyardMMO.Inferno.MonsterRules.ActiveSourceAbilities",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FBYMInfernoMonsterSourceRulesTest::RunTest(const FString& Parameters)
{
    using namespace BYMInfernoMonsterRules;
    TestTrue(TEXT("Spurtz and King Wormzer belong to the Inferno source roster"),
        IsInfernoMonster(TEXT("IC1")) && IsInfernoMonster(TEXT("IC8")));
    TestFalse(TEXT("Unrelated or unknown source IDs do not inherit Inferno abilities"),
        IsInfernoMonster(TEXT("IC9")) || IsInfernoMonster(TEXT("C1")));
    TestTrue(TEXT("Valgos and King Wormzer use underground direct movement"),
        IsBurrower(TEXT("IC4")) && IsBurrower(TEXT("IC8")));
    TestTrue(TEXT("Malphus alone is the Inferno wall jumper"),
        IsJumper(TEXT("IC3")) && !IsJumper(TEXT("IC4")));
    TestTrue(TEXT("Balthazar can be hit by either layer's target flags"), IsDualLayerTarget(TEXT("IC5")));
    TestFalse(TEXT("A normal ground monster is not a dual-layer target"), IsDualLayerTarget(TEXT("IC2")));
    TestEqual(TEXT("Source resource preference has a total 2.0 loot factor"), LootFactor(3), 2.);
    TestEqual(TEXT("Ordinary source per-hit loot factor remains one half"), LootFactor(4), .5);
    TestTrue(TEXT("King Wormzer's source pulse exists in the pre-MR3 branch"), KingBurstEnabled(TEXT("IC8"), false));
    TestFalse(TEXT("MR3 disables King Wormzer pulse damage"), KingBurstEnabled(TEXT("IC8"), true));
    TestFalse(TEXT("Valgos cannot inherit King Wormzer's pulse"), KingBurstEnabled(TEXT("IC4"), false));
    TestEqual(TEXT("Pulse uses applied hit damage rather than unmitigated base damage"), KingBurstDamage(17.), 68.);
    TestEqual(TEXT("A fully absorbed hit cannot create pulse damage"), KingBurstDamage(0.), 0.);
    TestEqual(TEXT("Invalid applied damage cannot create a pulse"),
        KingBurstDamage(std::numeric_limits<double>::quiet_NaN()), 0.);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMInfernoMonsterMovementRulesTest, "BackyardMMO.Inferno.MonsterRules.WaypointAndBurrowBoundaries",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FBYMInfernoMonsterMovementRulesTest::RunTest(const FString& Parameters)
{
    using namespace BYMInfernoMonsterRules;
    TestTrue(TEXT("Malphus normal movement retains both source speed halvings"),
        FMath::IsNearlyEqual(GroundStepSpeed(3.2), .8));
    TestTrue(TEXT("Ascending jump uses triple movement"), FMath::IsNearlyEqual(GroundStepSpeed(3.2, false, 1), 2.4));
    TestTrue(TEXT("Descending jump uses double movement"), FMath::IsNearlyEqual(GroundStepSpeed(3.2, false, 2), 1.6));
    TestTrue(TEXT("Defender movement modifier composes with a rising jump"),
        FMath::IsNearlyEqual(GroundStepSpeed(3.2, true, 1), 3.6));
    TestEqual(TEXT("Invalid movement speed never propagates NaN"),
        GroundStepSpeed(std::numeric_limits<double>::quiet_NaN()), 0.);
    TestTrue(TEXT("Exact ten-pixel waypoint boundary can start a wall jump"), CanBeginJump(true, false, 100., true));
    TestFalse(TEXT("A waypoint beyond ten pixels cannot start the next jump"), CanBeginJump(true, false, 100.01, true));
    TestFalse(TEXT("Dead or absent walls cannot trigger a jump"), CanBeginJump(true, false, 1., false));
    TestFalse(TEXT("A current jump cannot restart on the same waypoint"), CanBeginJump(true, true, 1., true));
    TestFalse(TEXT("Normal ground movement never grants wall jumping"), CanBeginJump(false, false, 1., true));
    TestTrue(TEXT("Moving attackers burrow"), ShouldBurrow(true, true, false, false));
    TestFalse(TEXT("Stationary attackers emerge for their hit"), ShouldBurrow(false, true, false, false));
    TestFalse(TEXT("Yard residents and retreating monsters do not enter combat burrow"), ShouldBurrow(true, false, false, true));
    TestFalse(TEXT("New close defenders approach without burrowing"), DefenseBurrow(false, 14399.));
    TestTrue(TEXT("Exact 120-pixel defense boundary burrows"), DefenseBurrow(false, 14400.));
    TestTrue(TEXT("An existing target retains underground pursuit at close distance"), DefenseBurrow(true, 900.));
    TestTrue(TEXT("A moving defender follows its direct pursuit burrow decision"), ShouldBurrow(true, false, true, true));
    TestFalse(TEXT("A moving close defender remains visible when burrow is disabled"), ShouldBurrow(true, false, true, false));
    return true;
}
}
#endif
