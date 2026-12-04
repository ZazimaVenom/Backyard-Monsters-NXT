#include "BYMSimulation.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "BYMChaosTestFixture.h"
#include <cmath>

namespace BYMChaosEconomyTests
{
using namespace BYMChaosTests;
const TCHAR* Types[3] = {TEXT("decoy"), TEXT("jars"), TEXT("vacuum")};
// Independently transcribed from the original three ActionScript cost tables;
// BASE.Charge floors each component, not their sum and not the Shiny quote.
const int32 ResearchCost[3][10][3] = {
    {{37599,43866,43866},{72169,84198,84198},{138513,161598,161598},{265769,310064,310064},{509415,594318,594318},{972778,1134907,1134907},{1833130,2138651,2138651},{3309676,3861289,3861289},{5369777,6264740,6264740},{7386672,8617784,8617784}},
    {{54788,73051,54788},{94981,126642,94981},{164651,219534,164651},{285371,380495,285371},{494329,659106,494329},{854888,1139850,854888},{1471266,1961688,1471266},{2497108,3329477,2497108},{4086751,5449001,4086751},{6188066,8250755,6188066}},
    {{36525,35451,35451},{72856,70713,70713},{145311,141038,141038},{289715,281194,281194},{576767,559803,559803},{1141625,1108047,1108047},{2211351,2146311,2146311},{3995477,3877963,3877963},{6194145,6011964,6011964},{7981712,7746956,7746956}}
};
const int32 ResearchSeconds[3][10] = {
    {14400,18900,25200,36000,55800,86400,216000,302400,345600,388800},
    {8100,13500,19800,30600,51300,86400,216000,302400,345600,388800},
    {7200,11700,18900,28800,49500,86400,259200,388800,475200,475200}
};
void FundInferno(const FObject& Save, int64 Amount)
{ for (const TCHAR* R : CanonicalResources) Child(SavedInferno(Save), TEXT("resources"))->SetNumberField(R, static_cast<double>(Amount)); }

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMChaosResearchLevelsTest,"BackyardMMO.Chaos.Economy.AllThirtyResearchLevelsAndInfernoWallet",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMChaosResearchLevelsTest::RunTest(const FString& Parameters)
{
    FSettingsGuard Guard; FObject Save = Fixture(*this); if (!Save) return false;
    FBYMSimulation S; if (!Load(*this, S, Save)) return false;
    TestEqual(TEXT("All original weapons are discoverable"), Array(ChaosView(S), TEXT("weapons")).Num(), 3);
    const FString SurfaceWallet = Encode(Child(Home(S), TEXT("resources")));
    const double XP = Num(SavedYard(S.Serialize()), TEXT("earnedExperience"));
    for (int32 Type = 0; Type < 3; ++Type)
        for (int32 Level = 1; Level <= 10; ++Level)
        {
            FObject Q = Child(Weapon(S, Types[Type]), TEXT("research")); const double Now = Num(Snapshot(S), TEXT("now"));
            TestEqual(TEXT("Source research duration"), Num(Q, TEXT("seconds")), static_cast<double>(ResearchSeconds[Type][Level - 1]));
            double Before[4]; for (int32 I = 0; I < 4; ++I) Before[I] = Balance(S, I);
            const FObject Request = StartRequest(S, Types[Type]);
            if (!TestTrue(TEXT("Eligible host starts real research"), Do(S, TEXT("chaosResearch"), Request))) return false;
            TestFalse(TEXT("Paid research request cannot replay"), Do(S, TEXT("chaosResearch"), Request));
            for (int32 I = 0; I < 3; ++I)
                TestEqual(TEXT("Exact original floored Inferno debit"), Balance(S, I), Before[I] - ResearchCost[Type][Level - 1][I]);
            TestEqual(TEXT("Chaos research never spends Magma"), Balance(S, 3), Before[3]);
            const double Deadline = Now + ResearchSeconds[Type][Level - 1];
            S.Tick(Deadline - .01, 0); TestEqual(TEXT("Research cannot grant early"), Num(Weapon(S, Types[Type]), TEXT("level")), static_cast<double>(Level - 1));
            S.Tick(Deadline, 0); TestEqual(TEXT("Research grants precisely one level at expiry"), Num(Weapon(S, Types[Type]), TEXT("level")), static_cast<double>(Level));
            TestTrue(TEXT("Completed slot clears"), Str(Job(S), TEXT("id")).IsEmpty());
        }
    TestEqual(TEXT("Inferno research never spends the surface wallet"), Encode(Child(Home(S), TEXT("resources"))), SurfaceWallet);
    TestEqual(TEXT("Weapon research does not invent XP"), Num(SavedYard(S.Serialize()), TEXT("earnedExperience")), XP);
    for (const TCHAR* Type : Types) TestFalse(TEXT("No eleventh weapon level"), Flag(Child(Weapon(S, Type), TEXT("research")), TEXT("canInstant")));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMChaosSlotsAndRefundTest,"BackyardMMO.Chaos.Economy.IndependentJobsSingleStockAndFrozenRefund",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMChaosSlotsAndRefundTest::RunTest(const FString& Parameters)
{
    FSettingsGuard Guard; FObject Save = Fixture(*this); if (!Save) return false; FundInferno(Save, 8000000);
    FBYMSimulation S; if (!Load(*this, S, Save)) return false;
    if (!TestTrue(TEXT("Research unlock can be bought with full source Shiny"), Do(S, TEXT("chaosResearchInstant"), StartRequest(S)))) return false;
    const double Before[3] = {Balance(S, 0), Balance(S, 1), Balance(S, 2)};
    if (!TestTrue(TEXT("Factory starts a real production job"), Do(S, TEXT("chaosProduce"), StartRequest(S, TEXT("decoy"), false)))) return false;
    TestEqual(TEXT("Marilyn1 production time is fifty minutes"), Num(Job(S, false), TEXT("seconds")), 3000.);
    TestEqual(TEXT("Marilyn1 Bones price"), Balance(S, 0), Before[0] - 14324.);
    TestEqual(TEXT("Marilyn1 Coal price"), Balance(S, 1), Before[1] - 28648.);
    TestEqual(TEXT("Marilyn1 Sulfur price"), Balance(S, 2), Before[2] - 28648.);
    const FString ProductionId = Str(Job(S, false), TEXT("id"));
    TestTrue(TEXT("Lab research can run while Factory produces"), Do(S, TEXT("chaosResearch"), StartRequest(S)));
    TestFalse(TEXT("A second Lab job cannot replace paid work"), Do(S, TEXT("chaosResearchInstant"), StartRequest(S, TEXT("jars"))));
    TestFalse(TEXT("Factory cannot replace its active job"), Do(S, TEXT("chaosProduceInstant"), StartRequest(S, TEXT("decoy"), false)));
    TestTrue(TEXT("Finish selected Lab job"), Do(S, TEXT("chaosFinish"), JobRequest(S)));
    TestEqual(TEXT("Factory paid job retains its identity after research upgrades"), Str(Job(S, false), TEXT("id")), ProductionId);
    const double BeforeRefund[3] = {Balance(S, 0), Balance(S, 1), Balance(S, 2)};
    FObject Cancel = JobRequest(S, false); TestEqual(TEXT("Cancellation refunds paid level1, not current level2"), Num(Child(Cancel, TEXT("minRefund")), TEXT("bones")), 14324.);
    TestTrue(TEXT("Cancel production returns the recorded debit"), Do(S, TEXT("chaosCancel"), Cancel));
    TestEqual(TEXT("No concurrent-research Bones refund exploit"), Balance(S, 0), BeforeRefund[0] + 14324.);
    TestEqual(TEXT("No concurrent-research Coal refund exploit"), Balance(S, 1), BeforeRefund[1] + 28648.);
    TestEqual(TEXT("No concurrent-research Sulfur refund exploit"), Balance(S, 2), BeforeRefund[2] + 28648.);
    TestFalse(TEXT("Cancelled job cannot be refunded twice"), Do(S, TEXT("chaosCancel"), Cancel));
    TestTrue(TEXT("Factory can create current level2 stock"), Do(S, TEXT("chaosProduceInstant"), StartRequest(S, TEXT("decoy"), false)));
    TestEqual(TEXT("Stock takes current researched level"), Num(Child(ChaosView(S), TEXT("stock")), TEXT("level")), 2.);
    const FString Stock = Str(Child(ChaosView(S), TEXT("stock")), TEXT("id"));
    TestTrue(TEXT("Other weapons can be researched with stocked Factory"), Do(S, TEXT("chaosResearchInstant"), StartRequest(S, TEXT("jars"))));
    TestFalse(TEXT("Only one completed weapon across all types"), Do(S, TEXT("chaosProduceInstant"), StartRequest(S, TEXT("jars"), false)));
    TestTrue(TEXT("Research can upgrade the already stocked type"), Do(S, TEXT("chaosResearchInstant"), StartRequest(S)));
    TestEqual(TEXT("Source stock uses upgraded research level"), Num(Child(ChaosView(S), TEXT("stock")), TEXT("level")), 3.);
    TestEqual(TEXT("Research does not duplicate or replace stock identity"), Str(Child(ChaosView(S), TEXT("stock")), TEXT("id")), Stock);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMChaosAuthorityTest,"BackyardMMO.Chaos.Economy.HostQuotesPrerequisitesAndShinyTransactions",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMChaosAuthorityTest::RunTest(const FString& Parameters)
{
    FSettingsGuard Guard; FObject Save = Fixture(*this, 1); if (!Save) return false; FundInferno(Save, 0);
    FBYMSimulation S; if (!Load(*this, S, Save)) return false;
    TestFalse(TEXT("Missing Inferno resources cannot start normal research"), Do(S, TEXT("chaosResearch"), StartRequest(S)));
    const double Surface = Num(Child(Home(S), TEXT("resources")), TEXT("twigs")), Shiny = Num(ChaosView(S), TEXT("shiny"));
    const FObject Quote = Child(Weapon(S, TEXT("decoy")), TEXT("research"));
    const double ExpectedResourcePrice = std::ceil(std::pow(std::sqrt((37599.9587467407 + 43866.6185378641 * 2.) / 2.), .75));
    TestEqual(TEXT("Missing-resource Shiny retains raw authored fractional costs"), Num(Quote, TEXT("missingPrice")), ExpectedResourcePrice);
    TestEqual(TEXT("Instant price includes the original four-hour time component"), Num(Quote, TEXT("instantPrice")), ExpectedResourcePrice + 80.);
    for (int32 Case = 0; Case < 5; ++Case)
    {
        FObject P = StartRequest(S, TEXT("decoy"), true, true);
        if (Case == 0) P->SetStringField(TEXT("building"), TEXT("foreign-lab"));
        if (Case == 1) P->SetNumberField(TEXT("revision"), .5);
        if (Case == 2) P->SetNumberField(TEXT("targetLevel"), 2);
        if (Case == 3) P->SetNumberField(TEXT("maxPrice"), ExpectedResourcePrice - 1);
        if (Case == 4) Child(P, TEXT("maxCost"))->SetNumberField(TEXT("bones"), 37598);
        TestFalse(TEXT("Forged or stale spending quote rejected"), Do(S, TEXT("chaosResearchMissing"), P));
    }
    TestEqual(TEXT("Rejected quotes preserve all Shiny"), Num(ChaosView(S), TEXT("shiny")), Shiny);
    TestEqual(TEXT("Rejected quotes cannot create Inferno resources"), Balance(S, 0), 0.);
    FObject Request = StartRequest(S, TEXT("decoy"), true, true);
    TestTrue(TEXT("Original missing-resource purchase starts a normal timer"), Do(S, TEXT("chaosResearchMissing"), Request));
    TestEqual(TEXT("Missing-resource transaction debits exact Shiny once"), Num(ChaosView(S), TEXT("shiny")), Shiny - ExpectedResourcePrice);
    TestEqual(TEXT("Bought materials are consumed atomically"), Balance(S, 0), 0.);
    TestEqual(TEXT("Normal backyard materials are untouched"), Num(Child(Home(S), TEXT("resources")), TEXT("twigs")), Surface);
    TestFalse(TEXT("Purchase replay cannot debit again"), Do(S, TEXT("chaosResearchMissing"), Request));
    S.Tick(Num(Snapshot(S), TEXT("now")) + 14100., 0);
    const double BeforeFree = Num(ChaosView(S), TEXT("shiny"));
    TestEqual(TEXT("Last five minutes finish for free"), Num(Job(S), TEXT("finishPrice")), 0.);
    Request = JobRequest(S); TestTrue(TEXT("Free finish is a real explicit host action"), Do(S, TEXT("chaosFinish"), Request));
    TestEqual(TEXT("Free finish never spends Shiny"), Num(ChaosView(S), TEXT("shiny")), BeforeFree);
    TestFalse(TEXT("Completed finish cannot replay"), Do(S, TEXT("chaosFinish"), Request));
    TestFalse(TEXT("Lab1 cannot research level2 even with Shiny"), Do(S, TEXT("chaosResearchInstant"), StartRequest(S)));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMChaosClockTest,"BackyardMMO.Chaos.Economy.DestroyedPauseRepairResumeAndHalfHealthAccess",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMChaosClockTest::RunTest(const FString& Parameters)
{
    FSettingsGuard Guard; FObject Save = Fixture(*this, 1); if (!Save) return false;
    FBYMSimulation S; if (!Load(*this, S, Save)) return false;
    TestTrue(TEXT("Start research before damage"), Do(S, TEXT("chaosResearch"), StartRequest(S)));
    Save = S.Serialize(); Building(SavedYard(Save), 134)->SetNumberField(TEXT("hp"), 1);
    FBYMSimulation Damaged; if (!Load(*this, Damaged, Save)) return false;
    TestFalse(TEXT("Under-half-health Lab cannot open actions"), Flag(Child(ChaosView(Damaged), TEXT("lab")), TEXT("canOpen")));
    Damaged.Tick(Num(Snapshot(Damaged), TEXT("now")) + 60., 0);
    TestEqual(TEXT("A damaged but surviving Lab keeps its original timer running"), Num(Job(Damaged), TEXT("remaining")), 14340.);
    Save = Damaged.Serialize(); Building(SavedYard(Save), 134)->SetNumberField(TEXT("hp"), 0);
    FBYMSimulation Destroyed; if (!Load(*this, Destroyed, Save)) return false;
    Destroyed.Tick(Num(Snapshot(Destroyed), TEXT("now")) + 600., 0);
    TestEqual(TEXT("Destroyed Lab pauses the same remaining timer"), Num(Job(Destroyed), TEXT("remaining")), 14340.);
    TestTrue(TEXT("Paused job is identified for UI"), Flag(Job(Destroyed), TEXT("paused")));
    Save = Destroyed.Serialize(); Building(SavedYard(Save), 134)->SetBoolField(TEXT("repairing"), true);
    FBYMSimulation Repairing; if (!Load(*this, Repairing, Save)) return false;
    Repairing.Tick(Num(Snapshot(Repairing), TEXT("now")) + 60., 0);
    TestEqual(TEXT("Repair start resumes research before half health"), Num(Job(Repairing), TEXT("remaining")), 14280.);
    TestFalse(TEXT("Repair progress below half health does not unlock new actions"), Flag(Child(ChaosView(Repairing), TEXT("lab")), TEXT("canOpen")));
    FBYMSimulation Reload; if (!Load(*this, Reload, Repairing.Serialize())) return false;
    TestEqual(TEXT("Paused/resumed remaining work survives .sav serialization"), Num(Job(Reload), TEXT("remaining")), 14280.);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMChaosPersistenceTest,"BackyardMMO.Chaos.Economy.LegacyCompatibilityStrictSaveAndPrivateState",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMChaosPersistenceTest::RunTest(const FString& Parameters)
{
    FSettingsGuard Guard; FObject Save = Fixture(*this); if (!Save) return false;
    SavedYard(Save)->RemoveField(TEXT("chaos")); FBYMSimulation S; if (!Load(*this, S, Save)) return false;
    TestEqual(TEXT("Old saves do not receive free research"), Num(Weapon(S, TEXT("decoy")), TEXT("level")), 0.);
    TestTrue(TEXT("Old saves can start a newly implemented original job"), Do(S, TEXT("chaosResearch"), StartRequest(S)));
    Save = S.Serialize(); const FString Id = Str(Job(S), TEXT("id"));
    FBYMSimulation Roundtrip; if (!Load(*this, Roundtrip, Save)) return false;
    TestEqual(TEXT("Paid job identity survives reload"), Str(Job(Roundtrip), TEXT("id")), Id);
    TestEqual(TEXT("Paid work survives reload"), Num(Job(Roundtrip), TEXT("remaining")), 14400.);
    for (int32 Case = 0; Case < 12; ++Case)
    {
        FObject Bad = Clone(Save), Y = SavedYard(Bad), C = Child(Y, TEXT("chaos")), J = Child(C, TEXT("research"));
        if (Case == 0) C->SetNumberField(TEXT("version"), 2);
        if (Case == 1) C->SetNumberField(TEXT("revision"), .5);
        if (Case == 2) Child(C, TEXT("levels"))->SetNumberField(TEXT("unknown"), 1);
        if (Case == 3) J->SetStringField(TEXT("building"), TEXT("someone-elses-lab"));
        if (Case == 4) J->SetNumberField(TEXT("remaining"), 14401);
        if (Case == 5) J->SetNumberField(TEXT("seconds"), 1);
        if (Case == 6) J->SetNumberField(TEXT("targetLevel"), 2);
        if (Case == 7) Child(J, TEXT("paid"))->SetNumberField(TEXT("bones"), 1);
        if (Case == 8) J->SetStringField(TEXT("id"), TEXT(""));
        if (Case == 9) Child(C, TEXT("levels"))->SetNumberField(TEXT("decoy"), 11);
        if (Case == 10) J->SetStringField(TEXT("remaining"), TEXT("forever"));
        if (Case == 11)
        {
            FObject Duplicate = Clone(C); Duplicate->SetNumberField(TEXT("revision"), 1);
            Child(Duplicate, TEXT("levels"))->SetNumberField(TEXT("decoy"), 1);
            Duplicate->SetObjectField(TEXT("research"), Obj()); SavedInferno(Bad)->SetObjectField(TEXT("chaos"), Duplicate);
        }
        FBYMSimulation Invalid; FString Error; TestFalse(TEXT("Malformed Chaos state refuses world startup"), Invalid.Initialize(Bad, Error));
        TestTrue(TEXT("Invalid Chaos state reports its source"), Error.Contains(TEXT("Chaos")));
    }
    const FObject Visit = Snapshot(S, Other, Owner);
    TestFalse(TEXT("Rival public yard does not expose Chaos queues or paid costs"), Child(Visit, TEXT("yard"))->HasField(TEXT("chaos")));
    TestTrue(TEXT("Visitor home snapshot remains their own locked Chaos state"), Child(Child(Visit, TEXT("home")), TEXT("chaos")).IsValid());
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMChaosConstructionWalletTest,"BackyardMMO.Chaos.Economy.ConstructionUpgradeRefundAndSpeedupWallets",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMChaosConstructionWalletTest::RunTest(const FString& Parameters)
{
    FSettingsGuard Guard; FObject Save = Fixture(*this, 1); if (!Save) return false; FundInferno(Save, 8000000);
    FObject Y = SavedYard(Save); FArray Structures = Array(Y, TEXT("buildings"));
    Structures.RemoveAll([](const TSharedPtr<FJsonValue>& V) { return Num(V->AsObject(), TEXT("type")) == 133.; });
    Y->SetArrayField(TEXT("buildings"), Structures);
    FBYMSimulation S; if (!Load(*this, S, Save)) return false;
    const FString SurfaceWallet = Encode(Child(Home(S), TEXT("resources")));
    const double ShinyBefore = Num(Child(SavedYard(S.Serialize()), TEXT("economy")), TEXT("shiny"));
    FObject Build = Obj(); Build->SetNumberField(TEXT("type"), 133); Build->SetNumberField(TEXT("x"), 7); Build->SetNumberField(TEXT("y"), 1);
    if (!TestTrue(TEXT("Original main-yard Factory builds against owned Under Hall and Lab"), Do(S, TEXT("build"), Build))) return false;
    TestEqual(TEXT("Factory construction spends original Inferno Bones"), Balance(S, 0), 6500000.);
    TestEqual(TEXT("Factory construction spends original Inferno Coal"), Balance(S, 1), 6500000.);
    TestEqual(TEXT("Factory construction preserves Inferno Sulfur"), Balance(S, 2), 8000000.);
    FObject B = Building(Child(Snapshot(S), TEXT("yard")), 133), Cancel = Obj();
    TestEqual(TEXT("Factory construction retains original twenty-four-hour duration"), Num(B, TEXT("workRemaining")), 86400.);
    Cancel->SetStringField(TEXT("building"), Str(B, TEXT("id"))); Cancel->SetStringField(TEXT("job"), Str(B, TEXT("jobId")));
    TestTrue(TEXT("Cancel construction refunds original Inferno wallet"), Do(S, TEXT("cancelConstruction"), Cancel));
    TestEqual(TEXT("Construction Bones refund returns full paid cost"), Balance(S, 0), 8000000.);
    TestEqual(TEXT("Construction Coal refund returns full paid cost"), Balance(S, 1), 8000000.);
    TestFalse(TEXT("Cancelled construction cannot refund twice"), Do(S, TEXT("cancelConstruction"), Cancel));
    if (!TestTrue(TEXT("Factory can restart after cancellation"), Do(S, TEXT("build"), Build))) return false;
    B = Building(Child(Snapshot(S), TEXT("yard")), 133); FObject Speedup = Obj();
    Speedup->SetStringField(TEXT("kind"), TEXT("building")); Speedup->SetStringField(TEXT("building"), Str(B, TEXT("id")));
    Speedup->SetStringField(TEXT("job"), Str(B, TEXT("jobId"))); Speedup->SetStringField(TEXT("code"), TEXT("SP2"));
    Speedup->SetNumberField(TEXT("revision"), 0); Speedup->SetNumberField(TEXT("maxPrice"), 20);
    TestTrue(TEXT("Factory accepts original one-hour building speedup"), Do(S, TEXT("shopSpeedup"), Speedup));
    TestEqual(TEXT("Building speedup charges only primary Shiny"), Num(Child(SavedYard(S.Serialize()), TEXT("economy")), TEXT("shiny")), ShinyBefore - 20.);
    TestEqual(TEXT("Building speedup does not debit Inferno materials again"), Balance(S, 0), 6500000.);
    TestEqual(TEXT("Factory one-hour speedup shortens remaining work"), Num(Building(Child(Snapshot(S), TEXT("yard")), 133), TEXT("workRemaining")), 82800.);
    TestFalse(TEXT("Building speedup revision cannot replay"), Do(S, TEXT("shopSpeedup"), Speedup));
    Speedup->SetStringField(TEXT("code"), TEXT("SP4")); Speedup->SetNumberField(TEXT("revision"), 1); Speedup->SetNumberField(TEXT("maxPrice"), 257);
    TestTrue(TEXT("Factory Finish Now completes the same paid construction"), Do(S, TEXT("shopSpeedup"), Speedup));
    TestEqual(TEXT("Completed Factory has source level one"), Num(Building(Child(Snapshot(S), TEXT("yard")), 133), TEXT("level")), 1.);
    FObject Upgrade = Obj(); Upgrade->SetStringField(TEXT("building"), TEXT("chaos-lab"));
    TestTrue(TEXT("Lab level two uses original Inferno upgrade costs"), Do(S, TEXT("upgrade"), Upgrade));
    TestEqual(TEXT("Lab upgrade debits original level-two Bones"), Balance(S, 0), 5300000.);
    TestEqual(TEXT("Lab upgrade debits original level-two Coal"), Balance(S, 1), 5300000.);
    B = Building(Child(Snapshot(S), TEXT("yard")), 134); Cancel->SetStringField(TEXT("building"), Str(B, TEXT("id"))); Cancel->SetStringField(TEXT("job"), Str(B, TEXT("jobId")));
    TestTrue(TEXT("Cancelled Lab upgrade restores Inferno materials"), Do(S, TEXT("cancelUpgrade"), Cancel));
    TestEqual(TEXT("Cancelled Lab upgrade returns Bones"), Balance(S, 0), 6500000.);
    TestEqual(TEXT("Cancelled Lab upgrade returns Coal"), Balance(S, 1), 6500000.);
    TestEqual(TEXT("Every Chaos construction and cancellation preserves surface wallet"), Encode(Child(Home(S), TEXT("resources"))), SurfaceWallet);
    TestEqual(TEXT("Secondary saved Shiny remains zero"), Num(Child(SavedInferno(S.Serialize()), TEXT("economy")), TEXT("shiny")), 0.);
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMChaosCapacityQuotesTest,"BackyardMMO.Chaos.Economy.CapacityBoundRefundAndMissingMaterialQuotes",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMChaosCapacityQuotesTest::RunTest(const FString& Parameters)
{
    FSettingsGuard Guard; FObject Save = Fixture(*this, 1); if (!Save) return false; FundInferno(Save, 8000000);
    FBYMSimulation S; if (!Load(*this, S, Save)) return false;
    if (!TestTrue(TEXT("Paid research starts for refund capacity test"), Do(S, TEXT("chaosResearch"), StartRequest(S)))) return false;
    const FObject OriginalRefund = JobRequest(S);
    const double Capacity = Num(Child(ChaosView(S), TEXT("capacity")), TEXT("bones")); Save = S.Serialize(); FundInferno(Save, static_cast<int64>(Capacity) - 100);
    FBYMSimulation NearlyFull; if (!Load(*this, NearlyFull, Save)) return false;
    TestFalse(TEXT("A changed lower refund cannot use the old confirmation"), Do(NearlyFull, TEXT("chaosCancel"), OriginalRefund));
    TestFalse(TEXT("Another account cannot use this cancellation receipt"), Accepted(NearlyFull.Execute(Other, TEXT("chaosCancel"), Encode(OriginalRefund))));
    const FObject RevisedRefund = JobRequest(NearlyFull);
    TestEqual(TEXT("Current refund is capped to actual Inferno free space"), Num(Child(RevisedRefund, TEXT("minRefund")), TEXT("bones")), 100.);
    TestTrue(TEXT("Confirmed overflow appears in private job data"), Num(Child(Job(NearlyFull), TEXT("lost")), TEXT("bones")) > 0.);
    TestTrue(TEXT("An explicitly reviewed capped cancellation succeeds"), Do(NearlyFull, TEXT("chaosCancel"), RevisedRefund));
    TestEqual(TEXT("Cancellation fills storage without exceeding it"), Balance(NearlyFull, 0), Capacity);
    TestFalse(TEXT("Capped cancellation cannot replay"), Do(NearlyFull, TEXT("chaosCancel"), RevisedRefund));
    Save = Fixture(*this, 1); if (!Save) return false; FundInferno(Save, 0);
    FObject Inferno = SavedInferno(Save); FArray Structures = Array(Inferno, TEXT("buildings"));
    Structures.RemoveAll([](const TSharedPtr<FJsonValue>& V) { return Num(V->AsObject(), TEXT("type")) == 6.; });
    Inferno->SetArrayField(TEXT("buildings"), Structures);
    FBYMSimulation Small; if (!Load(*this, Small, Save)) return false;
    const double Shiny = Num(ChaosView(Small), TEXT("shiny"));
    TestFalse(TEXT("Missing-material buy requires storage for the full raw source cost"), Do(Small, TEXT("chaosResearchMissing"), StartRequest(Small, TEXT("decoy"), true, true)));
    TestEqual(TEXT("Rejected capacity quote never spends Shiny"), Num(ChaosView(Small), TEXT("shiny")), Shiny);
    TestTrue(TEXT("Full instant purchase follows its original separate capacity-independent path"), Do(Small, TEXT("chaosResearchInstant"), StartRequest(Small)));
    TestEqual(TEXT("Instant purchase does not mint an over-cap Inferno wallet"), Balance(Small, 0), 0.);
    return true;
}
}
#endif
