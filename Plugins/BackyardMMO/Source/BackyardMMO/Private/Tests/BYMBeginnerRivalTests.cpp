#include "BYMSimulation.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "BYMSettings.h"
#include "Dom/JsonValue.h"
#include "Misc/AutomationTest.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"

// Execute the actual host simulation, catalog, command and save paths. The
// expected populations below are examples, not a second quota implementation.
namespace BYMBeginnerRivalTests
{
using FObject = TSharedPtr<FJsonObject>;
using FArray = TArray<TSharedPtr<FJsonValue>>;
const FString Beginner(TEXT("bot-000001"));
const FString Player(TEXT("beginner-test-player"));

struct FSettingsGuard
{
    UBYMSettings* S = GetMutableDefault<UBYMSettings>();
    const int32 Bots = S->RivalBotCount, Percent = S->BeginnerRivalPercent, Cells = S->YardCells;
    const int32 Starting = S->StartingResources, Floor = S->ResourceStorageFloor, Budget = S->BotActionsPerTick;
    const float Decision = S->BotDecisionSeconds, Production = S->ResourceProductionMultiplier;
    const float Training = S->TrainingTimeMultiplier, Construction = S->ConstructionTimeMultiplier;
    const float Step = S->SimulationStepSeconds, Damage = S->CombatDamageMultiplier, Movement = S->MonsterMovementMultiplier;
    explicit FSettingsGuard(int32 Count = 0)
    {
        S->RivalBotCount = Count; S->BeginnerRivalPercent = 15; S->YardCells = 40;
        S->StartingResources = 5000; S->ResourceStorageFloor = 1000; S->BotActionsPerTick = 100;
        S->BotDecisionSeconds = 86400; S->ResourceProductionMultiplier = 0;
        S->TrainingTimeMultiplier = 1; S->ConstructionTimeMultiplier = 1; S->SimulationStepSeconds = 1;
        S->CombatDamageMultiplier = 1; S->MonsterMovementMultiplier = 1;
    }
    ~FSettingsGuard()
    {
        S->RivalBotCount = Bots; S->BeginnerRivalPercent = Percent; S->YardCells = Cells;
        S->StartingResources = Starting; S->ResourceStorageFloor = Floor; S->BotActionsPerTick = Budget;
        S->BotDecisionSeconds = Decision; S->ResourceProductionMultiplier = Production;
        S->TrainingTimeMultiplier = Training; S->ConstructionTimeMultiplier = Construction; S->SimulationStepSeconds = Step;
        S->CombatDamageMultiplier = Damage; S->MonsterMovementMultiplier = Movement;
    }
};

FObject Decode(const FString& Text)
{ FObject O; FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), O); return O; }
FString Encode(const FObject& O)
{ FString Text; FJsonSerializer::Serialize(O.ToSharedRef(), TJsonWriterFactory<>::Create(&Text)); return Text; }
FObject Child(const FObject& O, const TCHAR* Field)
{ const FObject* V = nullptr; return O && O->TryGetObjectField(Field, V) && V ? *V : FObject(); }
FArray Array(const FObject& O, const TCHAR* Field)
{ const FArray* V = nullptr; return O && O->TryGetArrayField(Field, V) && V ? *V : FArray(); }
double Number(const FObject& O, const TCHAR* Field, double Missing = -1.)
{ double V = Missing; if (O) O->TryGetNumberField(Field, V); return V; }
FString String(const FObject& O, const TCHAR* Field)
{ FString V; if (O) O->TryGetStringField(Field, V); return V; }
bool Flag(const FObject& O, const TCHAR* Field)
{ bool V = false; return O && O->TryGetBoolField(Field, V) && V; }
bool Accepted(const FString& Reply) { return Flag(Decode(Reply), TEXT("ok")); }
FObject SavedYard(const FObject& Save, const FString& Id)
{
    for (const auto& V : Array(Save, TEXT("yards")))
        if (String(V->AsObject(), TEXT("id")) == Id) return V->AsObject();
    return nullptr;
}
FObject Building(const FObject& Yard, int32 Type)
{
    for (const auto& V : Array(Yard, TEXT("buildings")))
        if (Number(V->AsObject(), TEXT("type")) == Type) return V->AsObject();
    return nullptr;
}
FObject Snapshot(const FBYMSimulation& S, const FString& Id = Beginner)
{ return Decode(S.Snapshot(Id, FString())); }
FObject Yard(const FBYMSimulation& S, const FString& Id = Beginner)
{ return Child(Snapshot(S, Id), TEXT("yard")); }
bool Load(FAutomationTestBase& T, FBYMSimulation& S, const FObject& Save = nullptr)
{ FString Error; if (S.Initialize(Save, Error)) return true; T.AddError(TEXT("Beginner rival fixture: ") + Error); return false; }
bool AddPlayer(FAutomationTestBase& T, FBYMSimulation& S)
{ FString Error; if (S.AddPlayer(Player, Player, Error)) return true; T.AddError(Error); return false; }
FString BuildingRequest(const FObject& YardObject, int32 Type)
{ return FString::Printf(TEXT("{\"building\":\"%s\"}"), *String(Building(YardObject, Type), TEXT("id"))); }

TArray<FString> PublicBeginnerIds(const FBYMSimulation& S)
{
    TArray<FString> Result;
    const int32 Total = Array(S.Serialize(), TEXT("yards")).Num();
    for (int32 Page = 0; Page * 50 < Total; ++Page)
        for (const auto& V : Array(Decode(S.Ladder(Page)), TEXT("entries")))
            if (Flag(V->AsObject(), TEXT("beginnerRival"))) Result.Add(String(V->AsObject(), TEXT("id")));
    Result.Sort(); return Result;
}

void CheckProfile(FAutomationTestBase& T, const FObject& Y)
{
    T.TestTrue(TEXT("A beginner is still a genuine rival bot"), Flag(Y, TEXT("bot")));
    T.TestEqual(TEXT("Host saves the completed beginner migration"), Number(Y, TEXT("beginnerVersion")), 1.);
    T.TestEqual(TEXT("All eleven original starter buildings remain"), Array(Y, TEXT("buildings")).Num(), 11);
    for (const auto& V : Array(Y, TEXT("buildings")))
    {
        T.TestEqual(TEXT("Every beginner building stays level one"), Number(V->AsObject(), TEXT("level")), 1.);
        T.TestEqual(TEXT("No advanced building job can finish later"), Number(V->AsObject(), TEXT("targetLevel")), 1.);
        T.TestEqual(TEXT("No advanced construction remains queued"), Number(V->AsObject(), TEXT("workRemaining")), 0.);
    }
    T.TestEqual(TEXT("Beginner experience cannot accumulate"), Number(Y, TEXT("earnedExperience")), 0.);
    T.TestEqual(TEXT("Original starter building value remains accurate"), Number(Y, TEXT("baseValue")), 3087.);
    const FObject Levels = Child(Y, TEXT("monsterLevels"));
    T.TestTrue(TEXT("The only discovered monster is Pokey"), Levels && Levels->Values.Num() == 1);
    T.TestEqual(TEXT("Pokey stays at original level one"), Number(Levels, TEXT("C1")), 1.);
    const FObject Army = Child(Y, TEXT("army"));
    if (Army) for (const TPair<FString, TSharedPtr<FJsonValue>>& P : Army->Values)
        T.TestEqual(TEXT("Only Pokeys occupy beginner housing"), P.Key, FString(TEXT("C1")));
    for (const auto& V : Array(Y, TEXT("training")))
        T.TestEqual(TEXT("Only Pokeys remain in the paid Hatchery queue"), String(V->AsObject(), TEXT("type")), FString(TEXT("C1")));
    T.TestEqual(TEXT("Academy research cannot remain pending"), Array(Y, TEXT("monsterResearch")).Num(), 0);
    const FObject Powers = Child(Child(Y, TEXT("lab")), TEXT("powers"));
    T.TestTrue(TEXT("No advanced Monster Lab powers survive"), Powers && Powers->Values.IsEmpty());
    T.TestEqual(TEXT("Yard expansion remains at its original size"), Number(Child(Y, TEXT("economy")), TEXT("expansionLevel")), 0.);
    T.TestEqual(TEXT("Storage packing cannot upgrade behind the level cap"), Number(Child(Y, TEXT("economy")), TEXT("packingLevel")), 0.);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMBeginnerPopulationTest, "BackyardMMO.BeginnerRivals.ConfiguredPopulationQuota",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FBYMBeginnerPopulationTest::RunTest(const FString& Parameters)
{
    FSettingsGuard Guard;
    const int32 Counts[] = {0, 1, 6, 7, 20, 100, 1000};
    const int32 Expected[] = {0, 1, 1, 2, 3, 15, 150};
    for (int32 I = 0; I < UE_ARRAY_COUNT(Counts); ++I)
    {
        Guard.S->RivalBotCount = Counts[I]; FBYMSimulation S;
        if (!Load(*this, S) || !AddPlayer(*this, S)) return false;
        const FObject Save = S.Serialize(); int32 Beginners = 0, Rivals = 0;
        for (const auto& V : Array(Save, TEXT("yards")))
        {
            const FObject Y = V->AsObject(); if (!Flag(Y, TEXT("bot"))) continue; ++Rivals;
            if (Number(Y, TEXT("beginnerVersion")) == 1.) { ++Beginners; CheckProfile(*this, Y); }
        }
        TestEqual(TEXT("The percentage never changes the configured bot population"), Rivals, Counts[I]);
        TestEqual(FString::Printf(TEXT("Configured population %d reserves its rounded-up fifteen percent"), Counts[I]), Beginners, Expected[I]);
        TestEqual(TEXT("The global ladder identifies every active beginner"), PublicBeginnerIds(S).Num(), Expected[I]);
        TestFalse(TEXT("A human account is never selected by the bot quota"), Flag(Yard(S, Player), TEXT("beginnerRival")));
        TestTrue(TEXT("Human persistence has no applied beginner migration"), Number(SavedYard(Save, Player), TEXT("beginnerVersion")) != 1.);
        TMap<FString, int32> GlobalRanks;
        for (int32 Page = 0; Page * 50 < Counts[I] + 1; ++Page)
            for (const auto& V : Array(Decode(S.Ladder(Page)), TEXT("entries")))
                GlobalRanks.Add(String(V->AsObject(), TEXT("id")), static_cast<int32>(Number(V->AsObject(), TEXT("rank"))));
        const FObject FirstPage = Decode(S.Ladder(0, true));
        TestTrue(TEXT("The filtered response explicitly describes its selected mode"), Flag(FirstPage, TEXT("beginnerOnly")));
        TestEqual(TEXT("Filtered total reports eligible rivals rather than every saved yard"), Number(FirstPage, TEXT("total")), static_cast<double>(Expected[I]));
        TestEqual(TEXT("The configured quota is visible to the client"), Number(FirstPage, TEXT("configuredBeginnerCount")), static_cast<double>(Expected[I]));
        TestEqual(TEXT("Fresh rivals require no deferred migrations"), Number(FirstPage, TEXT("pendingBeginnerCount")), 0.);
        const int32 Pages = Counts[I] == 1000 ? 3 : 1;
        TestEqual(TEXT("Beginner pages retain the existing fifty-row limit"), Number(FirstPage, TEXT("totalPages")), static_cast<double>(Pages));
        TSet<FString> FilteredIds;
        for (int32 Page = 0; Page < Pages; ++Page)
            for (const auto& V : Array(Decode(S.Ladder(Page, true)), TEXT("entries")))
            {
                const FObject Entry = V->AsObject(); const FString Id = String(Entry, TEXT("id"));
                TestTrue(TEXT("Filtered rows are active normalized rival bots"), Flag(Entry, TEXT("bot")) && Flag(Entry, TEXT("activeBot")) && Flag(Entry, TEXT("beginnerRival")));
                TestEqual(TEXT("Filtering preserves the real global rank"), static_cast<int32>(Number(Entry, TEXT("rank"))), GlobalRanks.FindRef(Id));
                TestEqual(TEXT("Filtered cards expose the genuine starter Town Hall"), Number(Entry, TEXT("townHall")), 1.);
                TestEqual(TEXT("Filtered cards expose the genuine starter player level"), Number(Entry, TEXT("level")), 2.);
                TestFalse(TEXT("A rival cannot appear on two filtered pages"), FilteredIds.Contains(Id)); FilteredIds.Add(Id);
            }
        TestEqual(TEXT("Every eligible beginner is reachable across filtered pages"), FilteredIds.Num(), Expected[I]);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMBeginnerResizeTest, "BackyardMMO.BeginnerRivals.ResizeAndReloadKeepStableCohort",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FBYMBeginnerResizeTest::RunTest(const FString& Parameters)
{
    FSettingsGuard Guard(100); FBYMSimulation Original;
    if (!Load(*this, Original)) return false;
    const TArray<FString> Initial = PublicBeginnerIds(Original);
    Guard.S->RivalBotCount = 20; FBYMSimulation Reduced;
    if (!Load(*this, Reduced, Original.Serialize())) return false;
    const TArray<FString> Small = PublicBeginnerIds(Reduced);
    TestEqual(TEXT("Lowering bot count retains saved dormant yards"), Array(Reduced.Serialize(), TEXT("yards")).Num(), 100);
    TestEqual(TEXT("Only three of twenty active rivals are advertised as beginners"), Small.Num(), 3);
    for (const FString& Id : Small) TestTrue(TEXT("Reducing population keeps existing beginner identities"), Initial.Contains(Id));
    Guard.S->RivalBotCount = 100; FBYMSimulation Restored;
    if (!Load(*this, Restored, Reduced.Serialize())) return false;
    const TArray<FString> Again = PublicBeginnerIds(Restored);
    TestEqual(TEXT("Reactivation restores fifteen active beginners"), Again.Num(), Initial.Num());
    for (const FString& Id : Initial) TestTrue(TEXT("Save and reload do not reroll the selected identities"), Again.Contains(Id));
    Guard.S->BeginnerRivalPercent = 0; FBYMSimulation Disabled;
    if (!Load(*this, Disabled, Restored.Serialize())) return false;
    TestEqual(TEXT("An explicit zero-percent host override disables the reservation"), PublicBeginnerIds(Disabled).Num(), 0);
    Guard.S->BeginnerRivalPercent = 100; FBYMSimulation All;
    if (!Load(*this, All, Disabled.Serialize())) return false;
    TestEqual(TEXT("A hundred-percent host override reserves every active rival"), PublicBeginnerIds(All).Num(), 100);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMBeginnerEconomyTest, "BackyardMMO.BeginnerRivals.PaidTrainingCollectionRepairAndReload",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FBYMBeginnerEconomyTest::RunTest(const FString& Parameters)
{
    FSettingsGuard Guard(1); Guard.S->ResourceProductionMultiplier = 1;
    FBYMSimulation Seed; if (!Load(*this, Seed)) return false;
    FObject Save = Seed.Serialize(), Initial = SavedYard(Save, Beginner);
    Initial->SetNumberField(TEXT("nextDecision"), Number(Snapshot(Seed), TEXT("now")) + 86400.);
    Building(Initial, 20)->SetNumberField(TEXT("hp"), 3000.);
    FBYMSimulation S; if (!Load(*this, S, Save)) return false;
    TestTrue(TEXT("Beginner buys ordinary level-one Pokey training"), Accepted(S.Execute(Beginner, TEXT("train"), TEXT("{\"type\":\"C1\",\"count\":3}"))));
    TestEqual(TEXT("Three Pokeys debit their source cost of 250 Goo each"), Number(Child(Yard(S), TEXT("resources")), TEXT("goo")), 4250.);
    Save = S.Serialize(); const FObject Before = SavedYard(Save, Beginner);
    FBYMSimulation Reload; if (!Load(*this, Reload, Save)) return false;
    const FObject After = SavedYard(Reload.Serialize(), Beginner);
    TestEqual(TEXT("A completed migration never heals damage during reload"), Number(Building(After, 20), TEXT("hp")), 3000.);
    TestEqual(TEXT("Paid training survives reload without another reset"), Array(After, TEXT("training")).Num(), Array(Before, TEXT("training")).Num());
    TestEqual(TEXT("Reload cannot replenish the spent Goo"), Number(Child(After, TEXT("resources")), TEXT("goo")), 4250.);
    TestTrue(TEXT("Ordinary source repair remains available"), Accepted(Reload.Execute(Beginner, TEXT("repair"), BuildingRequest(After, 20))));
    double Now = Number(Snapshot(Reload), TEXT("now")); Reload.Tick(Now + 400., 1.f);
    TestEqual(TEXT("Time completes paid Pokeys in the normal Hatchery"), Number(Child(Yard(Reload), TEXT("army")), TEXT("C1")), 3.);
    TestEqual(TEXT("Ordinary repair restores the level-one Cannon"), Number(Building(Yard(Reload), 20), TEXT("hp")), 6000.);
    const double Twigs = Number(Child(Yard(Reload), TEXT("resources")), TEXT("twigs"));
    TestTrue(TEXT("Beginner can collect its genuine production"), Accepted(Reload.Execute(Beginner, TEXT("collect"), TEXT("{}"))));
    TestTrue(TEXT("Production collection increases the real resource wallet"), Number(Child(Yard(Reload), TEXT("resources")), TEXT("twigs")) > Twigs);
    CheckProfile(*this, SavedYard(Reload.Serialize(), Beginner));
    TestEqual(TEXT("The displayed level remains the natural starter level"), Number(Child(Yard(Reload), TEXT("experience")), TEXT("level")), 2.);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMBeginnerDamagedHousingTest, "BackyardMMO.BeginnerRivals.DamagedHousingAndPaidQueueSurviveCohortReentry",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FBYMBeginnerDamagedHousingTest::RunTest(const FString& Parameters)
{
    FSettingsGuard Guard(1); FBYMSimulation Seed; if (!Load(*this, Seed)) return false;
    if (!TestTrue(TEXT("The queue used in this fixture was paid through the actual host command"), Accepted(Seed.Execute(Beginner, TEXT("train"), TEXT("{\"type\":\"C1\",\"count\":3}"))))) return false;
    FObject Save = Seed.Serialize(), Before = SavedYard(Save, Beginner);
    Before->SetNumberField(TEXT("nextDecision"), Number(Snapshot(Seed), TEXT("now")) + 86400.);
    Child(Before, TEXT("army"))->SetNumberField(TEXT("C1"), 25.);
    Building(Before, 15)->SetNumberField(TEXT("hp"), 0.);
    Building(Before, 20)->SetNumberField(TEXT("hp"), 1234.);
    const FString HousingId = String(Building(Before, 15), TEXT("id"));
    FBYMSimulation S; if (!Load(*this, S, Save)) return false;
    const double Now = Number(Snapshot(S), TEXT("now"));
    Guard.S->BeginnerRivalPercent = 0; S.Tick(Now + .01, 0.f);
    TestFalse(TEXT("Live host settings can temporarily remove the reserved role"), Flag(Yard(S), TEXT("beginnerRival")));
    Guard.S->BeginnerRivalPercent = 15; S.Tick(Now + .02, 0.f);
    TestTrue(TEXT("Live re-entry restores the same reserved rival"), Flag(Yard(S), TEXT("beginnerRival")));
    Guard.S->BeginnerRivalPercent = 0; FBYMSimulation Disabled;
    if (!Load(*this, Disabled, S.Serialize())) return false;
    Guard.S->BeginnerRivalPercent = 15; FBYMSimulation Reentered;
    if (!Load(*this, Reentered, Disabled.Serialize())) return false;
    FObject After = SavedYard(Reentered.Serialize(), Beginner);
    CheckProfile(*this, After);
    TestEqual(TEXT("Destroyed Housing does not discard its previously owned Pokeys"), Number(Child(After, TEXT("army")), TEXT("C1")), 25.);
    TestEqual(TEXT("Destroyed Housing is not rebuilt for free on role re-entry"), Number(Building(After, 15), TEXT("hp")), 0.);
    TestEqual(TEXT("Unrelated combat damage is retained through re-entry"), Number(Building(After, 20), TEXT("hp")), 1234.);
    TestEqual(TEXT("The original Housing identity survives both kinds of re-entry"), String(Building(After, 15), TEXT("id")), HousingId);
    TestEqual(TEXT("The paid queue survives role changes and restart"), Array(After, TEXT("training")).Num(), 3);
    TestEqual(TEXT("Role changes do not refund the paid Pokey queue"), Number(Child(After, TEXT("resources")), TEXT("goo")), 4250.);
    if (!TestTrue(TEXT("The damaged Housing can begin its ordinary repair"), Accepted(Reentered.Execute(Beginner, TEXT("repair"), BuildingRequest(After, 15))))) return false;
    Reentered.Tick(Number(Snapshot(Reentered), TEXT("now")) + 1200., 0.f);
    Save = Reentered.Serialize(); FBYMSimulation RepairedReload;
    if (!Load(*this, RepairedReload, Save)) return false;
    After = SavedYard(RepairedReload.Serialize(), Beginner);
    TestEqual(TEXT("Completed repair is retained on restart"), Number(Building(After, 15), TEXT("hp")), 4000.);
    TestEqual(TEXT("The full ready army is retained without exceeding source Housing"), Number(Child(After, TEXT("army")), TEXT("C1")), 25.);
    TestEqual(TEXT("Paid output correctly waits while original Housing is full"), Array(After, TEXT("training")).Num(), 3);
    TestEqual(TEXT("Repairing Housing does not heal another damaged building"), Number(Building(After, 20), TEXT("hp")), 1234.);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMBeginnerAuthorityTest, "BackyardMMO.BeginnerRivals.AdvancedCommandsCannotEscapeProfile",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FBYMBeginnerAuthorityTest::RunTest(const FString& Parameters)
{
    FSettingsGuard Guard(1); Guard.S->StartingResources = 7500; FBYMSimulation S;
    if (!Load(*this, S) || !AddPlayer(*this, S)) return false;
    const FObject Before = SavedYard(S.Serialize(), Beginner);
    const FString Wallet = Encode(Child(Before, TEXT("resources")));
    const TCHAR* Operations[] = {TEXT("build"), TEXT("upgrade"), TEXT("research"), TEXT("unlock"), TEXT("labStart"),
        TEXT("labInstant"), TEXT("missionClaim"), TEXT("shopBuy"), TEXT("mapView"), TEXT("mapInvade"), TEXT("bunkerTransfer"), TEXT("catapultArm")};
    for (const TCHAR* Op : Operations)
    {
        const FString Payload = FString(Op) == TEXT("upgrade") ? BuildingRequest(Before, 14) : TEXT("{}");
        const FObject Result = Decode(S.Execute(Beginner, Op, Payload));
        TestFalse(FString(TEXT("Beginner host policy rejects ")) + Op, Flag(Result, TEXT("ok")));
        const FString Message = String(Result, TEXT("error"));
        TestTrue(TEXT("Rejection is the beginner policy, not a malformed fixture"), Message.Contains(TEXT("beginner")) || Message.Contains(TEXT("Beginner")));
    }
    TestFalse(TEXT("A non-Pokey species cannot enter the beginner queue"), Accepted(S.Execute(Beginner, TEXT("train"), TEXT("{\"type\":\"C2\",\"count\":1}"))));
    TestEqual(TEXT("Rejected advanced actions cannot spend or grant resources"), Encode(Child(SavedYard(S.Serialize(), Beginner), TEXT("resources"))), Wallet);
    TestTrue(TEXT("The same Town Hall upgrade remains available to a real player"), Accepted(S.Execute(Player, TEXT("upgrade"), BuildingRequest(Yard(S, Player), 14))));
    CheckProfile(*this, SavedYard(S.Serialize(), Beginner));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMBeginnerAutonomousRaidTest, "BackyardMMO.BeginnerRivals.AutonomousPaidPokeyRaidAndPermanentLevel",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FBYMBeginnerAutonomousRaidTest::RunTest(const FString& Parameters)
{
    FSettingsGuard Guard(1); Guard.S->BotDecisionSeconds = 1; Guard.S->MonsterMovementMultiplier = 10;
    FBYMSimulation Seed; if (!Load(*this, Seed) || !AddPlayer(*this, Seed)) return false;
    FObject Save = Seed.Serialize(); SavedYard(Save, Beginner)->SetNumberField(TEXT("nextDecision"), 0.);
    // An already-damaged human yard makes a deterministic short real battle;
    // no test invents a victory or gives the bot a starting army. Destroy the
    // Cannon completely: source towers still deal half damage at one HP.
    for (const auto& V : Array(SavedYard(Save, Player), TEXT("buildings")))
        V->AsObject()->SetNumberField(TEXT("hp"), Number(V->AsObject(), TEXT("type")) == 20. ? 0. : 1.);
    FBYMSimulation S; if (!Load(*this, S, Save)) return false;
    double Now = Number(Snapshot(S), TEXT("now")); bool SawAttack = false, Won = false; FObject LastBattle;
    for (int32 StepIndex = 0; StepIndex < 1200 && !Won; ++StepIndex)
    {
        Now += 1.; S.Tick(Now, 1.f);
        const FObject View = Snapshot(S), Bot = Child(View, TEXT("home")), Battle = Child(View, TEXT("battle"));
        if (Battle && String(Battle, TEXT("attacker")) == Beginner && !Array(Battle, TEXT("troops")).IsEmpty())
        {
            LastBattle = Battle;
            if (!SawAttack)
            {
                SawAttack = true;
                const int32 Deployed = Array(Battle, TEXT("troops")).Num();
                TestTrue(TEXT("An autonomous beginner spends its own Goo before deploying"), Number(Child(Bot, TEXT("resources")), TEXT("goo")) <= 5000. - Deployed * 250.);
                TestTrue(TEXT("Paid training budget bounds the deployment"), Deployed > 0 && Deployed <= 20);
                for (const auto& Unit : Array(Battle, TEXT("troops")))
                {
                    TestEqual(TEXT("The real bot battle deploys only Pokeys"), String(Unit->AsObject(), TEXT("type")), FString(TEXT("C1")));
                    TestEqual(TEXT("Deployed Pokeys retain their source level-one stats"), Number(Unit->AsObject(), TEXT("level")), 1.);
                }
            }
        }
        Won = Number(Bot, TEXT("wins")) > 0.;
        if (SawAttack && !Battle && !Array(Bot, TEXT("log")).IsEmpty()) break;
    }
    Save = S.Serialize();
    TestTrue(TEXT("The autonomous policy trains and launches a real invasion"), SawAttack);
    if (!Won)
    {
        FObject Diagnostics = MakeShared<FJsonObject>();
        Diagnostics->SetArrayField(TEXT("history"), Array(SavedYard(Save, Beginner), TEXT("log")));
        if (LastBattle) Diagnostics->SetObjectField(TEXT("lastBattle"), LastBattle);
        FArray Health;
        for (const auto& V : Array(SavedYard(Save, Player), TEXT("buildings")))
        {
            FObject B = MakeShared<FJsonObject>(); const FObject Existing = V->AsObject();
            B->SetStringField(TEXT("id"), String(Existing, TEXT("id")));
            for (const TCHAR* Key : {TEXT("type"), TEXT("hp"), TEXT("x"), TEXT("y")}) B->SetNumberField(Key, Number(Existing, Key));
            Health.Add(MakeShared<FJsonValueObject>(B));
        }
        Diagnostics->SetArrayField(TEXT("remainingBuildings"), Health);
        AddError(TEXT("Autonomous raid diagnostics: ") + Encode(Diagnostics));
    }
    TestTrue(TEXT("Normal movement, targeting and damage can win the invasion"), Won);
    CheckProfile(*this, SavedYard(Save, Beginner));
    TestTrue(TEXT("Winning beginners still compete for ordinary RP"), Number(SavedYard(Save, Beginner), TEXT("rp")) > 0.);
    TestTrue(TEXT("The defended human receives the ordinary invasion shield"), Number(SavedYard(Save, Player), TEXT("shieldUntil")) > Now);
    return true;
}
}
#endif
