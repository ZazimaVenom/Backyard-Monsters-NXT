#include "BYMSimulation.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "BYMSettings.h"
#include "Dom/JsonValue.h"
#include "Misc/AutomationTest.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"

// Real simulation fixtures: all invasions/deployments use the public host
// command path. Valid saves position creatures for deterministic combat checks.
namespace BYMHealingTests
{
    using FObject = TSharedPtr<FJsonObject>;
    using FArray = TArray<TSharedPtr<FJsonValue>>;
    const FString Owner(TEXT("healing-owner")), Other(TEXT("healing-other"));
    struct FSettingsGuard
    {
        UBYMSettings* S = GetMutableDefault<UBYMSettings>();
        int32 Bots = S->RivalBotCount, Cells = S->YardCells, Starting = S->StartingResources, Storage = S->ResourceStorageFloor;
        float Damage = S->CombatDamageMultiplier, Movement = S->MonsterMovementMultiplier, Step = S->CombatSimulationStepSeconds;
        float Duration = S->MaximumBattleSeconds, Progression = S->MonsterProgressionTimeMultiplier;
        FSettingsGuard()
        {
            S->RivalBotCount = 0; S->YardCells = 100; S->StartingResources = 20000000; S->ResourceStorageFloor = 20000000;
            S->CombatDamageMultiplier = 1; S->MonsterMovementMultiplier = 1; S->CombatSimulationStepSeconds = .1f;
            S->MaximumBattleSeconds = 300; S->MonsterProgressionTimeMultiplier = 1;
        }
        ~FSettingsGuard()
        {
            S->RivalBotCount = Bots; S->YardCells = Cells; S->StartingResources = Starting; S->ResourceStorageFloor = Storage;
            S->CombatDamageMultiplier = Damage; S->MonsterMovementMultiplier = Movement; S->CombatSimulationStepSeconds = Step;
            S->MaximumBattleSeconds = Duration; S->MonsterProgressionTimeMultiplier = Progression;
        }
    };
    FObject Obj() { return MakeShared<FJsonObject>(); }
    FObject Decode(const FString& Text) { FObject O; FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), O); return O; }
    FString Encode(const FObject& O) { FString Text; FJsonSerializer::Serialize(O.ToSharedRef(), TJsonWriterFactory<>::Create(&Text)); return Text; }
    FObject Clone(const FObject& O) { return Decode(Encode(O)); }
    FObject Child(const FObject& O, const TCHAR* K) { const FObject* V = nullptr; return O && O->TryGetObjectField(K, V) && V ? *V : FObject(); }
    FArray Array(const FObject& O, const TCHAR* K) { static const FArray Empty; const FArray* V = nullptr; return O && O->TryGetArrayField(K, V) && V ? *V : Empty; }
    double Number(const FObject& O, const TCHAR* K) { double V = 0; if (O) O->TryGetNumberField(K, V); return V; }
    FString String(const FObject& O, const TCHAR* K) { FString V; if (O) O->TryGetStringField(K, V); return V; }
    bool Flag(const FObject& O, const TCHAR* K) { bool V = false; return O && O->TryGetBoolField(K, V) && V; }
    FObject Find(const FArray& A, const FString& Id) { for (const auto& V : A) if (V && V->Type == EJson::Object && String(V->AsObject(), TEXT("id")) == Id) return V->AsObject(); return nullptr; }
    FObject First(const FObject& O, const TCHAR* K) { const FArray& A = Array(O, K); return A.IsEmpty() ? FObject() : A[0]->AsObject(); }
    FObject Yard(const FObject& Save, const FString& Id) { return Find(Array(Save, TEXT("yards")), Id); }
    FObject SavedBattle(const FObject& Save) { return First(Save, TEXT("battles")); }
    FObject Snapshot(const FBYMSimulation& Sim) { return Decode(Sim.Snapshot(Owner, Other)); }
    FObject Battle(const FBYMSimulation& Sim) { return Child(Snapshot(Sim), TEXT("battle")); }
    FObject OfType(const FObject& B, const TCHAR* Type, int32 Ordinal = 0)
    { for (const auto& V : Array(B, TEXT("troops"))) if (String(V->AsObject(), TEXT("type")) == Type && Ordinal-- == 0) return V->AsObject(); return nullptr; }
    bool Accepted(const FString& R) { return Flag(Decode(R), TEXT("ok")); }
    bool Load(FAutomationTestBase& Test, FBYMSimulation& Sim, const FObject& Save)
    { FString Error; if (Sim.Initialize(Save, Error)) return true; Test.AddError(TEXT("Healing fixture: ") + Error); return false; }
    bool Rejected(const FObject& Save) { FString Error; FBYMSimulation Sim; return !Sim.Initialize(Save, Error) && !Error.IsEmpty(); }
    void Step(FBYMSimulation& Sim, double& Now, int32 Count = 1)
    { for (int32 I = 0; I < Count; ++I) { Now += .1; Sim.Tick(Now, .1f); } }
    int32 Events(const FObject& B, const TCHAR* Kind)
    { int32 N = 0; for (const auto& V : Array(B, TEXT("events"))) if (String(V->AsObject(), TEXT("kind")) == Kind) ++N; return N; }
    FObject Building(const TCHAR* Id, int32 Type, int32 X, int32 Y, double HP, int32 Level = 1)
    {
        FObject B = Obj(); B->SetStringField(TEXT("id"), Id); B->SetNumberField(TEXT("type"), Type);
        B->SetNumberField(TEXT("level"), Level); B->SetNumberField(TEXT("targetLevel"), Level);
        B->SetNumberField(TEXT("x"), X); B->SetNumberField(TEXT("y"), Y); B->SetNumberField(TEXT("hp"), HP);
        B->SetNumberField(TEXT("readyAt"), 0); B->SetNumberField(TEXT("stored"), 0); B->SetNumberField(TEXT("workRemaining"), 0);
        B->SetStringField(TEXT("jobId"), FString()); B->SetBoolField(TEXT("repairing"), false);
        if (Type == 22) B->SetObjectField(TEXT("garrison"), Obj()); return B;
    }
    FObject Base(FAutomationTestBase& Test, int32 HealLevel = 1, const TCHAR* HealerType = TEXT("C15"))
    {
        FBYMSimulation Seed; if (!Load(Test, Seed, nullptr)) return nullptr;
        FString Error; if (!Seed.AddPlayer(Owner, Owner, Error) || !Seed.AddPlayer(Other, Other, Error)) { Test.AddError(Error); return nullptr; }
        FObject Save = Seed.Serialize(); FObject Own = Yard(Save, Owner);
        FObject Army = Obj(), Levels = Obj();
        for (const TCHAR* Type : {TEXT("C1"), TEXT("C12"), TEXT("C14"), HealerType})
        { Army->SetNumberField(Type, 10); Levels->SetNumberField(Type, FString(Type) == HealerType ? HealLevel : 1); }
        Own->SetObjectField(TEXT("army"), Army); Own->SetObjectField(TEXT("monsterLevels"), Levels);
        FArray OwnBuildings = Array(Own, TEXT("buildings"));
        for (const auto& Value : OwnBuildings) if (Number(Value->AsObject(), TEXT("type")) == 5)
        { Value->AsObject()->SetNumberField(TEXT("level"), 5); Value->AsObject()->SetNumberField(TEXT("targetLevel"), 5); Value->AsObject()->SetNumberField(TEXT("hp"), 56000); }
        OwnBuildings.Add(MakeShared<FJsonValueObject>(Building(TEXT("healing-locker"), 8, 80, 10, 32000, 3)));
        OwnBuildings.Add(MakeShared<FJsonValueObject>(Building(TEXT("healing-academy"), 26, 95, 10, 30000, 5)));
        OwnBuildings.Add(MakeShared<FJsonValueObject>(Building(TEXT("healing-bunker"), 22, 95, 40, 10000)));
        Own->SetArrayField(TEXT("buildings"), OwnBuildings);
        FArray Enemy;
        Enemy.Add(MakeShared<FJsonValueObject>(Building(TEXT("healing-town"), 14, 4, 4, 4000)));
        Enemy.Add(MakeShared<FJsonValueObject>(Building(TEXT("healing-collector"), 1, 95, 80, 250)));
        Yard(Save, Other)->SetArrayField(TEXT("buildings"), Enemy); Yard(Save, Other)->SetArrayField(TEXT("hatcheries"), FArray());
        return Save;
    }
    FObject Fixture(FAutomationTestBase& Test, int32 HealLevel = 1, int32 Healers = 1, int32 Fighters = 1, const TCHAR* FighterType = TEXT("C12"), const TCHAR* HealerType = TEXT("C15"))
    {
        const FObject Initial = Base(Test, HealLevel, HealerType); if (!Initial) return nullptr;
        FBYMSimulation Sim; if (!Load(Test, Sim, Initial)) return nullptr;
        if (!Test.TestTrue(TEXT("Healer scenario starts a real invasion"), Accepted(Sim.Execute(Owner, TEXT("invade"), TEXT("{\"target\":\"healing-other\"}"))))) return nullptr;
        const TCHAR* Types[] = {HealerType, FighterType}; const int32 Counts[] = {Healers, Fighters};
        for (int32 Index = 0; Index < 2; ++Index)
            if (Counts[Index] > 0 && !Test.TestTrue(TEXT("Deployment is checked by the real host"), Accepted(Sim.Execute(Owner, TEXT("deploy"),
                FString::Printf(TEXT("{\"type\":\"%s\",\"count\":%d,\"x\":124,\"y\":23}"), Types[Index], Counts[Index]))))) return nullptr;
        FObject Save = Sim.Serialize();
        int32 HealerIndex = 0, FighterIndex = 0;
        for (const auto& Value : Array(SavedBattle(Save), TEXT("troops")))
        {
            const FObject T = Value->AsObject(); const bool Healer = String(T, TEXT("type")) == HealerType;
            T->SetNumberField(TEXT("x"), Healer ? 30. + HealerIndex++ * .1 : 32. + FighterIndex++ * 2.);
            T->SetNumberField(TEXT("y"), 30); T->SetNumberField(TEXT("hp"), Healer ? (FString(HealerType) == TEXT("C16") ? 750 : 8000) : (FString(FighterType) == TEXT("C14") ? 800 : 4000));
            T->SetNumberField(TEXT("attackCooldown"), 60);
            if (Healer) Child(T, TEXT("healer"))->SetNumberField(TEXT("frame"), 0);
        }
        return Save;
    }

    IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMZafreetiProgressionTest, "BackyardMMO.Healing.OriginalUnlockResearchAndRestrictions", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
    bool FBYMZafreetiProgressionTest::RunTest(const FString& Parameters)
    {
        FSettingsGuard Guard; FObject Save = Base(*this); if (!Save) return false;
        Child(Yard(Save, Owner), TEXT("monsterLevels"))->RemoveField(TEXT("C15")); Child(Yard(Save, Owner), TEXT("army"))->RemoveField(TEXT("C15"));
        FBYMSimulation Sim; if (!Load(*this, Sim, Save)) return false;
        TestFalse(TEXT("Blocked Vorg cannot be purchased"), Accepted(Sim.Execute(Owner, TEXT("unlock"), TEXT("{\"type\":\"C16\"}"))));
        if (!TestTrue(TEXT("Source-active Zafreeti can be unlocked"), Accepted(Sim.Execute(Owner, TEXT("unlock"), TEXT("{\"type\":\"C15\"}"))))) return false;
        FObject Job = Child(Yard(Sim.Serialize(), Owner), TEXT("monsterUnlock"));
        TestEqual(TEXT("Original unlock Putty price"), Number(Job, TEXT("puttyPaid")), 6192000.);
        TestEqual(TEXT("Original unlock time"), Number(Job, TEXT("readyAt")) - Number(Job, TEXT("startedAt")), 216000.);
        FBYMSimulation Resumed; if (!Load(*this, Resumed, Sim.Serialize())) return false;
        Resumed.Tick(Number(Job, TEXT("readyAt")) + 1, .1f);
        TestEqual(TEXT("Reloaded paid C15 unlock completes"), Number(Child(Yard(Resumed.Serialize(), Owner), TEXT("monsterLevels")), TEXT("C15")), 1.);
        TestTrue(TEXT("Original Academy research is available"), Accepted(Resumed.Execute(Owner, TEXT("research"), TEXT("{\"type\":\"C15\"}"))));
        FObject Research = First(Yard(Resumed.Serialize(), Owner), TEXT("monsterResearch"));
        TestEqual(TEXT("Research level2 price"), Number(Research, TEXT("puttyPaid")), 6192000.);
        TestEqual(TEXT("Research level2 duration"), Number(Research, TEXT("readyAt")) - Number(Research, TEXT("startedAt")), 129600.);
        TestFalse(TEXT("Healers remain excluded from ordinary Bunkers"), Accepted(Resumed.Execute(Owner, TEXT("bunkerTransfer"), TEXT("{\"building\":\"healing-bunker\",\"selection\":{\"C15\":1}}"))));
        return true;
    }

    IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMZafreetiPulseFlightTest, "BackyardMMO.Healing.SourcePulseFlightClampingAndResearch", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
    bool FBYMZafreetiPulseFlightTest::RunTest(const FString& Parameters)
    {
        FSettingsGuard Guard;
        for (const int32 Level : {1, 5})
        {
            FObject Save = Fixture(*this, Level); if (!Save) return false;
            FBYMSimulation Sim; if (!Load(*this, Sim, Save)) return false;
            double Now = Number(Snapshot(Sim), TEXT("now")); Step(Sim, Now);
            TestEqual(TEXT("One source pulse launches before its projectile arrives"), Events(Battle(Sim), TEXT("monsterHeal")), 1);
            TestEqual(TEXT("Launch does not apply an instant heal"), Number(OfType(Battle(Sim), TEXT("C12")), TEXT("hp")), 4000.);
            TestTrue(TEXT("In-flight healing is host-owned save state"), Array(SavedBattle(Sim.Serialize()), TEXT("healingProjectiles")).Num() > 0);
            Step(Sim, Now, 2);
            TestEqual(TEXT("Original research level determines healing"), Number(OfType(Battle(Sim), TEXT("C12")), TEXT("hp")), Level == 1 ? 4400. : 5000.);
            TestEqual(TEXT("A20-tick cooldown does not repeat before the source check/decrement cadence"), Events(Battle(Sim), TEXT("monsterHeal")), 1);
            Step(Sim, Now);
            TestEqual(TEXT("Next source pulse is emitted after cooldown"), Events(Battle(Sim), TEXT("monsterHeal")), 2);
            const FObject Current = Battle(Sim); const FArray& E = Array(Current, TEXT("events")); double FirstAt = -1, SecondAt = -1;
            for (const auto& V : E) if (String(V->AsObject(), TEXT("kind")) == TEXT("monsterHeal")) { if (FirstAt < 0) FirstAt = Number(V->AsObject(), TEXT("at")); else SecondAt = Number(V->AsObject(), TEXT("at")); }
            TestTrue(TEXT("Source pulse spacing is21/72 seconds"), FMath::Abs(SecondAt - FirstAt - 21. / 72.) < .0001);
            Save = Sim.Serialize(); OfType(SavedBattle(Save), TEXT("C12"))->SetNumberField(TEXT("hp"), 7999);
            FBYMSimulation Clamp; if (!Load(*this, Clamp, Save)) return false; Now = Number(Snapshot(Clamp), TEXT("now")); Step(Clamp, Now, 5);
            TestEqual(TEXT("Healing cannot exceed maximum health"), Number(OfType(Battle(Clamp), TEXT("C12")), TEXT("hp")), 8000.);
            TestEqual(TEXT("Healing never damages or repairs enemy buildings"), Number(Find(Array(Yard(Clamp.Serialize(), Other), TEXT("buildings")), TEXT("healing-collector")), TEXT("hp")), 250.);
            TestEqual(TEXT("Healer cannot use the ordinary damaging event path"), Events(Battle(Clamp), TEXT("monsterAttack")), 0);
        }
        return true;
    }

    IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMZafreetiTargetTest, "BackyardMMO.Healing.AllySelectionScanRangeAndFollowing", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
    bool FBYMZafreetiTargetTest::RunTest(const FString& Parameters)
    {
        FSettingsGuard Guard; FObject Save = Fixture(*this, 1, 2, 2); if (!Save) return false;
        OfType(SavedBattle(Save), TEXT("C15"), 1)->SetNumberField(TEXT("hp"), 1);
        OfType(SavedBattle(Save), TEXT("C12"), 0)->SetNumberField(TEXT("hp"), 8000);
        const FString WoundedId = String(OfType(SavedBattle(Save), TEXT("C12"), 1), TEXT("id"));
        FBYMSimulation Sim; if (!Load(*this, Sim, Save)) return false;
        double Now = Number(Snapshot(Sim), TEXT("now")); Step(Sim, Now, 3);
        TestEqual(TEXT("Injured ally is preferred over a nearer healthy ally"), String(OfType(Battle(Sim), TEXT("C15")), TEXT("healTarget")), WoundedId);
        TestEqual(TEXT("Healers cannot heal each other"), Number(OfType(Battle(Sim), TEXT("C15"), 1), TEXT("hp")), 1.);
        TestEqual(TEXT("Two healers heal the eligible allied fighter"), Number(OfType(Battle(Sim), TEXT("C12"), 1), TEXT("hp")), 4800.);
        Save = Fixture(*this); if (!Save) return false;
        OfType(SavedBattle(Save), TEXT("C12"))->SetNumberField(TEXT("x"), 50);
        FBYMSimulation Following; if (!Load(*this, Following, Save)) return false; Now = Number(Snapshot(Following), TEXT("now")); Step(Following, Now);
        TestEqual(TEXT("An ally inside600 ground pixels is followed beyond heal range"), String(OfType(Battle(Following), TEXT("C15")), TEXT("state")), FString(TEXT("moving")));
        TestTrue(TEXT("Flying support moves toward its ally"), Number(OfType(Battle(Following), TEXT("C15")), TEXT("x")) > 30.);
        TestEqual(TEXT("No heal is launched outside150 projected pixels"), Events(Battle(Following), TEXT("monsterHeal")), 0);
        Save = Fixture(*this); if (!Save) return false;
        OfType(SavedBattle(Save), TEXT("C12"))->SetNumberField(TEXT("x"), 70);
        FBYMSimulation Outside; if (!Load(*this, Outside, Save)) return false; Now = Number(Snapshot(Outside), TEXT("now")); Step(Outside, Now);
        TestTrue(TEXT("An ally beyond600 ground pixels is not acquired"), String(OfType(Battle(Outside), TEXT("C15")), TEXT("healTarget")).IsEmpty());
        TestEqual(TEXT("An out-of-scan healer stays in place"), Number(OfType(Battle(Outside), TEXT("C15")), TEXT("x")), 30.);
        return true;
    }

    IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMZafreetiReloadTest, "BackyardMMO.Healing.ProjectileDeathReloadAndSaveValidation", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
    bool FBYMZafreetiReloadTest::RunTest(const FString& Parameters)
    {
        FSettingsGuard Guard; FObject Save = Fixture(*this); if (!Save) return false;
        FBYMSimulation Sim; if (!Load(*this, Sim, Save)) return false;
        double Now = Number(Snapshot(Sim), TEXT("now")); Step(Sim, Now); Save = Sim.Serialize();
        FBYMSimulation Resumed; if (!Load(*this, Resumed, Save)) return false;
        double OtherNow = Number(Snapshot(Resumed), TEXT("now"));
        Step(Sim, Now, 6); Step(Resumed, OtherNow, 6);
        TestEqual(TEXT("In-flight save/reload preserves healing totals"), Number(OfType(Battle(Resumed), TEXT("C12")), TEXT("hp")), Number(OfType(Battle(Sim), TEXT("C12")), TEXT("hp")));
        TestEqual(TEXT("Save/reload preserves the pulse cooldown"), Number(Child(OfType(SavedBattle(Resumed.Serialize()), TEXT("C15")), TEXT("healer")), TEXT("cooldownTicks")), Number(Child(OfType(SavedBattle(Sim.Serialize()), TEXT("C15")), TEXT("healer")), TEXT("cooldownTicks")));
        FObject DeadSave = Clone(Save); OfType(SavedBattle(DeadSave), TEXT("C12"))->SetNumberField(TEXT("hp"), 0);
        FBYMSimulation Dead; if (!Load(*this, Dead, DeadSave)) return false; OtherNow = Number(Snapshot(Dead), TEXT("now")); Step(Dead, OtherNow, 5);
        TestEqual(TEXT("In-flight healing cannot resurrect a dead monster"), Number(OfType(Battle(Dead), TEXT("C12")), TEXT("hp")), 0.);
        TestEqual(TEXT("A projectile with a dead recipient is discarded"), Array(SavedBattle(Dead.Serialize()), TEXT("healingProjectiles")).Num(), 0);
        FObject CasterDead = Clone(Save); OfType(SavedBattle(CasterDead), TEXT("C15"))->SetNumberField(TEXT("hp"), 0);
        FBYMSimulation AfterCaster; if (!Load(*this, AfterCaster, CasterDead)) return false; OtherNow = Number(Snapshot(AfterCaster), TEXT("now")); Step(AfterCaster, OtherNow, 3);
        TestEqual(TEXT("An already launched original projectile may arrive after caster death"), Number(OfType(Battle(AfterCaster), TEXT("C12")), TEXT("hp")), 4400.);
        FObject Bad = Clone(Save); First(SavedBattle(Bad), TEXT("healingProjectiles"))->SetNumberField(TEXT("amount"), 999999);
        TestTrue(TEXT("Forged heal magnitude cannot load"), Rejected(Bad));
        Bad = Clone(Save); First(SavedBattle(Bad), TEXT("healingProjectiles"))->SetStringField(TEXT("target"), TEXT("healing-town"));
        TestTrue(TEXT("A heal projectile cannot target an enemy building"), Rejected(Bad));
        Bad = Clone(Save); First(SavedBattle(Bad), TEXT("healingProjectiles"))->SetStringField(TEXT("target"), String(OfType(SavedBattle(Bad), TEXT("C15")), TEXT("id")));
        TestTrue(TEXT("A heal projectile cannot target its healer"), Rejected(Bad));
        Bad = Clone(Save); Child(OfType(SavedBattle(Bad), TEXT("C15")), TEXT("healer"))->SetNumberField(TEXT("giveUpSearches"), 801);
        TestTrue(TEXT("Invalid search budget is rejected"), Rejected(Bad));
        Bad = Clone(Save); OfType(SavedBattle(Bad), TEXT("C15"))->SetStringField(TEXT("healTarget"), TEXT("healing-collector"));
        TestTrue(TEXT("Hostile target cannot be loaded as an ally"), Rejected(Bad));
        return true;
    }

    IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMZafreetiFlyingReloadTest, "BackyardMMO.Healing.FlyingRecipientPhaseAndMovingProjectileReload", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
    bool FBYMZafreetiFlyingReloadTest::RunTest(const FString& Parameters)
    {
        FSettingsGuard Guard; FObject Save = Fixture(*this, 1, 1, 1, TEXT("C14")); if (!Save) return false;
        FObject Flyer = OfType(SavedBattle(Save), TEXT("C14")); Flyer->SetNumberField(TEXT("healingFrame"), 713);
        Flyer->SetNumberField(TEXT("x"), 36);
        FBYMSimulation Sim; if (!Load(*this, Sim, Save)) return false;
        double Now = Number(Snapshot(Sim), TEXT("now")); Step(Sim, Now);
        Save = Sim.Serialize();
        if (!TestTrue(TEXT("A moving flying recipient has a heal in flight"), !Array(SavedBattle(Save), TEXT("healingProjectiles")).IsEmpty())) return false;
        TestEqual(TEXT("Flying bob phase advances at the source rate"), Number(OfType(SavedBattle(Save), TEXT("C14")), TEXT("healingFrame")), 720.);
        FBYMSimulation Resumed; if (!Load(*this, Resumed, Save)) return false;
        double OtherNow = Number(Snapshot(Resumed), TEXT("now"));
        for (int32 I = 0; I < 7; ++I)
        {
            Step(Sim, Now); Step(Resumed, OtherNow);
            const FObject OriginalBattle = SavedBattle(Sim.Serialize()), ResumedBattle = SavedBattle(Resumed.Serialize());
            TestEqual(TEXT("Moving flying target retains identical healing across reload"), Number(OfType(OriginalBattle, TEXT("C14")), TEXT("hp")), Number(OfType(ResumedBattle, TEXT("C14")), TEXT("hp")));
            TestEqual(TEXT("Moving flying target retains source phase across reload"), Number(OfType(OriginalBattle, TEXT("C14")), TEXT("healingFrame")), Number(OfType(ResumedBattle, TEXT("C14")), TEXT("healingFrame")));
            TestEqual(TEXT("Flying heal projectiles resolve at the same tick after reload"), Array(OriginalBattle, TEXT("healingProjectiles")).Num(), Array(ResumedBattle, TEXT("healingProjectiles")).Num());
            if (!Array(OriginalBattle, TEXT("healingProjectiles")).IsEmpty() && !Array(ResumedBattle, TEXT("healingProjectiles")).IsEmpty())
            {
                const FObject A = First(OriginalBattle, TEXT("healingProjectiles")), B = First(ResumedBattle, TEXT("healingProjectiles"));
                for (const TCHAR* K : {TEXT("x"), TEXT("y"), TEXT("vx"), TEXT("vy"), TEXT("frame")})
                    TestTrue(TEXT("Saved source projectile motion remains identical"), FMath::Abs(Number(A, K) - Number(B, K)) < .000001);
            }
        }
        TestEqual(TEXT("Flying allies receive capped healing"), Number(OfType(Battle(Resumed), TEXT("C14")), TEXT("hp")), 1600.);
        Save = Clone(Save); OfType(SavedBattle(Save), TEXT("C14"))->SetNumberField(TEXT("healingFrame"), -1);
        TestTrue(TEXT("Corrupt flyer phase is rejected"), Rejected(Save));
        return true;
    }

    IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMZafreetiRetreatedDefenseTest, "BackyardMMO.Healing.WithdrawnHealersCannotBeTargetedByDefenses", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
    bool FBYMZafreetiRetreatedDefenseTest::RunTest(const FString& Parameters)
    {
        FSettingsGuard Guard;
        for (const int32 DefenseType : {115, 138})
        {
            FObject Save = Fixture(*this, 1, 1, 0); if (!Save) return false;
            FArray Buildings = Array(Yard(Save, Other), TEXT("buildings"));
            Buildings.Add(MakeShared<FJsonValueObject>(Building(TEXT("withdrawal-defense"), DefenseType, 26, 26, DefenseType == 115 ? 15000 : 400000)));
            Yard(Save, Other)->SetArrayField(TEXT("buildings"), Buildings);
            FObject T = OfType(SavedBattle(Save), TEXT("C15")), H = Child(T, TEXT("healer"));
            H->SetNumberField(TEXT("spawnX"), 30); H->SetNumberField(TEXT("spawnY"), 30);
            FBYMSimulation Active; if (!Load(*this, Active, Save)) return false;
            double Now = Number(Snapshot(Active), TEXT("now")); Step(Active, Now);
            TestTrue(TEXT("This live flying healer is genuinely within the defense's firing solution"), Number(OfType(Battle(Active), TEXT("C15")), TEXT("hp")) < 8000);
            H->SetBoolField(TEXT("retreating"), true); H->SetBoolField(TEXT("retreated"), true);
            FBYMSimulation Withdrawn; if (!Load(*this, Withdrawn, Save)) return false;
            Now = Number(Snapshot(Withdrawn), TEXT("now")); Step(Withdrawn, Now, 20);
            TestTrue(TEXT("Undeployed reserves keep withdrawal fixture active"), Withdrawn.HasActiveBattles());
            TestEqual(TEXT("Both ordinary and Stronghold defenses exclude withdrawn actors"), Number(OfType(Battle(Withdrawn), TEXT("C15")), TEXT("hp")), 8000.);
            TestEqual(TEXT("Withdrawn actors do not trigger defense effects"), Events(Battle(Withdrawn), TEXT("defenseAttack")), 0);
        }
        return true;
    }

    IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMZafreetiRetreatTest, "BackyardMMO.Healing.HealerOnlyRetreatReservesAndNoDuplication", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
    bool FBYMZafreetiRetreatTest::RunTest(const FString& Parameters)
    {
        FSettingsGuard Guard;
        for (const bool KeepReserves : {false, true})
        {
            FObject Save = Fixture(*this, 1, 1, 0); if (!Save) return false;
            FObject T = OfType(SavedBattle(Save), TEXT("C15")); FObject H = Child(T, TEXT("healer"));
            H->SetNumberField(TEXT("spawnX"), 30); H->SetNumberField(TEXT("spawnY"), 30);
            Yard(Save, Owner)->SetObjectField(TEXT("army"), Obj());
            if (KeepReserves) Child(Yard(Save, Owner), TEXT("army"))->SetNumberField(TEXT("C1"), 1);
            FBYMSimulation Sim; if (!Load(*this, Sim, Save)) return false; double Now = Number(Snapshot(Sim), TEXT("now"));
            Step(Sim, Now, 100);
            TestTrue(TEXT("Healer-only wave retains the source800-search grace period"), Sim.HasActiveBattles());
            const double Remaining = Number(Child(OfType(SavedBattle(Sim.Serialize()), TEXT("C15")), TEXT("healer")), TEXT("giveUpSearches"));
            TestTrue(TEXT("Search budget advances on source ticks"), Remaining >= 79 && Remaining <= 81);
            FBYMSimulation Resumed; if (!Load(*this, Resumed, Sim.Serialize())) return false; Now = Number(Snapshot(Resumed), TEXT("now")); Step(Resumed, Now, 15);
            TestEqual(TEXT("Battle ends only when withdrawal leaves no legal reserves"), Resumed.HasActiveBattles(), KeepReserves);
            TestEqual(TEXT("Withdrawal does not manufacture a new ready healer"), Number(Child(Yard(Resumed.Serialize(), Owner), TEXT("army")), TEXT("C15")), 0.);
            if (KeepReserves)
            {
                TestEqual(TEXT("Withdrawn healer has a non-death terminal state"), String(OfType(Battle(Resumed), TEXT("C15")), TEXT("state")), FString(TEXT("retreated")));
                TestTrue(TEXT("Player may still deploy a damaging reserve"), Accepted(Resumed.Execute(Owner, TEXT("deploy"), TEXT("{\"type\":\"C1\",\"count\":1,\"x\":124,\"y\":23}"))));
            }
        }
        return true;
    }
    IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMVorgPulseTest, "BackyardMMO.Vorg.SourceHealingCadenceResearchAndNoDamage", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
    bool FBYMVorgPulseTest::RunTest(const FString& Parameters)
    {
        FSettingsGuard Guard;
        for (const int32 Level : {1, 6})
        {
            FObject Save = Fixture(*this, Level, 1, 1, TEXT("C12"), TEXT("C16")); if (!Save) return false;
            FBYMSimulation Sim; if (!Load(*this, Sim, Save)) return false;
            double Now = Number(Snapshot(Sim), TEXT("now")); Step(Sim, Now);
            TestEqual(TEXT("Vorg launches a real delayed original projectile"), Events(Battle(Sim), TEXT("monsterHeal")), 1);
            TestEqual(TEXT("Launch never applies instant healing"), Number(OfType(Battle(Sim), TEXT("C12")), TEXT("hp")), 4000.);
            const FArray Shots = Array(SavedBattle(Sim.Serialize()), TEXT("healingProjectiles"));
            if (!TestTrue(TEXT("Host stores the in-flight heal"), !Shots.IsEmpty())) return false;
            TestEqual(TEXT("Original negative damage becomes positive healing magnitude"), Number(Shots[0]->AsObject(), TEXT("amount")), Level == 1 ? 60. : 110.);
            Step(Sim, Now, 2);
            TestEqual(TEXT("Delay10 produces two launches in21source ticks"), Events(Battle(Sim), TEXT("monsterHeal")), 2);
            TestTrue(TEXT("Vorg heals its wounded ally"), Number(OfType(Battle(Sim), TEXT("C12")), TEXT("hp")) > 4000.);
            TestEqual(TEXT("Vorg cannot enter a building attack path"), Events(Battle(Sim), TEXT("monsterAttack")), 0);
            TestEqual(TEXT("No healing changes enemy building health"), Number(Find(Array(Yard(Sim.Serialize(), Other), TEXT("buildings")), TEXT("healing-collector")), TEXT("hp")), 250.);
            TestEqual(TEXT("Original Vorg maximum health retained"), Number(OfType(Battle(Sim), TEXT("C16")), TEXT("hp")), 750.);
        }
        return true;
    }

    IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMVorgAllyTest, "BackyardMMO.Vorg.MixedHealersFlyingAlliesAndAntiHeal", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
    bool FBYMVorgAllyTest::RunTest(const FString& Parameters)
    {
        FSettingsGuard Guard; FObject Save = Fixture(*this, 1, 2, 1, TEXT("C14"), TEXT("C16")); if (!Save) return false;
        FObject OtherHealer = OfType(SavedBattle(Save), TEXT("C16"), 1);
        OtherHealer->SetNumberField(TEXT("hp"), 1);
        FBYMSimulation Sim; if (!Load(*this, Sim, Save)) return false;
        double Now = Number(Snapshot(Sim), TEXT("now")); Step(Sim, Now, 8);
        TestEqual(TEXT("Vorg antiHeal prevents other Vorg from healing it"), Number(OfType(Battle(Sim), TEXT("C16"), 1), TEXT("hp")), 1.);
        TestTrue(TEXT("Original ground-and-air target mask heals flying allies"), Number(OfType(Battle(Sim), TEXT("C14")), TEXT("hp")) > 800.);
        Save = Fixture(*this, 1, 1, 1, TEXT("C12"), TEXT("C16")); if (!Save) return false;
        FObject Troop = OfType(SavedBattle(Save), TEXT("C16"));
        FObject Caster = Clone(Troop); Caster->SetStringField(TEXT("id"), TEXT("mixed-zafreeti")); Caster->SetStringField(TEXT("type"), TEXT("C15")); Caster->SetNumberField(TEXT("hp"), 1);
        Child(Yard(Save, Owner), TEXT("monsterLevels"))->SetNumberField(TEXT("C15"), 1);
        FArray Troops = Array(SavedBattle(Save), TEXT("troops")); Troops.Add(MakeShared<FJsonValueObject>(Caster)); SavedBattle(Save)->SetArrayField(TEXT("troops"), Troops);
        SavedBattle(Save)->SetNumberField(TEXT("deployed"), Number(SavedBattle(Save), TEXT("deployed")) + 1);
        FBYMSimulation Mixed; if (!Load(*this, Mixed, Save)) return false; Now = Number(Snapshot(Mixed), TEXT("now")); Step(Mixed, Now, 5);
        TestEqual(TEXT("Vorg cannot heal the other healer species"), Number(OfType(Battle(Mixed), TEXT("C15")), TEXT("hp")), 1.);
        TestEqual(TEXT("Zafreeti cannot heal Vorg"), Number(OfType(Battle(Mixed), TEXT("C16")), TEXT("hp")), 750.);
        TestTrue(TEXT("Both support species heal the same eligible ally"), Number(OfType(Battle(Mixed), TEXT("C12")), TEXT("hp")) > 4400.);
        return true;
    }

    IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMVorgReloadTest, "BackyardMMO.Vorg.ProjectileReloadForgeryAndDeadRecipient", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
    bool FBYMVorgReloadTest::RunTest(const FString& Parameters)
    {
        FSettingsGuard Guard; FObject Save = Fixture(*this, 1, 1, 1, TEXT("C12"), TEXT("C16")); if (!Save) return false;
        FBYMSimulation Sim; if (!Load(*this, Sim, Save)) return false;
        double Now = Number(Snapshot(Sim), TEXT("now")); Step(Sim, Now); Save = Sim.Serialize();
        FBYMSimulation Resumed; if (!Load(*this, Resumed, Save)) return false;
        double ReloadNow = Number(Snapshot(Resumed), TEXT("now")); Step(Sim, Now, 8); Step(Resumed, ReloadNow, 8);
        TestEqual(TEXT("In-flight Vorg reload preserves healing results"), Number(OfType(Battle(Sim), TEXT("C12")), TEXT("hp")), Number(OfType(Battle(Resumed), TEXT("C12")), TEXT("hp")));
        TestEqual(TEXT("Vorg source10tick cooldown survives reload"), Number(Child(OfType(SavedBattle(Sim.Serialize()), TEXT("C16")), TEXT("healer")), TEXT("cooldownTicks")), Number(Child(OfType(SavedBattle(Resumed.Serialize()), TEXT("C16")), TEXT("healer")), TEXT("cooldownTicks")));
        FObject Bad = Clone(Save); First(SavedBattle(Bad), TEXT("healingProjectiles"))->SetNumberField(TEXT("amount"), 400);
        TestTrue(TEXT("Vorg cannot load a Zafreeti-sized healing projectile"), Rejected(Bad));
        Bad = Clone(Save); Child(OfType(SavedBattle(Bad), TEXT("C16")), TEXT("healer"))->SetNumberField(TEXT("cooldownTicks"), 11);
        TestTrue(TEXT("Vorg cooldown exceeding its own source delay is rejected"), Rejected(Bad));
        Bad = Clone(Save); OfType(SavedBattle(Bad), TEXT("C16"))->SetStringField(TEXT("targetCreep"), TEXT("enemy"));
        TestTrue(TEXT("Vorg cannot load an enemy combat target"), Rejected(Bad));
        Bad = Clone(Save); OfType(SavedBattle(Bad), TEXT("C12"))->SetNumberField(TEXT("hp"), 0);
        FBYMSimulation Dead; if (!Load(*this, Dead, Bad)) return false; ReloadNow = Number(Snapshot(Dead), TEXT("now")); Step(Dead, ReloadNow, 4);
        TestEqual(TEXT("Vorg healing cannot revive a dead ally"), Number(OfType(Battle(Dead), TEXT("C12")), TEXT("hp")), 0.);
        return true;
    }

    IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMVorgProgressionTest, "BackyardMMO.Vorg.EarnedTrainingResearchPersistenceAndBunkerRestriction", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
    bool FBYMVorgProgressionTest::RunTest(const FString& Parameters)
    {
        FSettingsGuard Guard; FObject Save = Base(*this, 1, TEXT("C16")); if (!Save) return false;
        FObject Own = Yard(Save, Owner); Own->SetObjectField(TEXT("army"), Obj());
        FBYMSimulation Sim; if (!Load(*this, Sim, Save)) return false;
        const FObject Initial = Child(Decode(Sim.Snapshot(Owner, FString())), TEXT("monsterOptions"));
        const FObject Option = Child(Initial, TEXT("C16")), Stats = Child(Option, TEXT("currentStats"));
        TestFalse(TEXT("Previously owned event monster remains available after migration"), Flag(Option, TEXT("sourceBlocked")));
        TestEqual(TEXT("Vorg uses60 housing"), Number(Stats, TEXT("housing")), 60.);
        TestEqual(TEXT("Original L1 paid hatch price"), Number(Stats, TEXT("goo")), 16000.);
        TestEqual(TEXT("Original L1 hatch duration"), Number(Stats, TEXT("time")), 1200.);
        if (!TestTrue(TEXT("Host accepts paid Vorg training"), Accepted(Sim.Execute(Owner, TEXT("train"), TEXT("{\"type\":\"C16\",\"count\":1}"))))) return false;
        FBYMSimulation Resumed; if (!Load(*this, Resumed, Sim.Serialize())) return false;
        double Now = Number(Decode(Resumed.Snapshot(Owner, FString())), TEXT("now")); Resumed.Tick(Now + 1201, .1f);
        TestEqual(TEXT("Paid trained Vorg survives reload and enters the army"), Number(Child(Yard(Resumed.Serialize(), Owner), TEXT("army")), TEXT("C16")), 1.);
        TestFalse(TEXT("Original Bunker list excludes flying healers"), Accepted(Resumed.Execute(Owner, TEXT("bunkerTransfer"), TEXT("{\"building\":\"healing-bunker\",\"selection\":{\"C16\":1}}"))));
        if (!TestTrue(TEXT("Event-unlocked Vorg can use normal Academy research"), Accepted(Resumed.Execute(Owner, TEXT("research"), TEXT("{\"type\":\"C16\"}"))))) return false;
        const FObject Job = First(Yard(Resumed.Serialize(), Owner), TEXT("monsterResearch"));
        TestEqual(TEXT("Source level2 research consumes384000Putty"), Number(Job, TEXT("puttyPaid")), 384000.);
        TestEqual(TEXT("Source level2 research takes one day"), Number(Job, TEXT("readyAt")) - Number(Job, TEXT("startedAt")), 86400.);
        FBYMSimulation ResearchReload; if (!Load(*this, ResearchReload, Resumed.Serialize())) return false;
        ResearchReload.Tick(Number(Job, TEXT("readyAt")) + 1, .1f);
        TestEqual(TEXT("Vorg research completes exactly once after reload"), Number(Child(Yard(ResearchReload.Serialize(), Owner), TEXT("monsterLevels")), TEXT("C16")), 2.);
        return true;
    }

    IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMVorgRetreatTest, "BackyardMMO.Vorg.NoAlliesWithdrawsWithoutDuplicatingReadyStock", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
    bool FBYMVorgRetreatTest::RunTest(const FString& Parameters)
    {
        FSettingsGuard Guard; FObject Save = Fixture(*this, 1, 1, 0, TEXT("C12"), TEXT("C16")); if (!Save) return false;
        Child(Yard(Save, Owner), TEXT("army"))->SetNumberField(TEXT("C16"), 0);
        const FObject Unit = OfType(SavedBattle(Save), TEXT("C16")), Healing = Child(Unit, TEXT("healer"));
        Healing->SetNumberField(TEXT("giveUpSearches"), 1);
        Healing->SetNumberField(TEXT("spawnX"), Number(Unit, TEXT("x"))); Healing->SetNumberField(TEXT("spawnY"), Number(Unit, TEXT("y")));
        FBYMSimulation Sim; if (!Load(*this, Sim, Save)) return false;
        double Now = Number(Snapshot(Sim), TEXT("now")); Step(Sim, Now, 2);
        TestEqual(TEXT("A lone Vorg never attacks the yard"), Events(Battle(Sim), TEXT("monsterAttack")), 0);
        TestEqual(TEXT("Source withdrawal does not duplicate trained stock"), Number(Child(Yard(Sim.Serialize(), Owner), TEXT("army")), TEXT("C16")), 0.);
        if (OfType(Battle(Sim), TEXT("C16"))) TestEqual(TEXT("Vorg exits with the support retreat state"), String(OfType(Battle(Sim), TEXT("C16")), TEXT("state")), FString(TEXT("retreated")));
        FBYMSimulation Reload; TestTrue(TEXT("Withdrawn healer save remains valid"), Load(*this, Reload, Sim.Serialize()));
        return true;
    }

}
#endif
