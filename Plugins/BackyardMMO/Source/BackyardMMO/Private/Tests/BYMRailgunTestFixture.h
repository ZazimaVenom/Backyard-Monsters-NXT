#pragma once
#include "BYMLabCombatFixture.h"

namespace BYMRailgunTests
{
using namespace BYMLabCombatTests;
inline const FString Gun(TEXT("original-railgun"));
struct FSettingsGuard : BYMLabCombatTests::FSettingsGuard
{
    const int32 Percent=S->BeginnerRivalPercent,Floor=S->ResourceStorageFloor,Starting=S->StartingResources,Budget=S->BotActionsPerTick;
    const float Construction=S->ConstructionTimeMultiplier,Decision=S->BotDecisionSeconds,SimulationStep=S->SimulationStepSeconds;
    FSettingsGuard(){S->BeginnerRivalPercent=0;S->ResourceStorageFloor=500000000;S->StartingResources=500000000;S->ConstructionTimeMultiplier=.01f;S->MonsterMovementMultiplier=.01f;S->CombatSimulationStepSeconds=.05f;S->BotActionsPerTick=100;S->BotDecisionSeconds=86400;S->SimulationStepSeconds=1;}
    ~FSettingsGuard(){S->BeginnerRivalPercent=Percent;S->ResourceStorageFloor=Floor;S->StartingResources=Starting;S->ConstructionTimeMultiplier=Construction;S->BotDecisionSeconds=Decision;S->SimulationStepSeconds=SimulationStep;S->BotActionsPerTick=Budget;}
};
inline FObject OwnSnapshot(const FBYMSimulation& S,const FString& Id=Owner){return Decode(S.Snapshot(Id,Id));}
inline FObject Own(const FBYMSimulation& S,const FString& Id=Owner){return Child(OwnSnapshot(S,Id),TEXT("yard"));}
inline FObject TypeBuilding(const FObject& Y,int32 Type)
{for(const auto& V:Array(Y,TEXT("buildings")))if(Number(V->AsObject(),TEXT("type"))==Type)return V->AsObject();return nullptr;}
inline int32 CountType(const FObject& Y,int32 Type)
{int32 N=0;for(const auto& V:Array(Y,TEXT("buildings")))if(Number(V->AsObject(),TEXT("type"))==Type)++N;return N;}
inline FString Request(const FString& Id){return FString::Printf(TEXT("{\"building\":\"%s\"}"),*Id);}
inline FString BuildRequest(int32 X,int32 Y){return FString::Printf(TEXT("{\"type\":118,\"x\":%d,\"y\":%d}"),X,Y);}
inline void SetTown(const FObject& Y,int32 Level)
{const auto Town=TypeBuilding(Y,14);Town->SetNumberField(TEXT("level"),Level);Town->SetNumberField(TEXT("targetLevel"),Level);Town->SetNumberField(TEXT("hp"),4000);}
inline FObject Homes(FAutomationTestBase& T,int32 Level=5)
{
    FBYMSimulation Seed;if(!Load(T,Seed,nullptr))return nullptr;FString E;
    if(!Seed.AddPlayer(Owner,Owner,E)||!Seed.AddPlayer(Other,Other,E)){T.AddError(E);return nullptr;}
    const auto Save=Seed.Serialize();for(const FString& Id:{Owner,Other}){SetTown(Yard(Save,Id),Level);Child(Yard(Save,Id),TEXT("economy"))->SetArrayField(TEXT("mushrooms"),FArray());}return Save;
}
inline double Wallet(const FBYMSimulation& S,const TCHAR* Resource,const FString& Id=Owner){return Number(Child(Own(S,Id),TEXT("resources")),Resource);}
inline void Elapse(FBYMSimulation& S,double Seconds)
{
    double Now=Number(OwnSnapshot(S),TEXT("now"));for(const auto& V:Array(S.Serialize(),TEXT("yards")))Now=FMath::Max(Now,Number(V->AsObject(),TEXT("lastEconomy")));
    S.Tick(Now+Seconds,1.f);
}
inline void SmallStep(FBYMSimulation& S,int32 Count=1)
{double Now=Number(Snapshot(S),TEXT("now"));for(int32 I=0;I<Count;++I){Now+=.05;S.Tick(Now,.05f);}}
inline FArray EnemyBuildings(double Health=17640,int32 Level=1)
{
    FArray Bs;Bs.Add(MakeShared<FJsonValueObject>(Building(Gun,118,40,40,Health,Level)));
    Bs.Add(MakeShared<FJsonValueObject>(Building(TEXT("primary"),17,60,60,1000)));
    Bs.Add(MakeShared<FJsonValueObject>(Building(TEXT("town"),14,80,80,4000)));
    Bs.Add(MakeShared<FJsonValueObject>(Building(TEXT("remote-a"),1,4,80,500)));
    Bs.Add(MakeShared<FJsonValueObject>(Building(TEXT("remote-b"),2,15,80,500)));return Bs;
}
inline FObject CombatBase(FAutomationTestBase& T,double Health=17640,int32 Level=1)
{
    auto Save=BYMLabCombatTests::Base(T,TEXT("C12"),0,EnemyBuildings(Health,Level));if(!Save)return nullptr;
    for(const TCHAR* Type:{TEXT("C1"),TEXT("C3"),TEXT("C9"),TEXT("C10"),TEXT("C12"),TEXT("C13"),TEXT("C14")})
    {Child(Yard(Save,Owner),TEXT("army"))->SetNumberField(Type,10);Child(Yard(Save,Owner),TEXT("monsterLevels"))->SetNumberField(Type,4);}
    return Save;
}
inline bool Begin(FAutomationTestBase& T,FBYMSimulation& S,const FObject& Save)
{return Save&&Load(T,S,Save)&&T.TestTrue(TEXT("Railgun fixture begins a real invasion"),Accepted(S.Execute(Owner,TEXT("invade"),TEXT("{\"target\":\"lab-defender\"}"))));}
inline bool DeployType(FAutomationTestBase& T,FBYMSimulation& S,const TCHAR* Type,int32 Count=1)
{return T.TestTrue(TEXT("Railgun attacker deploys through paid host army limits"),Accepted(S.Execute(Owner,TEXT("deploy"),FString::Printf(TEXT("{\"type\":\"%s\",\"count\":%d,\"x\":124,\"y\":23}"),Type,Count))));}
inline void Position(const FObject& U,double X,double Y)
{U->SetNumberField(TEXT("x"),X);U->SetNumberField(TEXT("y"),Y);U->SetStringField(TEXT("target"),TEXT("primary"));U->SetNumberField(TEXT("attackCooldown"),60);}
inline void Clock(const FObject& Save,int32 Ticks,const FString& Target=FString(),double Accumulator=0.)
{
    const auto State=Obj(),Entry=Obj();State->SetNumberField(TEXT("version"),1);Entry->SetStringField(TEXT("building"),Gun);Entry->SetNumberField(TEXT("level"),1);
    Entry->SetNumberField(TEXT("fireTicks"),Ticks);Entry->SetNumberField(TEXT("accumulator"),Accumulator);Entry->SetStringField(TEXT("target"),Target);Entry->SetBoolField(TEXT("hasTargets"),!Target.IsEmpty());Entry->SetNumberField(TEXT("aimFrame"),0);
    FArray Entries;Entries.Add(MakeShared<FJsonValueObject>(Entry));State->SetArrayField(TEXT("states"),Entries);SavedBattle(Save)->SetObjectField(TEXT("railgunState"),State);
}
inline FObject StateEntry(const FObject& Save){return First(Array(Child(SavedBattle(Save),TEXT("railgunState")),TEXT("states")));}
inline double UnitHP(const FBYMSimulation& S,const FString& Id){return Number(Find(Array(Battle(S),TEXT("troops")),Id),TEXT("hp"));}
inline FObject FirstBeam(const FBYMSimulation& S)
{for(const auto& V:Array(Battle(S),TEXT("events")))if(String(V->AsObject(),TEXT("kind"))==TEXT("railgunFire"))return V->AsObject();return nullptr;}
inline FObject Armed(FAutomationTestBase& T,double Health=17640,int32 Level=1)
{
    FBYMSimulation S;if(!Begin(T,S,CombatBase(T,Health,Level))||!DeployType(T,S,TEXT("C12")))return nullptr;
    const auto Save=S.Serialize(),Unit=Troop(SavedBattle(Save));Position(Unit,44.75,36.75);Clock(Save,1,String(Unit,TEXT("id")));StateEntry(Save)->SetNumberField(TEXT("level"),Level);return Save;
}
}
