#include "BYMSimulation.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "BYMLabCombatFixture.h"

namespace BYMChampionCombatTests
{
using namespace BYMLabCombatTests;
FArray CombatYard(bool Cage = false)
{
    FArray Result;
    Result.Add(MakeShared<FJsonValueObject>(Building(TEXT("primary"), 14, 40, 40, 600000, 10)));
    Result.Add(MakeShared<FJsonValueObject>(Building(TEXT("remote"), 1, 4, 80, 500)));
    if (Cage) Result.Add(MakeShared<FJsonValueObject>(Building(TEXT("champion-cage"), 114, 60, 10, 10000)));
    return Result;
}
FObject Owned(const FObject& Save, const FString& Who = Owner)
{ return First(Array(Child(Yard(Save, Who), TEXT("champions")), TEXT("entries"))); }
void AddChampion(const FObject& Save, const FString& Who, const TCHAR* Type, int32 Level, double HP, int32 Bonus = 0)
{
    const FObject Y = Yard(Save, Who), State = Obj(), C = Obj();
    State->SetNumberField(TEXT("version"), 1); State->SetNumberField(TEXT("revision"), 1);
    C->SetStringField(TEXT("id"), Who + TEXT("-champion")); C->SetStringField(TEXT("type"), Type); C->SetStringField(TEXT("name"), TEXT("Champion"));
    C->SetNumberField(TEXT("level"), Level); C->SetNumberField(TEXT("feeds"), 0); C->SetNumberField(TEXT("bonus"), Bonus); C->SetNumberField(TEXT("hp"), HP);
    C->SetNumberField(TEXT("feedReadyAt"), 82800); C->SetNumberField(TEXT("lastAdvance"), 0); C->SetNumberField(TEXT("healAccumulator"), 0); C->SetBoolField(TEXT("frozen"), false);
    FArray Entries; Entries.Add(MakeShared<FJsonValueObject>(C)); State->SetArrayField(TEXT("entries"), Entries); Y->SetObjectField(TEXT("champions"), State);
}
FObject CombatBase(FAutomationTestBase& Test, const TCHAR* Type, int32 Level, double HP, int32 Bonus = 0, bool DefenderCage = false)
{
    FObject Save = Base(Test, TEXT("C1"), 0, CombatYard(DefenderCage)); if (!Save) return nullptr;
    AddChampion(Save, Owner, Type, Level, HP, Bonus);
    return Save;
}
bool Begin(FAutomationTestBase& Test, FBYMSimulation& S, const FObject& Save, bool NormalTroop = false)
{
    if (!Load(Test, S, Save)) return false;
    if (!Test.TestTrue(TEXT("Champion fixture starts a host invasion"), Accepted(S.Execute(Owner, TEXT("invade"), TEXT("{\"target\":\"lab-defender\"}"))))) return false;
    const FObject Active = Child(Child(Decode(S.Snapshot(Owner, Other)), TEXT("champions")), TEXT("active"));
    const FObject P = Clone(Child(Child(Child(Active, TEXT("actions")), TEXT("deploy")), TEXT("payload")));
    if (!Test.TestTrue(TEXT("Host supplies an individual champion deployment quote"), P.IsValid())) return false;
    P->SetNumberField(TEXT("x"), 124); P->SetNumberField(TEXT("y"), 23);
    if (!Test.TestTrue(TEXT("Champion deploys through its separate host command"), Accepted(S.Execute(Owner, TEXT("championDeploy"), Encode(P))))) return false;
    if (NormalTroop && !Test.TestTrue(TEXT("Ordinary troops still deploy with a champion"), Accepted(S.Execute(Owner, TEXT("deploy"), TEXT("{\"type\":\"C1\",\"count\":1,\"x\":124,\"y\":23}"))))) return false;
    return true;
}
void Position(const FObject& T, double X, double Y)
{ T->SetNumberField(TEXT("x"), X); T->SetNumberField(TEXT("y"), Y); }
FObject Contact(FAutomationTestBase& Test, const TCHAR* Type, int32 Level, double HP, int32 Bonus = 0, bool Ally = false)
{
    FBYMSimulation S; if (!Begin(Test, S, CombatBase(Test, Type, Level, HP, Bonus), Ally)) return nullptr;
    FObject Save = S.Serialize(); FObject T = Troop(SavedBattle(Save), Type);
    Position(T, 38.5, 40); T->SetStringField(TEXT("target"), TEXT("primary"));
    if (Ally) Position(Troop(SavedBattle(Save), TEXT("C1")), 37, 40);
    return Save;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMChampionMeleeCadenceTest, "BackyardMMO.Champions.CombatOriginalMeleeCadenceAndIndividualHealth", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FBYMChampionMeleeCadenceTest::RunTest(const FString& Parameters)
{
    FSettingsGuard Guard;
    for (const TCHAR* Type : { TEXT("G1"), TEXT("G2") })
    {
        const double Health = FString(Type) == TEXT("G1") ? 40000. : 12000.;
        const double Damage = FString(Type) == TEXT("G1") ? 1000. : 3000.;
        FObject Save = Contact(*this, Type, 1, Health); FBYMSimulation S; if (!Save || !Load(*this, S, Save)) return false;
        double Clock = 0; Step(S, Clock);
        TestEqual(TEXT("Champion attacks once on its first eligible source tick"), HP(S, TEXT("primary")), 600000. - Damage);
        Step(S, Clock, 6);
        TestEqual(TEXT("Raw delay56 does not produce a premature second strike"), HP(S, TEXT("primary")), 600000. - Damage);
        Step(S, Clock, 2);
        TestEqual(TEXT("The second strike occurs after57 source ticks"), HP(S, TEXT("primary")), 600000. - Damage * 2.);
        const FObject Current = Troop(Battle(S), Type);
        TestEqual(TEXT("Champion health is not an ordinary trained monster count"), Number(Current, TEXT("maxHp")), Health);
        TestEqual(TEXT("Individual saved HP remains authoritative"), Number(Owned(S.Serialize()), TEXT("hp")), Number(Current, TEXT("hp")));
        TestEqual(TEXT("No champion enters the ordinary army map"), Number(Child(Yard(S.Serialize(), Owner), TEXT("army")), Type), 0.);
        TestFalse(TEXT("Ordinary deployment cannot duplicate a champion"), Accepted(S.Execute(Owner, TEXT("deploy"), FString::Printf(TEXT("{\"type\":\"%s\",\"count\":1,\"x\":124,\"y\":23}"), Type))));
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMChampionProjectileReloadTest, "BackyardMMO.Champions.CombatFomorImpactAndInFlightReload", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FBYMChampionProjectileReloadTest::RunTest(const FString& Parameters)
{
    FSettingsGuard Guard; FObject Save = Contact(*this, TEXT("G3"), 3, 20000); if (!Save) return false;
    Position(Troop(SavedBattle(Save), TEXT("G3")), 33, 40);
    FBYMSimulation Live; if (!Load(*this, Live, Save)) return false; double Clock = 0; Step(Live, Clock);
    TestEqual(TEXT("Launching a Fomor fireball does not instantly damage its target"), HP(Live, TEXT("primary")), 600000.);
    TestTrue(TEXT("Fomor emits original ranged projectiles"), Events(Battle(Live), TEXT("championProjectile")) > 0);
    TestTrue(TEXT("Fomor has an authoritative in-flight projectile"), !Array(SavedBattle(Live.Serialize()), TEXT("championProjectiles")).IsEmpty());
    FBYMSimulation Restored; if (!Load(*this, Restored, Live.Serialize())) return false; double ReloadClock = Clock;
    Step(Live, Clock, 20); Step(Restored, ReloadClock, 20);
    TestTrue(TEXT("Only actual projectile arrival damages a building"), HP(Live, TEXT("primary")) < 600000.);
    TestEqual(TEXT("An in-flight reload does not duplicate or lose damage"), HP(Restored, TEXT("primary")), HP(Live, TEXT("primary")));
    TestEqual(TEXT("Reload retains the source fireball cadence"), Number(Troop(SavedBattle(Restored.Serialize()), TEXT("G3")), TEXT("championCooldownTicks")), Number(Troop(SavedBattle(Live.Serialize()), TEXT("G3")), TEXT("championCooldownTicks")));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMChampionAuraTest, "BackyardMMO.Champions.CombatFomorAuraRangeRemovalAndFoodBonus", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FBYMChampionAuraTest::RunTest(const FString& Parameters)
{
    FSettingsGuard Guard; FObject Save = Contact(*this, TEXT("G3"), 6, 44000, 3, true); FBYMSimulation S; if (!Save || !Load(*this, S, Save)) return false;
    double Clock = 0; Step(S, Clock, 5); FObject B = Battle(S), Ally = Troop(B, TEXT("C1")), Fomor = Troop(B, TEXT("G3"));
    TestTrue(TEXT("Fomor reaches source250-pixel aura recipients"), !String(Ally, TEXT("championAuraSource")).IsEmpty());
    TestTrue(TEXT("Level6 plus maximum food grants75percent armor"), FMath::Abs(Number(Ally, TEXT("championAuraArmor")) - .75) < .000001);
    TestTrue(TEXT("Speed and attack rate share the source2.5multiplier"), FMath::Abs(Number(Ally, TEXT("championAuraSpeed")) - 2.5) < .000001);
    TestEqual(TEXT("Fomor never grants its own aura to itself"), Number(Fomor, TEXT("championAuraSpeed")), 1.);
    TestEqual(TEXT("Food health bonus is included in battle health capacity"), Number(Fomor, TEXT("maxHp")), 44000.);
    Save = S.Serialize(); Position(Troop(SavedBattle(Save), TEXT("C1")), 110, 90);
    FBYMSimulation Away; if (!Load(*this, Away, Save)) return false; Step(Away, Clock, 5); Ally = Troop(Battle(Away), TEXT("C1"));
    TestEqual(TEXT("Leaving the source radius removes the speed modifier"), Number(Ally, TEXT("championAuraSpeed")), 1.);
    TestEqual(TEXT("Leaving the source radius removes armor"), Number(Ally, TEXT("championAuraArmor")), 0.);
    TestTrue(TEXT("Expired aura ownership is removed, not multiplied repeatedly"), String(Ally, TEXT("championAuraSource")).IsEmpty());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMChampionDefenseAndPersistenceTest, "BackyardMMO.Champions.CombatDefenseRetaliationAndNoIdentityDuplication", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FBYMChampionDefenseAndPersistenceTest::RunTest(const FString& Parameters)
{
    FSettingsGuard Guard; FObject Save = CombatBase(*this, TEXT("G1"), 1, 40000, 0, true); if (!Save) return false;
    AddChampion(Save, Other, TEXT("G2"), 1, 12000);
    FBYMSimulation Seed; if (!Begin(*this, Seed, Save)) return false; Save = Seed.Serialize();
    FObject Attacker = Troop(SavedBattle(Save), TEXT("G1")), GuardUnit = Defender(SavedBattle(Save), TEXT("G2"));
    if (!TestTrue(TEXT("The rival's active champion becomes a separate defensive individual"), GuardUnit.IsValid())) return false;
    Position(Attacker, 35, 35); Position(GuardUnit, 35.5, 35.5);
    FBYMSimulation S; if (!Load(*this, S, Save)) return false; double Clock = 0; Step(S, Clock);
    TestTrue(TEXT("A defensive champion damages an invading champion"), Number(Troop(Battle(S), TEXT("G1")), TEXT("hp")) < 40000.);
    TestTrue(TEXT("A melee attacker retaliates against the defender"), !String(Troop(Battle(S), TEXT("G1")), TEXT("targetCreep")).IsEmpty());
    TestEqual(TEXT("Defensive champion does not consume ordinary Bunker stock"), String(Defender(SavedBattle(S.Serialize()), TEXT("G2")), TEXT("bunker")), FString());
    Save = S.Serialize(); FBYMSimulation Reload; if (!Load(*this, Reload, Save)) return false;
    FObject Tampered = Clone(Save); FObject B = SavedBattle(Tampered); FArray Troops = Array(B, TEXT("troops")); FObject Duplicate = Clone(Troops[0]->AsObject()); Duplicate->SetStringField(TEXT("id"), TEXT("duplicate-native-id")); Troops.Add(MakeShared<FJsonValueObject>(Duplicate)); B->SetArrayField(TEXT("troops"), Troops); B->SetNumberField(TEXT("deployed"), Troops.Num());
    TestTrue(TEXT("A second combat instance of one champion is rejected on reload"), Rejected(Tampered));
    Tampered = Clone(Save); Troop(SavedBattle(Tampered), TEXT("G1"))->SetStringField(TEXT("championOwner"), Other);
    TestTrue(TEXT("A combat champion cannot claim another account's saved identity"), Rejected(Tampered));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMChampionFlightAndInjuryTest, "BackyardMMO.Champions.CombatFlightByLevelAndPersistentInjury", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FBYMChampionFlightAndInjuryTest::RunTest(const FString& Parameters)
{
    FSettingsGuard Guard;
    for (int32 Level : { 2, 3 })
    {
        FObject Save = Contact(*this, TEXT("G3"), Level, Level == 2 ? 17500 : 20000); FBYMSimulation S;
        if (!Save || !Load(*this, S, Save)) return false;
        TestEqual(TEXT("Fomor only takes flight at original level3"), Flag(Troop(Battle(S), TEXT("G3")), TEXT("flying")), Level >= 3);
        FObject Forged = Clone(Save); Troop(SavedBattle(Forged), TEXT("G3"))->SetBoolField(TEXT("flying"), Level < 3);
        TestTrue(TEXT("Saved flight cannot override source progression"), Rejected(Forged));
    }
    FObject Save = Contact(*this, TEXT("G1"), 1, 40000); if (!Save) return false;
    Owned(Save)->SetNumberField(TEXT("hp"), 0); Troop(SavedBattle(Save), TEXT("G1"))->SetNumberField(TEXT("hp"), 0);
    FBYMSimulation S; if (!Load(*this, S, Save)) return false; double Clock = 0; Step(S, Clock);
    TestTrue(TEXT("Combat injury retains the same saved individual"), Owned(S.Serialize()).IsValid());
    TestEqual(TEXT("The injured champion does not respawn at full health"), Number(Owned(S.Serialize()), TEXT("hp")), 0.);
    TestTrue(TEXT("Injury is a retreat event, not ordinary stock consumption"), Events(Battle(S), TEXT("championRetreat")) > 0);
    TestTrue(TEXT("Champion never returns to the ordinary ready army"), !Child(Yard(S.Serialize(), Owner), TEXT("army"))->HasField(TEXT("G1")));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMChampionDefenseTargetModesTest, "BackyardMMO.Champions.CombatTowerAndRailgunUsePerIndividualFlight", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FBYMChampionDefenseTargetModesTest::RunTest(const FString& Parameters)
{
    FSettingsGuard Guard;
    for (int32 Tower : { 20, 115, 118 }) for (int32 Level : { 2, 3 })
    {
        const double Health = Level == 2 ? 17500. : 20000.; FObject Save = CombatBase(*this, TEXT("G3"), Level, Health); if (!Save) return false;
        FArray Buildings = Array(Yard(Save, Other), TEXT("buildings"));
        Buildings.Add(MakeShared<FJsonValueObject>(Building(TEXT("test-tower"), Tower, 30, 30, Tower == 20 ? 6000 : Tower == 115 ? 15000 : 17640)));
        Yard(Save, Other)->SetArrayField(TEXT("buildings"), Buildings);
        FBYMSimulation Seed; if (!Begin(*this, Seed, Save)) return false; Save = Seed.Serialize();
        FObject Unit = Troop(SavedBattle(Save), TEXT("G3")); Position(Unit, 30, 28); Unit->SetStringField(TEXT("target"), TEXT("test-tower"));
        FBYMSimulation S; if (!Load(*this, S, Save)) return false; double Clock = 0; Step(S, Clock, Tower == 118 ? 35 : 1);
        const bool ShouldHit = Tower == 115 ? Level == 3 : Level == 2;
        const double Remaining = Number(Owned(S.Serialize()), TEXT("hp"));
        if (ShouldHit) TestTrue(TEXT("The source target mode damages the matching Fomor level"), Remaining < Health);
        else TestEqual(TEXT("The source target mode excludes the other Fomor movement class"), Remaining, Health);
        FBYMSimulation Reload; if (!Load(*this, Reload, S.Serialize())) return false;
        TestEqual(TEXT("Flight-aware defense state survives host reload"), Number(Owned(Reload.Serialize()), TEXT("hp")), Remaining);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMChampionTrapTargetModesTest, "BackyardMMO.Champions.CombatGroundTrapAndHeavySpeciesRules", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FBYMChampionTrapTargetModesTest::RunTest(const FString& Parameters)
{
    FSettingsGuard Guard;
    for (int32 Trap : { 24, 117 }) for (int32 Level : { 2, 3 })
    {
        const double Health = Level == 2 ? 17500. : 20000.; FObject Save = CombatBase(*this, TEXT("G3"), Level, Health); if (!Save) return false;
        FArray Buildings = Array(Yard(Save, Other), TEXT("buildings"));
        Buildings.Add(MakeShared<FJsonValueObject>(Building(TEXT("test-trap"), Trap, 30, 30, 10)));
        Yard(Save, Other)->SetArrayField(TEXT("buildings"), Buildings);
        FBYMSimulation Seed; if (!Begin(*this, Seed, Save)) return false; Save = Seed.Serialize();
        Position(Troop(SavedBattle(Save), TEXT("G3")), 30, 30);
        FBYMSimulation S; if (!Load(*this, S, Save)) return false; double Clock = 0; Step(S, Clock);
        const bool ShouldHit = Trap == 24 && Level == 2;
        if (ShouldHit) TestTrue(TEXT("Ground Fomor triggers an ordinary Booby Trap"), Number(Owned(S.Serialize()), TEXT("hp")) < Health);
        else TestEqual(TEXT("Flight or Heavy Trap species whitelist excludes this champion"), Number(Owned(S.Serialize()), TEXT("hp")), Health);
    }
    return true;
}

double ResourceTotal(const FObject& Resources)
{
    double Total = 0; for (const TCHAR* Key : { TEXT("twigs"), TEXT("pebbles"), TEXT("putty"), TEXT("goo") }) Total += Number(Resources, Key); return Total;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMChampionHarvestTest, "BackyardMMO.Champions.CombatHarvestDebitsCollectorOrBankOnceAndSurvivesRetreat", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FBYMChampionHarvestTest::RunTest(const FString& Parameters)
{
    FSettingsGuard Guard;
    for (bool Collector : { false, true })
    {
        FObject Save = CombatBase(*this, TEXT("G1"), 1, 40000); if (!Save) return false;
        for (const TCHAR* Key : { TEXT("twigs"), TEXT("pebbles"), TEXT("putty"), TEXT("goo") })
        { Child(Yard(Save, Owner), TEXT("resources"))->SetNumberField(Key, 0); Child(Yard(Save, Other), TEXT("resources"))->SetNumberField(Key, 10000); }
        if (Collector)
        {
            FArray Buildings; FObject Resource = Building(TEXT("primary"), 1, 40, 40, 6500, 5); Resource->SetNumberField(TEXT("stored"), 4000);
            Buildings.Add(MakeShared<FJsonValueObject>(Resource)); Buildings.Add(MakeShared<FJsonValueObject>(Building(TEXT("town"), 14, 80, 80, 4000)));
            Yard(Save, Other)->SetArrayField(TEXT("buildings"), Buildings);
        }
        FBYMSimulation Seed; if (!Begin(*this, Seed, Save)) return false; Save = Seed.Serialize();
        FObject Unit = Troop(SavedBattle(Save), TEXT("G1")); Position(Unit, 38.5, 40); Unit->SetStringField(TEXT("target"), TEXT("primary"));
        FBYMSimulation S; if (!Load(*this, S, Save)) return false; double Clock = 0; Step(S, Clock);
        const double Expected = Collector ? 2000. : 1800.; Save = S.Serialize();
        TestEqual(TEXT("The source per-hit modifier credits only its actual harvested resource"), ResourceTotal(Child(Yard(Save, Owner), TEXT("resources"))), Expected);
        TestEqual(TEXT("The host records already-credited harvest for reporting"), ResourceTotal(Child(SavedBattle(Save), TEXT("championLoot"))), Expected);
        TestEqual(TEXT("Collector harvest and bank harvest use separate source pools"), ResourceTotal(Child(Yard(Save, Other), TEXT("resources"))), Collector ? 40000. : 38000.);
        if (Collector) TestEqual(TEXT("A collector loses the exact two-thousand stored harvest"), Number(Find(Array(Yard(Save, Other), TEXT("buildings")), TEXT("primary")), TEXT("stored")), 2000.);
        FBYMSimulation Reload; if (!Load(*this, Reload, Save)) return false; Step(Reload, Clock);
        TestEqual(TEXT("Reload inside the attack cooldown cannot replay the harvest"), ResourceTotal(Child(Yard(Reload.Serialize(), Owner), TEXT("resources"))), Expected);
        TestTrue(TEXT("A raider can leave after a partial harvest"), Accepted(Reload.Execute(Owner, TEXT("retreat"), TEXT("{}"))));
        TestEqual(TEXT("Retreat retains already-earned harvest without a terminal duplicate"), ResourceTotal(Child(Yard(Reload.Serialize(), Owner), TEXT("resources"))), Expected);
        FBYMSimulation Again; if (!Load(*this, Again, Reload.Serialize())) return false;
        TestEqual(TEXT("A later host reload never pays historical harvest again"), ResourceTotal(Child(Yard(Again.Serialize(), Owner), TEXT("resources"))), Expected);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMChampionSupportHealingTest, "BackyardMMO.Champions.CombatZafreetiUsesOriginalTenPercentChampionHealing", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FBYMChampionSupportHealingTest::RunTest(const FString& Parameters)
{
    FSettingsGuard Guard; FObject Save = CombatBase(*this, TEXT("G1"), 1, 30000); if (!Save) return false;
    Child(Yard(Save, Owner), TEXT("army"))->SetNumberField(TEXT("C15"), 1);
    Child(Yard(Save, Owner), TEXT("monsterLevels"))->SetNumberField(TEXT("C15"), 1);
    FBYMSimulation Seed; if (!Begin(*this, Seed, Save)) return false;
    if (!TestTrue(TEXT("The source healer deploys alongside a unique champion"), Accepted(Seed.Execute(Owner, TEXT("deploy"), TEXT("{\"type\":\"C15\",\"count\":1,\"x\":124,\"y\":23}"))))) return false;
    Save = Seed.Serialize(); Position(Troop(SavedBattle(Save), TEXT("G1")), 30, 30); Position(Troop(SavedBattle(Save), TEXT("C15")), 31, 30);
    FBYMSimulation S; if (!Load(*this, S, Save)) return false; double Clock = 0; Step(S, Clock, 20);
    double Healed = 0; int32 Impacts = 0;
    for (const auto& Value : Array(Battle(S), TEXT("events")))
        if (String(Value->AsObject(), TEXT("kind")) == TEXT("healImpact"))
        {
            const double Amount = Number(Value->AsObject(), TEXT("healing")); Healed += Amount; ++Impacts;
            TestEqual(TEXT("Original FIREBALL reduces each400point heal to40for a champion"), Amount, 40.);
        }
    TestTrue(TEXT("Actual Zafreeti projectiles reached the champion"), Impacts > 0);
    TestEqual(TEXT("Only the source-reduced healing reaches persisted individual health"), Number(Owned(S.Serialize()), TEXT("hp")), 30000. + Healed);
    return true;
}
}
#endif
