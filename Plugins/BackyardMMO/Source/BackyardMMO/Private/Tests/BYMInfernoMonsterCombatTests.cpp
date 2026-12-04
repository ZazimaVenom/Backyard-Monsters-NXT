#include "BYMSimulation.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "BYMChaosTestFixture.h"
namespace BYMInfernoMonsterCombatTests
{
using namespace BYMChaosTests;
const FString InfernoOwner=TEXT("inferno:")+Owner,InfernoEnemy=TEXT("inferno:")+Other;
struct FSettings
{
    FSettingsGuard Base;UBYMSettings* S=GetMutableDefault<UBYMSettings>();
    const float Movement=S->MonsterMovementMultiplier,Damage=S->CombatDamageMultiplier,Step=S->CombatSimulationStepSeconds;
    FSettings(){S->MonsterMovementMultiplier=1;S->CombatDamageMultiplier=1;S->CombatSimulationStepSeconds=.05f;}
    ~FSettings(){S->MonsterMovementMultiplier=Movement;S->CombatDamageMultiplier=Damage;S->CombatSimulationStepSeconds=Step;}
};
FObject Battle(const FObject& Save){const FArray A=Array(Save,TEXT("battles"));return A.IsEmpty()?FObject():A[0]->AsObject();}
FObject Unit(const FBYMSimulation& S){const FArray A=Array(Battle(S.Serialize()),TEXT("troops"));return A.IsEmpty()?FObject():A[0]->AsObject();}
FObject Named(const FObject& Yard,const FString& Id){for(const auto& V:Array(Yard,TEXT("buildings")))if(Str(V->AsObject(),TEXT("id"))==Id)return V->AsObject();return nullptr;}
double HP(const FBYMSimulation& S,const FString& Id){return Num(Named(SavedInferno(S.Serialize(),Other),Id),TEXT("hp"));}
void Tick(FBYMSimulation& S,double Seconds)
{double At=Num(Snapshot(S),TEXT("now"));for(int32 I=0;I<FMath::CeilToInt(Seconds*20.-1e-8);++I){At+=.05;S.Tick(At,.05f);}}
bool Request(FAutomationTestBase& T,FBYMSimulation& S,const TCHAR* Operation,const FObject& P)
{const FObject R=Decode(S.Execute(Owner,Operation,Encode(P)));if(!Flag(R,TEXT("ok"))){T.AddError(Str(R,TEXT("error")));return false;}return true;}
// Seed two legitimate owned Inferno yards, then use actual neighbour admission,
// invasion and Flinger debit. Save edits below only position a committed troop
// to isolate the intended source behavior from travel time and random layout.
bool Prepare(FAutomationTestBase& T,FBYMSimulation& Result,const FString& Type,const FString& Target,double X,double Y,bool MR3=false,const FString& DefensiveType=FString())
{
    FObject Save=Fixture(T);if(!Save)return false;
    const FObject Primary=SavedYard(Save),EnemyPrimary=SavedYard(Save,Other),Mine=SavedInferno(Save);
    EnemyPrimary->SetObjectField(TEXT("infernoProgress"),Clone(Child(Primary,TEXT("infernoProgress"))));
    FArray Buildings=Array(Mine,TEXT("buildings"));const FObject Template=Buildings[0]->AsObject();
    Buildings.Add(MakeShared<FJsonValueObject>(MakeBuilding(Template,TEXT("test-flinger"),5,1,4000,50,2)));
    Buildings.Add(MakeShared<FJsonValueObject>(MakeBuilding(Template,TEXT("test-compound"),128,1,4000,60,20)));
    Buildings.Add(MakeShared<FJsonValueObject>(MakeBuilding(Template,TEXT("test-blast"),130,1,6000,40,40)));
    Buildings.Add(MakeShared<FJsonValueObject>(MakeBuilding(Template,TEXT("test-wall"),17,1,1000,8,22)));
    const FObject Collector=MakeBuilding(Template,TEXT("test-collector"),1,1,500,30,60);Collector->SetNumberField(TEXT("stored"),100);Buildings.Add(MakeShared<FJsonValueObject>(Collector));
    Mine->SetArrayField(TEXT("buildings"),Buildings);
    Child(Mine,TEXT("army"))->SetNumberField(Type,2);Child(Mine,TEXT("monsterLevels"))->SetNumberField(Type,1);
    const FObject Enemy=Clone(Mine);Enemy->SetStringField(TEXT("id"),InfernoEnemy);Enemy->SetStringField(TEXT("ownerId"),Other);Enemy->SetStringField(TEXT("name"),Other);
    Enemy->SetObjectField(TEXT("army"),Obj());
    if(!DefensiveType.IsEmpty()){Child(Enemy,TEXT("army"))->SetNumberField(DefensiveType,1);Child(Enemy,TEXT("monsterLevels"))->SetNumberField(DefensiveType,1);}
    FArray Yards=Array(Child(Save,TEXT("inferno")),TEXT("yards"));Yards.Add(MakeShared<FJsonValueObject>(Enemy));Child(Save,TEXT("inferno"))->SetArrayField(TEXT("yards"),Yards);
    if(MR3)
    {
        const FObject Hall=Building(Primary,14);Hall->SetNumberField(TEXT("level"),6);Hall->SetNumberField(TEXT("targetLevel"),6);Hall->SetNumberField(TEXT("hp"),130000);
        FArray Surface=Array(Primary,TEXT("buildings"));Surface.Add(MakeShared<FJsonValueObject>(MakeBuilding(Building(Primary,13),TEXT("test-maproom"),11,2,10000,40,60)));Primary->SetArrayField(TEXT("buildings"),Surface);
    }
    FBYMSimulation Start;if(!Load(T,Start,Save))return false;
    if(MR3&&!Request(T,Start,TEXT("mapView"),Obj()))return false;
    FObject P=Obj();P->SetStringField(TEXT("target"),InfernoEnemy);P->SetNumberField(TEXT("acceptedShieldUntil"),0);
    if(!Request(T,Start,TEXT("infernoMapInvade"),P))return false;
    P=Obj();P->SetStringField(TEXT("yard"),InfernoOwner);P->SetStringField(TEXT("type"),Type);P->SetNumberField(TEXT("count"),1);P->SetNumberField(TEXT("acceptedShieldUntil"),0);
    bool Deployed=false;
    for(int32 Cell=0;Cell<100&&!Deployed;++Cell){P->SetNumberField(TEXT("x"),Cell);P->SetNumberField(TEXT("y"),0);Deployed=Do(Start,TEXT("deploy"),P);}
    if(!T.TestTrue(TEXT("Original Inferno Flinger deployment is committed"),Deployed))return false;
    Save=Start.Serialize();const FObject B=Battle(Save),U=Array(B,TEXT("troops"))[0]->AsObject();
    U->SetNumberField(TEXT("x"),X);U->SetNumberField(TEXT("y"),Y);U->SetStringField(TEXT("target"),Target);
    // Keep enemy fire away from movement/strike assertions; source tower itself
    // remains alive and valid for Sabnox's tower multiplier.
    FObject Cooldowns=Obj();Cooldowns->SetNumberField(TEXT("test-blast"),60);B->SetObjectField(TEXT("defenseCooldown"),Cooldowns);
    return Load(T,Result,Save);
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMInfernoSabnoxFlightTest,"BackyardMMO.Inferno.Monsters.SabnoxMagmaFlightCapturedDamageAndReload",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMInfernoSabnoxFlightTest::RunTest(const FString& Parameters)
{
    FSettings Guard;
    for(const FString& Target:{FString(TEXT("inferno-silo-0")),FString(TEXT("test-blast"))})
    {
        const bool Tower=Target==TEXT("test-blast");FBYMSimulation S;
        if(!Prepare(*this,S,TEXT("IC7"),Target,Tower?48.:.5,Tower?42.:12.))return false;
        const double Before=HP(S,Target);Tick(S,.05);
        const FObject Save=S.Serialize();const FArray Shots=Array(Battle(Save),TEXT("labProjectiles"));
        if(!TestEqual(TEXT("Sabnox launches one actual projectile"),Shots.Num(),1))return false;
        TestEqual(TEXT("Launch does not apply distant instant damage"),HP(S,Target),Before);
        const FObject Shot=Shots[0]->AsObject();TestEqual(TEXT("Active original uses Magma"),Str(Shot,TEXT("projectile")),FString(TEXT("magma")));
        TestEqual(TEXT("Only a tower captures doubled source damage"),Num(Shot,TEXT("damage")),Tower?1400.:700.);
        TestEqual(TEXT("Sabnox has no borrowed Lab bounce"),Num(Shot,TEXT("bounces")),0.);
        FBYMSimulation Reload;if(!Load(*this,Reload,Save))return false;
        for(int32 I=0;I<12&&HP(Reload,Target)==Before;++I)Tick(Reload,.05);
        TestTrue(TEXT("Resumed Magma reaches its target"),HP(Reload,Target)<Before);
        TestEqual(TEXT("One actual impact applies exactly the captured source damage"),Before-HP(Reload,Target),Tower?1400.:700.);
        FObject Forged=Clone(Save);Array(Battle(Forged),TEXT("labProjectiles"))[0]->AsObject()->SetNumberField(TEXT("maxSpeed"),1000);
        FBYMSimulation Rejected;FString Error;TestFalse(TEXT("Impossible saved Sabnox speed rejected"),Rejected.Initialize(Forged,Error));
    }
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMInfernoKingModeTest,"BackyardMMO.Inferno.Monsters.KingBurstCapturesPrimaryAccountMapMode",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMInfernoKingModeTest::RunTest(const FString& Parameters)
{
    FSettings Guard;
    for(bool MR3:{false,true})
    {
        FBYMSimulation S;if(!Prepare(*this,S,TEXT("IC8"),TEXT("inferno-silo-0"),6.25,20.,MR3))return false;
        const double Primary=HP(S,TEXT("inferno-silo-0")),Neighbour=HP(S,TEXT("inferno-silo-1"));
        TestEqual(TEXT("Battle captures actual account source mode"),Flag(Battle(S.Serialize()),TEXT("sourceMapRoom3")),MR3);
        Tick(S,.05);TestTrue(TEXT("King Wormzer's normal hit remains active in both modes"),HP(S,TEXT("inferno-silo-0"))<Primary);
        if(MR3)TestEqual(TEXT("MR3 explicitly disables nearby-building burst"),HP(S,TEXT("inferno-silo-1")),Neighbour);
        else TestTrue(TEXT("Pre-entry original burst reaches nearby building anchor"),HP(S,TEXT("inferno-silo-1"))<Neighbour);
        const FObject Save=S.Serialize();FBYMSimulation Reload;if(!Load(*this,Reload,Save))return false;
        const double After=HP(Reload,TEXT("inferno-silo-1"));Tick(Reload,.1);
        TestEqual(TEXT("Reload never replays a completed burst"),HP(Reload,TEXT("inferno-silo-1")),After);
    }
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMInfernoBurrowTest,"BackyardMMO.Inferno.Monsters.ValgosBurrowAndDurablePhase",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMInfernoBurrowTest::RunTest(const FString& Parameters)
{
    FSettings Guard;FBYMSimulation S;if(!Prepare(*this,S,TEXT("IC4"),TEXT("inferno-silo-0"),15.,24.))return false;
    Tick(S,.15);const FObject Save=S.Serialize(),I=Child(Unit(S),TEXT("inferno"));
    TestTrue(TEXT("Moving Valgos is underground"),Flag(I,TEXT("burrowed")));
    TestTrue(TEXT("Original source movement clock advances"),Num(I,TEXT("sourceFrame"))>0);
    FBYMSimulation Reload;if(!Load(*this,Reload,Save))return false;
    TestEqual(TEXT("Burrow state survives a host reload"),Flag(Child(Unit(Reload),TEXT("inferno")),TEXT("burrowed")),true);
    TestEqual(TEXT("Burrow motion phase does not restart at reload"),Num(Child(Unit(Reload),TEXT("inferno")),TEXT("sourceFrame")),Num(I,TEXT("sourceFrame")));
    const double Before=HP(Reload,TEXT("inferno-silo-0"));for(int32 K=0;K<200&&HP(Reload,TEXT("inferno-silo-0"))==Before;++K)Tick(Reload,.05);
    TestTrue(TEXT("Valgos reaches its real target and attacks"),HP(Reload,TEXT("inferno-silo-0"))<Before);
    TestFalse(TEXT("Valgos emerges for the attack"),Flag(Child(Unit(Reload),TEXT("inferno")),TEXT("burrowed")));
    FObject Bad=Clone(Save);Child(Array(Battle(Bad),TEXT("troops"))[0]->AsObject(),TEXT("inferno"))->SetNumberField(TEXT("jumpRemaining"),.4);
    FBYMSimulation Rejected;FString Error;TestFalse(TEXT("A saved Valgos cannot forge Malphus jumping"),Rejected.Initialize(Bad,Error));
    if(!TestFalse(TEXT("Burrow save has an actual target waypoint"),Str(I,TEXT("waypointTarget")).IsEmpty()))return false;
    for(const TCHAR* Coordinate:{TEXT("waypointX"),TEXT("waypointY")})
    {
        Bad=Clone(Save);Child(Array(Battle(Bad),TEXT("troops"))[0]->AsObject(),TEXT("inferno"))->RemoveField(Coordinate);
        FBYMSimulation Missing;TestFalse(TEXT("Missing active waypoint coordinate cannot default to zero"),Missing.Initialize(Bad,Error));
        Bad=Clone(Save);Child(Array(Battle(Bad),TEXT("troops"))[0]->AsObject(),TEXT("inferno"))->SetStringField(Coordinate,TEXT("not-a-coordinate"));
        FBYMSimulation WrongType;TestFalse(TEXT("Active waypoint requires a numeric coordinate"),WrongType.Initialize(Bad,Error));
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMInfernoBurrowSidesTest,"BackyardMMO.Inferno.Monsters.BurrowArrivalAllFourSidesAndStaleWaypoint",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMInfernoBurrowSidesTest::RunTest(const FString& Parameters)
{
    FSettings Guard;const FString Target(TEXT("inferno-silo-0"));
    for(const FString& Type:{FString(TEXT("IC4")),FString(TEXT("IC8"))})for(int32 Side=0;Side<4;++Side)
    {
        FBYMSimulation Prepared;if(!Prepare(*this,Prepared,Type,Target,15.,24.))return false;
        FObject Save=Prepared.Serialize(),U=Array(Battle(Save),TEXT("troops"))[0]->AsObject();
        // Force each source random-side branch with the platform's real hash;
        // do not depend on GUID order or the portable FString hash matching UE.
        FString Id;uint32 Seed=0;bool Found=false;
        for(int32 Candidate=0;Candidate<4096&&!Found;++Candidate)
        {
            Id=FString::Printf(TEXT("burrow-%s-%d-%d"),*Type,Side,Candidate);
            Seed=GetTypeHash(Id+Target+TEXT("0"));Found=static_cast<int32>(Seed%4)==Side;
        }
        if(!TestTrue(TEXT("Fixture selects the requested source approach side"),Found))return false;
        U->SetStringField(TEXT("id"),Id);FBYMSimulation S;if(!Load(*this,S,Save))return false;
        const double Before=HP(S,Target);Tick(S,.05);
        TestEqual(TEXT("A matching waypoint still cannot hit from outside ten pixels"),HP(S,Target),Before);
        const FObject Phase=Child(Unit(S),TEXT("inferno"));
        const double Fraction=static_cast<double>((Seed>>4)&65535)/65536.;
        // Pod collisionFootprints are 80px square (four source cells),
        // independently of its 120px artwork/build-menu nominal size.
        const double ExpectedX=Side==0?2.+Fraction*4.:(Side==1?6.:(Side==2?6.-Fraction*2.:1.));
        const double ExpectedY=Side<=1?24.:(Side==2?19.:24.-Fraction*2.);
        TestEqual(TEXT("Host selects the original side's X coordinate"),Num(Phase,TEXT("waypointX")),ExpectedX);
        TestEqual(TEXT("Host selects the original side's Y coordinate"),Num(Phase,TEXT("waypointY")),ExpectedY);
        TestTrue(TEXT("Travel to every selected side actually burrows"),Flag(Phase,TEXT("burrowed")));
        FBYMSimulation Reloaded;if(!Load(*this,Reloaded,S.Serialize()))return false;
        for(int32 K=0;K<200&&HP(Reloaded,Target)==Before;++K)Tick(Reloaded,.05);
        TestTrue(TEXT("Every saved source side reaches and damages the selected building"),HP(Reloaded,Target)<Before);
        TestFalse(TEXT("Arrival emerges to attack on every side"),Flag(Child(Unit(Reloaded),TEXT("inferno")),TEXT("burrowed")));
    }
    for(const FString& Stale:{FString(),FString(TEXT("inferno-silo-1"))})
    {
        FBYMSimulation Prepared;if(!Prepare(*this,Prepared,TEXT("IC4"),Target,15.,24.))return false;
        FObject Save=Prepared.Serialize(),U=Array(Battle(Save),TEXT("troops"))[0]->AsObject(),Phase=Child(U,TEXT("inferno"));
        const double X=Stale.IsEmpty()?15.:14.;U->SetNumberField(TEXT("x"),X);
        Phase->SetStringField(TEXT("waypointTarget"),Stale);Phase->SetNumberField(TEXT("waypointX"),X);Phase->SetNumberField(TEXT("waypointY"),24.);
        FBYMSimulation S;if(!Load(*this,S,Save))return false;const double Before=HP(S,Target);Tick(S,.05);
        TestEqual(TEXT("An empty or previous target's waypoint cannot grant a remote hit"),HP(S,Target),Before);
        TestEqual(TEXT("A stale waypoint is replaced by the actual current building"),Str(Child(Unit(S),TEXT("inferno")),TEXT("waypointTarget")),Target);
    }
    FBYMSimulation Prepared;if(!Prepare(*this,Prepared,TEXT("IC4"),Target,15.,24.))return false;
    FObject Forged=Prepared.Serialize(),U=Array(Battle(Forged),TEXT("troops"))[0]->AsObject(),Phase=Child(U,TEXT("inferno"));
    Phase->SetStringField(TEXT("waypointTarget"),Target);Phase->SetNumberField(TEXT("waypointX"),15.);Phase->SetNumberField(TEXT("waypointY"),24.);
    FBYMSimulation Rejected;FString Error;
    TestFalse(TEXT("Saved matching waypoint cannot be forged at a remote troop position"),Rejected.Initialize(Forged,Error));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMInfernoMalphusJumpTest,"BackyardMMO.Inferno.Monsters.MalphusCrossesLivingWallAndResumesJump",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMInfernoMalphusJumpTest::RunTest(const FString& Parameters)
{
    FSettings Guard;FBYMSimulation S;if(!Prepare(*this,S,TEXT("IC3"),TEXT("inferno-silo-0"),9.5,22.5))return false;
    const double WallHP=HP(S,TEXT("test-wall"));bool Jumping=false;
    for(int32 I=0;I<30;++I){Tick(S,.05);if(Num(Child(Unit(S),TEXT("inferno")),TEXT("jumpRemaining"))>0){Jumping=true;break;}}
    if(!TestTrue(TEXT("Malphus begins the original living-wall hop"),Jumping))return false;
    const FObject Save=S.Serialize();const double Jump=Num(Child(Unit(S),TEXT("inferno")),TEXT("jumpRemaining"));
    FBYMSimulation Reload;if(!Load(*this,Reload,Save))return false;
    TestEqual(TEXT("Mid-jump source time is preserved"),Num(Child(Unit(Reload),TEXT("inferno")),TEXT("jumpRemaining")),Jump);
    Tick(Reload,.5);TestTrue(TEXT("Malphus physically crosses the wall footprint"),Num(Unit(Reload),TEXT("x"))<8.);
    TestEqual(TEXT("Crossing does not damage or remove the wall"),HP(Reload,TEXT("test-wall")),WallHP);
    TestFalse(TEXT("Wall jumping never grants underground invisibility"),Flag(Child(Unit(Reload),TEXT("inferno")),TEXT("burrowed")));return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMInfernoBalthazarTargetTest,"BackyardMMO.Inferno.Monsters.BalthazarFlyingMotionStillAcceptsGroundDefense",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMInfernoBalthazarTargetTest::RunTest(const FString& Parameters)
{
    FSettings Guard;Guard.S->MonsterMovementMultiplier=.01f;FBYMSimulation S;if(!Prepare(*this,S,TEXT("IC5"),TEXT("test-blast"),41.,40.))return false;
    const double Before=Num(Unit(S),TEXT("hp"));bool Captured=false;
    for(int32 I=0;I<40;++I)
    {
        Tick(S,.05);const FArray Shots=Array(Child(Battle(S.Serialize()),TEXT("infernoTowerState")),TEXT("projectiles"));
        for(const auto& V:Shots)if(Num(V->AsObject(),TEXT("type"))==130)Captured=true;
        if(Captured&&Num(Unit(S),TEXT("hp"))<Before)break;
    }
    TestTrue(TEXT("Ground-only Blast Tower can acquire Balthazar's dual-layer flags"),Captured);
    TestTrue(TEXT("Its real projectile damages flying Balthazar"),Num(Unit(S),TEXT("hp"))<Before);
    const FObject I=Child(Unit(S),TEXT("inferno"));
    TestTrue(TEXT("Balthazar retains original low physical flight altitude"),Num(I,TEXT("sourceAltitudePixels"))>=35.&&Num(I,TEXT("sourceAltitudePixels"))<=45.);
    FBYMSimulation Reload;if(!Load(*this,Reload,S.Serialize()))return false;
    TestEqual(TEXT("Physical flight altitude does not jump on reload"),Num(Child(Unit(Reload),TEXT("inferno")),TEXT("sourceAltitudePixels")),Num(I,TEXT("sourceAltitudePixels")));return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMInfernoCompoundAttackTest,"BackyardMMO.Inferno.Monsters.CompoundDefendersUseHunterBiteAndRealMagma",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMInfernoCompoundAttackTest::RunTest(const FString& Parameters)
{
    FSettings Guard;
    for(const FString& DefenderType:{FString(TEXT("IC5")),FString(TEXT("IC7"))})
    {
        FBYMSimulation S;if(!Prepare(*this,S,TEXT("IC6"),TEXT("test-compound"),DefenderType==TEXT("IC5")?59.:50.5,24.,false,DefenderType))return false;
        FObject Paused=S.Serialize();Array(Battle(Paused),TEXT("troops"))[0]->AsObject()->SetNumberField(TEXT("attackCooldown"),60.);
        FBYMSimulation Active;if(!Load(*this,Active,Paused))return false;
        const double Before=Num(Unit(Active),TEXT("hp"));bool Shot=false;FObject ShotSave;
        for(int32 I=0;I<100&&Num(Unit(Active),TEXT("hp"))==Before;++I)
        {
            Tick(Active,.05);
            if(DefenderType==TEXT("IC7")&&!Array(Battle(Active.Serialize()),TEXT("labProjectiles")).IsEmpty())
            {Shot=true;ShotSave=Active.Serialize();break;}
        }
        if(DefenderType==TEXT("IC5"))TestEqual(TEXT("Dispatched Balthazar applies exact triple source bite"),Before-Num(Unit(Active),TEXT("hp")),1800.);
        else
        {
            if(!TestTrue(TEXT("Dispatched Sabnox creates a real pending missile"),Shot))return false;
            TestEqual(TEXT("Defensive launch does not prepay damage"),Num(Unit(Active),TEXT("hp")),Before);
            FBYMSimulation Reload;if(!Load(*this,Reload,ShotSave))return false;
            for(int32 I=0;I<20&&Num(Unit(Reload),TEXT("hp"))==Before;++I)Tick(Reload,.05);
            TestEqual(TEXT("Reloaded defensive Sabnox impact applies normal creature damage"),Before-Num(Unit(Reload),TEXT("hp")),700.);
        }
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMInfernoCollectorPreferenceTest,"BackyardMMO.Inferno.Monsters.ResourceHuntersLeaveDepletedCollectorAcrossReload",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMInfernoCollectorPreferenceTest::RunTest(const FString& Parameters)
{
    FSettings Guard;FBYMSimulation S;if(!Prepare(*this,S,TEXT("IC6"),TEXT("test-collector"),29.5,62.))return false;
    Tick(S,.05);const FObject Save=S.Serialize();
    TestEqual(TEXT("One Grokus strike applies its source damage"),HP(S,TEXT("test-collector")),100.);
    TestEqual(TEXT("Resource strike empties this small collector"),Num(Named(SavedInferno(Save,Other),TEXT("test-collector")),TEXT("stored")),0.);
    TestEqual(TEXT("The exhausted collector is recorded once"),Array(Battle(Save),TEXT("infernoLootExhausted")).Num(),1);
    FBYMSimulation Reload;if(!Load(*this,Reload,Save))return false;Tick(Reload,1.2);
    TestEqual(TEXT("Grokus leaves a looted collector alive instead of wasting its next attack"),HP(Reload,TEXT("test-collector")),100.);
    TestTrue(TEXT("Grokus selects another original resource target"),Str(Unit(Reload),TEXT("target"))!=TEXT("test-collector"));return true;
}
}
#endif
