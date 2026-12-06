#include "BYMSimulation.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "BYMSettings.h"
#include "Dom/JsonValue.h"
#include "Misc/AutomationTest.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

namespace BYMRivalWithdrawalTests
{
    using FObject = TSharedPtr<FJsonObject>;
    using FArray = TArray<TSharedPtr<FJsonValue>>;
    constexpr double Start = 1770000060.;
    const FString Invader = TEXT("withdrawal-invader"), Defender = TEXT("withdrawal-player");
    const TCHAR* const Deploy = TEXT("{\"type\":\"C1\",\"count\":1,\"x\":39,\"y\":39}");

    struct FGuard
    {
        UBYMSettings* S = GetMutableDefault<UBYMSettings>();
        const int32 Bots = S->RivalBotCount, Beginners = S->BeginnerRivalPercent, Cells = S->YardCells;
        const int32 Resources = S->StartingResources, Win = S->RPWin, Loss = S->RPLoss, Troops = S->MaximumTroopsPerBattle;
        const float Duration = S->MaximumBattleSeconds, Training = S->TrainingTimeMultiplier, Shield = S->ShieldSeconds;
        const float Speed = S->MonsterMovementMultiplier, Step = S->CombatSimulationStepSeconds;
        const bool bClamp = S->bClampRPAtZero;
        FGuard()
        {
            S->RivalBotCount = 0; S->BeginnerRivalPercent = 0; S->YardCells = 40;
            S->StartingResources = 5000; S->RPWin = 25; S->RPLoss = 15; S->MaximumTroopsPerBattle = 100;
            S->MaximumBattleSeconds = 300; S->TrainingTimeMultiplier = 1; S->ShieldSeconds = 3600;
            S->MonsterMovementMultiplier = 1; S->CombatSimulationStepSeconds = .1f; S->bClampRPAtZero = false;
        }
        ~FGuard()
        {
            S->RivalBotCount = Bots; S->BeginnerRivalPercent = Beginners; S->YardCells = Cells;
            S->StartingResources = Resources; S->RPWin = Win; S->RPLoss = Loss; S->MaximumTroopsPerBattle = Troops;
            S->MaximumBattleSeconds = Duration; S->TrainingTimeMultiplier = Training; S->ShieldSeconds = Shield;
            S->MonsterMovementMultiplier = Speed; S->CombatSimulationStepSeconds = Step; S->bClampRPAtZero = bClamp;
        }
    };

    FObject Child(const FObject& O, const TCHAR* K)
    { const FObject* V = nullptr; return O && O->TryGetObjectField(K, V) && V ? *V : FObject(); }
    FArray Array(const FObject& O, const TCHAR* K)
    { const FArray* V = nullptr; return O && O->TryGetArrayField(K, V) && V ? *V : FArray(); }
    FObject First(const FObject& O, const TCHAR* K)
    { const FArray A = Array(O, K); return A.IsEmpty() ? FObject() : A[0]->AsObject(); }
    double Number(const FObject& O, const TCHAR* K)
    { double V = -1.; if (O) O->TryGetNumberField(K, V); return V; }
    FString String(const FObject& O, const TCHAR* K)
    { FString V; if (O) O->TryGetStringField(K, V); return V; }
    bool Flag(const FObject& O, const TCHAR* K)
    { bool V = false; return O && O->TryGetBoolField(K, V) && V; }
    FObject Yard(const FObject& Save, const FString& Id)
    {
        for (const auto& V : Array(Save, TEXT("yards"))) if (String(V->AsObject(), TEXT("id")) == Id) return V->AsObject();
        return nullptr;
    }
    bool Accepted(const FString& Reply)
    { FObject O; return FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Reply), O) && Flag(O, TEXT("ok")); }
    bool Load(FAutomationTestBase& Test, FBYMSimulation& Sim, const FObject& Save, double At = Start)
    {
        FString Error;
        if (Sim.SetHostClockForAutomation(At) && Sim.Initialize(Save, Error)) return true;
        Test.AddError(TEXT("Withdrawal fixture failed to load. ") + Error); return false;
    }

    // Both branches share a real player-command invasion. Only the owner flag
    // differs. Defer the AI queue to prove resolution runs on the combat clock.
    FObject Seed(FAutomationTestBase& Test, bool bDeploy = true)
    {
        FBYMSimulation Sim; FString Error;
        if (!Load(Test, Sim, nullptr, Start - 60.)) return nullptr;
        if (!Sim.AddPlayer(Invader, Invader, Error) || !Sim.AddPlayer(Defender, Defender, Error))
        { Test.AddError(Error); return nullptr; }
        if (!Test.TestTrue(TEXT("Pay for a wave and a reserve"), Accepted(Sim.Execute(Invader, TEXT("train"), TEXT("{\"type\":\"C1\",\"count\":2}"))))) return nullptr;
        Sim.Tick(Start, 0.f, true);
        if (!Test.TestTrue(TEXT("Start a backyard invasion"), Accepted(Sim.Execute(Invader, TEXT("invade"), TEXT("{\"target\":\"withdrawal-player\"}"))))) return nullptr;
        if (bDeploy && !Test.TestTrue(TEXT("Use one of the two trained monsters"), Accepted(Sim.Execute(Invader, TEXT("deploy"), Deploy)))) return nullptr;
        const FObject Save = Sim.Serialize(), Battle = First(Save, TEXT("battles"));
        if (!Test.TestTrue(TEXT("Host saved both participants and the full battle clock"), Yard(Save, Invader) && Yard(Save, Defender)
            && Number(Battle, TEXT("endsAt")) == Start + 300. && (!bDeploy || First(Battle, TEXT("troops")).IsValid()))) return nullptr;
        return Save;
    }
    void MakeRival(const FObject& Save)
    {
        GetMutableDefault<UBYMSettings>()->RivalBotCount = 1;
        const FObject Owner = Yard(Save, Invader);
        Owner->SetBoolField(TEXT("bot"), true); Owner->SetNumberField(TEXT("layoutRevision"), 1);
        Owner->SetNumberField(TEXT("nextDecision"), Start + 60.);
    }
    void AdvanceCombat(FBYMSimulation& Sim, int32 Tenths)
    {
        for (int32 I = 1; I <= Tenths && Sim.HasActiveBattles(); ++I) Sim.Tick(Start + I / 10., .1f, true);
    }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMRivalSpentWaveTest, "BackyardMMO.Bots.Withdrawal.SpentWaveWithReserves",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FBYMRivalSpentWaveTest::RunTest(const FString& Parameters)
{
    namespace R = BYMRivalWithdrawalTests;
    R::FGuard Guard;
    const auto Save = R::Seed(*this); if (!Save) return false;
    const auto Battle = R::First(Save, TEXT("battles"));
    const FString BattleId = R::String(Battle, TEXT("id"));
    R::First(Battle, TEXT("troops"))->SetNumberField(TEXT("hp"), 0);

    FBYMSimulation Human;
    if (!R::Load(*this, Human, Save)) return false;
    R::AdvanceCombat(Human, 250);
    TestTrue(TEXT("A player retains time to choose another wave"), Human.HasActiveBattles());
    TestTrue(TEXT("The remaining fighter really is deployable"), R::Accepted(Human.Execute(R::Invader, TEXT("deploy"), R::Deploy)));

    R::MakeRival(Save);
    FBYMSimulation Rival;
    if (!R::Load(*this, Rival, Save)) return false;
    R::AdvanceCombat(Rival, 80);
    if (!TestFalse(TEXT("A defeated rival releases the player long before its next turn"), Rival.HasActiveBattles())) return false;
    const auto End = Rival.Serialize(), Home = R::Yard(End, R::Defender), Away = R::Yard(End, R::Invader);
    const auto Defense = R::First(Home, TEXT("log")), Attack = R::First(Away, TEXT("log"));
    TestTrue(TEXT("Both sides record the same contested defense"), !BattleId.IsEmpty() && R::String(Defense, TEXT("battle")) == BattleId
        && R::String(Attack, TEXT("battle")) == BattleId && R::Flag(Defense, TEXT("contested")) && R::Flag(Attack, TEXT("contested"))
        && R::Flag(Defense, TEXT("won")) && !R::Flag(Attack, TEXT("won")));
    TestEqual(TEXT("Uncommitted reserve stays at home"), R::Number(R::Child(Away, TEXT("army")), TEXT("C1")), 1.);
    TestEqual(TEXT("Protection starts when the player wins"), R::Number(Home, TEXT("shieldUntil")), R::Number(Defense, TEXT("at")) + 3600.);
    TestEqual(TEXT("Defender earns the configured RP"), R::Number(Home, TEXT("rp")), 25.);
    TestEqual(TEXT("Invader pays the configured loss"), R::Number(Away, TEXT("rp")), -15.);

    FBYMSimulation Resumed;
    if (!R::Load(*this, Resumed, End, R::Start + 8.)) return false;
    Resumed.Tick(R::Start + 301., 1.f, true);
    const auto Later = Resumed.Serialize(), Player = R::Yard(Later, R::Defender), Bot = R::Yard(Later, R::Invader);
    TestEqual(TEXT("Original deadline cannot repeat defender credit"), R::Number(Player, TEXT("wins")), 1.);
    TestEqual(TEXT("Original deadline cannot repeat invader loss"), R::Number(Bot, TEXT("losses")), 1.);
    TestEqual(TEXT("Only one defense report after reload"), R::Array(Player, TEXT("log")).Num(), 1);
    TestEqual(TEXT("Only one invasion report after reload"), R::Array(Bot, TEXT("log")).Num(), 1);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMRivalEmptyLaunchTest, "BackyardMMO.Bots.Withdrawal.EmptyLaunchIsUncontested",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FBYMRivalEmptyLaunchTest::RunTest(const FString& Parameters)
{
    namespace R = BYMRivalWithdrawalTests;
    R::FGuard Guard;
    const auto Save = R::Seed(*this, false); if (!Save) return false;
    R::MakeRival(Save);
    FBYMSimulation Sim;
    if (!R::Load(*this, Sim, Save)) return false;
    R::AdvanceCombat(Sim, 80);
    if (!TestFalse(TEXT("An empty launch releases the player within eight seconds"), Sim.HasActiveBattles())) return false;
    const auto End = Sim.Serialize(), Home = R::Yard(End, R::Defender), Away = R::Yard(End, R::Invader);
    const auto Log = R::First(Away, TEXT("log"));
    TestTrue(TEXT("The rival receives only a scouting result"), Log && !R::Flag(Log, TEXT("contested")));
    TestEqual(TEXT("No free defense wins"), R::Number(Home, TEXT("wins")), 0.);
    TestEqual(TEXT("No free defensive RP"), R::Number(Home, TEXT("rp")), 0.);
    TestEqual(TEXT("No unearned protection"), R::Number(Home, TEXT("shieldUntil")), 0.);
    TestEqual(TEXT("No lost reserves"), R::Number(R::Child(Away, TEXT("army")), TEXT("C1")), 2.);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMRivalActiveCombatTest, "BackyardMMO.Bots.Withdrawal.MovingAndStalledFighters",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FBYMRivalActiveCombatTest::RunTest(const FString& Parameters)
{
    namespace R = BYMRivalWithdrawalTests;
    R::FGuard Guard;
    const auto Save = R::Seed(*this); if (!Save) return false;
    R::MakeRival(Save);
    // Disable the tower to isolate movement and fighting from incoming damage.
    for (const auto& V : R::Array(R::Yard(Save, R::Defender), TEXT("buildings")))
        if (R::Number(V->AsObject(), TEXT("type")) == 20) V->AsObject()->SetNumberField(TEXT("hp"), 0);
    const auto Troop = R::First(R::First(Save, TEXT("battles")), TEXT("troops"));
    Guard.S->MonsterMovementMultiplier = .02f;
    FBYMSimulation Moving;
    if (!R::Load(*this, Moving, Save)) return false;
    R::AdvanceCombat(Moving, 220);
    if (!TestTrue(TEXT("A long approach without a hit keeps the invasion open"), Moving.HasActiveBattles())) return false;
    const auto Walker = R::First(R::First(Moving.Serialize(), TEXT("battles")), TEXT("troops"));
    TestTrue(TEXT("The survivor advanced on the yard"), Walker && (R::Number(Walker, TEXT("x")) != R::Number(Troop, TEXT("x"))
        || R::Number(Walker, TEXT("y")) != R::Number(Troop, TEXT("y"))));

    // A valid saved maximum cooldown leaves a fighter standing in range
    // without movement or damage. A live HP value alone cannot hold the yard.
    Guard.S->MonsterMovementMultiplier = 1;
    Troop->SetNumberField(TEXT("attackCooldown"), 60.);
    FBYMSimulation Stalled;
    if (!R::Load(*this, Stalled, Save)) return false;
    R::AdvanceCombat(Stalled, 450);
    TestFalse(TEXT("A stationary fighter without progress stops before timeout"), Stalled.HasActiveBattles());
    TestEqual(TEXT("Stalemate counts as the player's defense"), R::Number(R::Yard(Stalled.Serialize(), R::Defender), TEXT("wins")), 1.);
    return true;
}
#endif
