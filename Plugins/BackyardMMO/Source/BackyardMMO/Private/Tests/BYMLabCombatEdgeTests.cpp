#include "BYMSimulation.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "BYMLabCombatFixture.h"
namespace BYMLabCombatEdges
{
using namespace BYMLabCombatTests;
FObject Released(FAutomationTestBase& T,const TCHAR* Attack,const TCHAR* Defend,int32 AttackPower=3,int32 DefendPower=3,int32 Count=1)
{
    FArray Buildings=DefaultBuildings();FObject Bunker=Building(TEXT("bunker"),22,50,40,105000,5);
    Child(Bunker,TEXT("garrison"))->SetNumberField(Defend,Count);Buildings.Add(MakeShared<FJsonValueObject>(Bunker));
    FObject BaseSave=Base(T,Attack,AttackPower,Buildings);if(!BaseSave)return nullptr;SetPower(Yard(BaseSave,Other),Defend,DefendPower);
    FObject Save=Deploy(T,BaseSave,Attack);if(!Save)return nullptr;FObject A=Troop(SavedBattle(Save));A->SetNumberField(TEXT("x"),65);A->SetNumberField(TEXT("y"),43);A->SetNumberField(TEXT("attackCooldown"),60);
    FBYMSimulation S;if(!Load(T,S,Save))return nullptr;double Now=Number(Snapshot(S),TEXT("now"));
    for(int32 I=0;I<30&&Array(Battle(S),TEXT("defenders")).Num()<Count;++I)Step(S,Now);
    if(!T.TestEqual(TEXT("Real Bunker release creates requested defenders"),Array(Battle(S),TEXT("defenders")).Num(),Count))return nullptr;
    return S.Serialize();
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMLabBoltBlinkTest,"BackyardMMO.LabCombat.BoltBlinkMovementTargetabilityAndReload",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMLabBoltBlinkTest::RunTest(const FString& Parameters)
{
    FSettingsGuard G;FObject Save=Fixture(*this,TEXT("C3"));if(!Save)return false;
    FObject A=Troop(SavedBattle(Save));A->SetNumberField(TEXT("x"),34);A->SetNumberField(TEXT("y"),40.75);A->SetNumberField(TEXT("attackCooldown"),60);
    FBYMSimulation S;if(!Load(*this,S,Save))return false;double Now=Number(Snapshot(S),TEXT("now"));Step(S,Now);
    TestTrue(TEXT("A short original path starts researched Blink"),Flag(Child(Troop(Battle(S)),TEXT("lab")),TEXT("blinking")));
    Save=S.Serialize();const double Points=Number(Child(Troop(SavedBattle(Save)),TEXT("lab")),TEXT("blinkPoints"));
    TestTrue(TEXT("Blink retains its remaining ten component advances"),Points>0&&Points<=10);
    FBYMSimulation R;if(!Load(*this,R,Save))return false;double Resume=Number(Snapshot(R),TEXT("now"));Step(S,Now,2);Step(R,Resume,2);
    TestTrue(TEXT("Reload preserves Blink displacement"),FMath::Abs(Number(Troop(Battle(S)),TEXT("x"))-Number(Troop(Battle(R)),TEXT("x")))<.00001);
    Step(R,Resume,5);TestFalse(TEXT("Blink restores targetability after its bounded travel"),Flag(Child(Troop(Battle(R)),TEXT("lab")),TEXT("blinking")));
    TestTrue(TEXT("Blink traverses toward the original path endpoint"),Number(Troop(Battle(R)),TEXT("x"))>38);
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMLabBrainCloakTest,"BackyardMMO.LabCombat.BrainMovingCloakOriginalRevealAndReload",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMLabBrainCloakTest::RunTest(const FString& Parameters)
{
    FSettingsGuard G;FObject Save=Fixture(*this,TEXT("C9"));if(!Save)return false;
    FObject A=Troop(SavedBattle(Save));A->SetNumberField(TEXT("x"),35);A->SetNumberField(TEXT("y"),40.75);A->SetNumberField(TEXT("attackCooldown"),60);
    FBYMSimulation S;if(!Load(*this,S,Save))return false;double Now=Number(Snapshot(S),TEXT("now"));Step(S,Now);
    TestTrue(TEXT("Moving researched Brain uses its invisible state"),Flag(Child(Troop(Battle(S)),TEXT("lab")),TEXT("cloaked")));
    for(int32 I=0;I<80&&String(Troop(Battle(S)),TEXT("state"))!=TEXT("attacking");++I)Step(S,Now);
    Save=S.Serialize();const FObject L=Child(Troop(SavedBattle(Save)),TEXT("lab"));const double Remaining=Number(L,TEXT("cloakRemaining"));
    if(!TestTrue(TEXT("Contact arms original level-three integer deadline"),Flag(L,TEXT("cloaked"))&&Remaining>1.9&&Remaining<=3.))return false;
    FBYMSimulation R;if(!Load(*this,R,Save))return false;double Resume=Number(Snapshot(R),TEXT("now"));Step(S,Now,10);Step(R,Resume,10);
    TestTrue(TEXT("Brain remains cloaked before its original deadline"),Flag(Child(Troop(Battle(R)),TEXT("lab")),TEXT("cloaked")));
    TestTrue(TEXT("Reload does not restart the reveal delay"),FMath::Abs(Number(Child(Troop(SavedBattle(S.Serialize())),TEXT("lab")),TEXT("cloakRemaining"))-Number(Child(Troop(SavedBattle(R.Serialize())),TEXT("lab")),TEXT("cloakRemaining")))<.00001);
    Step(R,Resume,25);TestFalse(TEXT("Stationary Brain reveals after source one/two/three-second timing"),Flag(Child(Troop(Battle(R)),TEXT("lab")),TEXT("cloaked")));
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMLabBanditoTest,"BackyardMMO.LabCombat.BanditoOriginalAttackRateGroundSplashAndSpin",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMLabBanditoTest::RunTest(const FString& Parameters)
{
    FSettingsGuard G;double Damages[2]={0,0};
    for(int32 P=0;P<2;++P)
    {
        FArray Buildings=DefaultBuildings();Buildings[0]=MakeShared<FJsonValueObject>(Building(TEXT("primary"),17,40,40,27000,5));
        FObject Save=Fixture(*this,TEXT("C7"),P?3:0,Buildings);if(!Save)return false;FBYMSimulation S;if(!Load(*this,S,Save))return false;
        double Now=Number(Snapshot(S),TEXT("now"));Step(S,Now,10);Damages[P]=27000-HP(S,TEXT("primary"));
        TestEqual(TEXT("Bandito whirlwind does not splash buildings"),HP(S,TEXT("secondary")),1000.);
        if(P)TestTrue(TEXT("Power-three interval is source cooldown divided by2.5"),FMath::Abs(Number(Troop(Battle(S)),TEXT("attackInterval"))-60./72./2.5)<.00001);
    }
    TestTrue(TEXT("Power-three Bandito executes more original attacks"),Damages[1]>Damages[0]);
    FObject Save=Released(*this,TEXT("C7"),TEXT("C12"),3,0,3);if(!Save)return false;FObject A=Troop(SavedBattle(Save));A->SetNumberField(TEXT("x"),70);A->SetNumberField(TEXT("y"),40);A->SetNumberField(TEXT("attackCooldown"),0);A->SetStringField(TEXT("target"),FString());
    int32 I=0;for(const auto& V:Array(SavedBattle(Save),TEXT("defenders"))){FObject D=V->AsObject();D->SetNumberField(TEXT("x"),71);D->SetNumberField(TEXT("y"),40+(I==0?0:(I==1?1:-1)));D->SetNumberField(TEXT("attackCooldown"),60);D->SetStringField(TEXT("target"),String(A,TEXT("id")));if(I++==0)A->SetStringField(TEXT("targetCreep"),String(D,TEXT("id")));}
    FBYMSimulation S;if(!Load(*this,S,Save))return false;double Now=Number(Snapshot(S),TEXT("now"));Step(S,Now);
    for(const auto& V:Array(Battle(S),TEXT("defenders")))TestEqual(TEXT("Whirlwind damages each nearby ground opponent once"),Number(V->AsObject(),TEXT("hp")),11650.);
    TestTrue(TEXT("Spin comes from authoritative component rotation"),Number(Child(Troop(Battle(S)),TEXT("lab")),TEXT("spinDegrees"))>0);
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMLabProjectXTest,"BackyardMMO.LabCombat.ProjectXSourceDeathSplashExactlyOnce",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMLabProjectXTest::RunTest(const FString& Parameters)
{
    FSettingsGuard G;FArray Buildings=DefaultBuildings();Buildings.Add(MakeShared<FJsonValueObject>(Building(TEXT("cannon"),20,47,40,6000)));
    FObject Save=Fixture(*this,TEXT("C11"),3,Buildings);if(!Save)return false;FObject A=Troop(SavedBattle(Save));A->SetNumberField(TEXT("hp"),1);A->SetNumberField(TEXT("attackCooldown"),60);
    FBYMSimulation S;if(!Load(*this,S,Save))return false;double Now=Number(Snapshot(S),TEXT("now"));Step(S,Now);
    TestEqual(TEXT("Real defensive damage kills Project X"),Number(Troop(Battle(S)),TEXT("hp")),0.);
    TestEqual(TEXT("Active source death component emits a single burst"),Events(Battle(S),TEXT("labArea")),1);
    TestTrue(TEXT("Death burst damages neighboring buildings"),HP(S,TEXT("secondary"))<1000.);
    const double HPAfter=HP(S,TEXT("secondary"));FBYMSimulation R;if(!Load(*this,R,S.Serialize()))return false;Now=Number(Snapshot(R),TEXT("now"));Step(R,Now,5);
    TestEqual(TEXT("Handled death survives reload without a second burst"),HP(R,TEXT("secondary")),HPAfter);
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMLabEyeRaTest,"BackyardMMO.LabCombat.EyeRaDelayedAirburstAndPrematureDeath",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMLabEyeRaTest::RunTest(const FString& Parameters)
{
    FSettingsGuard G;FObject Save=Fixture(*this,TEXT("C5"));if(!Save)return false;FBYMSimulation S;if(!Load(*this,S,Save))return false;
    double Now=Number(Snapshot(S),TEXT("now"));Step(S,Now);FObject A=Troop(Battle(S));
    TestEqual(TEXT("Eye-ra cannot destroy its primary at jump launch"),HP(S,TEXT("primary")),1000.);
    TestEqual(TEXT("Original power-three jump height is80pixels"),Number(Child(A,TEXT("lab")),TEXT("jumpHeightPixels")),80.);
    TestEqual(TEXT("Pending jump keeps original attack animation"),String(A,TEXT("state")),FString(TEXT("attacking")));
    FBYMSimulation R;if(!Load(*this,R,S.Serialize()))return false;double Resume=Number(Snapshot(R),TEXT("now"));Step(R,Resume,3);
    TestEqual(TEXT("No backdated damage before the.4-second jump completes"),HP(R,TEXT("primary")),1000.);
    Step(R,Resume,2);TestEqual(TEXT("Original jump resolves into primary damage"),HP(R,TEXT("primary")),0.);TestEqual(TEXT("Eye-ra is consumed by its resolved airburst"),Number(Troop(Battle(R)),TEXT("hp")),0.);
    FArray Buildings=DefaultBuildings();Buildings.Add(MakeShared<FJsonValueObject>(Building(TEXT("cannon"),20,47,40,6000)));Save=Fixture(*this,TEXT("C5"),3,Buildings);if(!Save)return false;Troop(SavedBattle(Save))->SetNumberField(TEXT("hp"),1);
    FBYMSimulation Killed;if(!Load(*this,Killed,Save))return false;Now=Number(Snapshot(Killed),TEXT("now"));Step(Killed,Now,6);
    TestEqual(TEXT("Attacking Eye-ra killed during the jump has no death airburst"),HP(Killed,TEXT("primary")),1000.);TestEqual(TEXT("A cancelled jump emits no explosion"),Events(Battle(Killed),TEXT("monsterExplode")),0);
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMLabDefensiveEyeRaTest,"BackyardMMO.LabCombat.DefensiveEyeRaAirburstAndGroundDeathRules",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMLabDefensiveEyeRaTest::RunTest(const FString& Parameters)
{
    FSettingsGuard G;
    for(int32 Jump=0;Jump<2;++Jump)
    {
        FObject Save=Released(*this,TEXT("C14"),TEXT("C5"),3,3);if(!Save)return false;FObject A=Troop(SavedBattle(Save)),D=Defender(SavedBattle(Save));
        A->SetNumberField(TEXT("x"),70);A->SetNumberField(TEXT("y"),40);A->SetNumberField(TEXT("attackCooldown"),Jump?60:0);A->SetStringField(TEXT("target"),FString());A->SetStringField(TEXT("targetCreep"),String(D,TEXT("id")));
        D->SetNumberField(TEXT("x"),71);D->SetNumberField(TEXT("y"),40);D->SetNumberField(TEXT("attackCooldown"),Jump?0:60);D->SetNumberField(TEXT("hp"),Jump?1600:1);D->SetStringField(TEXT("target"),String(A,TEXT("id")));
        FBYMSimulation S;if(!Load(*this,S,Save))return false;double Now=Number(Snapshot(S),TEXT("now"));Step(S,Now);
        TestEqual(TEXT("Defensive Eye-ra cannot backdate air damage"),Number(Troop(Battle(S)),TEXT("hp")),3000.);
        if(Jump)TestEqual(TEXT("Defensive airburst uses its original jump"),Number(Child(Defender(Battle(S)),TEXT("lab")),TEXT("jumpHeightPixels")),80.);
        Step(S,Now,6);TestEqual(TEXT("Defending Eye-ra death updates garrison exactly once"),Number(Child(Find(Array(Yard(S.Serialize(),Other),TEXT("buildings")),TEXT("bunker")),TEXT("garrison")),TEXT("C5")),0.);
        TestEqual(TEXT("Only an actual powered jump damages flying invaders"),Number(Troop(Battle(S)),TEXT("hp")),Jump?0.:3000.);
        if(Jump){for(const auto& V:Array(Battle(S),TEXT("events")))if(String(V->AsObject(),TEXT("kind"))==TEXT("monsterExplode"))TestFalse(TEXT("Original defending airburst leaves no scorch"),Flag(V->AsObject(),TEXT("scorch")));}
    }
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMLabAirDefenseTest,"BackyardMMO.LabCombat.PoweredBunkerAirTargetsOwnResearchAndDaveEyeRaSearch",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMLabAirDefenseTest::RunTest(const FString& Parameters)
{
    FSettingsGuard G;FObject Save=Released(*this,TEXT("C14"),TEXT("C12"),3,2);if(!Save)return false;
    TestEqual(TEXT("Defending DAVE captures the rival's own power level"),Number(Child(Defender(SavedBattle(Save)),TEXT("lab")),TEXT("level")),2.);
    TestEqual(TEXT("Powered Bunker can acquire a flying invader"),String(Defender(SavedBattle(Save)),TEXT("target")),String(Troop(SavedBattle(Save)),TEXT("id")));
    Save=Released(*this,TEXT("C12"),TEXT("C5"),3,0);if(!Save)return false;FObject A=Troop(SavedBattle(Save)),D=Defender(SavedBattle(Save));
    A->SetNumberField(TEXT("x"),70);A->SetNumberField(TEXT("y"),70);A->SetStringField(TEXT("target"),TEXT("remote-a"));A->SetStringField(TEXT("targetCreep"),FString());A->SetNumberField(TEXT("attackCooldown"),60);
    D->SetNumberField(TEXT("x"),60);D->SetNumberField(TEXT("y"),70);D->SetStringField(TEXT("target"),String(A,TEXT("id")));D->SetNumberField(TEXT("attackCooldown"),60);D->SetNumberField(TEXT("retargetRemaining"),3.5);
    Child(A,TEXT("lab"))->SetNumberField(TEXT("searchTicks"),29);
    FBYMSimulation S;if(!Load(*this,S,Save))return false;double Now=Number(Snapshot(S),TEXT("now"));Step(S,Now);
    TestEqual(TEXT("Moving powered DAVE finds nearby defending Eye-ra without being hit"),String(Troop(SavedBattle(S.Serialize())),TEXT("targetCreep")),String(D,TEXT("id")));
    return true;
}
}
#endif
