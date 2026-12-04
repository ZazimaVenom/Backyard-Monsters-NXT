#include "BYMSimulation.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "BYMInfernoMapTestFixture.h"

namespace BYMInfernoMissionTests
{
using namespace BYMInfernoMapTests;
FObject MissionHome(const FBYMSimulation& Sim)
{ return Child(Snapshot(Sim, Owner, Realm()), TEXT("home")); }
FObject Mission(const FBYMSimulation& Sim, const FString& Identity)
{
    for (const auto& Entry : Array(Child(MissionHome(Sim), TEXT("missions")), TEXT("entries")))
        if (Str(Entry->AsObject(), TEXT("id")) == Identity) return Entry->AsObject();
    return nullptr;
}
FObject ClaimRequest(const FBYMSimulation& Sim, const FString& Identity, bool bPartial = false)
{
    FObject P = Obj(); P->SetStringField(TEXT("yard"), Realm()); P->SetStringField(TEXT("id"), Identity);
    P->SetStringField(TEXT("token"), Str(Mission(Sim, Identity), TEXT("token"))); P->SetBoolField(TEXT("acceptPartial"), bPartial); return P;
}
bool Claim(FBYMSimulation& Sim, const FString& Identity, bool bPartial = false)
{ return Do(Sim, TEXT("missionClaim"), ClaimRequest(Sim, Identity, bPartial)); }
double State(const FBYMSimulation& Sim, const TCHAR* Identity)
{ return Num(Child(Child(SavedInferno(Sim.Serialize()), TEXT("missions")), TEXT("states")), Identity); }
double Stat(const FBYMSimulation& Sim, const TCHAR* Identity)
{ return Num(Child(Child(SavedInferno(Sim.Serialize()), TEXT("missions")), TEXT("stats")), Identity); }
void Hall(const FObject& Save, int32 Level)
{
    const int32 HP[] = {4000,8800,20000,42000,94000,200000};
    const FObject B = Building(SavedInferno(Save), 14); B->SetNumberField(TEXT("level"), Level);
    B->SetNumberField(TEXT("targetLevel"), Level); B->SetNumberField(TEXT("hp"), HP[Level - 1]);
}
FObject AddBuilding(const FObject& Save, int32 Type, int32 Level, double HP, int32 X, int32 Y)
{
    FObject Mine = SavedInferno(Save), B = MakeBuilding(Building(Mine, 128), FString::Printf(TEXT("mission-inferno-%d"), Type), Type, Level, HP, X, Y);
    FArray Buildings = Array(Mine, TEXT("buildings")); Buildings.Add(MakeShared<FJsonValueObject>(B)); Mine->SetArrayField(TEXT("buildings"), Buildings); return B;
}
bool ClaimHalls(FAutomationTestBase& Test, FBYMSimulation& Sim)
{ return Test.TestTrue(TEXT("Claim Under Hall 2"), Claim(Sim, TEXT("IC13"))) && Test.TestTrue(TEXT("Claim Under Hall 3"), Claim(Sim, TEXT("IC14"))); }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMInfernoMissionDomains, "BackyardMonstersNXT.InfernoMissions.MigrationDomainVisibilityAndAuthority", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FBYMInfernoMissionDomains::RunTest(const FString& Parameters)
{
    using namespace BYMInfernoMissionTests; (void)Parameters; FSettingsGuard Guard;
    FObject Save = TwoOwners(*this); if (!Save) return false; FBYMSimulation Sim; if (!Load(*this, Sim, Save)) return false;
    const FObject Missions = Child(MissionHome(Sim), TEXT("missions"));
    TestEqual(TEXT("Private Inferno mission domain"), Str(Missions, TEXT("resourceDomain")), FString(TEXT("inferno")));
    TestEqual(TEXT("Private mission yard is authenticated secondary"), Str(Missions, TEXT("yardId")), Realm());
    TestEqual(TEXT("Existing completed Compound qualifies"), Num(Mission(Sim, TEXT("ICR3")), TEXT("state")), 1.);
    TestFalse(TEXT("Surface mission cannot appear in Inferno"), Mission(Sim, TEXT("CR3")).IsValid());
    TestEqual(TEXT("No invented collector history"), Stat(Sim, TEXT("singleclickbank")), 0.);
    TestFalse(TEXT("Absent original IS1 is not invented"), Mission(Sim, TEXT("IS1")).IsValid());
    TestFalse(TEXT("Broken source IS2 chain is not exposed"), Mission(Sim, TEXT("IS2")).IsValid());
    FObject P = ClaimRequest(Sim, TEXT("ICR3"));
    P->RemoveField(TEXT("yard")); TestFalse(TEXT("Missing Inferno context cannot claim through surface account"), Do(Sim, TEXT("missionClaim"), P));
    P = ClaimRequest(Sim, TEXT("ICR3")); P->SetStringField(TEXT("yard"), Realm(Other));
    TestFalse(TEXT("Other owner's Inferno identity cannot claim"), Do(Sim, TEXT("missionClaim"), P));
    TestFalse(TEXT("Synthetic yard never authenticates directly"), Accepted(Sim.Execute(Realm(), TEXT("missionClaim"), Encode(ClaimRequest(Sim, TEXT("ICR3"))))));
    TestFalse(TEXT("Secondary states never leak in public own yard"), Child(Snapshot(Sim, Owner, Realm()), TEXT("yard"))->HasField(TEXT("missions")));
    TestEqual(TEXT("Surface Compound mission remains a surface claim"), Num(Child(Child(SavedYard(Sim.Serialize()), TEXT("missions")), TEXT("states")), TEXT("CR3")), 1.);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMInfernoMissionResourceReward, "BackyardMonstersNXT.InfernoMissions.WalletXPOverCapacityReplayAndReload", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FBYMInfernoMissionResourceReward::RunTest(const FString& Parameters)
{
    using namespace BYMInfernoMissionTests; (void)Parameters; FSettingsGuard Guard;
    FObject Save = TwoOwners(*this); if (!Save) return false; FBYMSimulation Seed; if (!Load(*this, Seed, Save)) return false;
    Save = Seed.Serialize(); const double Capacity = Num(SavedInferno(Save), TEXT("storageCapacity"));
    for (const TCHAR* K : CanonicalResources) Child(SavedInferno(Save), TEXT("resources"))->SetNumberField(K, Capacity);
    FBYMSimulation Sim; if (!Load(*this, Sim, Save)) return false;
    const FString MainWallet = Encode(Child(SavedYard(Sim.Serialize()), TEXT("resources")));
    const double MainXP = Num(SavedYard(Sim.Serialize()), TEXT("earnedExperience")), InfernoXP = Num(SavedInferno(Sim.Serialize()), TEXT("earnedExperience"));
    FObject P = ClaimRequest(Sim, TEXT("ICR3"));
    TestTrue(TEXT("Claim full original Inferno reward over capacity"), Do(Sim, TEXT("missionClaim"), P));
    for (const TCHAR* K : CanonicalResources) TestEqual(TEXT("Full two thousand Inferno resource credit"), Num(Child(MissionHome(Sim), TEXT("resources")), K), Capacity + 2000.);
    TestEqual(TEXT("Source nominal resource XP goes to Inferno"), Num(SavedInferno(Sim.Serialize()), TEXT("earnedExperience")), InfernoXP + 160.);
    TestEqual(TEXT("Surface resources unchanged by Inferno rewards"), Encode(Child(SavedYard(Sim.Serialize()), TEXT("resources"))), MainWallet);
    TestEqual(TEXT("Surface action XP unchanged"), Num(SavedYard(Sim.Serialize()), TEXT("earnedExperience")), MainXP);
    TestFalse(TEXT("Repeated request cannot duplicate resources"), Do(Sim, TEXT("missionClaim"), P));
    FBYMSimulation Reloaded; if (!Load(*this, Reloaded, Sim.Serialize())) return false;
    TestEqual(TEXT("Claimed Inferno mission survives reload"), State(Reloaded, TEXT("ICR3")), 2.);
    TestFalse(TEXT("Replay still fails after reload"), Do(Reloaded, TEXT("missionClaim"), P));
    Save = Reloaded.Serialize(); Hall(Save, 2); Child(SavedInferno(Save), TEXT("resources"))->SetNumberField(TEXT("twigs"), 1000000000);
    FBYMSimulation Bounded; if (!Load(*this, Bounded, Save)) return false;
    TestFalse(TEXT("Hard numerical bound rejects whole reward"), Claim(Bounded, TEXT("IC13")));
    TestEqual(TEXT("Rejected claim stays ready"), State(Bounded, TEXT("IC13")), 1.);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMInfernoMissionUnlock, "BackyardMonstersNXT.InfernoMissions.ClaimedPrerequisiteAndCompletedStrongboxUnlock", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FBYMInfernoMissionUnlock::RunTest(const FString& Parameters)
{
    using namespace BYMInfernoMissionTests; (void)Parameters; FSettingsGuard Guard;
    FObject Save = TwoOwners(*this); if (!Save) return false; Hall(Save, 2); AddBuilding(Save, 8, 1, 4000, 60, 8);
    FBYMSimulation Sim; if (!Load(*this, Sim, Save)) return false;
    TestEqual(TEXT("Strongbox completion is latched while hidden"), State(Sim, TEXT("ICR1")), 1.);
    TestFalse(TEXT("Strongbox hidden until Under Hall prerequisite collected"), Mission(Sim, TEXT("ICR1")).IsValid());
    TestFalse(TEXT("Hidden completed mission cannot be claimed"), Claim(Sim, TEXT("ICR1")));
    TestTrue(TEXT("Collect exact original Under Hall prerequisite"), Claim(Sim, TEXT("IC13")));
    TestTrue(TEXT("Now collect the existing Strongbox"), Claim(Sim, TEXT("ICR1")));
    FObject P = Obj(); P->SetStringField(TEXT("yard"), Realm()); P->SetStringField(TEXT("type"), TEXT("IC2"));
    TestTrue(TEXT("Buy real Strongbox Zagnoid unlock"), Do(Sim, TEXT("unlock"), P));
    TestEqual(TEXT("Purchased unlock is not completed mission"), State(Sim, TEXT("IUC2")), 0.);
    const double Now = Num(Snapshot(Sim), TEXT("now")); Sim.Tick(Now + 14401., 0.f);
    TestEqual(TEXT("Completed original unlock latches IUC2"), State(Sim, TEXT("IUC2")), 1.);
    TestEqual(TEXT("Original ten Zagnoid nominal reward"), Num(Mission(Sim, TEXT("IUC2")), TEXT("nominalMonsters")), 10.);
    TestTrue(TEXT("Housing-limited Zagnoid claim requires confirmation"), Flag(Mission(Sim, TEXT("IUC2")), TEXT("requiresPartial")));
    TestTrue(TEXT("Confirmed original unlock reward commits"), Claim(Sim, TEXT("IUC2"), true));
    TestTrue(TEXT("Next original unlock mission becomes visible"), Mission(Sim, TEXT("IUC3")).IsValid());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMInfernoMissionOddity, "BackyardMonstersNXT.InfernoMissions.OriginalIC5ConditionIC4GiftAndLockedStockProof", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FBYMInfernoMissionOddity::RunTest(const FString& Parameters)
{
    using namespace BYMInfernoMissionTests; (void)Parameters; FSettingsGuard Guard;
    FObject Save = TwoOwners(*this); if (!Save) return false; Hall(Save, 3);
    Child(SavedInferno(Save), TEXT("monsterLevels"))->SetNumberField(TEXT("IC5"), 1);
    FBYMSimulation Sim; if (!Load(*this, Sim, Save) || !ClaimHalls(*this, Sim)) return false;
    TestEqual(TEXT("Source IUC5 requires IC5 while rewarding IC4"), Str(Mission(Sim, TEXT("IUC5")), TEXT("monsterType")), FString(TEXT("IC4")));
    TestEqual(TEXT("Original two Valgos gift"), Num(Mission(Sim, TEXT("IUC5")), TEXT("acceptedMonsters")), 2.);
    const double XP = Num(SavedInferno(Sim.Serialize()), TEXT("earnedExperience"));
    TestTrue(TEXT("Claim source oddity without rewriting rule"), Claim(Sim, TEXT("IUC5")));
    TestEqual(TEXT("Valgos gift stock belongs to Inferno army"), Num(Child(SavedInferno(Sim.Serialize()), TEXT("army")), TEXT("IC4")), 2.);
    TestEqual(TEXT("Current level-one Magma nominal value determines XP"), Num(SavedInferno(Sim.Serialize()), TEXT("earnedExperience")), XP + 1240.);
    TestEqual(TEXT("Gift does not unlock Strongbox species"), Num(Child(SavedInferno(Sim.Serialize()), TEXT("monsterLevels")), TEXT("IC4")), 0.);
    FObject P = Obj(); P->SetStringField(TEXT("yard"), Realm()); P->SetStringField(TEXT("type"), TEXT("IC4")); P->SetNumberField(TEXT("count"), 1);
    TestFalse(TEXT("Gift cannot train further locked species"), Do(Sim, TEXT("train"), P));
    FBYMSimulation Reloaded; if (!Load(*this, Reloaded, Sim.Serialize())) return false;
    TestEqual(TEXT("Accepted locked stock proof survives reload"), Num(Child(SavedInferno(Reloaded.Serialize()), TEXT("army")), TEXT("IC4")), 2.);
    Save = Reloaded.Serialize(); Child(SavedInferno(Save), TEXT("army"))->SetNumberField(TEXT("IC4"), 3); FBYMSimulation Forged; FString Error;
    TestFalse(TEXT("Locked stock exceeding actual accepted gift rejected"), Forged.Initialize(Save, Error));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMInfernoMissionPartial, "BackyardMonstersNXT.InfernoMissions.PartialClaimExactLossStaleConsentAndNominalXP", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FBYMInfernoMissionPartial::RunTest(const FString& Parameters)
{
    using namespace BYMInfernoMissionTests; (void)Parameters; FSettingsGuard Guard;
    FObject Save = TwoOwners(*this); if (!Save) return false; Hall(Save, 4);
    FBYMSimulation Sim; if (!Load(*this, Sim, Save) || !ClaimHalls(*this, Sim)) return false;
    TestEqual(TEXT("Compound200 minus five Spurtz75 fits four Valgos"), Num(Mission(Sim, TEXT("IC15")), TEXT("acceptedMonsters")), 4.);
    TestEqual(TEXT("Original reward loses sixteen on partial claim"), Num(Mission(Sim, TEXT("IC15")), TEXT("lostMonsters")), 16.);
    TestFalse(TEXT("Normal claim cannot discard the remainder"), Claim(Sim, TEXT("IC15")));
    const FObject Stale = ClaimRequest(Sim, TEXT("IC15"), true); Save = Sim.Serialize(); Child(SavedInferno(Save), TEXT("army"))->SetNumberField(TEXT("IC1"), 6);
    FBYMSimulation Changed; if (!Load(*this, Changed, Save)) return false;
    TestFalse(TEXT("Housing change invalidates accepted loss quote"), Do(Changed, TEXT("missionClaim"), Stale));
    TestEqual(TEXT("Fresh quote fits only three"), Num(Mission(Changed, TEXT("IC15")), TEXT("acceptedMonsters")), 3.);
    const double XP = Num(SavedInferno(Changed.Serialize()), TEXT("earnedExperience"));
    TestTrue(TEXT("Explicit current partial consent succeeds"), Claim(Changed, TEXT("IC15"), true));
    TestEqual(TEXT("XP values all twenty nominal original creatures"), Num(SavedInferno(Changed.Serialize()), TEXT("earnedExperience")), XP + 12400.);
    TestEqual(TEXT("Only accepted creatures are credited"), Num(Child(SavedInferno(Changed.Serialize()), TEXT("army")), TEXT("IC4")), 3.);
    FBYMSimulation Reloaded; if (!Load(*this, Reloaded, Changed.Serialize())) return false;
    TestEqual(TEXT("Partial loss is final across reload"), State(Reloaded, TEXT("IC15")), 2.);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMInfernoMissionBank, "BackyardMonstersNXT.InfernoMissions.CollectorAttemptNotWalletAcceptanceOrCollectAllSum", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FBYMInfernoMissionBank::RunTest(const FString& Parameters)
{
    using namespace BYMInfernoMissionTests; (void)Parameters; FSettingsGuard Guard;
    FObject Save = TwoOwners(*this); if (!Save) return false;
    AddBuilding(Save, 1, 2, 950, 60, 20)->SetNumberField(TEXT("stored"), 1500);
    Child(SavedInferno(Save), TEXT("resources"))->SetNumberField(TEXT("twigs"), 500000000);
    FBYMSimulation Sim; if (!Load(*this, Sim, Save)) return false;
    FObject P = Obj(); P->SetStringField(TEXT("yard"), Realm()); P->SetStringField(TEXT("building"), TEXT("mission-inferno-1"));
    TestTrue(TEXT("Collect Inferno collector with full wallet"), Do(Sim, TEXT("collect"), P));
    TestEqual(TEXT("Original single attempt records fifteen hundred"), Stat(Sim, TEXT("singleclickbank")), 1500.);
    TestEqual(TEXT("IBK1 completed independently in Inferno"), State(Sim, TEXT("IBK1")), 1.);
    TestEqual(TEXT("Inferno bank cannot advance surface bank record"), Num(Child(Child(SavedYard(Sim.Serialize()), TEXT("missions")), TEXT("stats")), TEXT("singleclickbank")), 0.);
    Save = TwoOwners(*this); if (!Save) return false;
    AddBuilding(Save, 1, 2, 950, 60, 20)->SetNumberField(TEXT("stored"), 800);
    AddBuilding(Save, 2, 2, 950, 68, 20)->SetNumberField(TEXT("stored"), 800);
    FBYMSimulation Combined; if (!Load(*this, Combined, Save)) return false;
    P->RemoveField(TEXT("building")); TestTrue(TEXT("Collect all Inferno collectors"), Do(Combined, TEXT("collect"), P));
    TestEqual(TEXT("Collect all preserves individual record not sixteen hundred sum"), Stat(Combined, TEXT("singleclickbank")), 800.);
    TestEqual(TEXT("Aggregate below per-collector threshold stays pending"), State(Combined, TEXT("IBK1")), 0.);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMInfernoMissionPersistence, "BackyardMonstersNXT.InfernoMissions.SaveRejectsCrossDomainMissingEvidenceAndBrokenPrerequisites", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FBYMInfernoMissionPersistence::RunTest(const FString& Parameters)
{
    using namespace BYMInfernoMissionTests; (void)Parameters; FSettingsGuard Guard;
    FObject Save = TwoOwners(*this); if (!Save) return false; Hall(Save, 3);
    FBYMSimulation Sim; if (!Load(*this, Sim, Save) || !ClaimHalls(*this, Sim)) return false; Save = Sim.Serialize();
    FString Error; FObject Invalid = Clone(Save); Child(Child(SavedInferno(Invalid), TEXT("missions")), TEXT("states"))->SetNumberField(TEXT("CR3"), 1);
    FBYMSimulation CrossDomain; TestFalse(TEXT("Surface progress cannot be copied into Inferno"), CrossDomain.Initialize(Invalid, Error));
    Invalid = Clone(Save); Child(Child(SavedYard(Invalid), TEXT("missions")), TEXT("states"))->SetNumberField(TEXT("ICR3"), 1);
    FBYMSimulation Reverse; TestFalse(TEXT("Inferno progress cannot be copied into surface"), Reverse.Initialize(Invalid, Error));
    Invalid = Clone(Save); Child(Child(SavedInferno(Invalid), TEXT("missions")), TEXT("states"))->SetNumberField(TEXT("IBK4"), 1);
    FBYMSimulation Evidence; TestFalse(TEXT("Claimable collector objective needs recorded evidence"), Evidence.Initialize(Invalid, Error));
    Invalid = Clone(Save); Child(Child(SavedInferno(Invalid), TEXT("missions")), TEXT("states"))->RemoveField(TEXT("IC13"));
    FBYMSimulation Prerequisite; TestFalse(TEXT("Claimed child needs claimed prerequisite"), Prerequisite.Initialize(Invalid, Error));
    Invalid = Clone(Save); Child(Child(SavedInferno(Invalid), TEXT("missions")), TEXT("states"))->SetNumberField(TEXT("IS2"), 1);
    FBYMSimulation Unreachable; TestFalse(TEXT("Missing-prerequisite original mission cannot enter save"), Unreachable.Initialize(Invalid, Error));
    return true;
}
#endif
