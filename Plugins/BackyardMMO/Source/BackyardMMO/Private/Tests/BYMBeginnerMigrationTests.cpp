#include "BYMSimulation.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "BYMSettings.h"
#include "Dom/JsonValue.h"
#include "Misc/AutomationTest.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"

namespace BYMBeginnerMigrationTests
{
    using FObject = TSharedPtr<FJsonObject>;
    using FArray = TArray<TSharedPtr<FJsonValue>>;
    const FString Beginner(TEXT("bot-000001")), Ordinary(TEXT("bot-000002")), Player(TEXT("beginner-migration-player"));

    struct FSettingsGuard
    {
        UBYMSettings* S = GetMutableDefault<UBYMSettings>();
        int32 Bots = S->RivalBotCount, Percent = S->BeginnerRivalPercent, Cells = S->YardCells;
        int32 Starting = S->StartingResources, RPWin = S->RPWin, RPLoss = S->RPLoss;
        float Production = S->ResourceProductionMultiplier, Decision = S->BotDecisionSeconds;
        float Duration = S->MaximumBattleSeconds, Shield = S->ShieldSeconds;
        FSettingsGuard()
        {
            S->RivalBotCount = 2; S->BeginnerRivalPercent = 0; S->YardCells = 40;
            S->StartingResources = 5000; S->ResourceProductionMultiplier = 0;
            S->BotDecisionSeconds = 86400; S->MaximumBattleSeconds = 300;
            S->RPWin = 25; S->RPLoss = 15; S->ShieldSeconds = 3600;
        }
        ~FSettingsGuard()
        {
            S->RivalBotCount = Bots; S->BeginnerRivalPercent = Percent; S->YardCells = Cells;
            S->StartingResources = Starting; S->ResourceProductionMultiplier = Production;
            S->BotDecisionSeconds = Decision; S->MaximumBattleSeconds = Duration;
            S->RPWin = RPWin; S->RPLoss = RPLoss; S->ShieldSeconds = Shield;
        }
    };

    FObject Obj() { return MakeShared<FJsonObject>(); }
    FObject Decode(const FString& Text)
    { FObject O; FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), O); return O; }
    FString Encode(const FObject& O)
    { FString Text; FJsonSerializer::Serialize(O.ToSharedRef(), TJsonWriterFactory<>::Create(&Text)); return Text; }
    FObject Clone(const FObject& O) { return Decode(Encode(O)); }
    FObject Child(const FObject& O, const TCHAR* Key)
    { const FObject* V = nullptr; return O && O->TryGetObjectField(Key, V) && V ? *V : FObject(); }
    FArray Array(const FObject& O, const TCHAR* Key)
    { const FArray* V = nullptr; return O && O->TryGetArrayField(Key, V) && V ? *V : FArray(); }
    double Number(const FObject& O, const TCHAR* Key)
    { double V = 0; if (O) O->TryGetNumberField(Key, V); return V; }
    FString String(const FObject& O, const TCHAR* Key)
    { FString V; if (O) O->TryGetStringField(Key, V); return V; }
    bool Flag(const FObject& O, const TCHAR* Key)
    { bool V = false; return O && O->TryGetBoolField(Key, V) && V; }
    bool Accepted(const FString& Text) { return Flag(Decode(Text), TEXT("ok")); }
    FObject Yard(const FObject& Save, const FString& Id)
    {
        for (const TSharedPtr<FJsonValue>& V : Array(Save, TEXT("yards")))
            if (V && V->Type == EJson::Object && String(V->AsObject(), TEXT("id")) == Id) return V->AsObject();
        return nullptr;
    }
    FObject Building(const FObject& Y, int32 Type)
    {
        for (const TSharedPtr<FJsonValue>& V : Array(Y, TEXT("buildings")))
            if (Number(V->AsObject(), TEXT("type")) == Type) return V->AsObject();
        return nullptr;
    }
    FObject PublicYard(const FBYMSimulation& S, const FString& Id)
    { return Child(Decode(S.Snapshot(Id, FString())), TEXT("yard")); }
    bool Load(FAutomationTestBase& Test, FBYMSimulation& S, const FObject& Save)
    {
        FString Error;
        if (S.Initialize(Save, Error)) return true;
        Test.AddError(TEXT("Beginner migration fixture: ") + Error); return false;
    }
    FString EncodedArray(const FObject& O, const TCHAR* Key)
    { FObject Wrapper = Obj(); Wrapper->SetArrayField(TEXT("items"), Array(O, Key)); return Encode(Wrapper); }

    // This is a valid progressed host save, not another implementation of bot
    // policy. Load it once with the policy disabled before testing migration.
    void ProgressYard(const FObject& Y, int32 Pokeys, int32 Record)
    {
        Y->RemoveField(TEXT("beginnerVersion"));
        Y->SetNumberField(TEXT("earnedExperience"), 1000000 + Record);
        Y->SetNumberField(TEXT("rp"), Record); Y->SetNumberField(TEXT("wins"), 17); Y->SetNumberField(TEXT("losses"), 9);
        Y->SetNumberField(TEXT("nextDecision"), Number(Y, TEXT("lastEconomy")) + 86400);
        for (const int32 Type : {5, 14, 15, 20})
        {
            FObject B = Building(Y, Type); B->SetNumberField(TEXT("level"), 2); B->SetNumberField(TEXT("targetLevel"), 2);
            B->SetNumberField(TEXT("hp"), Type == 20 ? 3210 : 4000);
        }
        FObject Army = Obj(); Army->SetNumberField(TEXT("C1"), Pokeys); Army->SetNumberField(TEXT("C3"), 3); Y->SetObjectField(TEXT("army"), Army);
        Child(Y, TEXT("monsterLevels"))->SetNumberField(TEXT("C1"), 3);
        Child(Y, TEXT("monsterLevels"))->SetNumberField(TEXT("C3"), 4);
        FObject Lab = Child(Y, TEXT("lab")); Lab->SetNumberField(TEXT("revision"), 3);
        Child(Lab, TEXT("powers"))->SetNumberField(TEXT("C3"), 3);
        Child(Y, TEXT("economy"))->SetNumberField(TEXT("shiny"), 1234);
        Child(Y, TEXT("economy"))->SetArrayField(TEXT("mushrooms"), FArray());
        FObject Entry = Obj(); Entry->SetStringField(TEXT("opponent"), TEXT("An earlier rival"));
        Entry->SetStringField(TEXT("reason"), TEXT("Existing history survives migration")); Entry->SetBoolField(TEXT("won"), true);
        FArray History; History.Add(MakeShared<FJsonValueObject>(Entry)); Y->SetArrayField(TEXT("log"), History);
    }
    FObject LegacySave(FAutomationTestBase& Test)
    {
        FBYMSimulation Seed; if (!Load(Test, Seed, nullptr)) return nullptr;
        FString Error;
        if (!Seed.AddPlayer(Player, TEXT("Unchanged human"), Error)) { Test.AddError(Error); return nullptr; }
        FObject Save = Seed.Serialize();
        ProgressYard(Yard(Save, Beginner), 40, 1234);
        ProgressYard(Yard(Save, Ordinary), 6, 876);
        ProgressYard(Yard(Save, Player), 5, 432);
        FBYMSimulation Canonical; if (!Load(Test, Canonical, Save)) return nullptr;
        return Canonical.Serialize();
    }
    void PreservedRecord(FAutomationTestBase& Test, const FObject& Before, const FObject& After)
    {
        for (const TCHAR* Key : {TEXT("id"), TEXT("name")})
            Test.TestEqual(FString(TEXT("Migration preserves ")) + Key, String(After, Key), String(Before, Key));
        for (const TCHAR* Key : {TEXT("rp"), TEXT("wins"), TEXT("losses"), TEXT("shieldUntil")})
            Test.TestEqual(FString(TEXT("Migration preserves ")) + Key, Number(After, Key), Number(Before, Key));
        Test.TestEqual(TEXT("Migration preserves owned Shiny"), Number(Child(After, TEXT("economy")), TEXT("shiny")), Number(Child(Before, TEXT("economy")), TEXT("shiny")));
        Test.TestEqual(TEXT("Migration preserves existing battle history"), EncodedArray(After, TEXT("log")), EncodedArray(Before, TEXT("log")));
    }
    void SameProgressedYard(FAutomationTestBase& Test, const FObject& Before, const FObject& After)
    {
        PreservedRecord(Test, Before, After);
        Test.TestEqual(TEXT("Nonselected owner retains earned experience"), Number(After, TEXT("earnedExperience")), Number(Before, TEXT("earnedExperience")));
        Test.TestEqual(TEXT("Nonselected owner retains buildings, health and coordinates"), EncodedArray(After, TEXT("buildings")), EncodedArray(Before, TEXT("buildings")));
        for (const TCHAR* Key : {TEXT("resources"), TEXT("army"), TEXT("monsterLevels"), TEXT("lab"), TEXT("economy"), TEXT("missions")})
        {
            const FObject A = Child(After, Key), B = Child(Before, Key);
            Test.TestEqual(FString(TEXT("Nonselected owner retains ")) + Key, A ? Encode(A) : FString(), B ? Encode(B) : FString());
        }
    }
    void StarterProfile(FAutomationTestBase& Test, const FObject& Y)
    {
        Test.TestEqual(TEXT("Normalization is persistently versioned"), Number(Y, TEXT("beginnerVersion")), 1.);
        Test.TestEqual(TEXT("Weak yard retains all eleven source starter buildings"), Array(Y, TEXT("buildings")).Num(), 11);
        for (const TSharedPtr<FJsonValue>& V : Array(Y, TEXT("buildings")))
        {
            Test.TestEqual(TEXT("Every beginner building remains level one"), Number(V->AsObject(), TEXT("level")), 1.);
            Test.TestEqual(TEXT("No advanced building upgrade remains queued"), Number(V->AsObject(), TEXT("targetLevel")), 1.);
            Test.TestEqual(TEXT("No previous construction work remains"), Number(V->AsObject(), TEXT("workRemaining")), 0.);
        }
        const FObject Levels = Child(Y, TEXT("monsterLevels")), Army = Child(Y, TEXT("army"));
        Test.TestEqual(TEXT("Pokey is the sole available monster species"), Levels->Values.Num(), 1);
        Test.TestEqual(TEXT("Pokey remains level one"), Number(Levels, TEXT("C1")), 1.);
        for (const TPair<FString, TSharedPtr<FJsonValue>>& Entry : Army->Values)
            Test.TestEqual(TEXT("No advanced species survives in the ready army"), Entry.Key, FString(TEXT("C1")));
        Test.TestEqual(TEXT("Advanced experience cannot keep a beginner high level"), Number(Y, TEXT("earnedExperience")), 0.);
        Test.TestEqual(TEXT("Starter building value uses the genuine original catalog"), Number(Y, TEXT("baseValue")), 3087.);
        Test.TestEqual(TEXT("Old Lab powers are removed"), Child(Child(Y, TEXT("lab")), TEXT("powers"))->Values.Num(), 0);
        Test.TestEqual(TEXT("Old monster research cannot finish later"), Array(Y, TEXT("monsterResearch")).Num(), 0);
        Test.TestEqual(TEXT("Old monster unlock cannot finish later"), Child(Y, TEXT("monsterUnlock"))->Values.Num(), 0);
    }

    IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMBeginnerLegacyMigrationTest, "BackyardMMO.BeginnerRivals.LegacyMigrationPreservesOtherOwners",
        EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
    bool FBYMBeginnerLegacyMigrationTest::RunTest(const FString& Parameters)
    {
        FSettingsGuard Guard; FObject Legacy = LegacySave(*this); if (!Legacy) return false;
        FObject Before = Yard(Legacy, Beginner);
        Before->SetNumberField(TEXT("shieldUntil"), Number(Before, TEXT("lastEconomy")) + 1800);
        Guard.S->BeginnerRivalPercent = 15;
        FBYMSimulation Migrated; if (!Load(*this, Migrated, Legacy)) return false;
        const FObject AfterSave = Migrated.Serialize(), After = Yard(AfterSave, Beginner);
        StarterProfile(*this, After); PreservedRecord(*this, Before, After);
        TestEqual(TEXT("Existing Pokeys are retained only up to starter Housing capacity"), Number(Child(After, TEXT("army")), TEXT("C1")), 25.);
        TestTrue(TEXT("The migrated active rival is publicly identified"), Flag(PublicYard(Migrated, Beginner), TEXT("beginnerRival")));
        TestEqual(TEXT("Its visible level is genuinely low"), Number(Child(PublicYard(Migrated, Beginner), TEXT("experience")), TEXT("level")), 2.);
        SameProgressedYard(*this, Yard(Legacy, Ordinary), Yard(AfterSave, Ordinary));
        SameProgressedYard(*this, Yard(Legacy, Player), Yard(AfterSave, Player));
        TestFalse(TEXT("Normal rival is not relabelled a beginner"), Flag(PublicYard(Migrated, Ordinary), TEXT("beginnerRival")));
        TestFalse(TEXT("A real player is never a beginner bot"), Flag(PublicYard(Migrated, Player), TEXT("beginnerRival")));

        // Once migrated, a restart must not recreate the starter yard, refill
        // the wallet, repair damage or restore lost creatures for free.
        FObject Restart = Clone(AfterSave), Damaged = Yard(Restart, Beginner);
        Building(Damaged, 20)->SetNumberField(TEXT("hp"), 1234);
        Child(Damaged, TEXT("army"))->SetNumberField(TEXT("C1"), 7);
        Child(Damaged, TEXT("resources"))->SetNumberField(TEXT("goo"), 123);
        const FString CannonId = String(Building(Damaged, 20), TEXT("id"));
        FBYMSimulation Reloaded; if (!Load(*this, Reloaded, Restart)) return false;
        const FObject ReloadedYard = Yard(Reloaded.Serialize(), Beginner);
        StarterProfile(*this, ReloadedYard); PreservedRecord(*this, Damaged, ReloadedYard);
        TestEqual(TEXT("Repeat loading retains damaged health"), Number(Building(ReloadedYard, 20), TEXT("hp")), 1234.);
        TestEqual(TEXT("Repeat loading preserves building identities"), String(Building(ReloadedYard, 20), TEXT("id")), CannonId);
        TestEqual(TEXT("Repeat loading does not replace spent army"), Number(Child(ReloadedYard, TEXT("army")), TEXT("C1")), 7.);
        TestEqual(TEXT("Repeat loading does not refill spent resources"), Number(Child(ReloadedYard, TEXT("resources")), TEXT("goo")), 123.);
        return true;
    }

    bool DeployEdge(FAutomationTestBase& Test, FBYMSimulation& S)
    {
        const FObject Viewed = Child(Decode(S.Snapshot(Player, Beginner)), TEXT("yard"));
        const int32 MinX = static_cast<int32>(Number(Viewed, TEXT("minX"))), MinY = static_cast<int32>(Number(Viewed, TEXT("minY")));
        const int32 MaxX = static_cast<int32>(Number(Viewed, TEXT("maxX"))), MaxY = static_cast<int32>(Number(Viewed, TEXT("maxY")));
        for (int32 X = MinX; X < MaxX; ++X) for (const int32 Y : {MinY, MaxY - 1})
            if (Accepted(S.Execute(Player, TEXT("deploy"), FString::Printf(TEXT("{\"type\":\"C1\",\"count\":1,\"x\":%d,\"y\":%d}"), X, Y)))) return true;
        Test.AddError(TEXT("The real host did not accept any legal edge deployment.")); return false;
    }

    IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMBeginnerBusyMigrationTest, "BackyardMMO.BeginnerRivals.LegacyBattleDefersMigrationUntilSettlement",
        EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
    bool FBYMBeginnerBusyMigrationTest::RunTest(const FString& Parameters)
    {
        FSettingsGuard Guard; const FObject Legacy = LegacySave(*this); if (!Legacy) return false;
        FBYMSimulation Before; if (!Load(*this, Before, Legacy)) return false;
        if (!TestTrue(TEXT("Legacy fixture starts an ordinary host invasion"), Accepted(Before.Execute(Player, TEXT("invade"), TEXT("{\"target\":\"bot-000001\"}")))) || !DeployEdge(*this, Before)) return false;
        const FObject Engaged = Before.Serialize(), EngagedYard = Yard(Engaged, Beginner);
        const FArray OldBattles = Array(Engaged, TEXT("battles"));
        if (!TestEqual(TEXT("Exactly one actual battle is persisted"), OldBattles.Num(), 1)) return false;
        const FObject OldBattle = OldBattles[0]->AsObject();

        Guard.S->BeginnerRivalPercent = 15;
        FBYMSimulation Pending; if (!Load(*this, Pending, Engaged)) return false;
        const FObject PendingSave = Pending.Serialize(), PendingYard = Yard(PendingSave, Beginner);
        TestTrue(TEXT("An existing contested battle remains active"), Pending.HasActiveBattles());
        TestFalse(TEXT("An unmigrated engaged rival is not advertised as weak"), Flag(PublicYard(Pending, Beginner), TEXT("beginnerRival")));
        const FObject PendingLadder = Decode(Pending.Ladder(0, true));
        TestTrue(TEXT("The host explicitly identifies the beginner ladder filter"), Flag(PendingLadder, TEXT("beginnerOnly")));
        TestEqual(TEXT("The configured beginner quota includes the deferred rival"), Number(PendingLadder, TEXT("configuredBeginnerCount")), 1.);
        TestEqual(TEXT("The filtered ladder reports one pending migration"), Number(PendingLadder, TEXT("pendingBeginnerCount")), 1.);
        TestEqual(TEXT("The filtered ladder does not count the advanced pending rival as active beginner"), Number(PendingLadder, TEXT("activeBeginnerCount")), 0.);
        TestEqual(TEXT("An advanced pending rival is absent from the beginner result count"), Number(PendingLadder, TEXT("total")), 0.);
        TestEqual(TEXT("No misleading weak-rival entry appears before migration"), Array(PendingLadder, TEXT("entries")).Num(), 0);
        TestEqual(TEXT("The in-flight defender's buildings and health remain intact"), EncodedArray(PendingYard, TEXT("buildings")), EncodedArray(EngagedYard, TEXT("buildings")));
        TestEqual(TEXT("The in-flight defender keeps its actual army until settlement"), Encode(Child(PendingYard, TEXT("army"))), Encode(Child(EngagedYard, TEXT("army"))));
        TestEqual(TEXT("The in-flight defender keeps its researched levels"), Encode(Child(PendingYard, TEXT("monsterLevels"))), Encode(Child(EngagedYard, TEXT("monsterLevels"))));
        const FArray PendingBattles = Array(PendingSave, TEXT("battles"));
        if (!TestEqual(TEXT("Migration does not remove the live battle"), PendingBattles.Num(), 1)) return false;
        const FObject PendingBattle = PendingBattles[0]->AsObject();
        for (const TCHAR* Key : {TEXT("id"), TEXT("attacker"), TEXT("defender")})
            TestEqual(FString(TEXT("Live battle preserves ")) + Key, String(PendingBattle, Key), String(OldBattle, Key));
        TestEqual(TEXT("Already paid deployment remains committed"), Number(PendingBattle, TEXT("deployed")), 1.);
        const FArray OldTroops = Array(OldBattle, TEXT("troops")), PendingTroops = Array(PendingBattle, TEXT("troops"));
        if (!TestEqual(TEXT("The committed troop remains in the live simulation"), PendingTroops.Num(), 1)) return false;
        for (const TCHAR* Key : {TEXT("id"), TEXT("type"), TEXT("target")})
            TestEqual(FString(TEXT("Live troop preserves ")) + Key, String(PendingTroops[0]->AsObject(), Key), String(OldTroops[0]->AsObject(), Key));
        for (const TCHAR* Key : {TEXT("hp"), TEXT("level"), TEXT("x"), TEXT("y")})
            TestEqual(FString(TEXT("Live troop preserves ")) + Key, Number(PendingTroops[0]->AsObject(), Key), Number(OldTroops[0]->AsObject(), Key));

        if (!TestTrue(TEXT("The attacker can settle the real battle normally"), Accepted(Pending.Execute(Player, TEXT("retreat"), TEXT("{}"))))) return false;
        TestFalse(TEXT("Retreat ends battle authority"), Pending.HasActiveBattles());
        const FObject Settled = Yard(Pending.Serialize(), Beginner);
        TestEqual(TEXT("Ordinary defender victory is credited before migration"), Number(Settled, TEXT("rp")), Number(EngagedYard, TEXT("rp")) + 25.);
        TestEqual(TEXT("The defender's victory counter is credited normally"), Number(Settled, TEXT("wins")), Number(EngagedYard, TEXT("wins")) + 1.);
        const double Now = Number(Decode(Pending.Snapshot(Player, FString())), TEXT("now"));
        TestEqual(TEXT("The normal one-hour shield is awarded"), Number(Settled, TEXT("shieldUntil")), Now + 3600.);
        Pending.Tick(Now + 1.1, .1f);
        const FObject Migrated = Yard(Pending.Serialize(), Beginner);
        StarterProfile(*this, Migrated); PreservedRecord(*this, Settled, Migrated);
        TestTrue(TEXT("Only the settled normalized rival is now shown as beginner"), Flag(PublicYard(Pending, Beginner), TEXT("beginnerRival")));
        TestEqual(TEXT("Post-battle normalization does not refund or manufacture Pokeys"), Number(Child(Migrated, TEXT("army")), TEXT("C1")), 25.);
        const FObject MigratedLadder = Decode(Pending.Ladder(0, true));
        TestEqual(TEXT("Settlement clears the pending beginner count"), Number(MigratedLadder, TEXT("pendingBeginnerCount")), 0.);
        TestEqual(TEXT("The genuinely weak rival now counts as active beginner"), Number(MigratedLadder, TEXT("activeBeginnerCount")), 1.);
        TestEqual(TEXT("The filtered result count includes the migrated rival"), Number(MigratedLadder, TEXT("total")), 1.);
        const FArray BeginnerEntries = Array(MigratedLadder, TEXT("entries"));
        if (TestEqual(TEXT("The filtered ladder returns exactly the migrated rival"), BeginnerEntries.Num(), 1))
            TestEqual(TEXT("The new beginner entry retains the original rival identity"), String(BeginnerEntries[0]->AsObject(), TEXT("id")), Beginner);
        return true;
    }
}
#endif
