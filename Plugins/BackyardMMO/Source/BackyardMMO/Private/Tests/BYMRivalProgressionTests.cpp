#include "BYMSimulation.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "BYMLabCombatFixture.h"
#include "BYMSettings.h"
#include "Dom/JsonValue.h"
#include "Misc/AutomationTest.h"

namespace BYMRivalProgressionTests
{
    using FObject = TSharedPtr<FJsonObject>;
    using FArray = TArray<TSharedPtr<FJsonValue>>;
    constexpr double Epoch = 1770000000.;

    struct FSettingsGuard
    {
        UBYMSettings* S = GetMutableDefault<UBYMSettings>();
        const int32 Count = S->RivalBotCount, Beginners = S->BeginnerRivalPercent, Budget = S->BotActionsPerTick;
        const int32 Slots = S->MaximumConcurrentBattles, Starting = S->StartingResources, Floor = S->ResourceStorageFloor;
        const int32 Shiny = S->StartingShiny, Cells = S->YardCells, Buildings = S->MaxBuildingsPerYard;
        const float Decision = S->BotDecisionSeconds, Step = S->SimulationStepSeconds, Combat = S->CombatSimulationStepSeconds;
        const float Training = S->TrainingTimeMultiplier, Construction = S->ConstructionTimeMultiplier, Shield = S->ShieldSeconds;
        const float Production = S->ResourceProductionMultiplier, Research = S->MonsterProgressionTimeMultiplier;
        const bool bCarnage = S->bCreatureCarnageEnabled;
        FSettingsGuard()
        {
            S->RivalBotCount = 10; S->BeginnerRivalPercent = 15; S->BotActionsPerTick = 4;
            S->MaximumConcurrentBattles = 32; S->StartingResources = 5000; S->ResourceStorageFloor = 1000;
            S->StartingShiny = 1500; S->YardCells = 40; S->MaxBuildingsPerYard = 150;
            S->BotDecisionSeconds = 60; S->SimulationStepSeconds = 1; S->CombatSimulationStepSeconds = 0.1f;
            S->TrainingTimeMultiplier = 1; S->ConstructionTimeMultiplier = 1; S->ShieldSeconds = 3600;
            S->ResourceProductionMultiplier = 1; S->MonsterProgressionTimeMultiplier = 1;
        }
        ~FSettingsGuard()
        {
            S->RivalBotCount = Count; S->BeginnerRivalPercent = Beginners; S->BotActionsPerTick = Budget;
            S->MaximumConcurrentBattles = Slots; S->StartingResources = Starting; S->ResourceStorageFloor = Floor;
            S->StartingShiny = Shiny; S->YardCells = Cells; S->MaxBuildingsPerYard = Buildings;
            S->BotDecisionSeconds = Decision; S->SimulationStepSeconds = Step; S->CombatSimulationStepSeconds = Combat;
            S->TrainingTimeMultiplier = Training; S->ConstructionTimeMultiplier = Construction; S->ShieldSeconds = Shield;
            S->ResourceProductionMultiplier = Production; S->MonsterProgressionTimeMultiplier = Research;
            S->bCreatureCarnageEnabled = bCarnage;
        }
    };

    bool Load(FAutomationTestBase& T, FBYMSimulation& Sim, double Time, const FObject& Save = nullptr)
    {
        FString Error;
        if (Sim.SetHostClockForAutomation(Time) && Sim.Initialize(Save, Error)) return true;
        T.AddError(TEXT("Could not initialize rival progression fixture. ") + Error);
        return false;
    }

    FObject Child(const FObject& O, const TCHAR* Field)
    { const FObject* V = nullptr; return O && O->TryGetObjectField(Field, V) && V ? *V : FObject(); }
    FArray Array(const FObject& O, const TCHAR* Field)
    { const FArray* V = nullptr; return O && O->TryGetArrayField(Field, V) && V ? *V : FArray(); }
    double Number(const FObject& O, const TCHAR* Field)
    { double V = -1; if (O) O->TryGetNumberField(Field, V); return V; }
    FString String(const FObject& O, const TCHAR* Field)
    { FString V; if (O) O->TryGetStringField(Field, V); return V; }
    FObject Yard(const FObject& Save, const FString& Id)
    {
        for (const auto& V : Array(Save, TEXT("yards")))
            if (String(V->AsObject(), TEXT("id")) == Id) return V->AsObject();
        return nullptr;
    }
    FObject Store(const FObject& Y)
    {
        for (const auto& V : Array(Y, TEXT("buildings")))
            if (Number(V->AsObject(), TEXT("type")) == 12) return V->AsObject();
        return nullptr;
    }
    bool Attacked(const FObject& Y)
    {
        for (const auto& V : Array(Y, TEXT("log")))
        {
            bool bContested = false;
            if (String(V->AsObject(), TEXT("role")) == TEXT("attacker") &&
                V->AsObject()->TryGetBoolField(TEXT("contested"), bContested) && bContested) return true;
        }
        return false;
    }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMRivalBuildAndRaidTest, "BackyardMMO.Bots.PaidConstructionAndRaids",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FBYMRivalBuildAndRaidTest::RunTest(const FString& Parameters)
{
    namespace R = BYMRivalProgressionTests;
    R::FSettingsGuard Guard;
    FBYMSimulation Sim;
    if (!R::Load(*this, Sim, R::Epoch)) return false;

    // Observe a real first turn at its saved deadline, independent of the platform's string hash.
    FString Id;
    double First = R::Epoch + 60.;
    for (const auto& V : R::Array(Sim.Serialize(), TEXT("yards")))
    {
        const auto Y = V->AsObject();
        if (R::Number(Y, TEXT("beginnerVersion")) > 0 || R::Number(Y, TEXT("nextDecision")) >= First) continue;
        First = R::Number(Y, TEXT("nextDecision"));
        Id = R::String(Y, TEXT("id"));
    }
    if (!TestTrue(TEXT("A regular rival has a first turn in the opening minute"), !Id.IsEmpty() && First >= R::Epoch)) return false;
    const int32 Due = FMath::Max(1, static_cast<int32>(First - R::Epoch));
    for (int32 Second = 1; Second <= Due; ++Second) Sim.Tick(R::Epoch + Second, 1.f);
    const auto Save = Sim.Serialize(), Builder = R::Yard(Save, Id), Job = R::Store(Builder);
    const auto Wallet = R::Child(Builder, TEXT("resources"));
    if (!TestTrue(TEXT("First turn begins a paid General Store with real worker time"),
        R::Number(Job, TEXT("level")) == 0 && R::Number(Job, TEXT("targetLevel")) == 1 &&
        R::Number(Job, TEXT("workRemaining")) == 10 && !R::String(Job, TEXT("jobId")).IsEmpty())) return false;
    // The starter's two level-one collectors each produce two units per ten seconds.
    const double Collected = 2. * (Due / 10);
    TestEqual(TEXT("Store construction consumes 1,080 Twigs"), R::Number(Wallet, TEXT("twigs")), 5000. + Collected - 1080.);
    TestEqual(TEXT("Store construction consumes 720 Pebbles"), R::Number(Wallet, TEXT("pebbles")), 5000. + Collected - 720.);

    FBYMSimulation Restored;
    if (!R::Load(*this, Restored, R::Epoch + Due, Save)) return false;
    const auto Reloaded = R::Store(R::Yard(Restored.Serialize(), Id));
    TestEqual(TEXT("Restart keeps the paid worker job"), R::String(Reloaded, TEXT("jobId")), R::String(Job, TEXT("jobId")));
    for (int32 Second = Due + 1; Second <= 120; ++Second) Restored.Tick(R::Epoch + Second, 1.f);
    const auto Opening = Restored.Serialize();
    TestEqual(TEXT("The original building survives completion"), R::String(R::Store(R::Yard(Opening, Id)), TEXT("id")), R::String(Job, TEXT("id")));
    int32 Regular = 0;
    for (const auto& V : R::Array(Opening, TEXT("yards")))
    {
        const auto Y = V->AsObject();
        if (R::Number(Y, TEXT("beginnerVersion")) > 0) continue;
        ++Regular;
        TestTrue(R::String(Y, TEXT("id")) + TEXT(" completed a visible General Store in two minutes"), R::Number(R::Store(Y), TEXT("level")) >= 1);
    }
    TestEqual(TEXT("The mixed population includes eight regular rivals"), Regular, 8);

    for (int32 Second = 121; Second <= 3600; ++Second) Restored.Tick(R::Epoch + Second, 1.f);
    int32 Beginners = 0, Upgraded = 0, Raiders = 0;
    for (const auto& V : R::Array(Restored.Serialize(), TEXT("yards")))
    {
        const auto Y = V->AsObject();
        const auto Buildings = R::Array(Y, TEXT("buildings"));
        bool bUpgraded = false;
        for (const auto& B : Buildings) if (R::Number(B->AsObject(), TEXT("level")) > 1) bUpgraded = true;
        if (R::Number(Y, TEXT("beginnerVersion")) > 0)
        {
            ++Beginners;
            const auto Levels = R::Child(Y, TEXT("monsterLevels"));
            TestTrue(TEXT("Beginners retain eleven starter buildings"), Buildings.Num() == 11 && !bUpgraded && !R::Store(Y));
            TestTrue(TEXT("Beginners keep only level-one Pokeys"), Levels && Levels->Values.Num() == 1 && R::Number(Levels, TEXT("C1")) == 1);
            continue;
        }
        if (bUpgraded) ++Upgraded;
        if (R::Attacked(Y)) ++Raiders;
    }
    TestEqual(TEXT("Both beginners remain restricted"), Beginners, 2);
    TestTrue(TEXT("Regular rivals finish upgrades during the first hour"), Upgraded > 0);
    TestTrue(TEXT("Builders also launch and settle real invasions"), Raiders > 0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMRivalRecoveryTest, "BackyardMMO.Bots.ExistingYardsResumeGrowth",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FBYMRivalRecoveryTest::RunTest(const FString& Parameters)
{
    namespace R = BYMRivalProgressionTests;
    R::FSettingsGuard Guard;
    FBYMSimulation Seed;
    if (!R::Load(*this, Seed, R::Epoch)) return false;
    const auto Save = Seed.Serialize();
    // Old yards can be many turns past their opener with no construction materials.
    // Keep their original Goo, Putty, collectors and full combat schedule.
    for (const auto& V : R::Array(Save, TEXT("yards")))
    {
        const auto Y = V->AsObject();
        if (R::Number(Y, TEXT("beginnerVersion")) > 0) continue;
        const auto Wallet = R::Child(Y, TEXT("resources"));
        if (!TestTrue(TEXT("The existing rival has a starter yard and wallet"), Wallet.IsValid() && R::Array(Y, TEXT("buildings")).Num() == 11)) return false;
        Wallet->SetNumberField(TEXT("twigs"), 0.);
        Wallet->SetNumberField(TEXT("pebbles"), 0.);
        Y->SetNumberField(TEXT("decisions"), 173.);
    }
    FBYMSimulation Sim;
    if (!R::Load(*this, Sim, R::Epoch, Save)) return false;
    for (int32 Second = 1; Second <= 21600; ++Second) Sim.Tick(R::Epoch + Second, 1.f);
    int32 Recovered = 0, Raiders = 0, Discovered = 0;
    for (const auto& V : R::Array(Sim.Serialize(), TEXT("yards")))
    {
        const auto Y = V->AsObject();
        if (R::Number(Y, TEXT("beginnerVersion")) > 0) continue;
        if (R::Number(R::Store(Y), TEXT("level")) >= 1 && R::Number(Y, TEXT("decisions")) > 173) ++Recovered;
        if (R::Attacked(Y)) ++Raiders;
        const auto Levels = R::Child(Y, TEXT("monsterLevels"));
        if (Levels && Levels->Values.Num() > 1) ++Discovered;
    }
    TestEqual(TEXT("Previously stalled rivals all earn and complete a General Store"), Recovered, 8);
    TestTrue(TEXT("Rivals keep raiding while rebuilding"), Raiders > 0);
    TestTrue(TEXT("Rivals complete Monster Locker discovery as their economy recovers"), Discovered > 0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMRivalAcademyTest, "BackyardMMO.Bots.PaidAcademyResearchAndTraining",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FBYMRivalAcademyTest::RunTest(const FString& Parameters)
{
    namespace R = BYMRivalProgressionTests;
    R::FSettingsGuard Guard;
    Guard.S->RivalBotCount = 1; Guard.S->BeginnerRivalPercent = 0; Guard.S->YardCells = 100;
    Guard.S->bCreatureCarnageEnabled = false; // Keep trained monsters home for the roster check.
    FBYMSimulation Seed, Sim;
    if (!R::Load(*this, Seed, R::Epoch)) return false;
    const FString Id(TEXT("bot-000001"));
    const auto Save = Seed.Serialize(), Y = R::Yard(Save, Id), Economy = R::Child(Y, TEXT("economy"));
    if (!TestTrue(TEXT("The rival has a persistent economy"), Economy.IsValid())) return false;

    // Set up a completed Academy and its prerequisites. Leave the army, research,
    // starting balance and decision schedule untouched.
    Economy->SetArrayField(TEXT("mushrooms"), R::FArray());
    auto Buildings = R::Array(Y, TEXT("buildings"));
    for (const auto& V : Buildings)
    {
        const auto B = V->AsObject();
        const double Type = R::Number(B, TEXT("type"));
        if (Type != 14 && Type != 8) continue;
        B->SetNumberField(TEXT("level"), Type == 14 ? 3 : 2);
        B->SetNumberField(TEXT("targetLevel"), Type == 14 ? 3 : 2);
        B->SetNumberField(TEXT("hp"), Type == 14 ? 20000 : 16000);
    }
    Buildings.Add(MakeShared<FJsonValueObject>(BYMLabCombatTests::Building(TEXT("rival-academy"), 26, 1, 1, 6000)));
    Y->SetArrayField(TEXT("buildings"), Buildings);
    if (!R::Load(*this, Sim, R::Epoch, Save)) return false;
    for (int32 Second = 1; Second <= 1200; ++Second) Sim.Tick(R::Epoch + Second, 1.f);
    const auto Home = R::Yard(Sim.Serialize(), Id);
    const auto Jobs = R::Array(Home, TEXT("monsterResearch"));
    if (!TestEqual(TEXT("Rival starts one Academy job without player commands"), Jobs.Num(), 1)) return false;
    const auto Job = Jobs[0]->AsObject();
    const double Ready = R::Number(Job, TEXT("readyAt"));
    TestEqual(TEXT("The Academy is researching Pokeys"), R::String(Job, TEXT("type")), FString(TEXT("C1")));
    TestEqual(TEXT("The rival pays the first research price"), R::Number(Job, TEXT("puttyPaid")), 4000.);
    TestEqual(TEXT("Research uses the full two-hour timer"), Ready - R::Number(Job, TEXT("startedAt")), 7200.);
    TestTrue(TEXT("The same rival has hatched its own Pokeys"), R::Number(R::Child(Home, TEXT("army")), TEXT("C1")) > 0);
    // Advance the authority clock to either side of the persisted completion boundary.
    Sim.Tick(Ready - 1., 0.f);
    TestEqual(TEXT("Pokeys remain level one before completion"), R::Number(R::Child(R::Yard(Sim.Serialize(), Id), TEXT("monsterLevels")), TEXT("C1")), 1.);
    Sim.Tick(Ready, 0.f);
    TestEqual(TEXT("The paid job awards level two on completion"), R::Number(R::Child(R::Yard(Sim.Serialize(), Id), TEXT("monsterLevels")), TEXT("C1")), 2.);
    return true;
}
#endif // WITH_DEV_AUTOMATION_TESTS
