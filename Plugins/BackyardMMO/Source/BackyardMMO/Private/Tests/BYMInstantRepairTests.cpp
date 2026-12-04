#include "BYMSimulation.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "BYMSettings.h"
#include "Dom/JsonValue.h"
#include "Misc/AutomationTest.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"
#include <cmath>

namespace BYMInstantRepairTests
{
using FObject = TSharedPtr<FJsonObject>;
using FArray = TArray<TSharedPtr<FJsonValue>>;
const FString Owner(TEXT("repair-owner")), Other(TEXT("repair-other"));
// These bot fixtures exercise ordinary paid instant-repair decisions.
struct FSettingsGuard
{
    UBYMSettings* S = GetMutableDefault<UBYMSettings>();
    const int32 Bots = S->RivalBotCount, BeginnerPercent = S->BeginnerRivalPercent, Cells = S->YardCells, Floor = S->ResourceStorageFloor, Limit = S->MaxBuildingsPerYard;
    const float Production = S->ResourceProductionMultiplier, Construction = S->ConstructionTimeMultiplier;
    FSettingsGuard() { S->RivalBotCount = 0; S->BeginnerRivalPercent = 0; S->YardCells = 100; S->ResourceStorageFloor = 100000; S->ResourceProductionMultiplier = 0; S->ConstructionTimeMultiplier = 1; S->MaxBuildingsPerYard = 1000; }
    ~FSettingsGuard() { S->RivalBotCount = Bots; S->BeginnerRivalPercent = BeginnerPercent; S->YardCells = Cells; S->ResourceStorageFloor = Floor; S->ResourceProductionMultiplier = Production; S->ConstructionTimeMultiplier = Construction; S->MaxBuildingsPerYard = Limit; }
};
FObject Obj() { return MakeShared<FJsonObject>(); }
FObject Decode(const FString& Text) { FObject O; FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), O); return O; }
FString Encode(const FObject& O) { FString Text; FJsonSerializer::Serialize(O.ToSharedRef(), TJsonWriterFactory<>::Create(&Text)); return Text; }
FObject Clone(const FObject& O) { return Decode(Encode(O)); }
FObject Child(const FObject& O, const TCHAR* K) { const FObject* P = nullptr; return O && O->TryGetObjectField(K, P) && P ? *P : FObject(); }
const FArray& Array(const FObject& O, const TCHAR* K) { static FArray Empty; const FArray* A = nullptr; return O && O->TryGetArrayField(K, A) && A ? *A : Empty; }
double Num(const FObject& O, const TCHAR* K) { double N = 0; if (O) O->TryGetNumberField(K, N); return N; }
FString Str(const FObject& O, const TCHAR* K) { FString V; if (O) O->TryGetStringField(K, V); return V; }
bool Flag(const FObject& O, const TCHAR* K) { bool B = false; if (O) O->TryGetBoolField(K, B); return B; }
bool Accepted(const FString& Reply) { return Flag(Decode(Reply), TEXT("ok")); }
FObject SavedYard(const FObject& Save, const FString& Id = Owner) { for (const auto& V : Array(Save, TEXT("yards"))) if (Str(V->AsObject(), TEXT("id")) == Id) return V->AsObject(); return nullptr; }
FObject Building(const FObject& Yard, int32 Type) { for (const auto& V : Array(Yard, TEXT("buildings"))) if (Num(V->AsObject(), TEXT("type")) == Type) return V->AsObject(); return nullptr; }
FObject NamedBuilding(const FObject& Yard, const FString& Id) { for (const auto& V : Array(Yard, TEXT("buildings"))) if (Str(V->AsObject(), TEXT("id")) == Id) return V->AsObject(); return nullptr; }
FObject Snapshot(const FBYMSimulation& S, const FString& Id = Owner, const FString& View = FString()) { return Decode(S.Snapshot(Id, View)); }
FObject Home(const FBYMSimulation& S) { return Child(Snapshot(S), TEXT("home")); }
FObject Yard(const FBYMSimulation& S) { return Child(Snapshot(S), TEXT("yard")); }
FObject Shop(const FBYMSimulation& S) { return Child(Home(S), TEXT("shop")); }
FObject Fix(const FBYMSimulation& S) { const FObject ShopObject = Shop(S); for (const auto& V : Array(ShopObject, TEXT("products"))) if (Str(V->AsObject(), TEXT("code")) == TEXT("FIX")) return V->AsObject(); return nullptr; }
FObject Request(const FObject& Quote)
{
    FObject P = Obj(); P->SetStringField(TEXT("code"), TEXT("FIX")); P->SetNumberField(TEXT("revision"), Num(Quote, TEXT("revision")));
    P->SetNumberField(TEXT("maxPrice"), Num(Quote, TEXT("price"))); P->SetStringField(TEXT("repairKey"), Str(Quote, TEXT("repairKey")));
    P->SetNumberField(TEXT("maxDamage"), Num(Quote, TEXT("missingHealth"))); P->SetNumberField(TEXT("maxCount"), Num(Quote, TEXT("damagedCount"))); return P;
}
bool Buy(FBYMSimulation& S) { return Accepted(S.Execute(Owner, TEXT("shopBuy"), Encode(Request(Fix(S))))); }
bool Load(FAutomationTestBase& T, FBYMSimulation& S, const FObject& Save)
{
    FString Error; if (!S.Initialize(Save, Error)) { T.AddError(Error); return false; }
    // A future-but-valid fixture epoch prevents native wall-clock loading time
    // from consuming repair seconds before an exact boundary assertion.
    S.Tick(Num(SavedYard(Save), TEXT("lastEconomy")), 0); return true;
}
FObject Fixture(FAutomationTestBase& T, bool WithStore = true)
{
    FBYMSimulation Seed; FString Error;
    if (!Seed.Initialize(nullptr, Error) || !Seed.AddPlayer(Owner, Owner, Error) || !Seed.AddPlayer(Other, Other, Error)) { T.AddError(Error); return nullptr; }
    FObject Save = Seed.Serialize(), Y = SavedYard(Save);
    for (const int32 Type : {1, 8, 13, 14, 15}) if (!Building(Y, Type))
    { T.AddError(FString::Printf(TEXT("Repair fixture is missing starter building%d"), Type)); return nullptr; }
    const double Epoch = Num(Snapshot(Seed), TEXT("now")) + 600.;
    for (const auto& Value : Array(Save, TEXT("yards")))
    {
        const FObject Item = Value->AsObject(); Item->SetNumberField(TEXT("lastEconomy"), Epoch); Item->SetNumberField(TEXT("shieldUntil"), 0);
        Child(Item, TEXT("economy"))->SetArrayField(TEXT("mushrooms"), FArray());
    }
    Child(Y, TEXT("economy"))->SetNumberField(TEXT("shiny"), 1000);
    if (WithStore)
    {
        FObject Store = Clone(Building(Y, 13)); Store->SetStringField(TEXT("id"), TEXT("repair-store")); Store->SetNumberField(TEXT("type"), 12);
        Store->SetNumberField(TEXT("x"), 1); Store->SetNumberField(TEXT("y"), 1); Store->SetNumberField(TEXT("hp"), 4000);
        FArray Items = Array(Y, TEXT("buildings")); Items.Add(MakeShared<FJsonValueObject>(Store)); Y->SetArrayField(TEXT("buildings"), Items);
    }
    return Save;
}
void Damage(const FObject& Y, int32 Type, double HP, bool Repairing)
{ const FObject B = Building(Y, Type); B->SetNumberField(TEXT("hp"), HP); B->SetBoolField(TEXT("repairing"), Repairing); }
void Work(const FObject& Save, const FObject& B, int32 Level, const FString& Id, double Remaining)
{
    SavedYard(Save)->RemoveField(TEXT("workerState"));
    B->SetNumberField(TEXT("level"), Level); B->SetNumberField(TEXT("targetLevel"), Level + 1);
    B->SetStringField(TEXT("jobId"), Id); B->SetNumberField(TEXT("workRemaining"), Remaining); B->SetNumberField(TEXT("readyAt"), 0);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMInstantRepairSourcePriceTest, "BackyardMMO.InstantRepair.SourceLongJobSumAndIntegerBoundary", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FBYMInstantRepairSourcePriceTest::RunTest(const FString& Parameters)
{
    FSettingsGuard Guard; const FObject Save = Fixture(*this); if (!Save) return false; const FObject Y = SavedYard(Save);
    Damage(Y, 14, 1200, true); Damage(Y, 8, 0, true); Damage(Y, 15, 0, true); Damage(Y, 13, 0, true); Damage(Y, 12, 0, true);
    FBYMSimulation S; if (!Load(*this, S, Save)) return false; const FObject P = Fix(S);
    TestEqual(TEXT("Five active source repair jobs are counted"), Num(P, TEXT("repairCount")), 5.);
    TestEqual(TEXT("Only two source jobs exceed five minutes"), Num(P, TEXT("longRepairCount")), 2.);
    TestEqual(TEXT("Town Hall311 plus Locker444 source integer seconds"), Num(P, TEXT("billableSeconds")), 755.);
    TestEqual(TEXT("Short active repairs appear in time saved but not price"), Num(P, TEXT("remaining")), 924.);
    TestEqual(TEXT("Source total time price5 plus two10Shiny surcharges"), Num(P, TEXT("price")), 25.);
    TestTrue(TEXT("Completed destroyed Store allows the source force shortcut"), Flag(P, TEXT("canBuy")));
    TestTrue(TEXT("Ordinary Store remains unavailable while destroyed"), !Flag(Shop(S), TEXT("storeAvailable")));
    const double XP = Num(SavedYard(S.Serialize()), TEXT("earnedExperience"));
    TestTrue(TEXT("Host repairs the yard using the source quote"), Buy(S));
    TestEqual(TEXT("Wallet charged once"), Num(Shop(S), TEXT("shiny")), 975.);
    TestEqual(TEXT("Repair awards no construction experience"), Num(SavedYard(S.Serialize()), TEXT("earnedExperience")), XP);
    TestEqual(TEXT("All damaged structures restored"), Num(Fix(S), TEXT("damagedCount")), 0.);
    TestFalse(TEXT("No second repair can be bought after completion"), Flag(Fix(S), TEXT("canBuy")));
    for (const double HP : {1291.1, 1291.})
    {
        const FObject Edge = Fixture(*this); if (!Edge) return false; Damage(SavedYard(Edge), 14, HP, true);
        FBYMSimulation Boundary; if (!Load(*this, Boundary, Edge)) return false;
        TestEqual(TEXT("Source int truncation distinguishes300fractional and301seconds"), Num(Fix(Boundary), TEXT("price")), HP > 1291. ? 0. : 12.);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMRepairAllFreeFlowTest, "BackyardMMO.InstantRepair.FreeBatchAndDirectStoreSourceBehavior", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FBYMRepairAllFreeFlowTest::RunTest(const FString& Parameters)
{
    FSettingsGuard Guard; FObject Save = Fixture(*this, false); if (!Save) return false;
    Damage(SavedYard(Save), 14, 0, false); Damage(SavedYard(Save), 13, 0, false);
    FBYMSimulation S; if (!Load(*this, S, Save)) return false;
    const double XP = Num(SavedYard(S.Serialize()), TEXT("earnedExperience"));
    TestTrue(TEXT("Free batch repair requires no General Store"), Flag(Shop(S), TEXT("canStartAllRepairs")));
    TestTrue(TEXT("Batch repair starts through ordinary owner command"), Accepted(S.Execute(Owner, TEXT("repairAll"), TEXT("{}"))));
    TestEqual(TEXT("Batch does not instantly restore health"), Num(Building(Yard(S), 14), TEXT("hp")), 0.);
    TestTrue(TEXT("Every damaged idle structure begins repairing"), Flag(Building(Yard(S), 14), TEXT("repairing")) && Flag(Building(Yard(S), 13), TEXT("repairing")));
    TestEqual(TEXT("Batch is free"), Num(Shop(S), TEXT("shiny")), 1000.);
    TestEqual(TEXT("Batch grants no experience"), Num(SavedYard(S.Serialize()), TEXT("earnedExperience")), XP);
    TestFalse(TEXT("Duplicate batch cannot restart its jobs"), Accepted(S.Execute(Owner, TEXT("repairAll"), TEXT("{}"))));
    TestFalse(TEXT("Instant repair still needs a completed Store"), Flag(Fix(S), TEXT("canBuy")));
    const double Start = Num(Snapshot(S), TEXT("now")); S.Tick(Start + 1, 0);
    TestEqual(TEXT("Town Hall heals at original ceil4000over480 rate"), Num(Building(Yard(S), 14), TEXT("hp")), 9.);
    Save = Fixture(*this); if (!Save) return false;
    Damage(SavedYard(Save), 13, 0, true); Damage(SavedYard(Save), 14, 0, false);
    FBYMSimulation Direct; if (!Load(*this, Direct, Save)) return false;
    TestEqual(TEXT("Direct source FIX prices only its one short active job"), Num(Fix(Direct), TEXT("repairCount")), 1.);
    TestEqual(TEXT("Source direct purchase includes the other idle damaged structure"), Num(Fix(Direct), TEXT("damagedCount")), 2.);
    TestEqual(TEXT("All-short active jobs are free in original source"), Num(Fix(Direct), TEXT("price")), 0.);
    TestTrue(TEXT("Original direct store path repairs all damaged structures"), Buy(Direct));
    TestEqual(TEXT("Idle damaged Town Hall is included by source BuyB"), Num(Building(Yard(Direct), 14), TEXT("hp")), 4000.);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMInstantRepairPreserveWorkTest, "BackyardMMO.InstantRepair.PaidWorkQueueStockAndRestart", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FBYMInstantRepairPreserveWorkTest::RunTest(const FString& Parameters)
{
    FSettingsGuard Guard; FObject Save = Fixture(*this); if (!Save) return false; FBYMSimulation Seed; if (!Load(*this, Seed, Save)) return false;
    FObject Train = Obj(); Train->SetStringField(TEXT("type"), TEXT("C1")); Train->SetNumberField(TEXT("count"), 2); Train->SetStringField(TEXT("building"), Str(Building(Yard(Seed), 13), TEXT("id")));
    TestTrue(TEXT("Fixture queues genuinely paid Hatchery monsters"), Accepted(Seed.Execute(Owner, TEXT("train"), Encode(Train))));
    Save = Seed.Serialize(); const FObject Y = SavedYard(Save);
    Work(Save, Building(Y, 15), 1, TEXT("repair-upgrade"), 123); Damage(Y, 15, 0, true);
    FObject New = Clone(Building(Y, 1)); New->SetStringField(TEXT("id"), TEXT("repair-construction")); New->SetNumberField(TEXT("x"), 10); New->SetNumberField(TEXT("y"), 1);
    Work(Save, New, 0, TEXT("repair-build-job"), 31); New->SetNumberField(TEXT("hp"), 0); New->SetBoolField(TEXT("repairing"), true); New->SetNumberField(TEXT("stored"), 0);
    FArray Buildings = Array(Y, TEXT("buildings")); Buildings.Add(MakeShared<FJsonValueObject>(New)); Y->SetArrayField(TEXT("buildings"), Buildings);
    Damage(Y, 13, 0, true); Damage(Y, 1, 0, true); Building(Y, 1)->SetNumberField(TEXT("stored"), 100); Building(Y, 1)->SetNumberField(TEXT("productionRemaining"), 7);
    FBYMSimulation S; if (!Load(*this, S, Save)) return false;
    const FObject Before = SavedYard(S.Serialize()); const FString Queue = Encode(Child(Array(Before, TEXT("hatcheries"))[0]->AsObject(), TEXT("active")));
    const double XP = Num(Before, TEXT("earnedExperience")); const FString Workers = Encode(Child(Before, TEXT("workerState")));
    TestTrue(TEXT("FIX accepts damaged construction, upgrade and Hatchery"), Buy(S));
    const FObject After = SavedYard(S.Serialize());
    TestEqual(TEXT("Paid upgrade level stays incomplete"), Num(Building(After, 15), TEXT("level")), 1.);
    TestEqual(TEXT("Paid upgrade work stays unchanged"), Num(Building(After, 15), TEXT("workRemaining")), 123.);
    TestEqual(TEXT("Paid construction stays levelzero"), Num(NamedBuilding(After, TEXT("repair-construction")), TEXT("level")), 0.);
    TestEqual(TEXT("Paid construction keeps remaining work"), Num(NamedBuilding(After, TEXT("repair-construction")), TEXT("workRemaining")), 31.);
    TestEqual(TEXT("Original job identity survives repair"), Str(Building(After, 15), TEXT("jobId")), FString(TEXT("repair-upgrade")));
    TestEqual(TEXT("Worker reservations survive instant repair"), Encode(Child(After, TEXT("workerState"))), Workers);
    TestEqual(TEXT("Paid active incubation survives repair"), Encode(Child(Array(After, TEXT("hatcheries"))[0]->AsObject(), TEXT("active"))), Queue);
    TestEqual(TEXT("Collected stock is not manufactured or discarded"), Num(Building(After, 1), TEXT("stored")), 100.);
    TestEqual(TEXT("Collector countdown is retained"), Num(Building(After, 1), TEXT("productionRemaining")), 7.);
    TestEqual(TEXT("No duplicated job XP on repair"), Num(After, TEXT("earnedExperience")), XP);
    FBYMSimulation Reload; if (!Load(*this, Reload, S.Serialize())) return false;
    TestEqual(TEXT("Full repaired health survives restart"), Num(Building(Yard(Reload), 13), TEXT("hp")), 4000.);
    TestEqual(TEXT("Repair does not complete an unfinished building on reload"), Num(NamedBuilding(SavedYard(Reload.Serialize()), TEXT("repair-construction")), TEXT("workRemaining")), 31.);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMInstantRepairQuoteTest, "BackyardMMO.InstantRepair.ConsentBoundsReplayAndMonotonicProgress", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FBYMInstantRepairQuoteTest::RunTest(const FString& Parameters)
{
    FSettingsGuard Guard; const FObject Save = Fixture(*this); if (!Save) return false; Damage(SavedYard(Save), 14, 0, true);
    FBYMSimulation S; if (!Load(*this, S, Save)) return false; const FObject Old = Request(Fix(S));
    for (const TCHAR* Field : {TEXT("repairKey"), TEXT("maxDamage"), TEXT("maxCount"), TEXT("revision"), TEXT("maxPrice")})
    { FObject Bad = Clone(Old); Bad->RemoveField(Field); TestFalse(TEXT("Missing consent field is rejected without spending"), Accepted(S.Execute(Owner, TEXT("shopBuy"), Encode(Bad)))); }
    FObject Bad = Clone(Old); Bad->SetNumberField(TEXT("maxPrice"), 0); TestFalse(TEXT("Increased price needs renewed consent"), Accepted(S.Execute(Owner, TEXT("shopBuy"), Encode(Bad))));
    Bad = Clone(Old); Bad->SetNumberField(TEXT("maxDamage"), 1); TestFalse(TEXT("Increased damage needs renewed consent"), Accepted(S.Execute(Owner, TEXT("shopBuy"), Encode(Bad))));
    Bad = Clone(Old); Bad->SetNumberField(TEXT("revision"), .5); TestFalse(TEXT("Fractional revisions are invalid"), Accepted(S.Execute(Owner, TEXT("shopBuy"), Encode(Bad))));
    const double Begin = Num(Snapshot(S), TEXT("now")); S.Tick(Begin + 20, 0);
    TestEqual(TEXT("Normal health progress preserves identity token"), Str(Fix(S), TEXT("repairKey")), Str(Old, TEXT("repairKey")));
    TestTrue(TEXT("Unchanged scope with lower damage/time accepts original consent"), Accepted(S.Execute(Owner, TEXT("shopBuy"), Encode(Old))));
    const double Wallet = Num(Shop(S), TEXT("shiny")); TestFalse(TEXT("Successful consent cannot be replayed"), Accepted(S.Execute(Owner, TEXT("shopBuy"), Encode(Old))));
    FBYMSimulation Reload; if (!Load(*this, Reload, S.Serialize())) return false;
    TestFalse(TEXT("Replay remains stale after host reload"), Accepted(Reload.Execute(Owner, TEXT("shopBuy"), Encode(Old))));
    TestEqual(TEXT("Replay never deducts again"), Num(Shop(Reload), TEXT("shiny")), Wallet);
    FObject Changed = Clone(Save); Building(SavedYard(Changed), 14)->SetStringField(TEXT("id"), TEXT("different-town-identity"));
    FBYMSimulation ChangedIdentity; if (!Load(*this, ChangedIdentity, Changed)) return false;
    TestFalse(TEXT("Equal aggregate damage with different building identity is rejected"), Accepted(ChangedIdentity.Execute(Owner, TEXT("shopBuy"), Encode(Old))));
    Changed = Clone(Save); Damage(SavedYard(Changed), 13, 0, true); FBYMSimulation More;
    if (!Load(*this, More, Changed)) return false; TestFalse(TEXT("Additional damaged buildings require a new quote"), Accepted(More.Execute(Owner, TEXT("shopBuy"), Encode(Old))));
    Changed = Clone(Save); Child(SavedYard(Changed), TEXT("economy"))->SetNumberField(TEXT("shiny"), 0); FBYMSimulation Broke;
    if (!Load(*this, Broke, Changed)) return false; TestFalse(TEXT("Host wallet determines affordability"), Buy(Broke));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMInstantRepairOwnershipTest, "BackyardMMO.InstantRepair.AuthenticatedScopeBattleAndPrivacy", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FBYMInstantRepairOwnershipTest::RunTest(const FString& Parameters)
{
    FSettingsGuard Guard; FObject Save = Fixture(*this); if (!Save) return false;
    Damage(SavedYard(Save), 13, 0, true); Damage(SavedYard(Save, Other), 13, 0, false);
    FBYMSimulation S; if (!Load(*this, S, Save)) return false;
    FObject Spoof = Request(Fix(S)); Spoof->SetStringField(TEXT("target"), Other); Spoof->SetStringField(TEXT("owner"), Other);
    TestTrue(TEXT("Client target cannot redirect the owner-bound purchase"), Accepted(S.Execute(Owner, TEXT("shopBuy"), Encode(Spoof))));
    TestEqual(TEXT("Foreign yard health stays damaged"), Num(Building(SavedYard(S.Serialize(), Other), 13), TEXT("hp")), 0.);
    TestFalse(TEXT("Rival view exposes no private shop repair data"), Child(Child(Snapshot(S, Other, Owner), TEXT("yard")), TEXT("shop")).IsValid());
    Save = Fixture(*this); if (!Save) return false; Damage(SavedYard(Save), 13, 0, true); Child(SavedYard(Save, Other), TEXT("army"))->SetNumberField(TEXT("C1"), 1);
    FBYMSimulation Battle; if (!Load(*this, Battle, Save)) return false; const FObject Quote = Request(Fix(Battle));
    FObject Attack = Obj(); Attack->SetStringField(TEXT("target"), Owner);
    TestTrue(TEXT("Actual rival invasion creates busy defender state"), Accepted(Battle.Execute(Other, TEXT("invade"), Encode(Attack))));
    TestFalse(TEXT("Instant repairs cannot alter an active defense"), Accepted(Battle.Execute(Owner, TEXT("shopBuy"), Encode(Quote))));
    TestFalse(TEXT("Batch repairs cannot start during an active defense"), Accepted(Battle.Execute(Owner, TEXT("repairAll"), TEXT("{}"))));
    TestEqual(TEXT("Rejected battle purchase retains wallet"), Num(Shop(Battle), TEXT("shiny")), 1000.);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMInstantRepairBotTest, "BackyardMMO.InstantRepair.RivalPaidPurchaseBudgetAndCadence", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FBYMInstantRepairBotTest::RunTest(const FString& Parameters)
{
    FSettingsGuard Guard; const FObject Base = Fixture(*this); if (!Base) return false; Guard.S->RivalBotCount = 1;
    auto Rival = [&](double Shiny, int32 Decision)
    {
        FObject Save = Clone(Base), Y = SavedYard(Save); Y->SetBoolField(TEXT("bot"), true); Y->SetNumberField(TEXT("layoutRevision"), 1);
        Y->SetNumberField(TEXT("decisions"), Decision); Y->SetNumberField(TEXT("nextDecision"), 0); Child(Y, TEXT("economy"))->SetNumberField(TEXT("shiny"), Shiny);
        Damage(Y, 14, 0, true); return Save;
    };
    FBYMSimulation S; if (!Load(*this, S, Rival(263, 46))) return false;
    TestEqual(TEXT("Original fully destroyed Town Hall repair costs13Shiny"), Num(Fix(S), TEXT("price")), 13.);
    S.Tick(Num(Snapshot(S), TEXT("now")) + .01, 60);
    TestEqual(TEXT("Normal rival decision uses the same paid FIX command"), Num(Shop(S), TEXT("shiny")), 250.);
    TestEqual(TEXT("Rival repaired its damaged Town Hall"), Num(Building(Yard(S), 14), TEXT("hp")), 4000.);
    TestEqual(TEXT("Rival purchase increments the common once-only revision"), Num(Fix(S), TEXT("revision")), 1.);
    FBYMSimulation Reload; if (!Load(*this, Reload, S.Serialize())) return false; TestEqual(TEXT("Rival wallet and repair persist"), Num(Shop(Reload), TEXT("shiny")), 250.);
    FBYMSimulation Reserve; if (!Load(*this, Reserve, Rival(262, 46))) return false; Reserve.Tick(Num(Snapshot(Reserve), TEXT("now")) + .01, 60);
    TestEqual(TEXT("Repair policy preserves at least250Shiny"), Num(Shop(Reserve), TEXT("shiny")), 262.);
    TestEqual(TEXT("Insufficient policy budget gives no free instant repair"), Num(Fix(Reserve), TEXT("revision")), 0.);
    FBYMSimulation Cadence; if (!Load(*this, Cadence, Rival(1000, 45))) return false; Cadence.Tick(Num(Snapshot(Cadence), TEXT("now")) + .01, 60);
    TestEqual(TEXT("Ordinary adjacent decision does not buy repair"), Num(Fix(Cadence), TEXT("revision")), 0.);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMInstantRepairMaximumYardTest, "BackyardMMO.InstantRepair.MaximumYardQuoteFitsCommandBudget", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FBYMInstantRepairMaximumYardTest::RunTest(const FString& Parameters)
{
    FSettingsGuard Guard; const FObject Save = Fixture(*this); if (!Save) return false; FBYMSimulation Seed; if (!Load(*this, Seed, Save)) return false;
    const FObject Y = SavedYard(Save), Bounds = Yard(Seed); FArray Buildings = Array(Y, TEXT("buildings")); const FArray Original = Array(Bounds, TEXT("buildings"));
    const int32 MinX = static_cast<int32>(Num(Bounds, TEXT("minX"))), MinY = static_cast<int32>(Num(Bounds, TEXT("minY")));
    const int32 MaxX = static_cast<int32>(Num(Bounds, TEXT("maxX"))), MaxY = static_cast<int32>(Num(Bounds, TEXT("maxY")));
    for (const auto& V : Buildings) { V->AsObject()->SetNumberField(TEXT("hp"), 0); V->AsObject()->SetBoolField(TEXT("repairing"), true); }
    for (int32 PosY = MinY + 1; PosY + 3 < MaxY && Buildings.Num() < 1000; PosY += 3) for (int32 X = MinX + 1; X + 3 < MaxX && Buildings.Num() < 1000; X += 3)
    {
        bool Overlaps = false;
        for (const auto& V : Original)
        {
            const FObject B = V->AsObject(); const double BX = Num(B, TEXT("x")), BY = Num(B, TEXT("y")), Size = Num(B, TEXT("size"));
            if (X < BX + Size && X + 3 > BX && PosY < BY + Size && PosY + 3 > BY) { Overlaps = true; break; }
        }
        if (Overlaps) continue;
        FObject Wall = Clone(Building(Y, 1)); Wall->SetStringField(TEXT("id"), FString::Printf(TEXT("large-repair-wall-%04d"), Buildings.Num()));
        Wall->SetNumberField(TEXT("type"), 17); Wall->SetNumberField(TEXT("x"), X); Wall->SetNumberField(TEXT("y"), PosY);
        Wall->SetNumberField(TEXT("productionRemaining"), 0); Wall->SetNumberField(TEXT("stored"), 0); Buildings.Add(MakeShared<FJsonValueObject>(Wall));
    }
    TestEqual(TEXT("Fixture reaches supported maximum1000structures"), Buildings.Num(), 1000); Y->SetArrayField(TEXT("buildings"), Buildings);
    FBYMSimulation Large; if (!Load(*this, Large, Save)) return false;
    const FObject P = Fix(Large); TestEqual(TEXT("Every damaged building is included"), Num(P, TEXT("damagedCount")), 1000.);
    const FString Payload = Encode(Request(P)); TestTrue(TEXT("Maximum-yard consent stays below existing command hardlimit"), Payload.Len() < 1024);
    TestTrue(TEXT("Compact identity detector remains bounded"), Str(P, TEXT("repairKey")).Len() <= 24);
    TestTrue(TEXT("The complete large-yard quote executes"), Buy(Large));
    TestEqual(TEXT("The actual purchase restores all1000structures"), Num(Fix(Large), TEXT("damagedCount")), 0.);
    return true;
}
}
#endif
