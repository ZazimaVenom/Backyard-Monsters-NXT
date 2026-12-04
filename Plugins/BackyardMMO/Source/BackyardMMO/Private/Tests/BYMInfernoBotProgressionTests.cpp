#include "BYMSimulation.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "BYMChaosTestFixture.h"

namespace BYMInfernoBotTests
{
using namespace BYMChaosTests;
FObject BotFixture(FAutomationTestBase& Test, int32 Decisions = 11, bool bAllUnlocked = false)
{
    UBYMSettings* Settings = GetMutableDefault<UBYMSettings>();
    const int32 PreviousBots = Settings->RivalBotCount; Settings->RivalBotCount = 0;
    FObject Save = Fixture(Test); Settings->RivalBotCount = PreviousBots;
    if (!Save) return nullptr;
    FObject Primary = SavedYard(Save), Yard = SavedInferno(Save);
    Primary->SetBoolField(TEXT("bot"), true); Primary->SetNumberField(TEXT("decisions"), Decisions); Primary->SetNumberField(TEXT("nextDecision"), 0);
    Yard->SetBoolField(TEXT("bot"), true);
    FArray Buildings = Array(Yard, TEXT("buildings")); const FObject Template = Buildings[0]->AsObject();
    const int32 Types[] = {8, 26, 13, 128, 5, 11};
    const int32 Levels[] = {4, 4, 3, 6, 4, 1};
    const int32 Health[] = {64000, 20000, 32000, 130000, 28000, 5000};
    for (int32 I = 0; I < 6; ++I)
        Buildings.Add(MakeShared<FJsonValueObject>(MakeBuilding(Template, FString::Printf(TEXT("inferno-bot-%d"), Types[I]), Types[I], Levels[I], Health[I], 20 + 8 * I, 3)));
    Yard->SetArrayField(TEXT("buildings"), Buildings);
    FObject Hatchery = Obj(); Hatchery->SetStringField(TEXT("building"), TEXT("inferno-bot-13"));
    Hatchery->SetObjectField(TEXT("active"), Obj()); Hatchery->SetArrayField(TEXT("queue"), FArray());
    Yard->SetArrayField(TEXT("hatcheries"), FArray{MakeShared<FJsonValueObject>(Hatchery)});
    if (bAllUnlocked)
        for (int32 I = 1; I <= 8; ++I) Child(Yard, TEXT("monsterLevels"))->SetNumberField(TEXT("IC") + FString::FromInt(I), 1);
    return Save;
}
bool RealmCommand(FBYMSimulation& Sim, const TCHAR* Operation, const FString& Type, int32 Count = 0)
{
    FObject Params = Obj(); Params->SetStringField(TEXT("yard"), TEXT("inferno:") + Owner); Params->SetStringField(TEXT("type"), Type);
    if (Count > 0) Params->SetNumberField(TEXT("count"), Count);
    return Do(Sim, Operation, Params);
}
FArray Queued(const FObject& Yard)
{
    FArray Entries;
    for (const auto& Value : Array(Yard, TEXT("hatcheries")))
    {
        const FObject Hatchery = Value->AsObject(), Active = Child(Hatchery, TEXT("active"));
        if (Active && !Str(Active, TEXT("type")).IsEmpty()) Entries.Add(MakeShared<FJsonValueObject>(Active));
        for (const auto& Waiting : Array(Hatchery, TEXT("queue"))) Entries.Add(Waiting);
    }
    return Entries;
}
void OneDecision(FBYMSimulation& Sim)
{
    const double Now = Num(Snapshot(Sim), TEXT("now")); Sim.Tick(Now + 1., 1.f);
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMInfernoBotPaidDiscovery, "BackyardMonstersNXT.Inferno.Bots.PaidDiscoveryAndResearch", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FBYMInfernoBotPaidDiscovery::RunTest(const FString& Parameters)
{
    using namespace BYMInfernoBotTests; (void)Parameters; FSettingsGuard Guard;
    FObject Save = BotFixture(*this); if (!Save) return false;
    Guard.S->RivalBotCount = 1;
    FBYMSimulation Sim; if (!Load(*this, Sim, Save)) return false;
    const double Before = Num(Child(SavedInferno(Sim.Serialize()), TEXT("resources")), TEXT("putty"));
    const double SurfaceBefore = Num(Child(SavedYard(Sim.Serialize()), TEXT("resources")), TEXT("putty"));
    OneDecision(Sim); FObject Result = SavedInferno(Sim.Serialize());
    const FObject Job = Child(Result, TEXT("monsterUnlock"));
    TestEqual(TEXT("Progressed bot discovers Zagnoid through the real Strongbox job"), Str(Job, TEXT("type")), FString(TEXT("IC2")));
    TestEqual(TEXT("Source sulfur debit, not free research"), Num(Child(Result, TEXT("resources")), TEXT("putty")), Before - 4800.);
    TestEqual(TEXT("Surface Putty is isolated"), Num(Child(SavedYard(Sim.Serialize()), TEXT("resources")), TEXT("putty")), SurfaceBefore);
    TestEqual(TEXT("Unlock is not immediately granted"), Num(Child(Result, TEXT("monsterLevels")), TEXT("IC2")), 0.);
    FBYMSimulation Reloaded; if (!Load(*this, Reloaded, Sim.Serialize())) return false;
    TestEqual(TEXT("Paid unlock survives a host restart"), Str(Child(SavedInferno(Reloaded.Serialize()), TEXT("monsterUnlock")), TEXT("type")), FString(TEXT("IC2")));
    const double Ready = Num(Job, TEXT("readyAt"));
    Reloaded.Tick(Ready + 1., 0.f);
    TestEqual(TEXT("Only completion of the original timer unlocks Zagnoid"), Num(Child(SavedInferno(Reloaded.Serialize()), TEXT("monsterLevels")), TEXT("IC2")), 1.);
    Save = BotFixture(*this, 11, true); if (!Save) return false;
    FBYMSimulation Research; if (!Load(*this, Research, Save)) return false;
    const double Sulfur = Num(Child(SavedInferno(Research.Serialize()), TEXT("resources")), TEXT("putty"));
    OneDecision(Research); Result = SavedInferno(Research.Serialize());
    const FArray Jobs = Array(Result, TEXT("monsterResearch"));
    if (!TestEqual(TEXT("Existing Academy starts one real job"), Jobs.Num(), 1)) return false;
    TestEqual(TEXT("Research uses earned species level"), Str(Jobs[0]->AsObject(), TEXT("type")), FString(TEXT("IC1")));
    TestEqual(TEXT("Original level-two sulfur cost"), Num(Child(Result, TEXT("resources")), TEXT("putty")), Sulfur - 2400.);
    TestEqual(TEXT("Research does not grant a free instant level"), Num(Child(Result, TEXT("monsterLevels")), TEXT("IC1")), 1.);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMInfernoBotMixedQueue, "BackyardMonstersNXT.Inferno.Bots.MixedArmyCountsReadyAndQueuedStock", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FBYMInfernoBotMixedQueue::RunTest(const FString& Parameters)
{
    using namespace BYMInfernoBotTests; (void)Parameters; FSettingsGuard Guard;
    FObject Save = BotFixture(*this, 8, false); if (!Save) return false;
    FObject Yard = SavedInferno(Save), Levels = Child(Yard, TEXT("monsterLevels"));
    Levels->SetNumberField(TEXT("IC2"), 1); Levels->SetNumberField(TEXT("IC3"), 1);
    Child(Yard, TEXT("army"))->SetNumberField(TEXT("IC1"), 3);
    for (int32 Resource = 0; Resource < 3; ++Resource) Child(Yard, TEXT("resources"))->SetNumberField(CanonicalResources[Resource], 0);
    Guard.S->RivalBotCount = 1; FBYMSimulation Sim; if (!Load(*this, Sim, Save)) return false;
    TestTrue(TEXT("Seed queue through the real paid train command"), RealmCommand(Sim, TEXT("train"), TEXT("IC2"), 10));
    const double Magma = Num(Child(SavedInferno(Sim.Serialize()), TEXT("resources")), TEXT("goo"));
    OneDecision(Sim); FObject Result = SavedInferno(Sim.Serialize());
    int32 Malphus = 0, Zagnoid = 0, Spurtz = 0;
    for (const auto& Value : Queued(Result))
    {
        const FObject Item = Value->AsObject();
        if (Str(Item, TEXT("type")) == TEXT("IC3")) Malphus += static_cast<int32>(Num(Item, TEXT("count")));
        if (Str(Item, TEXT("type")) == TEXT("IC2")) Zagnoid += static_cast<int32>(Num(Item, TEXT("count")));
        if (Str(Item, TEXT("type")) == TEXT("IC1")) Spurtz += static_cast<int32>(Num(Item, TEXT("count")));
    }
    TestEqual(TEXT("Underrepresented unlocked monster is trained"), Malphus, 3);
    TestEqual(TEXT("Existing queued Zagnoids count toward composition"), Zagnoid, 10);
    TestEqual(TEXT("Existing Spurtz stock does not get another identical queue"), Spurtz, 0);
    TestEqual(TEXT("All three Malphus are paid from Inferno Magma"), Num(Child(Result, TEXT("resources")), TEXT("goo")), Magma - 9000.);
    TestEqual(TEXT("No second bot/account is created"), Sim.GetActiveRivalCount(), 1);
    FBYMSimulation Reloaded; if (!Load(*this, Reloaded, Sim.Serialize())) return false;
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMInfernoBotSourceGates, "BackyardMonstersNXT.Inferno.Bots.SourceAcademyCapAndNoFunds", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FBYMInfernoBotSourceGates::RunTest(const FString& Parameters)
{
    using namespace BYMInfernoBotTests; (void)Parameters; FSettingsGuard Guard;
    FObject Save = BotFixture(*this, 11, true); if (!Save) return false;
    FObject Yard = SavedInferno(Save);
    for (int32 I = 1; I <= 8; ++I) Child(Yard, TEXT("monsterLevels"))->SetNumberField(TEXT("IC") + FString::FromInt(I), 5);
    Guard.S->RivalBotCount = 1; FBYMSimulation Funded; if (!Load(*this, Funded, Save)) return false;
    TestTrue(TEXT("Cap case has enough Sulfur to pay any next-level research"), Num(Child(SavedInferno(Funded.Serialize()), TEXT("resources")), TEXT("putty")) >= 100000000.);
    TestFalse(TEXT("Funded level-four Academy cannot research the sixth stat row"), RealmCommand(Funded, TEXT("research"), TEXT("IC1")));
    OneDecision(Funded);
    TestTrue(TEXT("Funded AI respects the original Academy gate"), Array(SavedInferno(Funded.Serialize()), TEXT("monsterResearch")).IsEmpty());
    TestEqual(TEXT("Earned level remains five"), Num(Child(SavedInferno(Funded.Serialize()), TEXT("monsterLevels")), TEXT("IC1")), 5.);
    for (const TCHAR* Resource : CanonicalResources) Child(Yard, TEXT("resources"))->SetNumberField(Resource, 0);
    FBYMSimulation Empty; if (!Load(*this, Empty, Save)) return false;
    OneDecision(Empty); const FObject Result = SavedInferno(Empty.Serialize());
    TestTrue(TEXT("No privileged AI research on empty wallets"), Array(Result, TEXT("monsterResearch")).IsEmpty());
    TestTrue(TEXT("No free training on an empty Magma balance"), Queued(Result).IsEmpty());
    for (const TCHAR* Resource : CanonicalResources) TestEqual(TEXT("Empty wallets stay empty"), Num(Child(Result, TEXT("resources")), Resource), 0.);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMInfernoBotBeginnerExclusion, "BackyardMonstersNXT.Inferno.Bots.PermanentBeginnersStayExcluded", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FBYMInfernoBotBeginnerExclusion::RunTest(const FString& Parameters)
{
    using namespace BYMInfernoBotTests; (void)Parameters; FSettingsGuard Guard;
    FObject Save = BotFixture(*this, 11, false); if (!Save) return false;
    Guard.S->RivalBotCount = 1; Guard.S->BeginnerRivalPercent = 100;
    FBYMSimulation Sim; if (!Load(*this, Sim, Save)) return false;
    TestFalse(TEXT("Existing beginner migration removes a progressed Inferno yard"), SavedInferno(Sim.Serialize()).IsValid());
    OneDecision(Sim);
    TestFalse(TEXT("Beginner AI cannot recreate the Inferno yard"), SavedInferno(Sim.Serialize()).IsValid());
    TestFalse(TEXT("Beginner cannot invoke paid Inferno discovery"), RealmCommand(Sim, TEXT("unlock"), TEXT("IC2")));
    const FObject Primary = SavedYard(Sim.Serialize());
    TestEqual(TEXT("Beginner retains its original level-one Pokey unlock"), Num(Child(Primary, TEXT("monsterLevels")), TEXT("C1")), 1.);
    TestEqual(TEXT("Beginner has no Inferno species unlock"), Num(Child(Primary, TEXT("monsterLevels")), TEXT("IC1")), 0.);
    TestEqual(TEXT("Beginner cannot start the Cavern progression"), Num(Child(Primary, TEXT("infernoProgress")), TEXT("portalLevel")), 0.);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMInfernoBotRaidArmy, "BackyardMonstersNXT.Inferno.Bots.RaidConsumesMixedOwnedArmyAndRotatesFlinger", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FBYMInfernoBotRaidArmy::RunTest(const FString& Parameters)
{
    using namespace BYMInfernoBotTests; (void)Parameters; FSettingsGuard Guard;
    TArray<FString> Formations;
    // Pick two known roster offsets using this platform's actual FString hash.
    // Unreal and the portable adapter need not hash an account identically.
    // BotAction increments first; avoid its legitimate every-seventh mission
    // claim without changing either production scheduling or the hashed order.
    TArray<int32> RaidDecisions;
    for (const uint32 DesiredOffset : {0U, 4U})
    {
        uint32 Cycle = (DesiredOffset + 8U - GetTypeHash(Owner) % 8U) % 8U;
        int32 Turn = 9 + 12 * static_cast<int32>(Cycle);
        if (Turn % 7 == 0) { Cycle += 8U; Turn = 9 + 12 * static_cast<int32>(Cycle); }
        RaidDecisions.Add(Turn - 1);
    }
    for (const int32 Decisions : RaidDecisions)
    {
        FObject Save = BotFixture(*this, Decisions, true); if (!Save) return false;
        FObject Yard = SavedInferno(Save), Flinger = Building(Yard, 5);
        Flinger->SetNumberField(TEXT("level"), 1); Flinger->SetNumberField(TEXT("targetLevel"), 1); Flinger->SetNumberField(TEXT("hp"), 4000);
        for (int32 I = 1; I <= 8; ++I) Child(Yard, TEXT("army"))->SetNumberField(TEXT("IC") + FString::FromInt(I), 1);
        const FString SurfaceArmy = Encode(Child(SavedYard(Save), TEXT("army")));
        Guard.S->RivalBotCount = 1; FBYMSimulation Sim; if (!Load(*this, Sim, Save)) return false;
        OneDecision(Sim); const FObject After = Sim.Serialize(); const FArray Battles = Array(After, TEXT("battles"));
        if (!TestEqual(*FString::Printf(TEXT("Ready progressed bot starts a real Inferno map raid (decision %d)"), Decisions), Battles.Num(), 1)) return false;
        const FObject Battle = Battles[0]->AsObject();
        TestEqual(TEXT("Attacking army belongs to its earned Inferno yard"), Str(Battle, TEXT("attacker")), FString(TEXT("inferno:")) + Owner);
        TestEqual(TEXT("Personal Moloch raid is not PvP"), Num(Child(Battle, TEXT("infernoMapBattle")), TEXT("kind")), 1.);
        const FArray Troops = Array(Battle, TEXT("troops"));
        TestTrue(TEXT("Bot deploys at least two trained species immediately"), Troops.Num() >= 2);
        TArray<FString> Deployed; int32 Used = 0;
        const int32 Housing[] = {15, 15, 15, 30, 40, 50, 80, 100};
        for (const auto& Value : Troops)
        {
            const FString Type = Str(Value->AsObject(), TEXT("type"));
            TestTrue(TEXT("No surface monster is substituted into the raid"), Type.StartsWith(TEXT("IC")));
            Deployed.Add(Type);
            for (int32 I = 1; I <= 8; ++I) if (Type == TEXT("IC") + FString::FromInt(I)) Used += Housing[I - 1];
        }
        TestTrue(TEXT("Original level-one Flinger capacity is respected"), Used <= 200);
        const FObject Stock = Child(SavedInferno(After), TEXT("army"));
        for (int32 I = 1; I <= 8; ++I)
        {
            const FString Type = TEXT("IC") + FString::FromInt(I);
            TestEqual(TEXT("Only actually deployed owned stock is consumed"), Num(Stock, *Type), Deployed.Contains(Type) ? 0. : 1.);
        }
        TestEqual(TEXT("Surface army is not spent by an Inferno bot raid"), Encode(Child(SavedYard(After), TEXT("army"))), SurfaceArmy);
        Deployed.Sort(); Formations.Add(FString::Join(Deployed, TEXT(",")));
        FBYMSimulation Reloaded; if (!Load(*this, Reloaded, After)) return false;
        TestEqual(TEXT("Active Inferno raid and deployed army survive reload"), Array(Array(Reloaded.Serialize(), TEXT("battles"))[0]->AsObject(), TEXT("troops")).Num(), Troops.Num());
    }
    TestTrue(TEXT("A later raid rotates which species fit the limited Flinger"), Formations.Num() == 2 && Formations[0] != Formations[1]);
    return true;
}
#endif
