#include "BYMSimulation.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "BYMLabCombatFixture.h"

namespace BYMLabCombatPersistenceTests
{
using namespace BYMLabCombatTests;

// Enter through ordinary invasion/deployment and Bunker release. The save
// edits below place valid units at precise contact/death/flight boundaries;
// real host damage and persistence code perform the transitions under test.
FObject Released(FAutomationTestBase& Test,const TCHAR* AttackerType,int32 AttackerPower,const TCHAR* DefenderType,int32 DefenderPower)
{
    FArray Buildings=DefaultBuildings();FObject Bunker=Building(TEXT("primary"),22,40,40,10000);
    Buildings[1]->AsObject()->SetNumberField(TEXT("x"),60);Buildings[1]->AsObject()->SetNumberField(TEXT("y"),60);
    Child(Bunker,TEXT("garrison"))->SetNumberField(DefenderType,1);Buildings[0]=MakeShared<FJsonValueObject>(Bunker);
    FObject Save=Base(Test,AttackerType,AttackerPower,Buildings);if(!Save)return nullptr;
    SetPower(Yard(Save,Other),DefenderType,DefenderPower);Save=Deploy(Test,Save,AttackerType);if(!Save)return nullptr;
    FObject Unit=Troop(SavedBattle(Save));Unit->SetNumberField(TEXT("x"),52);Unit->SetNumberField(TEXT("y"),43);Unit->SetNumberField(TEXT("attackCooldown"),60);
    FBYMSimulation Simulation;if(!Load(Test,Simulation,Save))return nullptr;double Now=Number(Snapshot(Simulation),TEXT("now"));
    Step(Simulation,Now,10);if(!Test.TestTrue(TEXT("Actual Bunker release supplies a defensive unit"),Defender(Battle(Simulation)).IsValid()))return nullptr;
    return Simulation.Serialize();
}
void HoldReturnedDefender(const FObject& Save,const FString& Id)
{
    const FObject BattleState=SavedBattle(Save),Unit=Find(Array(BattleState,TEXT("defenders")),Id);
    Unit->SetBoolField(TEXT("returned"),true);Unit->SetStringField(TEXT("target"),FString());Unit->SetNumberField(TEXT("x"),42);Unit->SetNumberField(TEXT("y"),43);
    if(const FObject State=Find(Array(BattleState,TEXT("bunkers")),TEXT("primary")))State->SetNumberField(TEXT("releaseRemaining"),.4);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMLabDeadBrainPersistenceTest,"BackyardMMO.LabCombat.Persistence.DeadCloakedBrainReload",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMLabDeadBrainPersistenceTest::RunTest(const FString& Parameters)
{
    FSettingsGuard Guard;FObject Save=Released(*this,TEXT("C9"),3,TEXT("C1"),0);if(!Save)return false;
    const FObject B=SavedBattle(Save),Brain=Troop(B),Enemy=Defender(B),Lab=Child(Brain,TEXT("lab"));
    Brain->SetNumberField(TEXT("x"),53);Brain->SetNumberField(TEXT("y"),43);Brain->SetNumberField(TEXT("hp"),1);Brain->SetNumberField(TEXT("attackCooldown"),60);
    Lab->SetBoolField(TEXT("cloaked"),true);Lab->SetNumberField(TEXT("cloakRemaining"),2.);
    Enemy->SetNumberField(TEXT("x"),52);Enemy->SetNumberField(TEXT("y"),43);Enemy->SetNumberField(TEXT("attackCooldown"),0);Enemy->SetStringField(TEXT("target"),String(Brain,TEXT("id")));
    FBYMSimulation Simulation;if(!Load(*this,Simulation,Save))return false;double Now=Number(Snapshot(Simulation),TEXT("now"));Step(Simulation,Now);
    Save=Simulation.Serialize();const FObject Dead=Troop(SavedBattle(Save));
    if(!TestEqual(TEXT("An existing defender target can kill the cloaked Brain"),Number(Dead,TEXT("hp")),0.))return false;
    TestFalse(TEXT("Common death cleanup removes cloak"),Flag(Child(Dead,TEXT("lab")),TEXT("cloaked")));
    TestEqual(TEXT("Common death cleanup also removes its armed reveal deadline"),Number(Child(Dead,TEXT("lab")),TEXT("cloakRemaining")),-1.);
    FBYMSimulation Reloaded;if(!Load(*this,Reloaded,Save))return false;
    TestEqual(TEXT("The actual dead powered unit survives a complete world reload"),Number(Troop(SavedBattle(Reloaded.Serialize())),TEXT("hp")),0.);return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMLabProjectileSaveBoundsTest,"BackyardMMO.LabCombat.Persistence.ProjectileCreationAndMalformedDamageBounds",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMLabProjectileSaveBoundsTest::RunTest(const FString& Parameters)
{
    FSettingsGuard Guard;
    for(const TCHAR* Type:{TEXT("C12"),TEXT("C14")})
    {
        FObject Save=Fixture(*this,Type,3);if(!Save)return false;FBYMSimulation Simulation;if(!Load(*this,Simulation,Save))return false;
        double Now=Number(Snapshot(Simulation),TEXT("now"));Step(Simulation,Now);Save=Simulation.Serialize();const FArray Shots=Array(SavedBattle(Save),TEXT("labProjectiles"));
        if(!TestEqual(TEXT("The actual first attack creates the original number of projectiles"),Shots.Num(),FString(Type)==TEXT("C12")?2:1))return false;
        const FObject Shot=Shots[0]->AsObject();TestTrue(TEXT("Fresh shots consume at most their exact creation source tick"),Number(Shot,TEXT("frame"))>=4&&Number(Shot,TEXT("frame"))<=5);
        if(FString(Type)==TEXT("C12"))
        {
            const FObject Shooter=Troop(SavedBattle(Save));
            const FVector2D Origin((Number(Shooter,TEXT("x"))-Number(Shooter,TEXT("y")))*20.-6.,(Number(Shooter,TEXT("x"))+Number(Shooter,TEXT("y")))*10.-4.);
            const FVector2D Position(Number(Shot,TEXT("x")),Number(Shot,TEXT("y")));
            TestTrue(TEXT("A fresh missile cannot travel through the coarse interval before launch"),(Position-Origin).Size()<=5.000001);
        }
        FBYMSimulation Reloaded;if(!Load(*this,Reloaded,Save))return false;
        // For a rocket, +1 is still below full monster damage: this proves
        // the specific half-shot cap rather than the generic base-damage cap.
        FObject Bad=Clone(Save);First(Array(SavedBattle(Bad),TEXT("labProjectiles")))->SetNumberField(TEXT("damage"),Number(Shot,TEXT("damage"))*(FString(Type)==TEXT("C12")?1.:2.)+1.);
        TestTrue(TEXT("A stronger-than-host projectile cannot resume from a malformed save"),Rejected(Bad));
        if(FString(Type)==TEXT("C14"))
        {
            Bad=Clone(Save);First(Array(SavedBattle(Bad),TEXT("labProjectiles")))->SetNumberField(TEXT("bounces"),2);
            TestTrue(TEXT("A spent ricochet cannot retain unattenuated initial damage"),Rejected(Bad));
        }
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMLabReturnedEffectTombstoneTest,"BackyardMMO.LabCombat.Persistence.ReturnedVenomTombstoneAndObsoleteShot",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMLabReturnedEffectTombstoneTest::RunTest(const FString& Parameters)
{
    FSettingsGuard Guard;
    for(bool KeepVenom:{true,false})
    {
        FObject Save=Released(*this,TEXT("C12"),3,TEXT("C8"),1);if(!Save)return false;
        FObject B=SavedBattle(Save),Attacker=Troop(B),Fang=Defender(B);const FString FangId=String(Fang,TEXT("id"));
        Attacker->SetNumberField(TEXT("x"),53);Attacker->SetNumberField(TEXT("y"),43);Attacker->SetNumberField(TEXT("attackCooldown"),60);
        Fang->SetNumberField(TEXT("x"),52);Fang->SetNumberField(TEXT("y"),43);Fang->SetNumberField(TEXT("attackCooldown"),0);Fang->SetStringField(TEXT("target"),String(Attacker,TEXT("id")));
        FBYMSimulation Poisoning;if(!Load(*this,Poisoning,Save))return false;double Now=Number(Snapshot(Poisoning),TEXT("now"));Step(Poisoning,Now);
        Save=Poisoning.Serialize();B=SavedBattle(Save);Attacker=Troop(B);
        if(!TestTrue(TEXT("A real Fang attack applies original persistent venom"),Number(Child(Attacker,TEXT("lab")),TEXT("poisonStacks"))>0))return false;
        HoldReturnedDefender(Save,FangId);Attacker->SetNumberField(TEXT("x"),47);Attacker->SetNumberField(TEXT("y"),43);Attacker->SetStringField(TEXT("targetCreep"),FString());Attacker->SetStringField(TEXT("target"),TEXT("primary"));Attacker->SetNumberField(TEXT("attackCooldown"),0);
        FBYMSimulation Launching;if(!Load(*this,Launching,Save))return false;Now=Number(Snapshot(Launching),TEXT("now"));Step(Launching,Now);Save=Launching.Serialize();B=SavedBattle(Save);
        FArray Shots=Array(B,TEXT("labProjectiles"));if(!TestEqual(TEXT("Real DAVE attack supplies two pending missiles"),Shots.Num(),2))return false;
        HoldReturnedDefender(Save,FangId);Attacker=Troop(B);Attacker->SetNumberField(TEXT("attackCooldown"),60);
        Find(Array(Yard(Save,Other),TEXT("buildings")),TEXT("primary"))->SetNumberField(TEXT("hp"),1);
        FObject Destroyer=Shots[0]->AsObject();Destroyer->SetNumberField(TEXT("x"),Number(Destroyer,TEXT("targetX"))-8.);Destroyer->SetNumberField(TEXT("y"),Number(Destroyer,TEXT("targetY")));Destroyer->SetNumberField(TEXT("distance"),8.);Destroyer->SetNumberField(TEXT("age"),.1);
        if(KeepVenom){Shots.SetNum(1);B->SetArrayField(TEXT("labProjectiles"),Shots);}
        else
        {
            Child(Attacker,TEXT("lab"))->SetNumberField(TEXT("poisonStacks"),0);
            const FObject Pending=Shots[1]->AsObject();Pending->SetStringField(TEXT("target"),FangId);Pending->SetBoolField(TEXT("building"),false);Pending->SetStringField(TEXT("targetKind"),TEXT("defender"));Pending->SetNumberField(TEXT("x"),0);Pending->SetNumberField(TEXT("y"),0);Pending->SetNumberField(TEXT("distance"),1000);Pending->SetNumberField(TEXT("age"),.1);
        }
        FBYMSimulation Destruction;if(!Load(*this,Destruction,Save))return false;Now=Number(Snapshot(Destruction),TEXT("now"));Step(Destruction,Now);Save=Destruction.Serialize();
        TestEqual(TEXT("The authoritative missile destroys the Bunker"),HP(Destruction,TEXT("primary")),0.);
        const FObject Tombstone=Find(Array(SavedBattle(Save),TEXT("defenders")),FangId);
        if(KeepVenom)
        {
            if(!TestTrue(TEXT("A returned venom source keeps its required identity"),Tombstone.IsValid()))return false;
            TestEqual(TEXT("Protected identity is a dead record, not restored inventory"),Number(Tombstone,TEXT("hp")),0.);
            TestTrue(TEXT("Destruction does not run a second returned-creature death"),Flag(Child(Tombstone,TEXT("lab")),TEXT("deathHandled")));
        }
        else
        {
            TestFalse(TEXT("The discarded returned-target shot does not retain unnecessary stock records"),Tombstone.IsValid());
            TestEqual(TEXT("No pending projectile keeps an erased returned target after destruction"),Array(SavedBattle(Save),TEXT("labProjectiles")).Num(),0);
        }
        FBYMSimulation Reloaded;if(!Load(*this,Reloaded,Save))return false;
        if(KeepVenom)
        {
            const double Before=Number(Troop(SavedBattle(Reloaded.Serialize())),TEXT("hp"));Now=Number(Snapshot(Reloaded),TEXT("now"));Step(Reloaded,Now,6);
            TestTrue(TEXT("Venom continues after reload using the retained dead Fang source"),Number(Troop(SavedBattle(Reloaded.Serialize())),TEXT("hp"))<Before);
        }
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMLabReturnedTargetMissileTest,"BackyardMMO.LabCombat.Persistence.ReturnedDefenderDiscardsMissilesWithoutLosingStock",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMLabReturnedTargetMissileTest::RunTest(const FString& Parameters)
{
    FSettingsGuard Guard;FObject Save=Released(*this,TEXT("C12"),3,TEXT("C8"),1);if(!Save)return false;
    FObject B=SavedBattle(Save),Attacker=Troop(B),Fang=Defender(B);const FString FangId=String(Fang,TEXT("id"));
    Attacker->SetNumberField(TEXT("x"),53);Attacker->SetNumberField(TEXT("y"),43);Attacker->SetNumberField(TEXT("attackCooldown"),0);Attacker->SetStringField(TEXT("targetCreep"),FangId);Attacker->SetStringField(TEXT("target"),FString());
    Fang->SetNumberField(TEXT("x"),46);Fang->SetNumberField(TEXT("y"),43);Fang->SetNumberField(TEXT("attackCooldown"),60);
    FBYMSimulation Launching;if(!Load(*this,Launching,Save))return false;double Now=Number(Snapshot(Launching),TEXT("now"));Step(Launching,Now);Save=Launching.Serialize();B=SavedBattle(Save);
    const FArray Shots=Array(B,TEXT("labProjectiles"));if(!TestEqual(TEXT("Actual DAVE attack launches two missiles at the active defender"),Shots.Num(),2))return false;
    HoldReturnedDefender(Save,FangId);Fang=Find(Array(B,TEXT("defenders")),FangId);Fang->SetNumberField(TEXT("hp"),1);
    Attacker=Troop(B);Attacker->SetStringField(TEXT("targetCreep"),FString());Attacker->SetNumberField(TEXT("attackCooldown"),60);
    // Resume at the first impact boundary after the dispatched instance has
    // returned. Source tickBBunker removes that instance; hidden stock is safe.
    const double TargetX=(Number(Fang,TEXT("x"))-Number(Fang,TEXT("y")))*20.,TargetY=(Number(Fang,TEXT("x"))+Number(Fang,TEXT("y")))*10.;
    for(const auto& Value:Shots)
    {
        const FObject Shot=Value->AsObject();TestEqual(TEXT("Pending missiles retain the original active defender identity"),String(Shot,TEXT("target")),FangId);
        Shot->SetNumberField(TEXT("x"),TargetX-8.);Shot->SetNumberField(TEXT("y"),TargetY);Shot->SetNumberField(TEXT("targetX"),TargetX);Shot->SetNumberField(TEXT("targetY"),TargetY);Shot->SetNumberField(TEXT("distance"),8.);Shot->SetNumberField(TEXT("age"),.1);
    }
    const double BeforeStock=Number(Child(Find(Array(Yard(Save,Other),TEXT("buildings")),TEXT("primary")),TEXT("garrison")),TEXT("C8"));
    FBYMSimulation Returning;if(!Load(*this,Returning,Save))return false;Now=Number(Snapshot(Returning),TEXT("now"));Step(Returning,Now);Save=Returning.Serialize();B=SavedBattle(Save);
    TestEqual(TEXT("Both obsolete missiles are discarded before hitting returned stock"),Array(B,TEXT("labProjectiles")).Num(),0);
    Fang=Find(Array(B,TEXT("defenders")),FangId);if(!TestTrue(TEXT("The living returned stock record remains"),Fang.IsValid()))return false;
    TestEqual(TEXT("An obsolete missile cannot damage a returned defender"),Number(Fang,TEXT("hp")),1.);
    TestTrue(TEXT("The defender remains returned"),Flag(Fang,TEXT("returned")));TestFalse(TEXT("No false defensive death is recorded"),Flag(Fang,TEXT("deathHandled")));
    TestEqual(TEXT("Surviving Bunker inventory is preserved"),Number(Child(Find(Array(Yard(Save,Other),TEXT("buildings")),TEXT("primary")),TEXT("garrison")),TEXT("C8")),BeforeStock);
    FBYMSimulation Reloaded;if(!Load(*this,Reloaded,Save))return false;
    TestEqual(TEXT("The valid returned state and stock survive full world reload"),Number(Child(Find(Array(Yard(Reloaded.Serialize(),Other),TEXT("buildings")),TEXT("primary")),TEXT("garrison")),TEXT("C8")),BeforeStock);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMLabCapturedDamageReloadTest,"BackyardMMO.LabCombat.Persistence.CapturedDamageSurvivesHostMultiplierChange",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMLabCapturedDamageReloadTest::RunTest(const FString& Parameters)
{
    FSettingsGuard Guard;Guard.S->CombatDamageMultiplier=100;
    FObject Save=Fixture(*this,TEXT("C12"),3);if(!Save)return false;
    // Captured scale includes the original MonsterDust modifier. Exercise the
    // actual legal maximum through a real launch, rather than forging a shot.
    FObject Boosts=Child(Child(Child(Yard(Save,Owner),TEXT("economy")),TEXT("storePurchases")),TEXT("timedBoosts"));
    FArray Expiries=Array(Boosts,TEXT("expires"));if(!TestEqual(TEXT("Store capture fixture has all eight expiry slots"),Expiries.Num(),8))return false;
    Expiries[3]=MakeShared<FJsonValueNumber>(Number(Yard(Save,Owner),TEXT("lastEconomy"))+1000.);Boosts->SetArrayField(TEXT("expires"),Expiries);
    FBYMSimulation Launching;if(!Load(*this,Launching,Save))return false;double Now=Number(Snapshot(Launching),TEXT("now"));Step(Launching,Now);
    Save=Launching.Serialize();const FArray Shots=Array(SavedBattle(Save),TEXT("labProjectiles"));
    if(!TestEqual(TEXT("The old host setting launches two real DAVE half-damage missiles"),Shots.Num(),2))return false;
    const double CapturedShot=Number(Shots[0]->AsObject(),TEXT("damage"));
    TestEqual(TEXT("Actual maximum host strength and MonsterDust capture125 together"),Number(Shots[0]->AsObject(),TEXT("multiplier")),125.);
    Boosts=Child(Child(Child(Yard(Save,Owner),TEXT("economy")),TEXT("storePurchases")),TEXT("timedBoosts"));
    Expiries=Array(Boosts,TEXT("expires"));Expiries[3]=MakeShared<FJsonValueNumber>(0.);Boosts->SetArrayField(TEXT("expires"),Expiries);
    Guard.S->CombatDamageMultiplier=1;
    FBYMSimulation Reloaded;if(!Load(*this,Reloaded,Save))return false;
    TestEqual(TEXT("Reload preserves the already-launched missile's original damage"),Number(First(Array(SavedBattle(Reloaded.Serialize()),TEXT("labProjectiles"))),TEXT("damage")),CapturedShot);
    FObject Bad=Clone(Save);First(Array(SavedBattle(Bad),TEXT("labProjectiles")))->SetNumberField(TEXT("damage"),CapturedShot+1.);
    TestTrue(TEXT("Captured settings still enforce the original half-shot upper bound"),Rejected(Bad));
    Bad=Clone(Save);First(Array(SavedBattle(Bad),TEXT("labProjectiles")))->SetNumberField(TEXT("multiplier"),125.000001);
    TestTrue(TEXT("Captured projectile settings cannot exceed100host times1.25MonsterDust"),Rejected(Bad));

    Guard.S->CombatDamageMultiplier=2;Save=Released(*this,TEXT("C12"),3,TEXT("C8"),1);if(!Save)return false;
    const FObject B=SavedBattle(Save),Attacker=Troop(B),Fang=Defender(B);
    Attacker->SetNumberField(TEXT("x"),53);Attacker->SetNumberField(TEXT("y"),43);Attacker->SetNumberField(TEXT("attackCooldown"),60);
    Fang->SetNumberField(TEXT("x"),52);Fang->SetNumberField(TEXT("y"),43);Fang->SetNumberField(TEXT("attackCooldown"),0);Fang->SetStringField(TEXT("target"),String(Attacker,TEXT("id")));
    FBYMSimulation Poisoning;if(!Load(*this,Poisoning,Save))return false;Now=Number(Snapshot(Poisoning),TEXT("now"));Step(Poisoning,Now);Save=Poisoning.Serialize();
    const FObject Poison=Child(Troop(SavedBattle(Save)),TEXT("lab"));const double CapturedDose=Number(Poison,TEXT("venomDamage"));
    if(!TestTrue(TEXT("The real Fang records a positive first venom dose"),CapturedDose>0&&Number(Poison,TEXT("poisonStacks"))>0))return false;
    Guard.S->CombatDamageMultiplier=1;FBYMSimulation PoisonReloaded;if(!Load(*this,PoisonReloaded,Save))return false;
    TestEqual(TEXT("A host setting change does not rewrite the first poison dose"),Number(Child(Troop(SavedBattle(PoisonReloaded.Serialize())),TEXT("lab")),TEXT("venomDamage")),CapturedDose);
    Bad=Clone(Save);Child(Troop(SavedBattle(Bad)),TEXT("lab"))->SetNumberField(TEXT("venomDamage"),CapturedDose+1.);
    TestTrue(TEXT("Captured settings also retain the original venom authority bound"),Rejected(Bad));
    Bad=Clone(Save);Child(Troop(SavedBattle(Bad)),TEXT("lab"))->SetNumberField(TEXT("venomMultiplier"),125.000001);
    TestTrue(TEXT("Captured poison settings cannot exceed100host times1.25MonsterDust"),Rejected(Bad));
    return true;
}
}
#endif
