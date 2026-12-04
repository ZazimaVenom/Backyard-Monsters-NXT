#pragma once
#include "BYMLabCombatFixture.h"

namespace BYMTrapTests
{
using BYMLabCombatTests::FObject;
using BYMLabCombatTests::FArray;
using BYMLabCombatTests::Owner;
using BYMLabCombatTests::Other;
using BYMLabCombatTests::Obj;
using BYMLabCombatTests::Decode;
using BYMLabCombatTests::Encode;
using BYMLabCombatTests::Clone;
using BYMLabCombatTests::Child;
using BYMLabCombatTests::Array;
using BYMLabCombatTests::Number;
using BYMLabCombatTests::String;
using BYMLabCombatTests::Flag;
using BYMLabCombatTests::Accepted;
using BYMLabCombatTests::Find;
using BYMLabCombatTests::First;
using BYMLabCombatTests::Yard;
using BYMLabCombatTests::SavedBattle;
using BYMLabCombatTests::Snapshot;
using BYMLabCombatTests::Battle;
using BYMLabCombatTests::Troop;
using BYMLabCombatTests::Defender;
using BYMLabCombatTests::Events;
using BYMLabCombatTests::Load;
using BYMLabCombatTests::Rejected;
using BYMLabCombatTests::Building;
using BYMLabCombatTests::SetPower;
inline const FString Hidden(TEXT("secret-trap-identity"));
struct FSettingsGuard : BYMLabCombatTests::FSettingsGuard
{
    const int32 Percent=S->BeginnerRivalPercent,Floor=S->ResourceStorageFloor,Start=S->StartingResources,Limit=S->MaxBuildingsPerYard,Budget=S->BotActionsPerTick;
    const float Construction=S->ConstructionTimeMultiplier,Decision=S->BotDecisionSeconds,SimulationStep=S->SimulationStepSeconds;
    FSettingsGuard(){S->BeginnerRivalPercent=0;S->ResourceStorageFloor=2000000;S->StartingResources=2000000;S->MaxBuildingsPerYard=150;S->ConstructionTimeMultiplier=1;S->MonsterMovementMultiplier=.01f;S->CombatSimulationStepSeconds=.05f;S->BotActionsPerTick=100;S->BotDecisionSeconds=86400;S->SimulationStepSeconds=1;}
    ~FSettingsGuard(){S->BeginnerRivalPercent=Percent;S->ResourceStorageFloor=Floor;S->StartingResources=Start;S->MaxBuildingsPerYard=Limit;S->ConstructionTimeMultiplier=Construction;S->BotDecisionSeconds=Decision;S->SimulationStepSeconds=SimulationStep;S->BotActionsPerTick=Budget;}
};
inline FObject OwnSnapshot(const FBYMSimulation& S,const FString& Id=Owner){return Decode(S.Snapshot(Id,Id));}
inline FObject Own(const FBYMSimulation& S,const FString& Id=Owner){return Child(OwnSnapshot(S,Id),TEXT("yard"));}
inline FObject TypeBuilding(const FObject& Y,int32 Type)
{for(const auto& V:Array(Y,TEXT("buildings")))if(Number(V->AsObject(),TEXT("type"))==Type)return V->AsObject();return nullptr;}
inline int32 CountType(const FObject& Y,int32 Type)
{int32 Count=0;for(const auto& V:Array(Y,TEXT("buildings")))if(Number(V->AsObject(),TEXT("type"))==Type)++Count;return Count;}
inline FString BuildingRequest(const FString& Id){return FString::Printf(TEXT("{\"building\":\"%s\"}"),*Id);}
inline FString BuildRequest(int32 Type,int32 X,int32 Y){return FString::Printf(TEXT("{\"type\":%d,\"x\":%d,\"y\":%d}"),Type,X,Y);}
inline void SetTown(const FObject& Y,int32 Level)
{const auto Town=TypeBuilding(Y,14);Town->SetNumberField(TEXT("level"),Level);Town->SetNumberField(TEXT("targetLevel"),Level);Town->SetNumberField(TEXT("hp"),4000);}
inline FObject Homes(FAutomationTestBase& T,int32 TownLevel=4)
{
    FBYMSimulation Seed;if(!Load(T,Seed,nullptr))return nullptr;FString E;
    if(!Seed.AddPlayer(Owner,Owner,E)||!Seed.AddPlayer(Other,Other,E)){T.AddError(E);return nullptr;}
    FObject Save=Seed.Serialize();
    for(const FString& Id:{Owner,Other}){const auto Y=Yard(Save,Id);SetTown(Y,TownLevel);Child(Y,TEXT("economy"))->SetArrayField(TEXT("mushrooms"),FArray());}
    return Save;
}
inline void Elapse(FBYMSimulation& S,double Seconds)
{
    double Now=Number(OwnSnapshot(S),TEXT("now"));
    // Reload anchors the live clock to wall time; this fixture may already have
    // advanced saved economy into the future. Finish after that saved frontier.
    for(const auto& V:Array(S.Serialize(),TEXT("yards")))Now=FMath::Max(Now,Number(V->AsObject(),TEXT("lastEconomy")));
    S.Tick(Now+Seconds,1.f);
}
inline bool FinishBuild(FAutomationTestBase& T,FBYMSimulation& S,int32 Type,int32 X,int32 Y)
{
    const FString Result=S.Execute(Owner,TEXT("build"),BuildRequest(Type,X,Y));
    if(!T.TestTrue(TEXT("Real host accepts paid trap construction: ")+Result,Accepted(Result)))return false;
    Elapse(S,120);return true;
}
inline FObject CombatBase(FAutomationTestBase& T,int32 TrapType=24)
{
    FArray Buildings;
    Buildings.Add(MakeShared<FJsonValueObject>(Building(Hidden,TrapType,40,40,10)));
    Buildings.Add(MakeShared<FJsonValueObject>(Building(TEXT("primary"),17,60,60,1000)));
    Buildings.Add(MakeShared<FJsonValueObject>(Building(TEXT("town"),14,80,80,4000)));
    Buildings.Add(MakeShared<FJsonValueObject>(Building(TEXT("remote-a"),1,4,80,500)));
    Buildings.Add(MakeShared<FJsonValueObject>(Building(TEXT("remote-b"),2,15,80,500)));
    FObject Save=BYMLabCombatTests::Base(T,TEXT("C12"),0,Buildings);if(!Save)return nullptr;
    const auto Home=Yard(Save,Owner);
    for(const TCHAR* Type:{TEXT("C1"),TEXT("C9"),TEXT("C10"),TEXT("C11"),TEXT("C12"),TEXT("C13"),TEXT("C14"),TEXT("C15")})
    {Child(Home,TEXT("army"))->SetNumberField(Type,10);Child(Home,TEXT("monsterLevels"))->SetNumberField(Type,4);}
    return Save;
}
inline bool DeployType(FAutomationTestBase& T,FBYMSimulation& S,const TCHAR* Type,int32 Count=1)
{return T.TestTrue(TEXT("Monster deploys through original host payment and army limits"),Accepted(S.Execute(Owner,TEXT("deploy"),FString::Printf(TEXT("{\"type\":\"%s\",\"count\":%d,\"x\":124,\"y\":23}"),Type,Count))));}
inline bool Begin(FAutomationTestBase& T,FBYMSimulation& S,const FObject& Save)
{return Save&&Load(T,S,Save)&&T.TestTrue(TEXT("Trap fixture starts an ordinary invasion"),Accepted(S.Execute(Owner,TEXT("invade"),TEXT("{\"target\":\"lab-defender\"}"))));}
inline void Position(const FObject& Unit,double X,double Y)
{Unit->SetNumberField(TEXT("x"),X);Unit->SetNumberField(TEXT("y"),Y);Unit->SetStringField(TEXT("target"),String(Unit,TEXT("type"))==TEXT("C15")?TEXT(""):TEXT("primary"));Unit->SetNumberField(TEXT("attackCooldown"),60);}
inline void Clock(const FObject& Save,int32 ScanTicks=0,bool Triggered=false,double Accumulator=0.)
{
    FObject State=Obj();State->SetNumberField(TEXT("version"),1);State->SetNumberField(TEXT("accumulator"),Accumulator);
    FObject Entry=Obj();Entry->SetStringField(TEXT("building"),Hidden);Entry->SetNumberField(TEXT("scanTicks"),ScanTicks);Entry->SetBoolField(TEXT("triggered"),Triggered);
    FArray States;States.Add(MakeShared<FJsonValueObject>(Entry));State->SetArrayField(TEXT("states"),States);SavedBattle(Save)->SetObjectField(TEXT("trapState"),State);
}
inline FObject ClockEntry(const FObject& Save){return First(Array(Child(SavedBattle(Save),TEXT("trapState")),TEXT("states")));}
inline void SmallStep(FBYMSimulation& S,double Seconds=.05)
{const double Now=Number(Snapshot(S),TEXT("now"));S.Tick(Now+Seconds,static_cast<float>(Seconds));}
inline bool HasHidden(const FBYMSimulation& S){return Find(Array(Yard(S.Serialize(),Other),TEXT("buildings")),Hidden).IsValid();}
inline double UnitHP(const FBYMSimulation& S,const FString& Id){return Number(Find(Array(Battle(S),TEXT("troops")),Id),TEXT("hp"));}
inline FObject ArmedFixture(FAutomationTestBase& T,int32 TrapType=24,const TCHAR* Species=TEXT("C10"),int32 Count=1)
{
    FBYMSimulation S;if(!Begin(T,S,CombatBase(T,TrapType))||!DeployType(T,S,Species,Count))return nullptr;
    FObject Save=S.Serialize();for(const auto& V:Array(SavedBattle(Save),TEXT("troops")))Position(V->AsObject(),40,40);
    Clock(Save);return Save;
}
}
