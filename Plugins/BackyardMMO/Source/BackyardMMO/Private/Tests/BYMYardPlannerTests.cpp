#include "BYMSimulation.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "BYMSettings.h"
#include "Dom/JsonValue.h"
#include "Misc/AutomationTest.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"

namespace BYMYardPlannerTests
{
using FObject = TSharedPtr<FJsonObject>;
using FArray = TArray<TSharedPtr<FJsonValue>>;
const FString Owner(TEXT("planner-owner")), Other(TEXT("planner-other"));
FObject Obj() { return MakeShared<FJsonObject>(); }
FObject Decode(const FString& Text) { FObject Value; FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), Value); return Value; }
FString Encode(const FObject& Value) { FString Text; FJsonSerializer::Serialize(Value.ToSharedRef(), TJsonWriterFactory<>::Create(&Text)); return Text; }
FObject Clone(const FObject& Value) { return Decode(Encode(Value)); }
FObject Child(const FObject& Value, const TCHAR* Key) { const FObject* Result = nullptr; return Value && Value->TryGetObjectField(Key, Result) && Result ? *Result : FObject(); }
FArray Array(const FObject& Value, const TCHAR* Key) { const FArray* Result = nullptr; return Value && Value->TryGetArrayField(Key, Result) && Result ? *Result : FArray(); }
double Number(const FObject& Value, const TCHAR* Key) { double Result = 0; if (Value) Value->TryGetNumberField(Key, Result); return Result; }
FString String(const FObject& Value, const TCHAR* Key) { FString Result; if (Value) Value->TryGetStringField(Key, Result); return Result; }
bool Flag(const FObject& Value, const TCHAR* Key) { bool Result = false; if (Value) Value->TryGetBoolField(Key, Result); return Result; }
bool Accepted(const FString& Reply) { return Flag(Decode(Reply), TEXT("ok")); }
FObject Yard(const FObject& Save, const FString& Id = Owner) { for (const auto& V : Array(Save, TEXT("yards"))) if (String(V->AsObject(), TEXT("id")) == Id) return V->AsObject(); return nullptr; }
FObject Building(const FObject& Y, int32 Type) { for (const auto& V : Array(Y, TEXT("buildings"))) if (Number(V->AsObject(), TEXT("type")) == Type) return V->AsObject(); return nullptr; }
FObject Snapshot(const FBYMSimulation& Sim, const FString& Id = Owner) { return Decode(Sim.Snapshot(Id, FString())); }
FObject View(const FBYMSimulation& Sim, const FString& Id = Owner) { return Child(Snapshot(Sim, Id), TEXT("yard")); }
FObject Home(const FBYMSimulation& Sim, const FString& Id = Owner) { return Child(Snapshot(Sim, Id), TEXT("home")); }
FObject Planner(const FBYMSimulation& Sim, const FString& Id = Owner) { return Child(Home(Sim, Id), TEXT("planner")); }
struct FGuard
{
    UBYMSettings* S = GetMutableDefault<UBYMSettings>();
    const int32 Bots = S->RivalBotCount, Cells = S->YardCells, Starting = S->StartingResources, Floor = S->ResourceStorageFloor;
    const float Construction = S->ConstructionTimeMultiplier, Production = S->ResourceProductionMultiplier;
    FGuard() { S->RivalBotCount = 0; S->YardCells = 100; S->StartingResources = 1000000; S->ResourceStorageFloor = 1000000; S->ConstructionTimeMultiplier = 1; S->ResourceProductionMultiplier = 0; }
    ~FGuard() { S->RivalBotCount = Bots; S->YardCells = Cells; S->StartingResources = Starting; S->ResourceStorageFloor = Floor; S->ConstructionTimeMultiplier = Construction; S->ResourceProductionMultiplier = Production; }
};
bool Load(FAutomationTestBase& Test, FBYMSimulation& Sim, const FObject& Save) { FString Error; if (Sim.Initialize(Save, Error)) return true; Test.AddError(Error); return false; }
FObject Seed(FAutomationTestBase& Test)
{
    FBYMSimulation Sim; FString Error;
    if (!Sim.Initialize(nullptr, Error) || !Sim.AddPlayer(Owner, Owner, Error) || !Sim.AddPlayer(Other, Other, Error)) { Test.AddError(Error); return nullptr; }
    FObject Save = Sim.Serialize();
    for (const auto& Value : Array(Save, TEXT("yards"))) Child(Value->AsObject(), TEXT("economy"))->SetArrayField(TEXT("mushrooms"), FArray());
    return Save;
}
FObject AddPlanner(const FObject& Y)
{
    FObject B = Clone(Building(Y, 13)); B->SetStringField(TEXT("id"), String(Y, TEXT("id")) + TEXT("-planner"));
    B->SetNumberField(TEXT("type"), 10); B->SetNumberField(TEXT("hp"), 16000); B->SetNumberField(TEXT("x"), 80); B->SetNumberField(TEXT("y"), 80);
    FArray Items = Array(Y, TEXT("buildings")); Items.Add(MakeShared<FJsonValueObject>(B)); Y->SetArrayField(TEXT("buildings"), Items); return B;
}
FObject Move(const FObject& B, double X, double PosY)
{
    FObject P = Obj(); P->SetStringField(TEXT("building"), String(B, TEXT("id")));
    P->SetNumberField(TEXT("x"), X); P->SetNumberField(TEXT("y"), PosY);
    P->SetNumberField(TEXT("expectedX"), Number(B, TEXT("x"))); P->SetNumberField(TEXT("expectedY"), Number(B, TEXT("y"))); return P;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMPlannerDiscoveryTest, "BackyardMMO.YardPlanner.SourceDiscoveryAndNormalMove", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FBYMPlannerDiscoveryTest::RunTest(const FString& Parameters)
{
    FGuard Guard; FObject Save = Seed(*this); if (!Save) return false; FBYMSimulation Sim; if (!Load(*this, Sim, Save)) return false;
    const FObject State = Snapshot(Sim), Option = Child(Child(State, TEXT("buildOptions")), TEXT("10"));
    bool Advertised = false; for (const auto& Value : Array(State, TEXT("buildableTypes"))) if (Value->AsNumber() == 10) Advertised = true;
    TestTrue(TEXT("Original Yard Planner appears in host construction catalogue even while locked"), Advertised);
    TestTrue(TEXT("Planner construction has an authoritative option"), Option.IsValid());
    TestFalse(TEXT("Town Hall 1 cannot construct the source TH3 planner"), Flag(Option, TEXT("canBuild")));
    TestFalse(TEXT("Missing planner cannot open"), Flag(Planner(Sim), TEXT("available")));
    TestTrue(TEXT("Missing planner tells the player how to unlock it"), String(Planner(Sim), TEXT("reason")).Contains(TEXT("Town Hall level 3")));
    const FObject B = Building(View(Sim), 1), Request = Move(B, 80, 60);
    TestFalse(TEXT("Planner command cannot bypass the missing structure"), Accepted(Sim.Execute(Owner, TEXT("plannerMove"), Encode(Request))));
    TestTrue(TEXT("Ordinary moving remains available without a planner"), Accepted(Sim.Execute(Owner, TEXT("move"), Encode(Request))));
    TestEqual(TEXT("Ordinary movement still commits to host state"), Number(Building(View(Sim), 1), TEXT("x")), 80.);
    TestFalse(TEXT("Public yard does not duplicate private planner controls"), View(Sim)->HasField(TEXT("planner")));
    TestFalse(TEXT("Derived planner controls are not stored as a new save subsystem"), Yard(Sim.Serialize())->HasField(TEXT("planner")));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMPlannerConstructionTest, "BackyardMMO.YardPlanner.SourceConstructionCostTimeAndAccess", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FBYMPlannerConstructionTest::RunTest(const FString& Parameters)
{
    FGuard Guard; FObject Save = Seed(*this); if (!Save) return false;
    FObject Town = Building(Yard(Save), 14); Town->SetNumberField(TEXT("level"), 3); Town->SetNumberField(TEXT("targetLevel"), 3); Town->SetNumberField(TEXT("hp"), 20000);
    FBYMSimulation Sim; if (!Load(*this, Sim, Save)) return false;
    FObject P = Obj(); P->SetNumberField(TEXT("type"), 10); P->SetNumberField(TEXT("x"), 80); P->SetNumberField(TEXT("y"), 80);
    const double Twigs = Number(Child(Home(Sim), TEXT("resources")), TEXT("twigs")), Pebbles = Number(Child(Home(Sim), TEXT("resources")), TEXT("pebbles"));
    TestTrue(TEXT("TH3 host constructs the real source building"), Accepted(Sim.Execute(Owner, TEXT("build"), Encode(P))));
    TestEqual(TEXT("Original Twig cost is charged"), Number(Child(Home(Sim), TEXT("resources")), TEXT("twigs")), Twigs - 250000.);
    TestEqual(TEXT("Original Pebble cost is charged"), Number(Child(Home(Sim), TEXT("resources")), TEXT("pebbles")), Pebbles - 250000.);
    FObject B = Building(View(Sim), 10); TestTrue(TEXT("Construction creates a visible planner structure"), B.IsValid());
    TestEqual(TEXT("Original twelve-hour construction duration is retained"), Number(B, TEXT("workRemaining")), 43200.);
    TestFalse(TEXT("Paid but unfinished planner cannot open"), Flag(Planner(Sim), TEXT("available")));
    TestFalse(TEXT("Source quantity cap prevents another planner"), Accepted(Sim.Execute(Owner, TEXT("build"), Encode(P))));
    const double Now = Number(Snapshot(Sim), TEXT("now")); Sim.Tick(Now + 86400., 0.f);
    TestEqual(TEXT("Worker completes the source planner"), Number(Building(View(Sim), 10), TEXT("level")), 1.);
    TestTrue(TEXT("Completed full-health planner can open"), Flag(Planner(Sim), TEXT("available")));
    TestEqual(TEXT("Access metadata identifies the completed building"), String(Planner(Sim), TEXT("building")), String(Building(View(Sim), 10), TEXT("id")));
    TestFalse(TEXT("Single-level source planner has no invented upgrades"), Flag(Building(View(Sim), 10), TEXT("upgradeAvailable")));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMPlannerAuthorityTest, "BackyardMMO.YardPlanner.OwnershipCollisionAndStalePreview", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FBYMPlannerAuthorityTest::RunTest(const FString& Parameters)
{
    FGuard Guard; FObject Save = Seed(*this); if (!Save) return false; AddPlanner(Yard(Save)); AddPlanner(Yard(Save, Other));
    FBYMSimulation Sim; if (!Load(*this, Sim, Save)) return false;
    const FObject B = Building(View(Sim), 1), Good = Move(B, 80, 60); const FString Request = Encode(Good);
    TestFalse(TEXT("A different authenticated account cannot move this building"), Accepted(Sim.Execute(Other, TEXT("plannerMove"), Request)));
    FObject Bad = Clone(Good); Bad->RemoveField(TEXT("expectedX"));
    TestFalse(TEXT("Missing expected position rejects stale-prone requests"), Accepted(Sim.Execute(Owner, TEXT("plannerMove"), Encode(Bad))));
    Bad = Clone(Good); Bad->SetNumberField(TEXT("expectedY"), Number(B, TEXT("y")) + .25);
    TestFalse(TEXT("Fractional expected positions cannot be rounded into acceptance"), Accepted(Sim.Execute(Owner, TEXT("plannerMove"), Encode(Bad))));
    Bad = Clone(Good); Bad->SetNumberField(TEXT("x"), 80.25);
    TestFalse(TEXT("Existing integer placement grid is enforced"), Accepted(Sim.Execute(Owner, TEXT("plannerMove"), Encode(Bad))));
    Bad = Clone(Good); Bad->SetStringField(TEXT("x"), TEXT("80"));
    TestFalse(TEXT("Numeric strings are not accepted as coordinates"), Accepted(Sim.Execute(Owner, TEXT("plannerMove"), Encode(Bad))));
    Bad = Clone(Good); Bad->SetNumberField(TEXT("x"), 1e30);
    TestFalse(TEXT("Excessive coordinates reject before integer conversion"), Accepted(Sim.Execute(Owner, TEXT("plannerMove"), Encode(Bad))));
    TestFalse(TEXT("Non-JSON NaN cannot enter coordinate math"), Accepted(Sim.Execute(Owner, TEXT("plannerMove"), TEXT("{\"x\":NaN}"))));
    const FObject Town = Building(View(Sim), 14);
    TestFalse(TEXT("Buildings cannot overlap another footprint"), Accepted(Sim.Execute(Owner, TEXT("plannerMove"), Encode(Move(B, Number(Town, TEXT("x")), Number(Town, TEXT("y")))))));
    TestFalse(TEXT("Yard border keeps its existing deployment collar"), Accepted(Sim.Execute(Owner, TEXT("plannerMove"), Encode(Move(B, 0, 60)))));
    TestFalse(TEXT("Whole footprint must remain inside the yard"), Accepted(Sim.Execute(Owner, TEXT("plannerMove"), Encode(Move(B, Number(View(Sim), TEXT("maxX")) - Number(B, TEXT("size")), 60)))));
    const FString BeforeResources = Encode(Child(Home(Sim), TEXT("resources")));
    TestTrue(TEXT("Legal conditional planner move commits"), Accepted(Sim.Execute(Owner, TEXT("plannerMove"), Request)));
    TestEqual(TEXT("Accepted X reaches authoritative yard"), Number(Building(View(Sim), 1), TEXT("x")), 80.);
    TestEqual(TEXT("Accepted Y reaches authoritative yard"), Number(Building(View(Sim), 1), TEXT("y")), 60.);
    TestEqual(TEXT("Moving spends no resources"), Encode(Child(Home(Sim), TEXT("resources"))), BeforeResources);
    TestFalse(TEXT("Replaying an old drag cannot move the building again"), Accepted(Sim.Execute(Owner, TEXT("plannerMove"), Request)));
    Bad = Clone(Good); Bad->SetNumberField(TEXT("x"), 70);
    TestFalse(TEXT("Stale expected position cannot overwrite another accepted move"), Accepted(Sim.Execute(Owner, TEXT("plannerMove"), Encode(Bad))));
    TestEqual(TEXT("Stale requests leave the committed location intact"), Number(Building(View(Sim), 1), TEXT("x")), 80.);
    const FObject RivalView = Decode(Sim.Snapshot(Other, Owner));
    TestFalse(TEXT("Rival yard cannot expose private planner controls"), Child(RivalView, TEXT("yard"))->HasField(TEXT("planner")));
    TestEqual(TEXT("Rival viewer receives only their own planner identity"), String(Child(Child(RivalView, TEXT("home")), TEXT("planner")), TEXT("building")), Other + TEXT("-planner"));
    FBYMSimulation Reload; if (!Load(*this, Reload, Sim.Serialize())) return false;
    TestEqual(TEXT("Existing world save preserves planner X"), Number(Building(View(Reload), 1), TEXT("x")), 80.);
    TestEqual(TEXT("Existing world save preserves planner Y"), Number(Building(View(Reload), 1), TEXT("y")), 60.);
    TestTrue(TEXT("Planner entry remains available after reload"), Flag(Planner(Reload), TEXT("available")));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMPlannerUnavailableTest, "BackyardMMO.YardPlanner.DamageConstructionAndMushroomLocks", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FBYMPlannerUnavailableTest::RunTest(const FString& Parameters)
{
    FGuard Guard; const FObject Original = Seed(*this); if (!Original) return false; AddPlanner(Yard(Original));
    FObject Save = Clone(Original); Building(Yard(Save), 10)->SetNumberField(TEXT("hp"), 15999);
    FBYMSimulation Damaged; if (!Load(*this, Damaged, Save)) return false;
    TestFalse(TEXT("Damaged planner cannot open"), Flag(Planner(Damaged), TEXT("available")));
    TestFalse(TEXT("Damaged planner command is rejected independently of UI"), Accepted(Damaged.Execute(Owner, TEXT("plannerMove"), Encode(Move(Building(View(Damaged), 1), 80, 60)))));
    Save = Clone(Original); Building(Yard(Save), 1)->SetNumberField(TEXT("hp"), 499);
    FBYMSimulation TargetDamage; if (!Load(*this, TargetDamage, Save)) return false;
    TestTrue(TEXT("Healthy planner can still open with a damaged other building"), Flag(Planner(TargetDamage), TEXT("available")));
    TestFalse(TEXT("Planner respects the existing target full-health move rule"), Accepted(TargetDamage.Execute(Owner, TEXT("plannerMove"), Encode(Move(Building(View(TargetDamage), 1), 80, 60)))));
    Save = Clone(Original); FObject Work = Building(Yard(Save), 10);
    Work->SetNumberField(TEXT("level"), 0); Work->SetNumberField(TEXT("targetLevel"), 1); Work->SetStringField(TEXT("jobId"), TEXT("planner-construction")); Work->SetNumberField(TEXT("workRemaining"), 43200);
    Yard(Save)->RemoveField(TEXT("workerState")); FBYMSimulation Unfinished; if (!Load(*this, Unfinished, Save)) return false;
    TestFalse(TEXT("Unfinished planner cannot open despite its full construction HP"), Flag(Planner(Unfinished), TEXT("available")));
    Save = Clone(Original); FObject Mushroom = Obj(); Mushroom->SetStringField(TEXT("id"), TEXT("planner-mushroom")); Mushroom->SetNumberField(TEXT("x"), 80); Mushroom->SetNumberField(TEXT("y"), 60);
    Mushroom->SetNumberField(TEXT("frame"), 1); Mushroom->SetNumberField(TEXT("reward"), 0); Mushroom->SetBoolField(TEXT("picking"), false); Mushroom->SetNumberField(TEXT("pickFinishAt"), 0);
    FArray Mushrooms; Mushrooms.Add(MakeShared<FJsonValueObject>(Mushroom)); Child(Yard(Save), TEXT("economy"))->SetArrayField(TEXT("mushrooms"), Mushrooms);
    FBYMSimulation Obstacle; if (!Load(*this, Obstacle, Save)) return false;
    TestFalse(TEXT("Planner cannot move a building over mushroom footprint"), Accepted(Obstacle.Execute(Owner, TEXT("plannerMove"), Encode(Move(Building(View(Obstacle), 1), 80, 60)))));
    TestFalse(TEXT("Mushroom identity is never accepted as a building move"), Accepted(Obstacle.Execute(Owner, TEXT("plannerMove"), Encode(Move(Mushroom, 70, 60)))));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMPlannerBattleTest, "BackyardMMO.YardPlanner.BattleAndLegacySaveIsolation", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FBYMPlannerBattleTest::RunTest(const FString& Parameters)
{
    FGuard Guard; FObject Save = Seed(*this); if (!Save) return false; AddPlanner(Yard(Save)); AddPlanner(Yard(Save, Other));
    Child(Yard(Save), TEXT("army"))->SetNumberField(TEXT("C1"), 1);
    FBYMSimulation Sim; if (!Load(*this, Sim, Save)) return false;
    const FObject BeforeOwner = Building(View(Sim), 1), BeforeOther = Building(View(Sim, Other), 1);
    FObject Invade = Obj(); Invade->SetStringField(TEXT("target"), Other);
    if (!TestTrue(TEXT("An actual host-authorized invasion starts"), Accepted(Sim.Execute(Owner, TEXT("invade"), Encode(Invade))))) return false;
    TestFalse(TEXT("Attacking player loses planner access"), Flag(Planner(Sim), TEXT("available")));
    TestFalse(TEXT("Defending player loses planner access"), Flag(Planner(Sim, Other), TEXT("available")));
    TestFalse(TEXT("Attacker cannot relocate their home through planner during battle"), Accepted(Sim.Execute(Owner, TEXT("plannerMove"), Encode(Move(BeforeOwner, 80, 60)))));
    TestFalse(TEXT("Defender cannot relocate a target during invasion"), Accepted(Sim.Execute(Other, TEXT("plannerMove"), Encode(Move(BeforeOther, 80, 60)))));
    TestTrue(TEXT("Scouting can end through the ordinary retreat command"), Accepted(Sim.Execute(Owner, TEXT("retreat"), TEXT("{}"))));
    TestTrue(TEXT("Planner availability returns after battle"), Flag(Planner(Sim), TEXT("available")));
    TestTrue(TEXT("Planner building itself can be repositioned after battle"), Accepted(Sim.Execute(Owner, TEXT("plannerMove"), Encode(Move(Building(View(Sim), 10), 70, 80)))));
    Save = Sim.Serialize();
    TestFalse(TEXT("No planner client session or draft is added to persistence"), Yard(Save)->HasField(TEXT("planner")));
    FBYMSimulation Reload; if (!Load(*this, Reload, Save)) return false;
    TestEqual(TEXT("The planner structure position persists through existing world save"), Number(Building(View(Reload), 10), TEXT("x")), 70.);
    const FObject NoPlannerSave = Seed(*this); if (!NoPlannerSave) return false;
    FBYMSimulation Legacy; if (!Load(*this, Legacy, NoPlannerSave)) return false;
    TestFalse(TEXT("An existing world without a planner still loads without invented progress"), Flag(Planner(Legacy), TEXT("available")));
    TestTrue(TEXT("Existing normal buildings remain present"), Building(View(Legacy), 14).IsValid());
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMPlannerExpansionBoundsTest, "BackyardMMO.YardPlanner.NextExpansionMatchesPurchasedBorder", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FBYMPlannerExpansionBoundsTest::RunTest(const FString& Parameters)
{
    FGuard Guard; FObject Save = Seed(*this); if (!Save) return false;
    AddPlanner(Yard(Save));
    FObject Store = Clone(Building(Yard(Save), 10));
    Store->SetStringField(TEXT("id"), TEXT("planner-expansion-store")); Store->SetNumberField(TEXT("type"), 12);
    Store->SetNumberField(TEXT("hp"), 4000); Store->SetNumberField(TEXT("x"), 70);
    FArray Items = Array(Yard(Save), TEXT("buildings")); Items.Add(MakeShared<FJsonValueObject>(Store)); Yard(Save)->SetArrayField(TEXT("buildings"), Items);
    FBYMSimulation Sim; if (!Load(*this, Sim, Save)) return false;
    FObject Bounds = Child(Planner(Sim), TEXT("nextBounds"));
    TestEqual(TEXT("Source first expansion width uses 20-pixel ceiling"), Number(Bounds, TEXT("width")), 138.);
    TestEqual(TEXT("Source first expansion height uses 20-pixel ceiling"), Number(Bounds, TEXT("height")), 110.);
    TestEqual(TEXT("Odd added width preserves the centered floor origin"), Number(Bounds, TEXT("minX")), -7.);
    TestEqual(TEXT("Added height preserves the centered floor origin"), Number(Bounds, TEXT("minY")), -5.);
    for (int32 Level = 0; Level < 6; ++Level)
    {
        Bounds = Child(Planner(Sim), TEXT("nextBounds"));
        if (!TestTrue(TEXT("Each purchasable expansion has authoritative preview bounds"), Bounds.IsValid())) return false;
        FObject Buy = Obj(); Buy->SetStringField(TEXT("code"), TEXT("ENL")); Buy->SetNumberField(TEXT("expectedLevel"), Level);
        if (!TestTrue(TEXT("The existing host shop buys the next expansion"), Accepted(Sim.Execute(Owner, TEXT("shopBuy"), Encode(Buy))))) return false;
        const FObject CurrentYard = View(Sim);
        for (const TCHAR* Key : {TEXT("minX"), TEXT("minY"), TEXT("width"), TEXT("height")})
            TestEqual(TEXT("Purchased yard geometry exactly matches the earlier preview"), Number(CurrentYard, Key), Number(Bounds, Key));
    }
    TestFalse(TEXT("The sixth expansion has no nonexistent next border"), Planner(Sim)->HasField(TEXT("nextBounds")));
    TestFalse(TEXT("Expansion preview never appears in public viewed-yard state"), View(Sim)->HasField(TEXT("planner")));
    FBYMSimulation Reload; if (!Load(*this, Reload, Sim.Serialize())) return false;
    TestFalse(TEXT("Maximum expansion still omits next border after reload"), Planner(Reload)->HasField(TEXT("nextBounds")));
    return true;
}

}
#endif
