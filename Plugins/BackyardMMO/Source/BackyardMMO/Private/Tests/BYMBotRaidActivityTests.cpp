#include "BYMSimulation.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "BYMSettings.h"
#include "Dom/JsonValue.h"
#include "Misc/AutomationTest.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

namespace BYMBotRaidActivityTests
{
    using FObject = TSharedPtr<FJsonObject>;
    using FArray = TArray<TSharedPtr<FJsonValue>>;

    struct FSettingsGuard
    {
        UBYMSettings* S = GetMutableDefault<UBYMSettings>();
        const int32 Count = S->RivalBotCount, Beginners = S->BeginnerRivalPercent, Budget = S->BotActionsPerTick;
        const int32 Slots = S->MaximumConcurrentBattles, Starting = S->StartingResources, Win = S->RPWin, Loss = S->RPLoss;
        const float Decision = S->BotDecisionSeconds, Idle = S->SimulationStepSeconds, Combat = S->CombatSimulationStepSeconds;
        const float Training = S->TrainingTimeMultiplier, Construction = S->ConstructionTimeMultiplier, Shield = S->ShieldSeconds;
        const bool bClamp = S->bClampRPAtZero;
        FSettingsGuard()
        {
            // An undersized legacy budget used to give each rival only two turns in ten minutes.
            // One battle slot makes the first settled result unambiguous on the public ladder.
            S->RivalBotCount = 300; S->BeginnerRivalPercent = 0; S->BotActionsPerTick = 1;
            S->MaximumConcurrentBattles = 1; S->StartingResources = 5000; S->RPWin = 25; S->RPLoss = 15;
            S->BotDecisionSeconds = 60; S->SimulationStepSeconds = 1; S->CombatSimulationStepSeconds = 0.1f;
            S->TrainingTimeMultiplier = 1; S->ConstructionTimeMultiplier = 1; S->ShieldSeconds = 3600;
            S->bClampRPAtZero = false;
        }
        ~FSettingsGuard()
        {
            S->RivalBotCount = Count; S->BeginnerRivalPercent = Beginners; S->BotActionsPerTick = Budget;
            S->MaximumConcurrentBattles = Slots; S->StartingResources = Starting; S->RPWin = Win; S->RPLoss = Loss;
            S->BotDecisionSeconds = Decision; S->SimulationStepSeconds = Idle; S->CombatSimulationStepSeconds = Combat;
            S->TrainingTimeMultiplier = Training; S->ConstructionTimeMultiplier = Construction; S->ShieldSeconds = Shield;
            S->bClampRPAtZero = bClamp;
        }
    };

    FObject Decode(const FString& Text)
    { FObject O; FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), O); return O; }
    FObject Child(const FObject& O, const TCHAR* Field)
    { const FObject* V = nullptr; return O && O->TryGetObjectField(Field, V) && V ? *V : FObject(); }
    FArray SavedYards(const FObject& Save)
    { const FArray* V = nullptr; return Save && Save->TryGetArrayField(TEXT("yards"), V) && V ? *V : FArray(); }
    FObject First(const FObject& O, const TCHAR* Field)
    {
        const FArray* V = nullptr;
        return O && O->TryGetArrayField(Field, V) && V && !V->IsEmpty() && (*V)[0] && (*V)[0]->Type == EJson::Object
            ? (*V)[0]->AsObject() : FObject();
    }
    FString String(const FObject& O, const TCHAR* Field)
    { FString V; if (O) O->TryGetStringField(Field, V); return V; }
    double Number(const FObject& O, const TCHAR* Field)
    { double V = -1; if (O) O->TryGetNumberField(Field, V); return V; }
    bool Flag(const FObject& O, const TCHAR* Field)
    { bool V = false; return O && O->TryGetBoolField(Field, V) && V; }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMBotRaidActivityTest, "BackyardMMO.Bots.AutonomousRaidSettlement",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FBYMBotRaidActivityTest::RunTest(const FString& Parameters)
{
    namespace Raid = BYMBotRaidActivityTests;
    Raid::FSettingsGuard Guard;
    FBYMSimulation Sim;
    FString Error;
    const double Epoch = 1770000000.;
    if (!Sim.SetHostClockForAutomation(Epoch) || !Sim.Initialize(nullptr, Error))
    { AddError(TEXT("Fresh rival world failed to initialize. ") + Error); return false; }

    // No seeded armies, save edits, player commands or accelerated build timers.
    int32 Tenths = 0;
    while (!Sim.HasActiveBattles() && Tenths < 6000)
    { Tenths += 10; Sim.Tick(Epoch + Tenths / 10., 1.f); }
    if (!TestTrue(TEXT("Fresh rivals start a real invasion within ten host minutes"), Sim.HasActiveBattles())) return false;
    const auto Battle = Raid::First(Sim.Serialize(), TEXT("battles"));
    const FString Id = Raid::String(Battle, TEXT("id")), Attacker = Raid::String(Battle, TEXT("attacker")), Defender = Raid::String(Battle, TEXT("defender"));
    if (!TestTrue(TEXT("Two distinct rivals enter the battle"), !Id.IsEmpty() && !Attacker.IsEmpty() && !Defender.IsEmpty() && Attacker != Defender)) return false;
    TestTrue(TEXT("The attacker deploys live troops without a player command"), Raid::Number(Battle, TEXT("deployed")) > 0 && Raid::First(Battle, TEXT("troops")).IsValid());
    const auto Home = [&Sim](const FString& YardId) { return Raid::Child(Sim.SnapshotObject(YardId, FString()), TEXT("home")); };
    for (const FString& YardId : {Attacker, Defender})
    {
        const auto Yard = Home(YardId);
        TestTrue(TEXT("Both participants are live regular rivals"), Raid::Flag(Yard, TEXT("activeBot")) && !Raid::Flag(Yard, TEXT("beginnerRival")));
        TestEqual(TEXT("Opening an invasion does not grant RP"), Raid::Number(Yard, TEXT("rp")), 0.);
    }

    // A different pair can reuse the slot on the settlement tick. Follow the
    // original defender's record instead of waiting for a globally idle host.
    while (Tenths < 6000)
    {
        ++Tenths;
        Sim.Tick(Epoch + Tenths / 10., 0.1f);
        if (!Sim.HasActiveBattles() || (Tenths % 50 == 0 && Raid::String(Raid::First(Home(Defender), TEXT("log")), TEXT("battle")) == Id)) break;
    }
    const auto AttackHome = Home(Attacker), DefenseHome = Home(Defender);
    const auto AttackLog = Raid::First(AttackHome, TEXT("log")), DefenseLog = Raid::First(DefenseHome, TEXT("log"));
    if (!TestTrue(TEXT("The autonomous invasion settles as contested on both sides within ten minutes"),
        Raid::String(AttackLog, TEXT("battle")) == Id && Raid::String(DefenseLog, TEXT("battle")) == Id &&
        Raid::Flag(AttackLog, TEXT("contested")) && Raid::Flag(DefenseLog, TEXT("contested")))) return false;
    TestTrue(TEXT("The two sides report opposite outcomes"), Raid::Flag(AttackLog, TEXT("won")) != Raid::Flag(DefenseLog, TEXT("won")));
    const bool bAttackerWon = Raid::Flag(AttackLog, TEXT("won"));
    const auto Winner = bAttackerWon ? AttackHome : DefenseHome, Loser = bAttackerWon ? DefenseHome : AttackHome;
    TestEqual(TEXT("Winner has exactly one win"), Raid::Number(Winner, TEXT("wins")), 1.);
    TestEqual(TEXT("Loser has exactly one loss"), Raid::Number(Loser, TEXT("losses")), 1.);
    TestEqual(TEXT("Winner earned the configured RP"), Raid::Number(Winner, TEXT("rp")), 25.);
    TestEqual(TEXT("Loss is charged once"), Raid::Number(Loser, TEXT("rp")), -15.);
    const auto Leader = Raid::First(Raid::Decode(Sim.Ladder(0)), TEXT("entries"));
    TestEqual(TEXT("The actual winner leads the public rankings"), Raid::String(Leader, TEXT("id")), bAttackerWon ? Attacker : Defender);
    TestEqual(TEXT("The public rankings show the earned RP"), Raid::Number(Leader, TEXT("rp")), 25.);
    TestEqual(TEXT("The defender receives the configured protection from settlement"), Raid::Number(DefenseHome, TEXT("shieldUntil")), Raid::Number(DefenseLog, TEXT("at")) + 3600.);
    const auto Retry = Raid::Decode(Sim.Execute(Attacker, TEXT("invade"), FString::Printf(TEXT("{\"target\":\"%s\"}"), *Defender)));
    TestTrue(TEXT("An immediate rematch is refused specifically by the shield"),
        !Raid::Flag(Retry, TEXT("ok")) && Raid::String(Retry, TEXT("error")).Contains(TEXT("shield")));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMBotRaidSchedulingTest, "BackyardMMO.Bots.RestartFairnessAndFrameBudget",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FBYMBotRaidSchedulingTest::RunTest(const FString& Parameters)
{
    namespace Raid = BYMBotRaidActivityTests;
    Raid::FSettingsGuard Guard;
    Guard.S->RivalBotCount = 7;
    Guard.S->BotActionsPerTick = 2;
    const double Epoch = 1770000000.;
    FString Error;
    FBYMSimulation Seed, Sim;
    if (!Seed.SetHostClockForAutomation(Epoch - 3600.) || !Seed.Initialize(nullptr, Error))
    { AddError(TEXT("Could not create the restart fixture. ") + Error); return false; }
    const auto Save = Seed.Serialize();
    const auto Records = Raid::SavedYards(Save);
    if (!TestEqual(TEXT("All seven rivals are saved"), Records.Num(), 7)) return false;
    // Rival 1 is still waiting. The oldest overdue rivals are at the end of
    // the roster, so scanning the first two entries each frame cannot pass.
    for (int32 I = 0; I < Records.Num(); ++I)
        Records[I]->AsObject()->SetNumberField(TEXT("nextDecision"), I == 0 ? Epoch + 12. : Epoch - I * 100.);
    if (!Sim.SetHostClockForAutomation(Epoch) || !Sim.Initialize(Save, Error))
    { AddError(TEXT("Could not load the overdue rival schedule. ") + Error); return false; }

    const auto CheckTurns = [&](const TCHAR* Reason, const TArray<int32>& Served)
    {
        const auto Yards = Raid::SavedYards(Sim.Serialize());
        if (!TestEqual(TEXT("Inactive rivals remain saved"), Yards.Num(), 7)) return;
        for (int32 I = 0; I < Yards.Num(); ++I)
        {
            const auto Yard = Yards[I]->AsObject();
            const FString Label = FString::Printf(TEXT("%s (rival %d)"), Reason, I + 1);
            TestEqual(Label, Raid::Number(Yard, TEXT("decisions")), Served.Contains(I + 1) ? 1. : 0.);
        }
    };
    Sim.Tick(Epoch, 1.f, true);
    CheckTurns(TEXT("Deferred host tick leaves all decisions for the frame pump"), {});
    Sim.PumpRivals();
    CheckTurns(TEXT("One frame processes only the two oldest deadlines"), {6, 7});
    Guard.S->RivalBotCount = 3;
    Sim.PumpRivals();
    TestEqual(TEXT("Shrink updates the active population"), Sim.GetActiveRivalCount(), 3);
    CheckTurns(TEXT("Inactive overdue rivals yield to active ones"), {2, 3, 6, 7});
    Guard.S->RivalBotCount = 0;
    Sim.PumpRivals();
    TestEqual(TEXT("The entire population can be paused"), Sim.GetActiveRivalCount(), 0);
    CheckTurns(TEXT("A paused frame serves nobody"), {2, 3, 6, 7});
    Guard.S->RivalBotCount = 7;
    Sim.PumpRivals();
    TestEqual(TEXT("Restoring the population reactivates saved yards"), Sim.GetActiveRivalCount(), 7);
    CheckTurns(TEXT("Reactivation serves the remaining overdue rivals"), {2, 3, 4, 5, 6, 7});
    Sim.PumpRivals();
    CheckTurns(TEXT("No replay of missed turns and no premature decisions"), {2, 3, 4, 5, 6, 7});
    Sim.Tick(Epoch + 12., 1.f, true);
    Sim.PumpRivals();
    CheckTurns(TEXT("The future deadline survives every resize"), {1, 2, 3, 4, 5, 6, 7});
    return true;
}
#endif
