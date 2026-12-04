#include "BYMSimulation.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "BYMChaosTestFixture.h"

namespace BYMInfernoTrainingModeTests
{
using namespace BYMChaosTests;
const FString Realm = TEXT("inferno:") + Owner;
const FString Incubator = TEXT("training-mode-incubator");
struct FTrainingSettings
{
    FSettingsGuard Base;
    UBYMSettings* S = GetMutableDefault<UBYMSettings>();
    const float Training = S->TrainingTimeMultiplier;
    FTrainingSettings() { S->TrainingTimeMultiplier = 1; }
    ~FTrainingSettings() { S->TrainingTimeMultiplier = Training; }
};
FObject Hatchery(const FBYMSimulation& S)
{
    for (const auto& V : Array(SavedInferno(S.Serialize()), TEXT("hatcheries")))
        if (Str(V->AsObject(), TEXT("building")) == Incubator) return V->AsObject();
    return nullptr;
}
double Magma(const FBYMSimulation& S) { return Num(Child(SavedInferno(S.Serialize()), TEXT("resources")), TEXT("goo")); }
FObject Train(int32 Count)
{
    FObject P = Obj(); P->SetStringField(TEXT("yard"), Realm); P->SetStringField(TEXT("building"), Incubator);
    P->SetStringField(TEXT("type"), TEXT("IC1")); P->SetNumberField(TEXT("count"), Count); return P;
}
FObject Cancel(const FObject& Entry)
{
    FObject P = Obj(); P->SetStringField(TEXT("yard"), Realm); P->SetStringField(TEXT("building"), Incubator);
    P->SetStringField(TEXT("entry"), Str(Entry, TEXT("id"))); P->SetNumberField(TEXT("expectedCount"), Num(Entry, TEXT("count"))); return P;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMInfernoPrimaryTrainingModeTest, "BackyardMMO.Inferno.Monsters.PrimaryMR3TrainingCostTimeAndCapturedRefund", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FBYMInfernoPrimaryTrainingModeTest::RunTest(const FString& Parameters)
{
    FTrainingSettings Guard; FObject Save = Fixture(*this); if (!Save) return false;
    FObject Primary = SavedYard(Save), Yard = SavedInferno(Save), Hall = Building(Primary, 14);
    Hall->SetNumberField(TEXT("level"), 6); Hall->SetNumberField(TEXT("targetLevel"), 6); Hall->SetNumberField(TEXT("hp"), 130000);
    FArray Surface = Array(Primary, TEXT("buildings"));
    Surface.Add(MakeShared<FJsonValueObject>(MakeBuilding(Building(Primary, 13), TEXT("training-mode-maproom"), 11, 2, 10000, 40, 60)));
    Primary->SetArrayField(TEXT("buildings"), Surface);
    FArray Structures = Array(Yard, TEXT("buildings")); const FObject Template = Structures[0]->AsObject();
    Structures.Add(MakeShared<FJsonValueObject>(MakeBuilding(Template, Incubator, 13, 1, 4000, 50, 2)));
    Structures.Add(MakeShared<FJsonValueObject>(MakeBuilding(Template, TEXT("training-mode-compound"), 128, 1, 4000, 60, 20)));
    Yard->SetArrayField(TEXT("buildings"), Structures);
    FObject Empty = Obj(); Empty->SetStringField(TEXT("building"), Incubator); Empty->SetObjectField(TEXT("active"), Obj()); Empty->SetArrayField(TEXT("queue"), FArray());
    Yard->SetArrayField(TEXT("hatcheries"), FArray{MakeShared<FJsonValueObject>(Empty)});
    Child(Yard, TEXT("resources"))->SetNumberField(TEXT("goo"), 10000);
    FBYMSimulation S; if (!Load(*this, S, Save)) return false;
    const double Initial = Magma(S);
    if (!TestTrue(TEXT("Pre-MR3 owner can train in the owned Inferno Incubator"), Do(S, TEXT("train"), Train(2)))) return false;
    TestEqual(TEXT("Pre-MR3 Spurtz costs the original 500 Magma each"), Initial - Magma(S), 1000.);
    TestEqual(TEXT("Pre-MR3 training lasts the original 15 seconds"), Num(Child(Hatchery(S), TEXT("active")), TEXT("remaining")), 15.);
    if (!TestTrue(TEXT("Primary account enters MR3 through its real Map Room"), Do(S, TEXT("mapView"), Obj()))) return false;
    const double Entered = Magma(S);
    if (!TestTrue(TEXT("Inferno secondary yard uses its primary account MR3 mode"), Do(S, TEXT("train"), Train(2)))) return false;
    TestEqual(TEXT("MR3 Spurtz costs exactly three times the original Magma"), Entered - Magma(S), 3000.);
    TestEqual(TEXT("Entering MR3 does not reprice an already active monster"), Num(Child(Hatchery(S), TEXT("active")), TEXT("priceScale")), 1.);
    const FArray Waiting = Array(Hatchery(S), TEXT("queue"));
    if (!TestEqual(TEXT("Old and new paid scales remain separate queue groups"), Waiting.Num(), 2)) return false;
    TestEqual(TEXT("Pre-entry waiting group keeps its captured scale"), Num(Waiting[0]->AsObject(), TEXT("priceScale")), 1.);
    TestEqual(TEXT("Post-entry waiting group captures the tripled scale"), Num(Waiting[1]->AsObject(), TEXT("priceScale")), 3.);
    for (int32 I = 0; I < 2; ++I)
    {
        const double Before = Magma(S); const FObject Active = Child(Hatchery(S), TEXT("active"));
        TestEqual(TEXT("Previously paid monster keeps its 15-second duration after MR3 entry"), Num(Active, TEXT("remaining")), 15.);
        if (!TestTrue(TEXT("Previously paid training can be cancelled"), Do(S, TEXT("cancelTraining"), Cancel(Active)))) return false;
        TestEqual(TEXT("Pre-entry cancellation refunds its captured 500 Magma"), Magma(S) - Before, 500.);
    }
    TestEqual(TEXT("MR3 training lasts exactly three times 15 seconds"), Num(Child(Hatchery(S), TEXT("active")), TEXT("remaining")), 45.);
    const FObject PaidSave = S.Serialize(); FBYMSimulation Reloaded; if (!Load(*this, Reloaded, PaidSave)) return false;
    TestEqual(TEXT("Host reload retains the captured 45-second MR3 clock"), Num(Child(Hatchery(Reloaded), TEXT("active")), TEXT("remaining")), 45.);
    TestEqual(TEXT("Host reload retains the captured MR3 paid scale"), Num(Child(Hatchery(Reloaded), TEXT("active")), TEXT("priceScale")), 3.);
    const FArray ReloadQueue = Array(Hatchery(Reloaded), TEXT("queue"));
    if (!TestEqual(TEXT("Reload preserves the remaining paid waiting monster"), ReloadQueue.Num(), 1)) return false;
    FObject CancelWaiting = Cancel(ReloadQueue[0]->AsObject()); double Before = Magma(Reloaded);
    if (!TestTrue(TEXT("Reloaded waiting monster can be cancelled"), Do(Reloaded, TEXT("cancelTraining"), CancelWaiting))) return false;
    TestEqual(TEXT("Reloaded MR3 waiting cancellation returns 1500 Magma"), Magma(Reloaded) - Before, 1500.);
    TestFalse(TEXT("A repeated waiting refund cannot pay twice"), Do(Reloaded, TEXT("cancelTraining"), CancelWaiting));
    Before = Magma(Reloaded);
    if (!TestTrue(TEXT("Reloaded active monster can be cancelled"), Do(Reloaded, TEXT("cancelTraining"), Cancel(Child(Hatchery(Reloaded), TEXT("active")))))) return false;
    TestEqual(TEXT("Reloaded MR3 active cancellation returns 1500 Magma"), Magma(Reloaded) - Before, 1500.);
    TestEqual(TEXT("All four cancellations restore exactly the original wallet"), Magma(Reloaded), Initial);
    return true;
}
}
#endif
