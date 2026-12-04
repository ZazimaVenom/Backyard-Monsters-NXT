#include "BYMSimulation.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "BYMInfernoMapTestFixture.h"
#include "BYMExperience.h"

namespace BYMInfernoNeighbourTests
{
using namespace BYMInfernoMapTests;
FObject NeighbourState(const FObject& Save, const FString& Id = Owner)
{
    for (const auto& Value : Array(Child(Save, TEXT("infernoMap")), TEXT("neighbours")))
        if (Str(Value->AsObject(), TEXT("owner")) == Id) return Value->AsObject();
    return nullptr;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMInfernoNeighbourAttackHistory, "BackyardMMO.Inferno.Neighbours.AttackStartDailyExclusionAndRestart", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FBYMInfernoNeighbourAttackHistory::RunTest(const FString& Parameters)
{
    (void)Parameters; FSettingsGuard Guard; FObject Seed = TwoOwners(*this); FBYMSimulation Sim;
    if (!Seed || !Load(*this, Sim, Seed)) return false;
    const FObject Rival = Entry(Map(Sim), TEXT("rival")); if (!TestTrue(TEXT("Neighbour discovered"), Rival.IsValid())) return false;
    const FObject AttackRequest = Request(Rival);
    for (int32 I = 1; I <= 10; ++I)
    {
        if (!TestTrue(TEXT("Accepted attack starts before the daily pair limit"), Do(Sim, TEXT("infernoMapInvade"), AttackRequest))) return false;
        const FObject During = Sim.Serialize(), History = NeighbourState(During);
        TestEqual(TEXT("Attack history is recorded before deployment"), Num(Child(History, TEXT("attacksTo")), *Other), static_cast<double>(I));
        TestEqual(TEXT("Same-day counter records every accepted attack"), Num(Child(History, TEXT("attacksToday")), *Other), static_cast<double>(I));
        TestTrue(TEXT("Empty retreat is still a completed accepted attack"), Flag(Retreat(Sim), TEXT("ok")));
    }
    FObject Save = Sim.Serialize(); const double LastAttack = Num(Child(NeighbourState(Save), TEXT("lastAttackAt")), *Other);
    TestEqual(TEXT("Finishing an empty raid never counts history twice"), Num(Child(NeighbourState(Save), TEXT("attacksTo")), *Other), 10.);
    TestEqual(TEXT("An empty raid does not consume paid reserves"), Num(Child(SavedInferno(Save), TEXT("army")), TEXT("IC1")), 5.);
    TestFalse(TEXT("Ten attacks hide the neighbour from the attacker"), Entry(Map(Sim), TEXT("rival")).IsValid());
    TestFalse(TEXT("Ten directed attacks hide the same pair from the defender"), Entry(Map(Sim, Other), TEXT("rival")).IsValid());
    TestFalse(TEXT("An old direct scout request cannot bypass hiding"), Do(Sim, TEXT("infernoMapScout"), AttackRequest));
    TestFalse(TEXT("An old direct attack request cannot bypass hiding"), Do(Sim, TEXT("infernoMapInvade"), AttackRequest));
    FBYMSimulation Reload; if (!Load(*this, Reload, Save)) return false;
    TestFalse(TEXT("Restart preserves daily exclusion"), Entry(Map(Reload), TEXT("rival")).IsValid());
    Reload.Tick(LastAttack + 14. * 86400., 0);
    TestFalse(TEXT("Exactly fourteen days remains excluded"), Entry(Map(Reload), TEXT("rival")).IsValid());
    Reload.Tick(LastAttack + 14. * 86400. + .01, 0);
    TestTrue(TEXT("Pair reappears strictly after fourteen days"), Entry(Map(Reload), TEXT("rival")).IsValid());
    TestEqual(TEXT("Elapsed time never erases last attacking-day count"), Num(Child(NeighbourState(Reload.Serialize()), TEXT("attacksToday")), *Other), 10.);
    TestTrue(TEXT("A later accepted attack is allowed"), Do(Reload, TEXT("infernoMapInvade"), AttackRequest));
    TestEqual(TEXT("New local calendar day resets only on a new attack"), Num(Child(NeighbourState(Reload.Serialize()), TEXT("attacksToday")), *Other), 1.);
    TestTrue(TEXT("Final empty retreat succeeds"), Flag(Retreat(Reload), TEXT("ok")));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMInfernoNeighbourRecentAndInactive, "BackyardMMO.Inferno.Neighbours.RecentOpponentRetentionAndInactiveBoundary", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FBYMInfernoNeighbourRecentAndInactive::RunTest(const FString& Parameters)
{
    (void)Parameters; FSettingsGuard Guard; FBYMSimulation Sim; const FObject Seed = TwoOwners(*this);
    if (!Seed || !Load(*this, Sim, Seed)) return false;
    const FObject Rival = Entry(Map(Sim), TEXT("rival")); if (!Rival || !Do(Sim, TEXT("infernoMapInvade"), Request(Rival))) return false;
    if (!Flag(Retreat(Sim), TEXT("ok"))) return false;
    FObject Save = Sim.Serialize(); const double Last = Num(Child(NeighbourState(Save), TEXT("lastAttackAt")), *Other);
    TestEqual(TEXT("Equal-level attack owes no retaliation"), Num(Child(NeighbourState(Save, Other), TEXT("retaliations")), *Owner), 0.);
    SavedInferno(Save, Other)->SetNumberField(TEXT("earnedExperience"), BYMExperience::Threshold(39));
    FBYMSimulation Retained; if (!Load(*this, Retained, Save)) return false;
    Retained.Tick(Last + 14. * 86400., 0);
    TestTrue(TEXT("Any recent attack keeps a far-away level on the map, even with no retaliation owed"), Entry(Map(Retained), TEXT("rival")).IsValid());
    Retained.Tick(Last + 14. * 86400. + 1801., 0);
    TestFalse(TEXT("After the next refresh an expired recent opponent can drift out of range"), Entry(Map(Retained), TEXT("rival")).IsValid());
    TestEqual(TEXT("Unlinking keeps directed historical totals"), Num(Child(NeighbourState(Retained.Serialize()), TEXT("attacksTo")), *Other), 1.);

    FBYMSimulation Idle; if (!Load(*this, Idle, Seed)) return false; Map(Idle);
    const double Active = Num(NeighbourState(Idle.Serialize(), Other), TEXT("lastActiveAt"));
    Idle.Tick(Active + 30. * 86400., 0);
    TestTrue(TEXT("Exactly thirty days since last activity remains eligible"), Entry(Map(Idle), TEXT("rival")).IsValid());
    Idle.Tick(Active + 30. * 86400. + 1801., 0);
    TestFalse(TEXT("Passive economy and host autosave do not renew an inactive human"), Entry(Map(Idle), TEXT("rival")).IsValid());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMInfernoNeighbourMalformedHistory, "BackyardMMO.Inferno.Neighbours.StrictDirectedHistoryAndSymmetricLinkSave", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FBYMInfernoNeighbourMalformedHistory::RunTest(const FString& Parameters)
{
    (void)Parameters; FSettingsGuard Guard; FBYMSimulation Sim; const FObject Seed = TwoOwners(*this);
    if (!Seed || !Load(*this, Sim, Seed)) return false;
    const FObject Rival = Entry(Map(Sim), TEXT("rival")); if (!Rival || !Do(Sim, TEXT("infernoMapInvade"), Request(Rival))) return false;
    if (!Flag(Retreat(Sim), TEXT("ok"))) return false;
    const FObject Save = Sim.Serialize();
    for (const TCHAR* Field : {TEXT("attacksToday"), TEXT("lastAttackAt"), TEXT("linkedAt")})
    {
        FObject Bad = Clone(Save); Child(NeighbourState(Bad), Field)->SetStringField(Other, TEXT("bad"));
        FBYMSimulation Reject; FString Error;
        TestFalse(TEXT("Typed history and link timestamps reject malformed host saves"), Reject.Initialize(Bad, Error));
    }
    FObject Bad = Clone(Save); Child(NeighbourState(Bad), TEXT("attacksToday"))->SetNumberField(Other, 1.5);
    FBYMSimulation Fraction; FString Error;
    TestFalse(TEXT("Fractional attack counts are not accepted"), Fraction.Initialize(Bad, Error));
    Bad = Clone(Save); Child(NeighbourState(Bad), TEXT("linkedAt"))->SetNumberField(Other, Num(Child(NeighbourState(Bad), TEXT("linkedAt")), *Other) - 1.);
    FBYMSimulation Asymmetric;
    TestFalse(TEXT("A persisted pair has one symmetric creation time"), Asymmetric.Initialize(Bad, Error));
    return true;
}
}
#endif
