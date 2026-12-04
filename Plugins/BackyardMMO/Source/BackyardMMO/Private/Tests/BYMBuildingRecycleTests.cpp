#include "BYMSimulation.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "BYMTrapTestFixture.h"
#include "BYMChaosTestFixture.h"
#include "BYMChampionTestFixture.h"

namespace BYMBuildingRecycleTests
{
using namespace BYMTrapTests;
inline FObject RecycleInfo(const FObject& B) { return Child(B, TEXT("recycle")); }
inline FObject RecycleQuote(const FObject& B) { return Child(RecycleInfo(B), TEXT("quote")); }
inline FObject RecycleBuildingRequest(const FObject& B)
{
    FObject P = Obj(); P->SetStringField(TEXT("building"), String(B, TEXT("id")));
    const auto Q = RecycleQuote(B); P->SetObjectField(TEXT("expectedQuote"), Q ? Clone(Q) : Obj()); return P;
}
inline bool Recycle(FBYMSimulation& S, const FObject& B, const FString& Id = Owner)
{ return Accepted(S.Execute(Id, TEXT("recycleBuilding"), Encode(RecycleBuildingRequest(B)))); }
inline void Wallet(const FObject& Y, double Amount)
{ for (const TCHAR* K : {TEXT("twigs"), TEXT("pebbles"), TEXT("putty"), TEXT("goo")}) Child(Y, TEXT("resources"))->SetNumberField(K, Amount); }
inline void Added(const FObject& Y, const FObject& B)
{ FArray A = Array(Y, TEXT("buildings")); A.Add(MakeShared<FJsonValueObject>(B)); Y->SetArrayField(TEXT("buildings"), A); }

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMBuildingRecycleAuthorityTest, "BackyardMMO.BuildingRecycle.CumulativeRefundAuthorityTypedQuotesReplayAndProgress", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FBYMBuildingRecycleAuthorityTest::RunTest(const FString& Parameters)
{
    FSettingsGuard Guard; FObject Save = Homes(*this); if (!Save) return false;
    const FObject Y = Yard(Save, Owner), Flinger = TypeBuilding(Y, 5); Wallet(Y, 1000);
    Flinger->SetNumberField(TEXT("level"), 3); Flinger->SetNumberField(TEXT("targetLevel"), 3); Flinger->SetNumberField(TEXT("hp"), 16000);
    FBYMSimulation S; if (!Load(*this, S, Save)) return false;
    // Collect one genuinely ready mission so both ready and claimed state are
    // exercised across building removal and the normal host-save roundtrip.
    for (const auto& V : Array(Child(Child(OwnSnapshot(S), TEXT("home")), TEXT("missions")), TEXT("entries")))
    {
        const auto M = V->AsObject(); if (!Flag(M, TEXT("canClaim"))) continue;
        FObject Claim = Obj(); Claim->SetStringField(TEXT("id"), String(M, TEXT("id")));
        Claim->SetStringField(TEXT("token"), String(M, TEXT("token"))); Claim->SetBoolField(TEXT("acceptPartial"), true);
        if (!TestTrue(TEXT("A ready source mission can be claimed before recycling"), Accepted(S.Execute(Owner, TEXT("missionClaim"), Encode(Claim))))) return false;
        break;
    }
    const FObject Before = Yard(S.Serialize(), Owner), B = TypeBuilding(Own(S), 5), Q = RecycleQuote(B);
    if (!TestTrue(TEXT("A healthy completed Flinger can be recycled"), Flag(RecycleInfo(B), TEXT("canRecycle")))) return false;
    // Source costs: (1000 + 20000 + 64300)/2 and (500 + 10000 + 32150)/2.
    TestEqual(TEXT("Refund accumulates all three attained source levels"), Number(Child(Q, TEXT("nominalRefund")), TEXT("twigs")), 42650.);
    TestEqual(TEXT("Independent source Putty costs are accumulated"), Number(Child(Q, TEXT("refund")), TEXT("putty")), 21325.);
    const FString Request = Encode(RecycleBuildingRequest(B));
    TestFalse(TEXT("A different owner cannot recycle this building"), Accepted(S.Execute(Other, TEXT("recycleBuilding"), Request)));
    for (int32 Kind = 0; Kind < 7; ++Kind)
    {
        const auto Bad = RecycleBuildingRequest(B), Expected = Child(Bad, TEXT("expectedQuote"));
        if (Kind == 0) Child(Expected, TEXT("refund"))->SetNumberField(TEXT("twigs"), 42651);
        if (Kind == 1) Expected->SetStringField(TEXT("level"), TEXT("3"));
        if (Kind == 2) Expected->SetNumberField(TEXT("building"), 0);
        if (Kind == 3) Expected->RemoveField(TEXT("garrisonLost"));
        if (Kind == 4) Expected->SetNumberField(TEXT("unexpected"), 1);
        if (Kind == 5) Child(Expected, TEXT("refund"))->SetNumberField(TEXT("shiny"), 1000);
        if (Kind == 6) Expected->SetBoolField(TEXT("queueLost"), false);
        TestFalse(TEXT("Forged, mistyped, omitted and surplus quote fields reject atomically"), Accepted(S.Execute(Owner, TEXT("recycleBuilding"), Encode(Bad))));
    }
    TestEqual(TEXT("Rejected attempts leave the building and wallet unchanged"), CountType(Own(S), 5), 1);
    if (!TestTrue(TEXT("The exact current host quote is accepted once"), Accepted(S.Execute(Owner, TEXT("recycleBuilding"), Request)))) return false;
    const auto After = Yard(S.Serialize(), Owner);
    TestEqual(TEXT("Removal immediately frees the building slot"), CountType(Own(S), 5), 0);
    for (const TCHAR* K : {TEXT("twigs"), TEXT("pebbles"), TEXT("putty"), TEXT("goo")})
        TestEqual(TEXT("Only the host-confirmed refund reaches the wallet"), Number(Child(After, TEXT("resources")), K), Number(Child(Before, TEXT("resources")), K) + Number(Child(Q, TEXT("refund")), K));
    TestEqual(TEXT("Recycling grants no earned experience"), Number(After, TEXT("earnedExperience")), Number(Before, TEXT("earnedExperience")));
    TestEqual(TEXT("Historical base value does not fall or grant XP again"), Number(After, TEXT("baseValue")), Number(Before, TEXT("baseValue")));
    TestEqual(TEXT("Recycling never refunds spent Shiny"), Number(Child(After, TEXT("economy")), TEXT("shiny")), Number(Child(Before, TEXT("economy")), TEXT("shiny")));
    FBYMSimulation Reload; if (!Load(*this, Reload, S.Serialize())) return false;
    const auto Reloaded = Yard(Reload.Serialize(), Owner);
    for (const TCHAR* Map : {TEXT("states"), TEXT("stats"), TEXT("grants")})
        for (const auto& Pair : Child(Child(Before, TEXT("missions")), Map)->Values)
            TestEqual(TEXT("Latched mission readiness, claims and historical stats survive removal/reload"), Number(Child(Child(Reloaded, TEXT("missions")), Map), *Pair.Key), Number(Child(Child(Before, TEXT("missions")), Map), *Pair.Key));
    TestEqual(TEXT("The removed building remains absent after reload"), CountType(Own(Reload), 5), 0);
    TestFalse(TEXT("Immediate replay cannot grant another refund"), Accepted(S.Execute(Owner, TEXT("recycleBuilding"), Request)));
    TestFalse(TEXT("Replay after save reload cannot grant another refund"), Accepted(Reload.Execute(Owner, TEXT("recycleBuilding"), Request)));
    const auto Rival = Child(Decode(Reload.Snapshot(Other, Owner)), TEXT("yard"));
    for (const auto& V : Array(Rival, TEXT("buildings"))) TestFalse(TEXT("Private recycling quotes are absent from rival snapshots"), V->AsObject()->HasField(TEXT("recycle")));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMBuildingRecycleStorageTest, "BackyardMMO.BuildingRecycle.SiloUsesPreRemovalCapacityAndPreservesOvercapWallet", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FBYMBuildingRecycleStorageTest::RunTest(const FString& Parameters)
{
    FSettingsGuard Guard; Guard.S->ResourceStorageFloor = 10000; FObject Save = Homes(*this); if (!Save) return false;
    const auto Y = Yard(Save, Owner), Silo = TypeBuilding(Y, 6), R = Child(Y, TEXT("resources"));
    Silo->SetNumberField(TEXT("level"), 2); Silo->SetNumberField(TEXT("targetLevel"), 2); Silo->SetNumberField(TEXT("hp"), 1400);
    Wallet(Y, 0); R->SetNumberField(TEXT("twigs"), 24990); R->SetNumberField(TEXT("pebbles"), 30000);
    FBYMSimulation S; if (!Load(*this, S, Save)) return false;
    const auto B = TypeBuilding(Own(S), 6), Q = RecycleQuote(B);
    TestEqual(TEXT("Odd cumulative source cost is halved once and rounded down"), Number(Child(Q, TEXT("nominalRefund")), TEXT("pebbles")), 2782.);
    TestEqual(TEXT("Refund quotes space in the old 25000-capacity silo"), Number(Child(Q, TEXT("refund")), TEXT("twigs")), 10.);
    TestEqual(TEXT("An already over-capacity resource quotes zero"), Number(Child(Q, TEXT("refund")), TEXT("pebbles")), 0.);
    TestEqual(TEXT("Confirmation reports smaller post-removal storage"), Number(Q, TEXT("storageAfter")), 10000.);
    if (!TestTrue(TEXT("Owner can explicitly accept capped silo recycling"), Recycle(S, B))) return false;
    TestEqual(TEXT("Existing Twigs plus accepted refund are not clamped down"), Number(Child(Own(S), TEXT("resources")), TEXT("twigs")), 25000.);
    TestEqual(TEXT("Pre-existing over-capacity Pebbles are never reduced"), Number(Child(Own(S), TEXT("resources")), TEXT("pebbles")), 30000.);
    TestEqual(TEXT("Removed silo capacity disappears immediately"), Number(Own(S), TEXT("storageCapacity")), 10000.);
    FBYMSimulation Reload; if (!Load(*this, Reload, S.Serialize())) return false;
    TestEqual(TEXT("Over-capacity balance survives normal host reload"), Number(Child(Own(Reload), TEXT("resources")), TEXT("pebbles")), 30000.);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMBuildingRecycleLockerTest, "BackyardMMO.BuildingRecycle.LockerUnlockCancellationExactRefundAndStaleIdentity", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FBYMBuildingRecycleLockerTest::RunTest(const FString& Parameters)
{
    FSettingsGuard Guard; FObject Save = Homes(*this); FBYMSimulation S; if (!Save || !Load(*this, S, Save)) return false;
    if (!TestTrue(TEXT("Source Bolt unlock starts in the actual Locker"), Accepted(S.Execute(Owner, TEXT("unlock"), TEXT("{\"type\":\"C3\"}"))))) return false;
    const auto B = TypeBuilding(Own(S), 8), Q = RecycleQuote(B); const FString Stale = Encode(RecycleBuildingRequest(B));
    TestEqual(TEXT("Locker quote identifies the unlock it will cancel"), String(Q, TEXT("unlockType")), FString(TEXT("C3")));
    TestEqual(TEXT("Locker quotes the full paid unlock cost separately"), Number(Child(Q, TEXT("unlockRefund")), TEXT("putty")), 16000.);
    if (!TestTrue(TEXT("Normal separate unlock cancellation still works"), Accepted(S.Execute(Owner, TEXT("cancelUnlock"), TEXT("{\"type\":\"C3\"}"))))) return false;
    if (!TestTrue(TEXT("The same species may start a new paid unlock"), Accepted(S.Execute(Owner, TEXT("unlock"), TEXT("{\"type\":\"C3\"}"))))) return false;
    TestFalse(TEXT("A matching species/price with a different job invalidates old consent"), Accepted(S.Execute(Owner, TEXT("recycleBuilding"), Stale)));
    Save = S.Serialize(); const double Cap = Number(Own(S), TEXT("storageCapacity"));
    Child(Yard(Save, Owner), TEXT("resources"))->SetNumberField(TEXT("putty"), Cap - 7);
    FBYMSimulation Capped; if (!Load(*this, Capped, Save)) return false;
    const auto Current = TypeBuilding(Own(Capped), 8), CurrentQuote = RecycleQuote(Current);
    TestEqual(TEXT("Full unlock refund obeys actual remaining Putty capacity"), Number(Child(CurrentQuote, TEXT("unlockRefund")), TEXT("putty")), 7.);
    if (!TestTrue(TEXT("Confirmed Locker removal cancels its specific unlock atomically"), Recycle(Capped, Current))) return false;
    TestTrue(TEXT("The removed Locker cannot leave an orphan unlock"), String(Child(Yard(Capped.Serialize(), Owner), TEXT("monsterUnlock")), TEXT("type")).IsEmpty());
    TestEqual(TEXT("Cancellation never unlocks the unfinished species"), Number(Child(Yard(Capped.Serialize(), Owner), TEXT("monsterLevels")), TEXT("C3")), 0.);
    TestEqual(TEXT("Previously unlocked Pokey is retained"), Number(Child(Yard(Capped.Serialize(), Owner), TEXT("monsterLevels")), TEXT("C1")), 1.);
    FBYMSimulation Reload; return Load(*this, Reload, Capped.Serialize());
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMBuildingRecycleStateGateTest, "BackyardMMO.BuildingRecycle.DamageWorkResearchBattleAndUnsupportedGuards", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FBYMBuildingRecycleStateGateTest::RunTest(const FString& Parameters)
{
    FSettingsGuard Guard; FObject Base = Homes(*this); if (!Base) return false;
    for (int32 Case = 0; Case < 4; ++Case)
    {
        FObject Save = Clone(Base), Y = Yard(Save, Owner), B = TypeBuilding(Y, 5);
        if (Case == 0) B->SetNumberField(TEXT("hp"), 3999);
        if (Case == 1) { B->SetNumberField(TEXT("hp"), 3999); B->SetBoolField(TEXT("repairing"), true); }
        if (Case >= 2)
        {
            B->SetNumberField(TEXT("level"), Case == 2 ? 0 : 1); B->SetNumberField(TEXT("targetLevel"), Case == 2 ? 1 : 2);
            B->SetNumberField(TEXT("workRemaining"), 1000); B->SetStringField(TEXT("jobId"), TEXT("paid-building-job")); Y->RemoveField(TEXT("workerState"));
        }
        FBYMSimulation S; if (!Load(*this, S, Save)) return false; const auto Current = TypeBuilding(Own(S), 5);
        TestFalse(TEXT("Damage, repair, construction and upgrade suppress completed recycling"), Flag(RecycleInfo(Current), TEXT("canRecycle")));
        TestFalse(TEXT("The same restriction is enforced by the host"), Recycle(S, Current));
    }
    Added(Yard(Base, Owner), Building(TEXT("recycle-academy"), 26, 1, 1, 6000));
    Added(Yard(Base, Owner), Building(TEXT("recycle-map"), 11, 12, 1, 5000));
    FBYMSimulation Research; if (!Load(*this, Research, Base)) return false;
    if (!TestTrue(TEXT("Actual Academy starts its paid monster research"), Accepted(Research.Execute(Owner, TEXT("research"), TEXT("{\"type\":\"C1\"}"))))) return false;
    TestFalse(TEXT("Researching Academy refuses removal"), Recycle(Research, TypeBuilding(Own(Research), 26)));
    TestFalse(TEXT("Town Hall is never removable"), Recycle(Research, TypeBuilding(Own(Research), 14)));
    TestFalse(TEXT("Map Room cannot bypass its unported departure migration"), Recycle(Research, TypeBuilding(Own(Research), 11)));
    FObject CombatSave = CombatBase(*this); FBYMSimulation Combat; if (!CombatSave || !Load(*this, Combat, CombatSave)) return false;
    const FString Old = Encode(RecycleBuildingRequest(TypeBuilding(Own(Combat), 5)));
    if (!TestTrue(TEXT("A real invasion starts"), Accepted(Combat.Execute(Owner, TEXT("invade"), TEXT("{\"target\":\"lab-defender\"}"))))) return false;
    TestFalse(TEXT("Attacker cannot recycle its Flinger during an invasion"), Accepted(Combat.Execute(Owner, TEXT("recycleBuilding"), Old)));
    const auto EnemyCollector = TypeBuilding(Own(Combat, Other), 1);
    TestFalse(TEXT("An invaded defender cannot recycle away a target"), Recycle(Combat, EnemyCollector, Other));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMBuildingRecycleProducingCollectorTest, "BackyardMMO.BuildingRecycle.ProducingCollectorBoundedLossConsentSurvivesElapsedTime", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FBYMBuildingRecycleProducingCollectorTest::RunTest(const FString& Parameters)
{
    FSettingsGuard Guard; Guard.S->ResourceProductionMultiplier = 1;
    FObject Save = Homes(*this); if (!Save) return false;
    const auto Y = Yard(Save, Owner), Producer = TypeBuilding(Y, 1);
    Producer->SetNumberField(TEXT("stored"), 10); Producer->SetNumberField(TEXT("productionRemaining"), .25);
    const double Epoch = Number(Y, TEXT("lastEconomy")) + 100.; Y->SetNumberField(TEXT("lastEconomy"), Epoch);
    FBYMSimulation S; if (!Load(*this, S, Save)) return false; S.Tick(Epoch, 0.f);
    const auto B = TypeBuilding(Own(S), 1), Q = RecycleQuote(B); const FString Request = Encode(RecycleBuildingRequest(B));
    TestEqual(TEXT("Native confirmation binds the source producer capacity"), Number(Q, TEXT("storedLossLimit")), 720.);
    TestFalse(TEXT("Exact quote excludes the ticking observed storage amount"), Q->HasField(TEXT("storedLost")));
    TestEqual(TEXT("Current uncollected resources remain visible outside the quote"), Number(RecycleInfo(B), TEXT("storedLost")), 10.);
    const auto Bad = RecycleBuildingRequest(B); Child(Bad, TEXT("expectedQuote"))->SetNumberField(TEXT("storedLossLimit"), 721);
    TestFalse(TEXT("A forged maximum loss cannot override source capacity"), Accepted(S.Execute(Owner, TEXT("recycleBuilding"), Encode(Bad))));
    S.Tick(Epoch + 2., 0.f);
    const auto Updated = TypeBuilding(Own(S), 1);
    TestTrue(TEXT("Real source production completed while the confirmation was open"), Number(RecycleInfo(Updated), TEXT("storedLost")) > 10.);
    const double WalletBefore = Number(Child(Own(S), TEXT("resources")), TEXT("twigs"));
    if (!TestTrue(TEXT("Explicit bounded-loss consent remains usable after production changes"), Accepted(S.Execute(Owner, TEXT("recycleBuilding"), Request)))) return false;
    TestEqual(TEXT("Producer removal does not silently auto-collect or refund discarded output"), Number(Child(Own(S), TEXT("resources")), TEXT("twigs")), WalletBefore);
    FBYMSimulation Reload; return Load(*this, Reload, S.Serialize());
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMBuildingRecycleChaosTest, "BackyardMMO.BuildingRecycle.InfernoWalletAndChaosProductionResearchStockGuards", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FBYMBuildingRecycleChaosTest::RunTest(const FString& Parameters)
{
    BYMChaosTests::FSettingsGuard Guard; FObject Save = BYMChaosTests::Fixture(*this, 1); if (!Save) return false;
    Wallet(BYMChaosTests::SavedInferno(Save), 0);
    FBYMSimulation S; if (!BYMChaosTests::Load(*this, S, Save)) return false;
    const auto HomeView = Child(BYMChaosTests::Snapshot(S), TEXT("yard")), B = TypeBuilding(HomeView, 133), Q = RecycleQuote(B);
    const double SurfaceBefore = Number(Child(BYMChaosTests::SavedYard(S.Serialize()), TEXT("resources")), TEXT("twigs"));
    TestEqual(TEXT("Surface Chaos refunds belong to the Inferno wallet"), String(Q, TEXT("resourceDomain")), FString(TEXT("inferno")));
    TestEqual(TEXT("Chaos Factory original half-cost is 750000 Bones"), Number(Child(Q, TEXT("refund")), TEXT("twigs")), 750000.);
    if (!TestTrue(TEXT("Idle Chaos Factory accepts owner-confirmed recycling"), Recycle(S, B, BYMChaosTests::Owner))) return false;
    TestEqual(TEXT("Surface wallet is not accidentally credited with Bones"), Number(Child(BYMChaosTests::SavedYard(S.Serialize()), TEXT("resources")), TEXT("twigs")), SurfaceBefore);
    TestEqual(TEXT("Native Inferno wallet receives Bones once"), Number(Child(BYMChaosTests::SavedInferno(S.Serialize()), TEXT("resources")), TEXT("twigs")), 750000.);
    FBYMSimulation Reload; if (!BYMChaosTests::Load(*this, Reload, S.Serialize())) return false;
    Save = BYMChaosTests::Fixture(*this, 1); FBYMSimulation Active; if (!Save || !BYMChaosTests::Load(*this, Active, Save)) return false;
    if (!TestTrue(TEXT("Real Chaos research begins"), BYMChaosTests::Do(Active, TEXT("chaosResearch"), BYMChaosTests::StartRequest(Active)))) return false;
    TestFalse(TEXT("Chaos Lab refuses removal during active research"), Recycle(Active, TypeBuilding(Child(BYMChaosTests::Snapshot(Active), TEXT("yard")), 134), BYMChaosTests::Owner));
    if (!TestTrue(TEXT("Real Chaos research can finish through its quoted command"), BYMChaosTests::Do(Active, TEXT("chaosFinish"), BYMChaosTests::JobRequest(Active)))) return false;
    if (!TestTrue(TEXT("Real Chaos production begins"), BYMChaosTests::Do(Active, TEXT("chaosProduce"), BYMChaosTests::StartRequest(Active, TEXT("decoy"), false)))) return false;
    TestFalse(TEXT("Factory refuses removal while producing"), Recycle(Active, TypeBuilding(Child(BYMChaosTests::Snapshot(Active), TEXT("yard")), 133), BYMChaosTests::Owner));
    if (!TestTrue(TEXT("Real Chaos production completes"), BYMChaosTests::Do(Active, TEXT("chaosFinish"), BYMChaosTests::JobRequest(Active, false)))) return false;
    TestFalse(TEXT("Factory refuses removal while holding the completed weapon"), Recycle(Active, TypeBuilding(Child(BYMChaosTests::Snapshot(Active), TEXT("yard")), 133), BYMChaosTests::Owner));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMBuildingRecycleChampionTest, "BackyardMMO.BuildingRecycle.ChampionCageAndFrozenChamberCannotOrphanChampions", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FBYMBuildingRecycleChampionTest::RunTest(const FString& Parameters)
{
    BYMChampionTests::FSettingsGuard Guard; FObject Save = BYMChampionTests::RaisedSave(*this); FBYMSimulation S;
    if (!Save || !BYMChampionTests::Load(*this, S, Save)) return false;
    TestFalse(TEXT("A Cage containing its active champion cannot be recycled"), Recycle(S, TypeBuilding(BYMChampionTests::Own(S), 114)));
    if (!BYMChampionTests::Do(*this, S, BYMChampionTests::Action(S, TEXT("freeze")), TEXT("Freeze active champion using the original action"))) return false;
    TestFalse(TEXT("A Chamber with a frozen champion cannot be recycled"), Recycle(S, TypeBuilding(BYMChampionTests::Own(S), 119)));
    TestTrue(TEXT("The now-empty Cage can be recycled without deleting frozen champions"), Recycle(S, TypeBuilding(BYMChampionTests::Own(S), 114)));
    FBYMSimulation Reload; if (!BYMChampionTests::Load(*this, Reload, S.Serialize())) return false;
    TestTrue(TEXT("The frozen champion survives Cage recycling and reload"), BYMChampionTests::Frozen(Reload).IsValid());
    return true;
}
}
#endif
