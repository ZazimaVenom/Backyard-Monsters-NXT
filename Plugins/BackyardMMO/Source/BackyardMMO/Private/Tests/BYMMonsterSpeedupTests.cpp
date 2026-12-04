#include "BYMSimulation.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "BYMSettings.h"
#include "Dom/JsonValue.h"
#include "Misc/AutomationTest.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"
#include <cmath>

// Real host actions, snapshots and saved jobs; no duplicate speedup model.
namespace BYMMonsterSpeedupTests
{
using FObject = TSharedPtr<FJsonObject>;
using FArray = TArray<TSharedPtr<FJsonValue>>;
const FString Owner(TEXT("monster-speedups")), Other(TEXT("monster-speedups-other"));
struct FSettingsGuard
{
    UBYMSettings* S = GetMutableDefault<UBYMSettings>();
    const int32 Bots = S->RivalBotCount, Cells = S->YardCells, Starting = S->StartingResources, Floor = S->ResourceStorageFloor;
    const float Progression = S->MonsterProgressionTimeMultiplier, Production = S->ResourceProductionMultiplier, Construction = S->ConstructionTimeMultiplier;
    FSettingsGuard() { S->RivalBotCount = 0; S->YardCells = 100; S->StartingResources = 100000; S->ResourceStorageFloor = 100000;
        S->MonsterProgressionTimeMultiplier = 1; S->ResourceProductionMultiplier = 0; S->ConstructionTimeMultiplier = 1; }
    ~FSettingsGuard() { S->RivalBotCount = Bots; S->YardCells = Cells; S->StartingResources = Starting; S->ResourceStorageFloor = Floor;
        S->MonsterProgressionTimeMultiplier = Progression; S->ResourceProductionMultiplier = Production; S->ConstructionTimeMultiplier = Construction; }
};
FObject Obj() { return MakeShared<FJsonObject>(); }
FObject Decode(const FString& Text) { FObject O; FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), O); return O; }
FString Encode(const FObject& O) { FString Text; FJsonSerializer::Serialize(O.ToSharedRef(), TJsonWriterFactory<>::Create(&Text)); return Text; }
FObject Clone(const FObject& O) { return Decode(Encode(O)); }
FObject Child(const FObject& O, const TCHAR* K) { const FObject* P = nullptr; return O && O->TryGetObjectField(K, P) && P ? *P : FObject(); }
const FArray& Array(const FObject& O, const TCHAR* K) { static FArray Empty; const FArray* A = nullptr; return O && O->TryGetArrayField(K, A) && A ? *A : Empty; }
double Num(const FObject& O, const TCHAR* K, double F = 0) { double N = F; if (O) O->TryGetNumberField(K, N); return N; }
FString Str(const FObject& O, const TCHAR* K) { FString V; if (O) O->TryGetStringField(K, V); return V; }
bool Flag(const FObject& O, const TCHAR* K) { bool B = false; if (O) O->TryGetBoolField(K, B); return B; }
bool Accepted(const FString& R) { return Flag(Decode(R), TEXT("ok")); }
FObject Snapshot(const FBYMSimulation& S) { return Decode(S.Snapshot(Owner, FString())); }
FObject Home(const FBYMSimulation& S) { return Child(Snapshot(S), TEXT("home")); }
FObject Shop(const FBYMSimulation& S) { return Child(Home(S), TEXT("shop")); }
FObject Yard(const FObject& Save) { for (const auto& V : Array(Save, TEXT("yards"))) if (Str(V->AsObject(), TEXT("id")) == Owner) return V->AsObject(); return nullptr; }
FObject Building(const FObject& Y, int32 Type) { for (const auto& V : Array(Y, TEXT("buildings"))) if (Num(V->AsObject(), TEXT("type")) == Type) return V->AsObject(); return nullptr; }
FObject Job(const FObject& Y, const FString& Kind, const FString& Type = TEXT("C1"))
{
    if (Kind == TEXT("unlock")) return Child(Y, TEXT("monsterUnlock"));
    for (const auto& V : Array(Y, TEXT("monsterResearch"))) if (Str(V->AsObject(), TEXT("type")) == Type) return V->AsObject();
    return nullptr;
}
FObject Offer(const FBYMSimulation& S, const FString& Kind, const FString& Type = TEXT("C1"))
{
    const FObject Store = Shop(S);
    for (const auto& V : Array(Store, TEXT("speedups"))) if (Str(V->AsObject(), TEXT("kind")) == Kind
        && (Kind == TEXT("unlock") || Str(V->AsObject(), TEXT("monster")) == Type)) return V->AsObject();
    return nullptr;
}
FObject Option(const FObject& O, const FString& Code)
{ for (const auto& V : Array(O, TEXT("options"))) if (Str(V->AsObject(), TEXT("code")) == Code) return V->AsObject(); return nullptr; }
FObject Request(const FObject& O, const FString& Code)
{
    FObject P = Obj();
    for (const TCHAR* K : {TEXT("kind"), TEXT("building"), TEXT("job")}) P->SetStringField(K, Str(O, K));
    P->SetStringField(TEXT("code"), Code); P->SetNumberField(TEXT("revision"), Num(O, TEXT("revision")));
    P->SetNumberField(TEXT("maxPrice"), Num(Option(O, Code), TEXT("price"))); return P;
}
bool Buy(FBYMSimulation& S, const FObject& O, const FString& Code)
{ return Accepted(S.Execute(Owner, TEXT("shopSpeedup"), Encode(Request(O, Code)))); }
bool Load(FAutomationTestBase& T, FBYMSimulation& S, const FObject& Save)
{
    FString Error; if (!S.Initialize(Save, Error)) { T.AddError(Error); return false; }
    // A future fixture anchor avoids an operating-system second boundary
    // changing the source integer countdown while this automation test runs.
    S.Tick(Num(Yard(Save), TEXT("lastEconomy")), 0); return true;
}
FObject Fixture(FAutomationTestBase& T, bool Research = false, bool Parallel = false)
{
    FBYMSimulation Seed; FString Error;
    if (!Seed.Initialize(nullptr, Error) || !Seed.AddPlayer(Owner, Owner, Error) || !Seed.AddPlayer(Other, Other, Error)) { T.AddError(Error); return nullptr; }
    Seed.Tick(Num(Snapshot(Seed), TEXT("now")) + 1000., 0);
    FObject Save = Seed.Serialize(), Y = Yard(Save);
    Child(Y, TEXT("economy"))->SetArrayField(TEXT("mushrooms"), FArray());
    Child(Y, TEXT("economy"))->SetNumberField(TEXT("shiny"), 100000);
    if (Research)
    {
        FObject Town = Building(Y, 14), Locker = Building(Y, 8);
        Town->SetNumberField(TEXT("level"), 5); Town->SetNumberField(TEXT("targetLevel"), 5); Town->SetNumberField(TEXT("hp"), 94000);
        Locker->SetNumberField(TEXT("level"), 2); Locker->SetNumberField(TEXT("targetLevel"), 2); Locker->SetNumberField(TEXT("hp"), 16000);
        FArray Buildings = Array(Y, TEXT("buildings"));
        for (int32 Index = 0; Index < (Parallel ? 2 : 1); ++Index)
        {
            FObject Academy = Clone(Locker); Academy->SetStringField(TEXT("id"), FString::Printf(TEXT("speedup-academy-%d"), Index));
            Academy->SetNumberField(TEXT("type"), 26); Academy->SetNumberField(TEXT("level"), 1); Academy->SetNumberField(TEXT("targetLevel"), 1);
            Academy->SetNumberField(TEXT("hp"), 6000); Academy->SetNumberField(TEXT("x"), 1 + Index * 10); Academy->SetNumberField(TEXT("y"), 1);
            Buildings.Add(MakeShared<FJsonValueObject>(Academy));
        }
        Y->SetArrayField(TEXT("buildings"), Buildings);
        if (Parallel) Child(Y, TEXT("monsterLevels"))->SetNumberField(TEXT("C2"), 1);
    }
    FBYMSimulation S; if (!Load(T, S, Save)) return nullptr;
    if (!T.TestTrue(TEXT("Fixture starts a genuinely paid Locker job"), Accepted(S.Execute(Owner, TEXT("unlock"), TEXT("{\"type\":\"C3\"}"))))) return nullptr;
    if (Research && !T.TestTrue(TEXT("Fixture starts a genuinely paid Academy job"), Accepted(S.Execute(Owner, TEXT("research"), TEXT("{\"type\":\"C1\"}"))))) return nullptr;
    if (Parallel && !T.TestTrue(TEXT("Fixture starts a second independent Academy job"), Accepted(S.Execute(Owner, TEXT("research"), TEXT("{\"type\":\"C2\"}"))))) return nullptr;
    return S.Serialize();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMMonsterSpeedupBoundariesTest, "BackyardMMO.MonsterSpeedups.OriginalThresholdsAndIntegerDeadlinePrices", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FBYMMonsterSpeedupBoundariesTest::RunTest(const FString& Parameters)
{
    FSettingsGuard Guard; const FObject Base = Fixture(*this); if (!Base) return false;
    struct FCase { double Remaining; const TCHAR* Code; bool Allowed; double Price; };
    const FCase Cases[] = {{300.,TEXT("SP1"),true,0},{300.999,TEXT("SP1"),true,0},{301.,TEXT("SP1"),false,0},
        {3599.999,TEXT("SP2"),false,20},{3600.,TEXT("SP2"),true,20},{7199.999,TEXT("SP3"),false,40},{7200.,TEXT("SP3"),true,40},
        {300.999,TEXT("SP4"),false,0},{301.,TEXT("SP4"),true,2},{7200.999,TEXT("SP4"),true,40},{100000.,TEXT("SP4"),true,282}};
    for (const FCase& C : Cases)
    {
        FObject Save = Clone(Base); const double At = Num(Yard(Save), TEXT("lastEconomy"));
        Job(Yard(Save), TEXT("unlock"))->SetNumberField(TEXT("readyAt"), At + C.Remaining);
        FBYMSimulation S; if (!Load(*this, S, Save)) return false;
        const FObject Q = Offer(S, TEXT("unlock")), P = Option(Q, C.Code);
        TestTrue(TEXT("Locker exposes a native selected-building quote without a General Store"), Q.IsValid());
        TestEqual(TEXT("Absolute deadlines truncate to the source integer second"), Num(Q, TEXT("remaining")), std::floor(C.Remaining));
        TestEqual(TEXT("Source product threshold controls the offer"), Flag(P, TEXT("canBuy")), C.Allowed);
        TestEqual(TEXT("Source product price is host calculated"), Num(P, TEXT("price")), C.Price);
        TestEqual(TEXT("Host purchase agrees with the displayed eligibility"), Buy(S, Q, C.Code), C.Allowed);
        TestEqual(TEXT("Only accepted speedups debit the exact source price"), Num(Shop(S), TEXT("shiny")), 100000. - (C.Allowed ? C.Price : 0.));
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMMonsterSpeedupIsolationTest, "BackyardMMO.MonsterSpeedups.LockerAndTwoAcademiesRemainIndependent", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FBYMMonsterSpeedupIsolationTest::RunTest(const FString& Parameters)
{
    FSettingsGuard Guard; const FObject Save = Fixture(*this, true, true); FBYMSimulation S; if (!Save || !Load(*this, S, Save)) return false;
    const FObject Unlock = Offer(S, TEXT("unlock")), First = Offer(S, TEXT("research"), TEXT("C1")), Second = Offer(S, TEXT("research"), TEXT("C2"));
    TestEqual(TEXT("Each source-selected building has exactly one quote"), Array(Shop(S), TEXT("speedups")).Num(), 3);
    TestTrue(TEXT("Two Academies have distinct persistent jobs"), Str(First, TEXT("job")) != Str(Second, TEXT("job")));
    TestTrue(TEXT("Two Academies have distinct source-selected buildings"), Str(First, TEXT("building")) != Str(Second, TEXT("building")));
    TestTrue(TEXT("Second Academy accepts its own one-hour reduction"), Buy(S, Second, TEXT("SP2")));
    TestEqual(TEXT("Only selected research deadline loses an hour"), Num(Offer(S,TEXT("research"),TEXT("C2")),TEXT("remaining")), Num(Second,TEXT("remaining"))-3600.);
    TestEqual(TEXT("Other Academy countdown remains unchanged"), Num(Offer(S,TEXT("research"),TEXT("C1")),TEXT("remaining")), Num(First,TEXT("remaining")));
    TestEqual(TEXT("Locker countdown remains unchanged"), Num(Offer(S,TEXT("unlock")),TEXT("remaining")), Num(Unlock,TEXT("remaining")));
    FObject Forged = Request(First,TEXT("SP2")); Forged->SetStringField(TEXT("building"), Str(Second,TEXT("building")));
    TestFalse(TEXT("One Academy job cannot authorize a different Academy"), Accepted(S.Execute(Owner,TEXT("shopSpeedup"),Encode(Forged))));
    TestFalse(TEXT("Another account cannot purchase the selected yard's job"), Accepted(S.Execute(Other,TEXT("shopSpeedup"),Encode(Request(First,TEXT("SP2"))))));
    TestEqual(TEXT("Rejected redirections never debit Shiny"), Num(Shop(S),TEXT("shiny")), 99980.);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMMonsterSpeedupCompletionTest, "BackyardMMO.MonsterSpeedups.SourceCompletionDelaysAndNoInventedExperience", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FBYMMonsterSpeedupCompletionTest::RunTest(const FString& Parameters)
{
    FSettingsGuard Guard; const FObject Save = Fixture(*this,true); FBYMSimulation S; if (!Save || !Load(*this,S,Save)) return false;
    const double At = Num(Snapshot(S),TEXT("now")), XP = Num(Yard(S.Serialize()),TEXT("earnedExperience"));
    FObject UnlockRequest = Request(Offer(S,TEXT("unlock")),TEXT("SP4"));
    TestTrue(TEXT("Locker Finish Now purchases through the host"), Accepted(S.Execute(Owner,TEXT("shopSpeedup"),Encode(UnlockRequest))));
    TestEqual(TEXT("Locker finishes at source Timestamp"), Num(Child(Yard(S.Serialize()),TEXT("monsterLevels")),TEXT("C3")), 1.);
    TestTrue(TEXT("Locker completion clears the entire paid job"), Child(Yard(S.Serialize()),TEXT("monsterUnlock"))->Values.IsEmpty());
    TestFalse(TEXT("Completed Locker quote cannot replay"), Accepted(S.Execute(Owner,TEXT("shopSpeedup"),Encode(UnlockRequest))));
    const FObject ResearchRequest = Request(Offer(S,TEXT("research")),TEXT("SP4"));
    TestTrue(TEXT("Academy Finish Now purchases through the host"), Accepted(S.Execute(Owner,TEXT("shopSpeedup"),Encode(ResearchRequest))));
    TestEqual(TEXT("Academy keeps the source Timestamp+1 deadline"), Num(Job(Yard(S.Serialize()),TEXT("research")),TEXT("readyAt")), At+1.);
    TestEqual(TEXT("Research level changes only on natural completion"), Num(Child(Yard(S.Serialize()),TEXT("monsterLevels")),TEXT("C1")), 1.);
    TestFalse(TEXT("Academy receipt cannot replay during its final second"), Accepted(S.Execute(Owner,TEXT("shopSpeedup"),Encode(ResearchRequest))));
    FBYMSimulation Reload; if (!Load(*this,Reload,S.Serialize())) return false; Reload.Tick(At+1.,0);
    TestEqual(TEXT("Natural completion raises the research level exactly once"), Num(Child(Yard(Reload.Serialize()),TEXT("monsterLevels")),TEXT("C1")), 2.);
    TestEqual(TEXT("Natural completion releases the Academy"), Array(Yard(Reload.Serialize()),TEXT("monsterResearch")).Num(), 0);
    Reload.Tick(At+2.,0); TestEqual(TEXT("A later tick cannot raise research again"), Num(Child(Yard(Reload.Serialize()),TEXT("monsterLevels")),TEXT("C1")), 2.);
    TestEqual(TEXT("Monster speedups and completions never award building XP"), Num(Yard(Reload.Serialize()),TEXT("earnedExperience")), XP);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMMonsterSpeedupReplayTest, "BackyardMMO.MonsterSpeedups.QuoteReplayCancellationAndRefunds", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FBYMMonsterSpeedupReplayTest::RunTest(const FString& Parameters)
{
    FSettingsGuard Guard; const FObject Save = Fixture(*this,true); FBYMSimulation S; if (!Save || !Load(*this,S,Save)) return false;
    const FObject Q = Offer(S,TEXT("research")), Receipt = Request(Q,TEXT("SP2"));
    const double Putty = Num(Child(Home(S),TEXT("resources")),TEXT("putty"));
    FObject Bad = Clone(Receipt); Bad->SetNumberField(TEXT("maxPrice"),19);
    TestFalse(TEXT("Displayed maximum cannot authorize a higher charge"), Accepted(S.Execute(Owner,TEXT("shopSpeedup"),Encode(Bad))));
    Bad = Clone(Receipt); Bad->SetNumberField(TEXT("revision"),.5);
    TestFalse(TEXT("Fractional revision is rejected"), Accepted(S.Execute(Owner,TEXT("shopSpeedup"),Encode(Bad))));
    Bad = Clone(Receipt); Bad->SetStringField(TEXT("kind"),TEXT("unlock"));
    TestFalse(TEXT("Typed quote cannot be reinterpreted as a Locker purchase"), Accepted(S.Execute(Owner,TEXT("shopSpeedup"),Encode(Bad))));
    TestTrue(TEXT("Valid one-hour purchase succeeds"), Accepted(S.Execute(Owner,TEXT("shopSpeedup"),Encode(Receipt))));
    TestFalse(TEXT("Same paid revision cannot subtract another hour"), Accepted(S.Execute(Owner,TEXT("shopSpeedup"),Encode(Receipt))));
    FBYMSimulation Reload; if (!Load(*this,Reload,S.Serialize())) return false;
    TestFalse(TEXT("Purchased revision remains stale after save/load"), Accepted(Reload.Execute(Owner,TEXT("shopSpeedup"),Encode(Receipt))));
    TestTrue(TEXT("Original cancellation remains available after buying a speedup"), Accepted(Reload.Execute(Owner,TEXT("cancelResearch"),TEXT("{\"type\":\"C1\"}"))));
    TestEqual(TEXT("Cancellation returns original research Putty only"), Num(Child(Home(Reload),TEXT("resources")),TEXT("putty")), Putty+4000.);
    TestEqual(TEXT("Cancellation does not return consumed Shiny"), Num(Shop(Reload),TEXT("shiny")), 99980.);
    TestTrue(TEXT("Same monster may start a new paid job"), Accepted(Reload.Execute(Owner,TEXT("research"),TEXT("{\"type\":\"C1\"}"))));
    TestTrue(TEXT("Replacement job has a different persistent identity"), Str(Offer(Reload,TEXT("research")),TEXT("job")) != Str(Q,TEXT("job")));
    TestFalse(TEXT("Old revision-zero quote cannot speed up the replacement job"), Accepted(Reload.Execute(Owner,TEXT("shopSpeedup"),Encode(Receipt))));
    TestEqual(TEXT("Replacement rejection preserves the Shiny wallet"), Num(Shop(Reload),TEXT("shiny")), 99980.);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMMonsterSpeedupPriorityTest, "BackyardMMO.MonsterSpeedups.RepairAndBuildingPriorityDoesNotPauseResearch", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FBYMMonsterSpeedupPriorityTest::RunTest(const FString& Parameters)
{
    FSettingsGuard Guard; const FObject Base = Fixture(*this,true); if (!Base) return false;
    FBYMSimulation Before; if (!Load(*this,Before,Base)) return false;
    const FObject ResearchReceipt = Request(Offer(Before,TEXT("research")),TEXT("SP2"));
    const FObject UnlockReceipt = Request(Offer(Before,TEXT("unlock")),TEXT("SP2"));
    const double At = Num(Snapshot(Before),TEXT("now"));
    FObject Repair = Clone(Base), R = Yard(Repair);
    Building(R,26)->SetNumberField(TEXT("hp"),1000); Building(R,26)->SetBoolField(TEXT("repairing"),true);
    Job(R,TEXT("research"))->SetNumberField(TEXT("readyAt"),At+5.);
    FBYMSimulation Healing; if (!Load(*this,Healing,Repair)) return false;
    TestFalse(TEXT("Source repair priority hides the Academy research offer"), Offer(Healing,TEXT("research")).IsValid());
    TestFalse(TEXT("Old Academy quote cannot bypass a newly started repair"), Accepted(Healing.Execute(Owner,TEXT("shopSpeedup"),Encode(ResearchReceipt))));
    Healing.Tick(At+5.,0);
    TestEqual(TEXT("Absolute research deadline still completes during repair"), Num(Child(Yard(Healing.Serialize()),TEXT("monsterLevels")),TEXT("C1")),2.);
    TestEqual(TEXT("Repair priority never consumes research Shiny"), Num(Shop(Healing),TEXT("shiny")),100000.);
    FObject Upgrade = Clone(Base), U = Yard(Upgrade), Locker = Building(U,8);
    Locker->SetNumberField(TEXT("targetLevel"),3); Locker->SetStringField(TEXT("jobId"),TEXT("monster-speedup-upgrade-fixture"));
    Locker->SetNumberField(TEXT("workRemaining"),10000); Locker->SetNumberField(TEXT("readyAt"),At+10000.); U->RemoveField(TEXT("workerState"));
    Job(U,TEXT("unlock"))->SetNumberField(TEXT("readyAt"),At+5.);
    FBYMSimulation Upgrading; if (!Load(*this,Upgrading,Upgrade)) return false;
    TestFalse(TEXT("Building upgrade owns the selected Locker slot"), Offer(Upgrading,TEXT("unlock")).IsValid());
    TestFalse(TEXT("Old Locker quote is not redirected to its new building job"), Accepted(Upgrading.Execute(Owner,TEXT("shopSpeedup"),Encode(UnlockReceipt))));
    Upgrading.Tick(At+5.,0);
    TestEqual(TEXT("Absolute Locker deadline is not paused by building work"), Num(Child(Yard(Upgrading.Serialize()),TEXT("monsterLevels")),TEXT("C3")),1.);
    TestEqual(TEXT("Unrelated building work is not instantly completed"), Num(Building(Yard(Upgrading.Serialize()),8),TEXT("level")),2.);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMMonsterSpeedupPersistenceTest, "BackyardMMO.MonsterSpeedups.LegacyMigrationAndStrictSavedQuotes", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FBYMMonsterSpeedupPersistenceTest::RunTest(const FString& Parameters)
{
    FSettingsGuard Guard; const FObject Base = Fixture(*this,true,true); if (!Base) return false;
    FObject Legacy = Clone(Base), Y = Yard(Legacy);
    FArray Jobs = Array(Y,TEXT("monsterResearch")); Jobs.Add(MakeShared<FJsonValueObject>(Job(Y,TEXT("unlock"))));
    for (const auto& V : Jobs) { V->AsObject()->RemoveField(TEXT("jobId")); V->AsObject()->RemoveField(TEXT("speedupRevision")); }
    Job(Y,TEXT("unlock"))->RemoveField(TEXT("building"));
    FBYMSimulation Migrated; if (!Load(*this,Migrated,Legacy)) return false;
    const FObject First = Offer(Migrated,TEXT("research")), Unlock = Offer(Migrated,TEXT("unlock"));
    TestFalse(TEXT("Old paid research receives one host job identity"), Str(First,TEXT("job")).IsEmpty());
    TestFalse(TEXT("Old paid Locker is bound to its existing building"), Str(Unlock,TEXT("building")).IsEmpty());
    TestEqual(TEXT("Old paid jobs begin with unused quote revision"), Num(First,TEXT("revision")),0.);
    FBYMSimulation Again; if (!Load(*this,Again,Migrated.Serialize())) return false;
    TestEqual(TEXT("Migrated research identity persists across reload"),Str(Offer(Again,TEXT("research")),TEXT("job")),Str(First,TEXT("job")));
    TestEqual(TEXT("Migrated Locker identity persists across reload"),Str(Offer(Again,TEXT("unlock")),TEXT("job")),Str(Unlock,TEXT("job")));
    for (int32 Case = 0; Case < 8; ++Case)
    {
        FObject Bad = Clone(Base), B = Job(Yard(Bad),TEXT("research"));
        if (Case == 0) B->SetNumberField(TEXT("speedupRevision"),.5);
        if (Case == 1) B->SetNumberField(TEXT("speedupRevision"),-1);
        if (Case == 2) B->SetNumberField(TEXT("speedupRevision"),1000000001.);
        if (Case == 3) B->SetStringField(TEXT("jobId"),FString());
        if (Case == 4) B->SetNumberField(TEXT("jobId"),12);
        if (Case == 5) B->RemoveField(TEXT("jobId"));
        if (Case == 6) B->RemoveField(TEXT("speedupRevision"));
        if (Case == 7) B->SetStringField(TEXT("jobId"),Str(Job(Yard(Bad),TEXT("unlock")),TEXT("jobId")));
        FBYMSimulation Invalid; FString Error;
        TestFalse(TEXT("Malformed present quote identity or revision fails closed"),Invalid.Initialize(Bad,Error));
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMMonsterSpeedupNaturalRaceTest, "BackyardMMO.MonsterSpeedups.NaturalCompletionAndBattleCannotConsumeStaleQuotes", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FBYMMonsterSpeedupNaturalRaceTest::RunTest(const FString& Parameters)
{
    FSettingsGuard Guard; FObject Base = Fixture(*this,true); if (!Base) return false;
    const double At = Num(Yard(Base),TEXT("lastEconomy")); Job(Yard(Base),TEXT("unlock"))->SetNumberField(TEXT("readyAt"),At+301.);
    FBYMSimulation S; if (!Load(*this,S,Base)) return false;
    const FObject Receipt = Request(Offer(S,TEXT("unlock")),TEXT("SP4"));
    if (!TestTrue(TEXT("Battle fixture trains its own army through the host"), Accepted(S.Execute(Owner,TEXT("train"),TEXT("{\"type\":\"C1\",\"count\":1}"))))) return false;
    S.Tick(At+301.,0);
    TestFalse(TEXT("Natural completion before confirmation rejects the old charge"),Accepted(S.Execute(Owner,TEXT("shopSpeedup"),Encode(Receipt))));
    TestEqual(TEXT("A naturally completed job retains its Shiny"),Num(Shop(S),TEXT("shiny")),100000.);
    TestEqual(TEXT("Natural completion still grants the unlocked species"),Num(Child(Yard(S.Serialize()),TEXT("monsterLevels")),TEXT("C3")),1.);
    const FObject ResearchReceipt = Request(Offer(S,TEXT("research")),TEXT("SP2"));
    if (!TestTrue(TEXT("Fixture enters an ordinary invasion"),Accepted(S.Execute(Owner,TEXT("invade"),FString::Printf(TEXT("{\"target\":\"%s\"}"),*Other))))) return false;
    TestFalse(TEXT("Active invasion blocks a research Store shortcut"),Accepted(S.Execute(Owner,TEXT("shopSpeedup"),Encode(ResearchReceipt))));
    TestEqual(TEXT("Battle rejection retains the Shiny wallet"),Num(Shop(S),TEXT("shiny")),100000.);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMMonsterSpeedupSourceTickTest, "BackyardMMO.MonsterSpeedups.AcademyReductionOvershootAndExactCompletion", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FBYMMonsterSpeedupSourceTickTest::RunTest(const FString& Parameters)
{
    FSettingsGuard Guard; const FObject Base = Fixture(*this,true); if (!Base) return false;
    struct FCase { double Remaining; const TCHAR* Code; double Delay; };
    const FCase Cases[] = {{299.,TEXT("SP1"),1.},{300.,TEXT("SP1"),0.},{300.75,TEXT("SP1"),.75},
        {3600.,TEXT("SP2"),0.},{7200.,TEXT("SP3"),0.}};
    for (const FCase& C : Cases)
    {
        FObject Save = Clone(Base); const double At = Num(Yard(Save),TEXT("lastEconomy"));
        Job(Yard(Save),TEXT("research"))->SetNumberField(TEXT("readyAt"),At+C.Remaining);
        FBYMSimulation S; if (!Load(*this,S,Save)) return false;
        const double XP = Num(Yard(S.Serialize()),TEXT("earnedExperience"));
        if (!TestTrue(TEXT("Original Academy reduction is accepted at its precise boundary"),Buy(S,Offer(S,TEXT("research")),C.Code))) return false;
        TestEqual(TEXT("Only an exact deadline completes on the purchase tick"), Num(Child(Yard(S.Serialize()),TEXT("monsterLevels")),TEXT("C1")), C.Delay>0?1.:2.);
        if (C.Delay>0)
        {
            TestEqual(TEXT("Source overshoot and fractional remainder keep their exact deadline"),Num(Job(Yard(S.Serialize()),TEXT("research")),TEXT("readyAt")),At+C.Delay);
            S.Tick(At+C.Delay,0);
        }
        TestEqual(TEXT("Research finishes once through natural advancement"),Num(Child(Yard(S.Serialize()),TEXT("monsterLevels")),TEXT("C1")),2.);
        TestEqual(TEXT("The completed Academy job is removed"),Array(Yard(S.Serialize()),TEXT("monsterResearch")).Num(),0);
        TestEqual(TEXT("Free and fixed-duration monster reductions grant no XP"),Num(Yard(S.Serialize()),TEXT("earnedExperience")),XP);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMMonsterSpeedupLockerRefundTest, "BackyardMMO.MonsterSpeedups.LockerRefundAndDecreasingAuthoritativeQuotes", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FBYMMonsterSpeedupLockerRefundTest::RunTest(const FString& Parameters)
{
    FSettingsGuard Guard; const FObject Save = Fixture(*this); FBYMSimulation S; if (!Save || !Load(*this,S,Save)) return false;
    const FObject Receipt = Request(Offer(S,TEXT("unlock")),TEXT("SP2"));
    TestTrue(TEXT("Locker accepts a partial paid speedup"),Accepted(S.Execute(Owner,TEXT("shopSpeedup"),Encode(Receipt))));
    TestTrue(TEXT("Shortened Locker unlock may still be canceled"),Accepted(S.Execute(Owner,TEXT("cancelUnlock"),TEXT("{\"type\":\"C3\"}"))));
    TestEqual(TEXT("Locker cancellation returns only original Putty"),Num(Child(Home(S),TEXT("resources")),TEXT("putty")),100000.);
    TestEqual(TEXT("Locker cancellation retains the spent Shiny debit"),Num(Shop(S),TEXT("shiny")),99980.);
    TestTrue(TEXT("A canceled Locker job can be replaced"),Accepted(S.Execute(Owner,TEXT("unlock"),TEXT("{\"type\":\"C3\"}"))));
    TestFalse(TEXT("Old Locker receipt cannot shorten its replacement"),Accepted(S.Execute(Owner,TEXT("shopSpeedup"),Encode(Receipt))));
    const FObject FinishReceipt = Request(Offer(S,TEXT("unlock")),TEXT("SP4")); const double At = Num(Snapshot(S),TEXT("now"));
    S.Tick(At+1800.,0);
    TestEqual(TEXT("Natural progress lowers the current source Finish Now price"),Num(Option(Offer(S,TEXT("unlock")),TEXT("SP4")),TEXT("price")),30.);
    TestTrue(TEXT("An older higher displayed maximum permits the lower current host charge"),Accepted(S.Execute(Owner,TEXT("shopSpeedup"),Encode(FinishReceipt))));
    TestEqual(TEXT("Host charges the actual lower price rather than the old maximum"),Num(Shop(S),TEXT("shiny")),99950.);
    return true;
}
} // namespace BYMMonsterSpeedupTests
#endif
