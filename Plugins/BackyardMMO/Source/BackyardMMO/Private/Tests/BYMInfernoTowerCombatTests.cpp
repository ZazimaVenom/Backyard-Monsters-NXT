#include "BYMSimulation.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "BYMChaosTestFixture.h"
namespace BYMInfernoTowerTests
{
using namespace BYMChaosTests;
struct FTowerSettings
{
    FSettingsGuard Base;
    UBYMSettings* S=GetMutableDefault<UBYMSettings>();
    const float Movement=S->MonsterMovementMultiplier,Damage=S->CombatDamageMultiplier;
    FTowerSettings(){S->MonsterMovementMultiplier=.01f;S->CombatDamageMultiplier=1.;}
    ~FTowerSettings(){S->MonsterMovementMultiplier=Movement;S->CombatDamageMultiplier=Damage;}
};
FObject BattleSave(const FObject& Save){const FArray A=Array(Save,TEXT("battles"));return A.IsEmpty()?FObject():A[0]->AsObject();}
FObject CampSave(const FObject& Save){const FArray A=Array(Child(Save,TEXT("inferno")),TEXT("sites"));return A.IsEmpty()?FObject():A[0]->AsObject();}
FObject BattleView(const FBYMSimulation& S,const FString& Site){return Child(Snapshot(S,Owner,Site),TEXT("battle"));}
FObject State(const FBYMSimulation& S){return Child(BattleSave(S.Serialize()),TEXT("infernoTowerState"));}
FObject Unit(const FBYMSimulation& S){const FArray A=Array(BattleSave(S.Serialize()),TEXT("troops"));return A.IsEmpty()?FObject():A[0]->AsObject();}
// C10 now correctly takes original Inferno venom. Remove only that precisely
// tracked source-clock damage when isolating a tower's impact timing.
double TowerOnlyHP(const FBYMSimulation& S)
{const FObject T=Unit(S);return Num(T,TEXT("hp"))+10.*(static_cast<int32>(Num(Child(T,TEXT("inferno")),TEXT("sourceFrame")))/60);}
void Tick(FBYMSimulation& S,double Seconds)
{double Now=Num(Snapshot(S),TEXT("now"));for(int32 I=0;I<FMath::CeilToInt(Seconds*20.-1e-8);++I){Now+=.05;S.Tick(Now,.05f);}}
FObject CampBuilding(const FObject& Save,const FString& Id)
{for(const auto& V:Array(CampSave(Save),TEXT("buildings")))if(Str(V->AsObject(),TEXT("id"))==Id)return V->AsObject();return nullptr;}
// A real authored stage-six invasion supplies identity, army debit, geometry
// and source stats. Test setup only isolates a surviving original tower and
// places its committed troop in range in the host save before resuming play.
bool Prepare(FAutomationTestBase& T,FBYMSimulation& S,int32 Type,FString& Site,FString& Tower)
{
    FObject Save=Fixture(T);if(!Save)return false;
    Child(SavedYard(Save),TEXT("infernoProgress"))->SetNumberField(TEXT("descentCompleted"),5);
    Child(Save,TEXT("inferno"))->SetArrayField(TEXT("yards"),FArray());
    Child(SavedYard(Save),TEXT("monsterLevels"))->SetNumberField(TEXT("C10"),1);
    Child(SavedYard(Save),TEXT("army"))->SetNumberField(TEXT("C10"),2);
    // No manufactured Chaos stock is needed for an Inferno defense test.
    FBYMSimulation Start;if(!Load(T,Start,Save))return false;
    FObject P=Obj();P->SetNumberField(TEXT("stage"),6);
    const FObject Response=Decode(Start.Execute(Owner,TEXT("infernoInvade"),Encode(P)));
    if(!T.TestTrue(TEXT("Actual sequential Descent invasion starts"),Flag(Response,TEXT("ok")))){T.AddError(Str(Response,TEXT("error")));return false;}
    Site=Str(Response,TEXT("view"));if(Site.IsEmpty())Site=Str(BattleSave(Start.Serialize()),TEXT("defender"));
    FObject Yard=Child(Snapshot(Start,Owner,Site),TEXT("yard")),Source;
    for(const auto& V:Array(Yard,TEXT("buildings")))if(Num(V->AsObject(),TEXT("type"))==Type){Source=V->AsObject();break;}
    if(!T.TestTrue(TEXT("Authored camp contains selected original tower"),Source.IsValid()))return false;Tower=Str(Source,TEXT("id"));
    bool Deployed=false;
    const int32 MinX=static_cast<int32>(Num(Yard,TEXT("minX"))),MinY=static_cast<int32>(Num(Yard,TEXT("minY")));
    for(int32 X=MinX;X<MinX+100&&!Deployed;++X)
    {
        P=Obj();P->SetStringField(TEXT("type"),TEXT("C10"));P->SetNumberField(TEXT("count"),1);P->SetNumberField(TEXT("x"),X);P->SetNumberField(TEXT("y"),MinY);
        Deployed=Do(Start,TEXT("deploy"),P);
    }
    if(!T.TestTrue(TEXT("Real Flinger deployment commits source troop"),Deployed))return false;
    Save=Start.Serialize();FObject Camp=CampSave(Save);Camp->SetObjectField(TEXT("army"),Obj());
    FString Hall;for(const auto& V:Array(Yard,TEXT("buildings")))if(Num(V->AsObject(),TEXT("type"))==14){Hall=Str(V->AsObject(),TEXT("id"));break;}
    for(const auto& V:Array(Camp,TEXT("buildings")))if(Str(V->AsObject(),TEXT("id"))!=Tower&&Str(V->AsObject(),TEXT("id"))!=Hall)V->AsObject()->SetNumberField(TEXT("hp"),0);
    const FObject B=BattleSave(Save),T0=Array(B,TEXT("troops"))[0]->AsObject();
    T0->SetNumberField(TEXT("x"),Num(Source,TEXT("x"))+4.75);T0->SetNumberField(TEXT("y"),Num(Source,TEXT("y"))+1.75);
    T0->SetStringField(TEXT("target"),Tower);T0->SetNumberField(TEXT("attackCooldown"),60.);
    B->SetArrayField(TEXT("defenders"),FArray());return Load(T,S,Save);
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMInfernoQuakeClockTest,"BackyardMMO.Inferno.Combat.QuakeWindupReloadAndHealthIndependentDamage",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMInfernoQuakeClockTest::RunTest(const FString& Parameters)
{
    FTowerSettings Guard;FBYMSimulation Full;FString Site,Tower;if(!Prepare(*this,Full,129,Site,Tower))return false;
    const double Before=TowerOnlyHP(Full);Tick(Full,1.);
    TestEqual(TEXT("Quake does not deal damage at windup start"),TowerOnlyHP(Full),Before);
    TestEqual(TEXT("Surface troop pays one exact source Inferno venom pulse during first second"),Num(Unit(Full),TEXT("hp")),Before-10.);
    const FArray Towers=Array(State(Full),TEXT("towers"));if(!TestEqual(TEXT("Only isolated Quake owns active clock"),Towers.Num(),1))return false;
    TestTrue(TEXT("Original animation is in delayed windup"),Flag(Towers[0]->AsObject(),TEXT("windup")));
    const FObject Save=Full.Serialize();FObject Damaged=Clone(Save);FObject Building=CampBuilding(Damaged,Tower);Building->SetNumberField(TEXT("hp"),Num(Building,TEXT("hp"))*.5);
    FBYMSimulation Reload,Half;if(!Load(*this,Reload,Save)||!Load(*this,Half,Damaged))return false;
    Tick(Reload,1.8);Tick(Half,1.8);TestEqual(TEXT("Source slow first28 frames have not yet hit"),TowerOnlyHP(Reload),Before);
    Tick(Reload,.5);Tick(Half,.5);const double After=TowerOnlyHP(Reload);
    TestTrue(TEXT("Delayed source Quake applies real damage"),After<Before);
    TestEqual(TEXT("Quake intentionally has no damaged-tower health factor"),TowerOnlyHP(Half),After);
    FObject Invalid=Clone(Save);Array(Child(BattleSave(Invalid),TEXT("infernoTowerState")),TEXT("towers"))[0]->AsObject()->SetNumberField(TEXT("animationFrame"),34);
    FBYMSimulation Rejected;FString Error;TestFalse(TEXT("Impossible saved windup frame rejected"),Rejected.Initialize(Invalid,Error));
    const FObject Completed=Reload.Serialize();FBYMSimulation Again;if(!Load(*this,Again,Completed))return false;Tick(Again,.2);
    TestEqual(TEXT("Reload does not replay completed quake impact"),TowerOnlyHP(Again),After);return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMInfernoProjectileClockTest,"BackyardMMO.Inferno.Combat.CannonMagmaFlightDamageAndReload",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMInfernoProjectileClockTest::RunTest(const FString& Parameters)
{
    FTowerSettings Guard;
    for(int32 Type:{130,132})
    {
        FBYMSimulation S;FString Site,Tower;if(!Prepare(*this,S,Type,Site,Tower))return false;
        const double Before=TowerOnlyHP(S);bool Flying=false;
        for(int32 I=0;I<80;++I){Tick(S,.05);if(!Array(State(S),TEXT("projectiles")).IsEmpty()){Flying=true;break;}}
        if(!TestTrue(TEXT("Original tower launches a real in-flight projectile"),Flying))return false;
        TestEqual(TEXT("Launch does not apply remote instant damage"),TowerOnlyHP(S),Before);
        const FObject Save=S.Serialize();const FObject Shot=Array(Child(BattleSave(Save),TEXT("infernoTowerState")),TEXT("projectiles"))[0]->AsObject();
        TestEqual(TEXT("Projectile retains its source tower type"),Num(Shot,TEXT("type")),static_cast<double>(Type));
        TestTrue(TEXT("Captured launch damage is positive"),Num(Shot,TEXT("damage"))>0);
        FBYMSimulation Reload;if(!Load(*this,Reload,Save))return false;
        TestEqual(TEXT("Reload preserves captured damage without prepaying hit"),TowerOnlyHP(Reload),Before);
        for(int32 I=0;I<60&&TowerOnlyHP(Reload)==Before;++I)Tick(Reload,.05);
        TestTrue(TEXT("Resumed source projectile reaches its victim"),TowerOnlyHP(Reload)<Before);
        FObject Invalid=Clone(Save);Array(Child(BattleSave(Invalid),TEXT("infernoTowerState")),TEXT("projectiles"))[0]->AsObject()->SetNumberField(TEXT("speed"),1000000);
        FBYMSimulation Rejected;FString Error;TestFalse(TEXT("Forged projectile speed rejected"),Rejected.Initialize(Invalid,Error));
    }
    return true;
}
}
#endif
