#include "BYMSimulation.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "BYMTrapTestFixture.h"
#include "BYMInfernoMapTestFixture.h"

// Independent integration coverage: real host commands, original catalog, and
// save roundtrips. These fixtures retain the current count-based army model.
namespace BYMBuildingRecycleDependencies
{
using namespace BYMTrapTests;
struct FGuard : FSettingsGuard
{
    const float Training = S->TrainingTimeMultiplier;
    FGuard() { S->TrainingTimeMultiplier = 1; S->MonsterMovementMultiplier = 1; }
    ~FGuard() { S->TrainingTimeMultiplier = Training; }
};
FObject Request(const FObject& B)
{
    FObject P = Obj(); P->SetStringField(TEXT("building"), String(B, TEXT("id")));
    P->SetObjectField(TEXT("expectedQuote"), Clone(Child(Child(B, TEXT("recycle")), TEXT("quote")))); return P;
}
FObject Add(const FObject& Y, int32 Type, const FString& Id, int32 X, int32 PosY)
{
    FObject B = Clone(TypeBuilding(Y, Type == 15 ? 15 : 13));
    B->SetStringField(TEXT("id"), Id); B->SetNumberField(TEXT("type"), Type);
    B->SetNumberField(TEXT("x"), X); B->SetNumberField(TEXT("y"), PosY);
    B->SetNumberField(TEXT("hp"), Type == 16 ? 64000 : Type == 9 ? 16000 : Type == 22 ? 10000 : 4000);
    B->SetObjectField(TEXT("garrison"), Obj());
    FArray Buildings = Array(Y, TEXT("buildings")); Buildings.Add(MakeShared<FJsonValueObject>(B)); Y->SetArrayField(TEXT("buildings"), Buildings);
    if (Type == 13)
    {
        FObject H = Obj(); H->SetStringField(TEXT("building"), Id); H->SetObjectField(TEXT("active"), Obj()); H->SetArrayField(TEXT("queue"), FArray());
        FArray Hatcheries = Array(Y, TEXT("hatcheries")); Hatcheries.Add(MakeShared<FJsonValueObject>(H)); Y->SetArrayField(TEXT("hatcheries"), Hatcheries);
    }
    return B;
}
FObject Hatchery(const FObject& Y, const FString& Id)
{ for (const auto& V : Array(Y, TEXT("hatcheries"))) if (String(V->AsObject(), TEXT("building")) == Id) return V->AsObject(); return nullptr; }
FObject Train(const FString& BuildingId, int32 Count)
{ FObject P = Obj(); P->SetStringField(TEXT("building"), BuildingId); P->SetStringField(TEXT("type"), TEXT("C1")); P->SetNumberField(TEXT("count"), Count); return P; }
bool Recycle(FAutomationTestBase& T, FBYMSimulation& S, const FObject& B)
{
    const FString Result = S.Execute(Owner, TEXT("recycleBuilding"), Encode(Request(B)));
    return T.TestTrue(TEXT("Host accepts the reviewed building recycle: ") + Result, Accepted(Result));
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMRecycleHousingDependencyTest, "BackyardMMO.BuildingRecycle.HousingExactFitAndHeldOutput", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FBYMRecycleHousingDependencyTest::RunTest(const FString& Parameters)
{
    FGuard Guard;
    for (int32 Count : {25, 26})
    {
        FObject Save = Homes(*this); if (!Save) return false;
        FObject Y = Yard(Save, Owner); Add(Y, 15, TEXT("extra-housing"), 80, 80);
        Child(Y, TEXT("army"))->SetNumberField(TEXT("C1"), Count);
        FBYMSimulation S; if (!Load(*this, S, Save)) return false;
        const FString HatcheryId = String(TypeBuilding(Own(S), 13), TEXT("id"));
        if (!TestTrue(TEXT("Paid training is allowed independently of Housing occupancy"), Accepted(S.Execute(Owner, TEXT("train"), Encode(Train(HatcheryId, 3)))))) return false;
        const FObject Extra = Find(Array(Own(S), TEXT("buildings")), TEXT("extra-housing"));
        TestEqual(TEXT("Removing one of two level-one Houses leaves250 space"), Number(Child(Child(Extra, TEXT("recycle")), TEXT("quote")), TEXT("housingAfter")), 250.);
        TestEqual(TEXT("Only the exact-fit roster can lose this House"), Flag(Child(Extra, TEXT("recycle")), TEXT("canRecycle")), Count == 25);
        if (Count == 26)
        {
            TestFalse(TEXT("Host independently blocks overflow even with its own fresh quote"), Accepted(S.Execute(Owner, TEXT("recycleBuilding"), Encode(Request(Extra)))));
            TestEqual(TEXT("Rejected recycling preserves both Housing structures"), CountType(Own(S), 15), 2);
            TestEqual(TEXT("Rejected recycling preserves every ready monster"), Number(Child(Own(S), TEXT("army")), TEXT("C1")), 26.);
            continue;
        }
        const FString ActiveId = String(Child(Hatchery(Own(S), HatcheryId), TEXT("active")), TEXT("id"));
        if (!Recycle(*this, S, Extra)) return false;
        TestEqual(TEXT("Housing recycling does not discard active paid output"), String(Child(Hatchery(Own(S), HatcheryId), TEXT("active")), TEXT("id")), ActiveId);
        Elapse(S, 20);
        TestEqual(TEXT("Full remaining Housing holds output without deleting the Army"), Number(Child(Own(S), TEXT("army")), TEXT("C1")), 25.);
        TestEqual(TEXT("The completed output is still owned by its Hatchery"), String(Child(Hatchery(Own(S), HatcheryId), TEXT("active")), TEXT("id")), ActiveId);
        FBYMSimulation Reload; if (!Load(*this, Reload, S.Serialize())) return false;
        TestEqual(TEXT("Held output and reduced Housing survive host reload"), CountType(Own(Reload), 15), 1);
        TestEqual(TEXT("Reload cannot refund, hatch or delete held output"), Number(Child(Own(Reload), TEXT("army")), TEXT("C1")), 25.);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMRecycleBunkerDependencyTest, "BackyardMMO.BuildingRecycle.BunkerLossTypedQuoteAndReplay", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FBYMRecycleBunkerDependencyTest::RunTest(const FString& Parameters)
{
    FGuard Guard; FObject Save = Homes(*this); if (!Save) return false;
    FObject Y = Yard(Save, Owner), B = Add(Y, 22, TEXT("recycle-bunker"), 80, 80);
    Child(B, TEXT("garrison"))->SetNumberField(TEXT("C1"), 3); Child(Y, TEXT("army"))->SetNumberField(TEXT("C1"), 2);
    FBYMSimulation S; if (!Load(*this, S, Save)) return false;
    const FObject Live = TypeBuilding(Own(S), 22), Good = Request(Live), Wallet = Clone(Child(Own(S), TEXT("resources")));
    TestEqual(TEXT("Confirmation discloses all permanently discarded defenders"), Number(Child(Child(Good, TEXT("expectedQuote")), TEXT("garrisonLost")), TEXT("C1")), 3.);
    for (int32 Case = 0; Case < 4; ++Case)
    {
        FObject Bad = Clone(Good), Quote = Child(Bad, TEXT("expectedQuote"));
        if (Case == 0) Child(Quote, TEXT("garrisonLost"))->SetStringField(TEXT("C1"), TEXT("3"));
        if (Case == 1) Quote->SetStringField(TEXT("level"), TEXT("1"));
        if (Case == 2) Quote->RemoveField(TEXT("garrisonLost"));
        if (Case == 3) Child(Quote, TEXT("garrisonLost"))->SetNumberField(TEXT("foreign"), 0);
        TestFalse(TEXT("Wrong-type, missing or extra loss fields cannot approve deletion"), Accepted(S.Execute(Owner, TEXT("recycleBuilding"), Encode(Bad))));
        TestEqual(TEXT("Rejected confirmation keeps the same Bunker"), CountType(Own(S), 22), 1);
        TestEqual(TEXT("Rejected confirmation never changes ready Army"), Number(Child(Own(S), TEXT("army")), TEXT("C1")), 2.);
    }
    const FString Payload = Encode(Good);
    if (!TestTrue(TEXT("Exact fresh loss confirmation recycles the Bunker"), Accepted(S.Execute(Owner, TEXT("recycleBuilding"), Payload)))) return false;
    TestEqual(TEXT("Bunker contents do not return as a free ready Army"), Number(Child(Own(S), TEXT("army")), TEXT("C1")), 2.);
    for (const TCHAR* Key : {TEXT("twigs"), TEXT("pebbles"), TEXT("putty"), TEXT("goo")})
        TestEqual(TEXT("Only the confirmed building refund reaches the wallet"), Number(Child(Own(S), TEXT("resources")), Key), Number(Wallet, Key) + Number(Child(Child(Good, TEXT("expectedQuote")), TEXT("refund")), Key));
    TestFalse(TEXT("A replay cannot recreate or cash out the lost garrison"), Accepted(S.Execute(Owner, TEXT("recycleBuilding"), Payload)));
    FBYMSimulation Reload; if (!Load(*this, Reload, S.Serialize())) return false;
    TestEqual(TEXT("Destroyed garrison has no orphan save owner"), CountType(Own(Reload), 22), 0);
    TestEqual(TEXT("Reload retains only the original ready Army"), Number(Child(Own(Reload), TEXT("army")), TEXT("C1")), 2.);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMRecycleTrainingDependencyTest, "BackyardMMO.BuildingRecycle.HatcheryAndHCCOwnedQueueLoss", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FBYMRecycleTrainingDependencyTest::RunTest(const FString& Parameters)
{
    FGuard Guard;
    for (bool Center : {false, true})
    {
        FObject Save = Homes(*this); if (!Save) return false;
        FObject Y = Yard(Save, Owner); Add(Y, Center ? 16 : 13, TEXT("recycle-training"), 80, 80);
        FBYMSimulation S; if (!Load(*this, S, Save)) return false;
        const FString OriginalId = String(TypeBuilding(Own(S), 13), TEXT("id"));
        if (!TestTrue(TEXT("Original Hatchery accepts prepaid stock"), Accepted(S.Execute(Owner, TEXT("train"), Encode(Train(OriginalId, 5)))))) return false;
        if (!Center && !TestTrue(TEXT("Second Hatchery owns its own independent queue"), Accepted(S.Execute(Owner, TEXT("train"), Encode(Train(TEXT("recycle-training"), 3)))))) return false;
        const FObject ToRemove = Find(Array(Own(S), TEXT("buildings")), TEXT("recycle-training"));
        const FObject P = Request(ToRemove), Quote = Child(P, TEXT("expectedQuote"));
        int32 Lost = 0; for (const auto& V : Array(Quote, TEXT("queueLost"))) Lost += static_cast<int32>(Number(V->AsObject(), TEXT("count")));
        TestEqual(TEXT("Quote identifies exactly this structure's queue loss"), Lost, Center ? 4 : 3);
        const FString Survivor = String(Child(Hatchery(Own(S), OriginalId), TEXT("active")), TEXT("id"));
        const double Goo = Number(Child(Own(S), TEXT("resources")), TEXT("goo"));
        if (!Recycle(*this, S, ToRemove)) return false;
        TestEqual(TEXT("Completed recycling never invokes the75-percent destruction training refund"), Number(Child(Own(S), TEXT("resources")), TEXT("goo")), Goo + Number(Child(Quote, TEXT("refund")), TEXT("goo")));
        TestEqual(TEXT("Unrelated already-assigned Hatchery job survives removal"), String(Child(Hatchery(Own(S), OriginalId), TEXT("active")), TEXT("id")), Survivor);
        if (Center) TestEqual(TEXT("Shared HCC waiting groups are gone"), Array(Child(Yard(S.Serialize(), Owner), TEXT("monsterManagement")), TEXT("hccQueue")).Num(), 0);
        else TestEqual(TEXT("First Hatchery keeps its four paid waiting creatures"), Number(First(Array(Hatchery(Own(S), OriginalId), TEXT("queue"))), TEXT("count")), 4.);
        FBYMSimulation Reload; if (!Load(*this, Reload, S.Serialize())) return false;
        TestEqual(TEXT("Paid survivor retains its identity after reload"), String(Child(Hatchery(Own(Reload), OriginalId), TEXT("active")), TEXT("id")), Survivor);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMRecycleJuicerDependencyTest, "BackyardMMO.BuildingRecycle.JuicerJourneysAndPersistedEffects", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FBYMRecycleJuicerDependencyTest::RunTest(const FString& Parameters)
{
    FGuard Guard; FObject Save = Homes(*this); if (!Save) return false;
    FObject Y = Yard(Save, Owner); Add(Y, 9, TEXT("recycle-juicer"), 80, 80);
    Child(Y, TEXT("army"))->SetNumberField(TEXT("C1"), 2); Child(Y, TEXT("resources"))->SetNumberField(TEXT("goo"), 1000);
    FBYMSimulation S; if (!Load(*this, S, Save)) return false;
    FObject P = Obj(), Selection = Obj(), Expected = Obj(); P->SetStringField(TEXT("building"), TEXT("recycle-juicer")); P->SetNumberField(TEXT("expectedLevel"), 1);
    Selection->SetNumberField(TEXT("C1"), 2); Expected->SetNumberField(TEXT("C1"), 2); P->SetObjectField(TEXT("selection"), Selection); P->SetObjectField(TEXT("expected"), Expected);
    if (!TestTrue(TEXT("Two owned monsters reserve real arrival journeys"), Accepted(S.Execute(Owner, TEXT("juice"), Encode(P))))) return false;
    TestEqual(TEXT("Reserved monsters no longer occupy Housing"), Number(Own(S), TEXT("housingUsed")), 0.);
    TestFalse(TEXT("Juicer cannot disappear while it owes arrival payouts"), Accepted(S.Execute(Owner, TEXT("recycleBuilding"), Encode(Request(TypeBuilding(Own(S), 9))))));
    if (!Recycle(*this, S, TypeBuilding(Own(S), 15))) return false;
    TestEqual(TEXT("Removing source Housing neither cancels nor duplicates journeys"), Array(Own(S), TEXT("juicerJourneys")).Num(), 2);
    FBYMSimulation Travelling; if (!Load(*this, Travelling, S.Serialize())) return false;
    double Arrival = 0; for (const auto& V : Array(Own(Travelling), TEXT("juicerJourneys"))) Arrival = FMath::Max(Arrival, Number(V->AsObject(), TEXT("arrivalAt")));
    Travelling.Tick(Arrival + .001, 0.f);
    TestEqual(TEXT("Both survivors of Housing removal still pay exactly once on arrival"), Number(Child(Own(Travelling), TEXT("resources")), TEXT("goo")), 1300.);
    FObject Management = Child(Yard(Travelling.Serialize(), Owner), TEXT("monsterManagement"));
    TestTrue(TEXT("Fixture has real saved Juicer animation activity"), Array(Management, TEXT("activity")).Num() > 0);
    TestTrue(TEXT("Fixture has real recent arrival effects"), Array(Management, TEXT("effects")).Num() > 0);
    if (!Recycle(*this, Travelling, TypeBuilding(Own(Travelling), 9))) return false;
    Management = Child(Yard(Travelling.Serialize(), Owner), TEXT("monsterManagement"));
    TestEqual(TEXT("Recycling clears removed Juicer activity ownership"), Array(Management, TEXT("activity")).Num(), 0);
    TestEqual(TEXT("Recycling clears removed Juicer effect ownership"), Array(Management, TEXT("effects")).Num(), 0);
    FBYMSimulation Reload; if (!Load(*this, Reload, Travelling.Serialize())) return false;
    TestEqual(TEXT("No dangling Juicer references invalidate host restart"), CountType(Own(Reload), 9), 0);
    TestEqual(TEXT("Restart cannot pay reserved creatures a second time"), Number(Child(Own(Reload), TEXT("resources")), TEXT("goo")), 1300.);
    return true;
}
}

namespace BYMBuildingRecycleInfernoDependencies
{
using namespace BYMInfernoMapTests;
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMRecycleCompoundDependencyTest, "BackyardMMO.BuildingRecycle.InfernoCompoundCapacityAndOwnership", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FBYMRecycleCompoundDependencyTest::RunTest(const FString& Parameters)
{
    FSettingsGuard Guard;
    for (int32 Count : {10, 11})
    {
        FObject Save = TwoOwners(*this); if (!Save) return false;
        FObject Mine = SavedInferno(Save), Compound = Building(Mine, 128), Extra = Clone(Compound);
        Extra->SetStringField(TEXT("id"), TEXT("extra-compound")); Extra->SetNumberField(TEXT("x"), 80); Extra->SetNumberField(TEXT("y"), 80);
        FArray Structures = Array(Mine, TEXT("buildings")); Structures.Add(MakeShared<FJsonValueObject>(Extra)); Mine->SetArrayField(TEXT("buildings"), Structures);
        Child(Mine, TEXT("monsterLevels"))->SetNumberField(TEXT("IC6"), 1);
        Child(Mine, TEXT("army"))->SetNumberField(TEXT("IC1"), Count); Child(Mine, TEXT("army"))->SetNumberField(TEXT("IC6"), 1);
        FBYMSimulation S; if (!Load(*this, S, Save)) return false;
        const FObject View = Child(Snapshot(S, Owner, Realm()), TEXT("yard"));
        FObject Selected; for (const auto& V : Array(View, TEXT("buildings"))) if (Str(V->AsObject(), TEXT("id")) == TEXT("extra-compound")) Selected = V->AsObject();
        if (!TestTrue(TEXT("Owned Inferno Compound exposes real recycle metadata"), Selected.IsValid())) return false;
        const FObject State = Child(Selected, TEXT("recycle")), Quote = Child(State, TEXT("quote"));
        TestEqual(TEXT("Remaining Compound holds200 original Inferno housing space"), Num(Quote, TEXT("housingAfter")), 200.);
        TestEqual(TEXT("Ten Spurtz plus one50-space Grokus fit exactly"), Flag(State, TEXT("canRecycle")), Count == 10);
        FObject P = Obj(); P->SetStringField(TEXT("yard"), Realm()); P->SetStringField(TEXT("building"), TEXT("extra-compound")); P->SetObjectField(TEXT("expectedQuote"), Clone(Quote));
        const double SurfaceGoo = Num(Child(Home(S), TEXT("resources")), TEXT("goo"));
        TestEqual(TEXT("Host enforces Compound occupancy using its own Inferno Army"), Do(S, TEXT("recycleBuilding"), P), Count == 10);
        TestEqual(TEXT("Inferno recycling never moves resources from surface wallet"), Num(Child(Home(S), TEXT("resources")), TEXT("goo")), SurfaceGoo);
        const FObject Saved = SavedInferno(S.Serialize());
        TestEqual(TEXT("No Inferno residents are culled during recycle validation or execution"), Num(Child(Saved, TEXT("army")), TEXT("IC1")), static_cast<double>(Count));
        TestEqual(TEXT("Mixed-species residents remain owned"), Num(Child(Saved, TEXT("army")), TEXT("IC6")), 1.);
        FBYMSimulation Reload; if (!Load(*this, Reload, S.Serialize())) return false;
        TestEqual(TEXT("Inferno Army remains separate and valid after reload"), Num(Child(SavedInferno(Reload.Serialize()), TEXT("army")), TEXT("IC1")), static_cast<double>(Count));
    }
    return true;
}
}
#endif
