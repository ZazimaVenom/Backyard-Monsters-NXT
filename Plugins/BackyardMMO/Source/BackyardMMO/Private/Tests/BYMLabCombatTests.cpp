#include "BYMSimulation.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "BYMLabCombatFixture.h"

namespace BYMLabPowerBehaviorTests
{
using namespace BYMLabCombatTests;

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMLabDaveMissilesTest,"BackyardMMO.LabCombat.DaveDelayedTwinMissilesAndReload",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMLabDaveMissilesTest::RunTest(const FString& Parameters)
{
    FSettingsGuard Guard;FObject Save=Fixture(*this,TEXT("C12"),3);if(!Save)return false;
    FObject Unit=Troop(SavedBattle(Save));Unit->SetNumberField(TEXT("x"),34);Unit->SetNumberField(TEXT("y"),40.5);
    FBYMSimulation S;if(!Load(*this,S,Save))return false;double Now=Number(Snapshot(S),TEXT("now"));Step(S,Now);
    TestEqual(TEXT("Ranged DAVE does not hit before missile travel"),HP(S,TEXT("primary")),1000.);
    Save=S.Serialize();const FArray Shots=Array(SavedBattle(Save),TEXT("labProjectiles"));
    if(!TestEqual(TEXT("DAVE creates the original twin rocket salvo"),Shots.Num(),2))return false;
    for(const auto& V:Shots){TestEqual(TEXT("Each rocket carries half the original trained damage"),Number(V->AsObject(),TEXT("damage")),850.);TestEqual(TEXT("Rocket art identifier"),String(V->AsObject(),TEXT("projectile")),FString(TEXT("rocket")));}
    TestEqual(TEXT("Deployment captures the owner's actual power"),Number(Child(Troop(SavedBattle(Save)),TEXT("lab")),TEXT("level")),3.);
    FBYMSimulation Reloaded;if(!Load(*this,Reloaded,Save))return false;double ReloadNow=Number(Snapshot(Reloaded),TEXT("now"));
    Step(S,Now,6);Step(Reloaded,ReloadNow,6);
    TestEqual(TEXT("Missile impact destroys the 1000HP target"),HP(S,TEXT("primary")),0.);
    TestEqual(TEXT("Mid-flight save restores the same authoritative damage"),HP(Reloaded,TEXT("primary")),HP(S,TEXT("primary")));
    TestEqual(TEXT("DAVE rockets do not ricochet into neighboring buildings"),HP(S,TEXT("secondary")),1000.);
    TestEqual(TEXT("Completed salvo is removed once"),Array(SavedBattle(Reloaded.Serialize()),TEXT("labProjectiles")).Num(),0);
    TestEqual(TEXT("Both authoritative impacts are visible to clients"),Events(Battle(Reloaded),TEXT("labImpact")),2);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMLabTeratornMagmaTest,"BackyardMMO.LabCombat.TeratornDelayedAttenuatedBounceAndReload",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMLabTeratornMagmaTest::RunTest(const FString& Parameters)
{
    FSettingsGuard Guard;FObject Save=Fixture(*this,TEXT("C14"),3);if(!Save)return false;FBYMSimulation S;if(!Load(*this,S,Save))return false;
    double Now=Number(Snapshot(S),TEXT("now"));Step(S,Now);Save=S.Serialize();
    TestEqual(TEXT("Magma damage waits for the original projectile flight"),HP(S,TEXT("primary")),1000.);
    FArray Shots=Array(SavedBattle(Save),TEXT("labProjectiles"));if(!TestEqual(TEXT("Teratorn launches one magma ball"),Shots.Num(),1))return false;
    TestEqual(TEXT("Trained Teratorn original initial damage"),Number(Shots[0]->AsObject(),TEXT("damage")),500.);
    TestEqual(TEXT("Power three authorizes three further targets"),Number(Shots[0]->AsObject(),TEXT("bounces")),3.);
    // Hold the next ordinary attack so this test observes a single chain.
    Troop(SavedBattle(Save))->SetNumberField(TEXT("attackCooldown"),60);FBYMSimulation A;if(!Load(*this,A,Save))return false;Now=Number(Snapshot(A),TEXT("now"));
    bool Bounced=false;
    for(int32 I=0;I<20&&!Bounced;++I){Step(A,Now);Shots=Array(SavedBattle(A.Serialize()),TEXT("labProjectiles"));for(const auto& V:Shots)if(String(V->AsObject(),TEXT("target"))==TEXT("secondary"))Bounced=true;}
    if(!TestTrue(TEXT("An actual impact selects the neighboring original target"),Bounced))return false;
    Save=A.Serialize();Shots=Array(SavedBattle(Save),TEXT("labProjectiles"));
    TestEqual(TEXT("The initial hit is exactly original damage"),HP(A,TEXT("primary")),500.);
    TestEqual(TEXT("Ricochet spends one bounce"),Number(Shots[0]->AsObject(),TEXT("bounces")),2.);
    TestEqual(TEXT("Ricochet halves damage"),Number(Shots[0]->AsObject(),TEXT("damage")),250.);
    FBYMSimulation Reloaded;if(!Load(*this,Reloaded,Save))return false;double ReloadNow=Number(Snapshot(Reloaded),TEXT("now"));
    Step(A,Now,12);Step(Reloaded,ReloadNow,12);
    TestEqual(TEXT("The second target receives the attenuated hit"),HP(A,TEXT("secondary")),750.);
    TestEqual(TEXT("A chain cannot immediately return to its previous target"),HP(A,TEXT("primary")),500.);
    TestEqual(TEXT("Mid-bounce reload preserves authoritative secondary damage"),HP(Reloaded,TEXT("secondary")),HP(A,TEXT("secondary")));
    TestEqual(TEXT("Completed chain leaves no projectile"),Array(SavedBattle(Reloaded.Serialize()),TEXT("labProjectiles")).Num(),0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMLabFinkFullDamageTest,"BackyardMMO.LabCombat.FinkExtraVictimsUsePreClampStrike",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMLabFinkFullDamageTest::RunTest(const FString& Parameters)
{
    FSettingsGuard Guard;
    for(int32 Power:{0,1,3})
    {
        FObject Save=Fixture(*this,TEXT("C4"),Power);if(!Save)return false;Find(Array(Yard(Save,Other),TEXT("buildings")),TEXT("primary"))->SetNumberField(TEXT("hp"),1);
        FArray Buildings=Array(Yard(Save,Other),TEXT("buildings"));Buildings.Add(MakeShared<FJsonValueObject>(Building(TEXT("screen-boundary"),17,40,43,1000)));Yard(Save,Other)->SetArrayField(TEXT("buildings"),Buildings);
        FBYMSimulation S;if(!Load(*this,S,Save))return false;double Now=Number(Snapshot(S),TEXT("now"));Step(S,Now);
        TestEqual(TEXT("Primary hit consumes its last HP"),HP(S,TEXT("primary")),0.);
        TestEqual(TEXT("Fink nearby victim receives full430 damage, independent of primary HP"),HP(S,TEXT("secondary")),Power>0?570.:1000.);
        TestEqual(TEXT("Distant buildings are outside Fink's radius"),HP(S,TEXT("remote-a")),500.);
        TestEqual(TEXT("Fink uses the original screen-space radius, not unprojected ground distance"),HP(S,TEXT("screen-boundary")),1000.);
        TestEqual(TEXT("Source power emits one area presentation event"),Events(Battle(S),TEXT("labArea")),Power>0?1:0);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMLabWormzerFullDamageTest,"BackyardMMO.LabCombat.WormzerShockwaveUsesPreClampStrike",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMLabWormzerFullDamageTest::RunTest(const FString& Parameters)
{
    FSettingsGuard Guard;
    // Source measures building splashes in the isometric plane and truncates
    // distance before its linear falloff: sqrt(50^2+10^2) => 50 source pixels.
    for(int32 Power:{0,1,2,3})
    {
        FObject Save=Fixture(*this,TEXT("C13"),Power);if(!Save)return false;Find(Array(Yard(Save,Other),TEXT("buildings")),TEXT("primary"))->SetNumberField(TEXT("hp"),1);
        FBYMSimulation S;if(!Load(*this,S,Save))return false;double Now=Number(Snapshot(S),TEXT("now"));Step(S,Now);
        TestEqual(TEXT("Primary strike consumes its last HP"),HP(S,TEXT("primary")),0.);
        TestEqual(TEXT("Wormzer uses the full600 strike scaled by power and source falloff"),HP(S,TEXT("secondary")),1000.-300.*Power);
        TestEqual(TEXT("Shockwave does not reach remote buildings"),HP(S,TEXT("remote-a")),500.);
        if(Power>0)
        {
            const FObject Lab=Child(Troop(SavedBattle(S.Serialize())),TEXT("lab"));TestEqual(TEXT("Shockwave remembers its attacked target"),String(Lab,TEXT("wormTarget")),FString(TEXT("primary")));
            FBYMSimulation Reloaded;TestTrue(TEXT("Actual post-shockwave combat remains loadable"),Load(*this,Reloaded,S.Serialize()));
        }
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMLabFangPoisonTest,"BackyardMMO.LabCombat.FangDelayedStackingVenomAndReload",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMLabFangPoisonTest::RunTest(const FString& Parameters)
{
    FSettingsGuard Guard;FArray Buildings=DefaultBuildings();Buildings[1]->AsObject()->SetNumberField(TEXT("x"),60);Buildings[1]->AsObject()->SetNumberField(TEXT("y"),60);
    FObject Bunker=Building(TEXT("primary"),22,40,40,10000);Child(Bunker,TEXT("garrison"))->SetNumberField(TEXT("C12"),1);Buildings[0]=MakeShared<FJsonValueObject>(Bunker);
    FObject Save=Base(*this,TEXT("C8"),3,Buildings);if(!Save)return false;SetPower(Yard(Save,Other),TEXT("C12"),0);Save=Deploy(*this,Save,TEXT("C8"));if(!Save)return false;
    FObject Fang=Troop(SavedBattle(Save));Fang->SetNumberField(TEXT("x"),52);Fang->SetNumberField(TEXT("y"),43);Fang->SetNumberField(TEXT("attackCooldown"),60);
    FBYMSimulation Release;if(!Load(*this,Release,Save))return false;double Now=Number(Snapshot(Release),TEXT("now"));Step(Release,Now,10);Save=Release.Serialize();
    FObject B=SavedBattle(Save),Victim=Defender(B);if(!TestTrue(TEXT("Original Bunker releases a real victim"),Victim.IsValid()))return false;
    Fang=Troop(B);Fang->SetNumberField(TEXT("x"),53);Fang->SetNumberField(TEXT("y"),43);Fang->SetStringField(TEXT("targetCreep"),String(Victim,TEXT("id")));Fang->SetNumberField(TEXT("attackCooldown"),0);
    Victim->SetNumberField(TEXT("x"),52);Victim->SetNumberField(TEXT("y"),43);Victim->SetNumberField(TEXT("attackCooldown"),60);
    FBYMSimulation FirstHit;if(!Load(*this,FirstHit,Save))return false;Now=Number(Snapshot(FirstHit),TEXT("now"));const double Initial=Number(Defender(SavedBattle(Save)),TEXT("hp"));Step(FirstHit,Now);Save=FirstHit.Serialize();
    Victim=Defender(SavedBattle(Save));FObject Venom=Child(Victim,TEXT("lab"));
    TestEqual(TEXT("First Fang hit deals trained direct660 damage"),Number(Victim,TEXT("hp")),Initial-660.);
    TestEqual(TEXT("First contact adds one persistent venom stack"),Number(Venom,TEXT("poisonStacks")),1.);
    TestEqual(TEXT("Original level3 venom stores30 percent of base strike"),Number(Venom,TEXT("venomDamage")),198.);
    TestEqual(TEXT("Poison cannot predate its contact"),Events(Battle(FirstHit),TEXT("labPoison")),0);
    Troop(SavedBattle(Save))->SetNumberField(TEXT("attackCooldown"),60);FBYMSimulation Poison;if(!Load(*this,Poison,Save))return false;Now=Number(Snapshot(Poison),TEXT("now"));Step(Poison,Now,4);
    TestEqual(TEXT("Venom waits for its source40-frame interval"),Number(Defender(SavedBattle(Poison.Serialize())),TEXT("hp")),Initial-660.);
    Step(Poison,Now,2);TestEqual(TEXT("First periodic venom is198 after save/reload"),Number(Defender(SavedBattle(Poison.Serialize())),TEXT("hp")),Initial-660.-198.);
    Save=Poison.Serialize();Troop(SavedBattle(Save))->SetNumberField(TEXT("attackCooldown"),0);FBYMSimulation SecondHit;if(!Load(*this,SecondHit,Save))return false;Now=Number(Snapshot(SecondHit),TEXT("now"));Step(SecondHit,Now);Save=SecondHit.Serialize();
    TestEqual(TEXT("Second contact stacks existing venom"),Number(Child(Defender(SavedBattle(Save)),TEXT("lab")),TEXT("poisonStacks")),2.);
    const double BeforeSecond=Number(Defender(SavedBattle(Save)),TEXT("hp"));Troop(SavedBattle(Save))->SetNumberField(TEXT("attackCooldown"),60);FBYMSimulation Stacked;if(!Load(*this,Stacked,Save))return false;Now=Number(Snapshot(Stacked),TEXT("now"));Step(Stacked,Now,5);
    TestEqual(TEXT("Two stacks deal twice the first application damage"),Number(Defender(SavedBattle(Stacked.Serialize())),TEXT("hp")),BeforeSecond-396.);
    return true;
}
}
#endif
