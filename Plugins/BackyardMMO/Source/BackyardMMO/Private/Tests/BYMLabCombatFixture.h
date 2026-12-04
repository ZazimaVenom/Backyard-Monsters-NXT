#pragma once
#include "BYMSimulation.h"
#include "BYMSettings.h"
#include "Dom/JsonValue.h"
#include "Misc/AutomationTest.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"
#include <cmath>
namespace BYMLabCombatTests
{
using FObject=TSharedPtr<FJsonObject>;using FArray=TArray<TSharedPtr<FJsonValue>>;
inline const FString Owner(TEXT("lab-fighter")),Other(TEXT("lab-defender"));
struct FSettingsGuard
{
    UBYMSettings* S=GetMutableDefault<UBYMSettings>();
    int32 Bots=S->RivalBotCount,Cells=S->YardCells;
    float Damage=S->CombatDamageMultiplier,Movement=S->MonsterMovementMultiplier,StepSize=S->CombatSimulationStepSeconds,Production=S->ResourceProductionMultiplier,Duration=S->MaximumBattleSeconds;
    FSettingsGuard(){S->RivalBotCount=0;S->YardCells=100;S->CombatDamageMultiplier=1;S->MonsterMovementMultiplier=1;S->CombatSimulationStepSeconds=.1f;S->ResourceProductionMultiplier=0;S->MaximumBattleSeconds=300;}
    ~FSettingsGuard(){S->RivalBotCount=Bots;S->YardCells=Cells;S->CombatDamageMultiplier=Damage;S->MonsterMovementMultiplier=Movement;S->CombatSimulationStepSeconds=StepSize;S->ResourceProductionMultiplier=Production;S->MaximumBattleSeconds=Duration;}
};
inline FObject Obj(){return MakeShared<FJsonObject>();}
inline FObject Decode(const FString& Text){FObject O;FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text),O);return O;}
inline FString Encode(const FObject& O){FString Text;FJsonSerializer::Serialize(O.ToSharedRef(),TJsonWriterFactory<>::Create(&Text));return Text;}
inline FObject Clone(const FObject& O){return Decode(Encode(O));}
inline FObject Child(const FObject& O,const TCHAR* K){const FObject* V=nullptr;return O&&O->TryGetObjectField(K,V)&&V?*V:FObject();}
inline FArray Array(const FObject& O,const TCHAR* K){const FArray* A=nullptr;return O&&O->TryGetArrayField(K,A)&&A?*A:FArray();}
inline double Number(const FObject& O,const TCHAR* K){double N=0;if(O)O->TryGetNumberField(K,N);return N;}
inline FString String(const FObject& O,const TCHAR* K){FString V;if(O)O->TryGetStringField(K,V);return V;}
inline bool Flag(const FObject& O,const TCHAR* K){bool B=false;return O&&O->TryGetBoolField(K,B)&&B;}
inline bool Accepted(const FString& R){return Flag(Decode(R),TEXT("ok"));}
inline FObject Find(const FArray& A,const FString& Id){for(const auto& V:A)if(V&&V->Type==EJson::Object&&String(V->AsObject(),TEXT("id"))==Id)return V->AsObject();return nullptr;}
inline FObject First(const FArray& A){return A.IsEmpty()?FObject():A[0]->AsObject();}
inline FObject Yard(const FObject& Save,const FString& Id){return Find(Array(Save,TEXT("yards")),Id);}
inline FObject SavedBattle(const FObject& Save){return First(Array(Save,TEXT("battles")));}
inline FObject Snapshot(const FBYMSimulation& S){return Decode(S.Snapshot(Owner,Other));}
inline FObject Battle(const FBYMSimulation& S){return Child(Snapshot(S),TEXT("battle"));}
inline FObject Troop(const FObject& B,const FString& Type=FString(),int32 Ordinal=0){for(const auto& V:Array(B,TEXT("troops")))if((Type.IsEmpty()||String(V->AsObject(),TEXT("type"))==Type)&&Ordinal--==0)return V->AsObject();return nullptr;}
inline FObject Defender(const FObject& B,const FString& Type=FString(),int32 Ordinal=0){for(const auto& V:Array(B,TEXT("defenders")))if((Type.IsEmpty()||String(V->AsObject(),TEXT("type"))==Type)&&Ordinal--==0)return V->AsObject();return nullptr;}
inline double HP(const FBYMSimulation& S,const FString& Id){return Number(Find(Array(Yard(S.Serialize(),Other),TEXT("buildings")),Id),TEXT("hp"));}
inline int32 Events(const FObject& B,const TCHAR* Kind){int32 N=0;for(const auto& V:Array(B,TEXT("events")))if(String(V->AsObject(),TEXT("kind"))==Kind)++N;return N;}
inline bool Load(FAutomationTestBase& T,FBYMSimulation& S,const FObject& Save){FString E;if(S.Initialize(Save,E))return true;T.AddError(TEXT("Lab combat fixture: ")+E);return false;}
inline bool Rejected(const FObject& Save){FString E;FBYMSimulation S;return !S.Initialize(Save,E)&&!E.IsEmpty();}
inline void Step(FBYMSimulation& S,double& Now,int32 Count=1){for(int32 I=0;I<Count;++I){Now+=.1;S.Tick(Now,.1f);}}
inline FObject Building(const FString& Id,int32 Type,int32 X,int32 Y,double Health,int32 Level=1)
{
    FObject B=Obj();B->SetStringField(TEXT("id"),Id);B->SetNumberField(TEXT("type"),Type);B->SetNumberField(TEXT("x"),X);B->SetNumberField(TEXT("y"),Y);B->SetNumberField(TEXT("hp"),Health);B->SetNumberField(TEXT("level"),Level);B->SetNumberField(TEXT("targetLevel"),Level);B->SetNumberField(TEXT("readyAt"),0);B->SetNumberField(TEXT("stored"),0);B->SetStringField(TEXT("jobId"),FString());B->SetNumberField(TEXT("workRemaining"),0);B->SetBoolField(TEXT("repairing"),false);if(Type==22)B->SetObjectField(TEXT("garrison"),Obj());return B;
}
inline FArray DefaultBuildings()
{
    FArray B;B.Add(MakeShared<FJsonValueObject>(Building(TEXT("primary"),17,40,40,1000)));B.Add(MakeShared<FJsonValueObject>(Building(TEXT("secondary"),17,43,40,1000)));B.Add(MakeShared<FJsonValueObject>(Building(TEXT("town"),14,80,80,4000)));B.Add(MakeShared<FJsonValueObject>(Building(TEXT("remote-a"),1,4,80,500)));B.Add(MakeShared<FJsonValueObject>(Building(TEXT("remote-b"),2,15,80,500)));return B;
}
inline void SetPower(const FObject& Y,const FString& Type,int32 Power)
{
    FObject L=Child(Y,TEXT("lab"));if(!L){L=Obj();L->SetNumberField(TEXT("version"),1);L->SetNumberField(TEXT("revision"),0);L->SetObjectField(TEXT("powers"),Obj());L->SetObjectField(TEXT("job"),Obj());Y->SetObjectField(TEXT("lab"),L);}
    if(Power>0){Child(L,TEXT("powers"))->SetNumberField(Type,Power);L->SetNumberField(TEXT("revision"),Number(L,TEXT("revision"))+Power);}
    else Child(L,TEXT("powers"))->RemoveField(Type);
    Child(Y,TEXT("monsterLevels"))->SetNumberField(Type,4);
}
inline FObject Base(FAutomationTestBase& T,const TCHAR* Type,int32 Power=3,const FArray& Enemy=FArray())
{
    FBYMSimulation Seed;if(!Load(T,Seed,nullptr))return nullptr;FString E;if(!Seed.AddPlayer(Owner,Owner,E)||!Seed.AddPlayer(Other,Other,E)){T.AddError(E);return nullptr;}
    FObject Save=Seed.Serialize(),Own=Yard(Save,Owner),Them=Yard(Save,Other);SetPower(Own,Type,Power);
    Child(Own,TEXT("army"))->SetNumberField(Type,10);Child(Own,TEXT("army"))->SetNumberField(TEXT("C1"),2);
    for(const auto& V:Array(Own,TEXT("buildings")))if(Number(V->AsObject(),TEXT("type"))==5){V->AsObject()->SetNumberField(TEXT("level"),5);V->AsObject()->SetNumberField(TEXT("targetLevel"),5);V->AsObject()->SetNumberField(TEXT("hp"),56000);}
    Them->SetArrayField(TEXT("buildings"),Enemy.IsEmpty()?DefaultBuildings():Enemy);Them->SetArrayField(TEXT("hatcheries"),FArray());
    for(const auto& V:Array(Save,TEXT("yards")))Child(V->AsObject(),TEXT("economy"))->SetArrayField(TEXT("mushrooms"),FArray());
    return Save;
}
inline FObject Deploy(FAutomationTestBase& T,const FObject& Initial,const TCHAR* Type,int32 Count=1)
{
    FBYMSimulation S;if(!Initial||!Load(T,S,Initial))return nullptr;
    if(!T.TestTrue(TEXT("Lab fixture starts a real host invasion"),Accepted(S.Execute(Owner,TEXT("invade"),TEXT("{\"target\":\"lab-defender\"}")))))return nullptr;
    if(!T.TestTrue(TEXT("Lab monster deploys through ordinary host limits"),Accepted(S.Execute(Owner,TEXT("deploy"),FString::Printf(TEXT("{\"type\":\"%s\",\"count\":%d,\"x\":124,\"y\":23}"),Type,Count)))))return nullptr;
    FObject Save=S.Serialize();int32 I=0;for(const auto& V:Array(SavedBattle(Save),TEXT("troops"))){FObject U=V->AsObject();U->SetNumberField(TEXT("x"),41.25+I++);U->SetNumberField(TEXT("y"),40.75);U->SetStringField(TEXT("target"),TEXT("primary"));U->SetNumberField(TEXT("attackCooldown"),0);}
    return Save;
}
inline FObject Fixture(FAutomationTestBase& T,const TCHAR* Type,int32 Power=3,const FArray& Enemy=FArray()){return Deploy(T,Base(T,Type,Power,Enemy),Type);}
}
