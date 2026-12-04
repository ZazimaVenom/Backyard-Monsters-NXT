#pragma once
#include "BYMLabCombatFixture.h"

namespace BYMChampionTests
{
using namespace BYMLabCombatTests;
struct FSettingsGuard : BYMLabCombatTests::FSettingsGuard
{
    const int32 Percent=S->BeginnerRivalPercent,Floor=S->ResourceStorageFloor,Starting=S->StartingResources;
    const float Decision=S->BotDecisionSeconds;
    FSettingsGuard(){S->BeginnerRivalPercent=0;S->ResourceStorageFloor=500000000;S->StartingResources=500000000;S->BotDecisionSeconds=86400;}
    ~FSettingsGuard(){S->BeginnerRivalPercent=Percent;S->ResourceStorageFloor=Floor;S->StartingResources=Starting;S->BotDecisionSeconds=Decision;}
};
// Restore the fixture's simulated clock after reload; production initializes at
// wall time, while these tests deliberately fast-forward within the save window.
inline bool Load(FAutomationTestBase& T,FBYMSimulation& S,const FObject& Save)
{
    if(!BYMLabCombatTests::Load(T,S,Save))return false;
    if(Save){double Clock=0.;for(const auto& V:Array(Save,TEXT("yards")))Clock=FMath::Max(Clock,Number(V->AsObject(),TEXT("lastEconomy")));S.Tick(Clock,0.f);}return true;
}
inline FObject OwnSnapshot(const FBYMSimulation& S,const FString& Id=Owner){return Decode(S.Snapshot(Id,Id));}
inline FObject Own(const FBYMSimulation& S,const FString& Id=Owner){return Child(OwnSnapshot(S,Id),TEXT("yard"));}
inline FObject Champions(const FBYMSimulation& S,const FString& Id=Owner){return Child(OwnSnapshot(S,Id),TEXT("champions"));}
inline FObject Active(const FBYMSimulation& S,const FString& Id=Owner){return Child(Champions(S,Id),TEXT("active"));}
inline FObject Choice(const FBYMSimulation& S,const FString& Type)
{for(const auto& V:Array(Champions(S),TEXT("choices")))if(String(V->AsObject(),TEXT("type"))==Type)return V->AsObject();return nullptr;}
inline FObject Action(const FBYMSimulation& S,const TCHAR* Kind){return Child(Child(Active(S),TEXT("actions")),Kind);}
inline FObject Frozen(const FBYMSimulation& S,const FString& Type=FString())
{for(const auto& V:Array(Champions(S),TEXT("frozen")))if(Type.IsEmpty()||String(V->AsObject(),TEXT("type"))==Type)return V->AsObject();return nullptr;}
inline FObject FrozenAction(const FBYMSimulation& S,const TCHAR* Kind,const FString& Type=FString())
{return Child(Child(Frozen(S,Type),TEXT("actions")),Kind);}
inline FString Invoke(FBYMSimulation& S,const FObject& Quote,const FString& Id=Owner,const FObject& Override=nullptr)
{return S.Execute(Id,String(Quote,TEXT("operation")),Encode(Override?Override:Child(Quote,TEXT("payload"))));}
inline bool Do(FAutomationTestBase& T,FBYMSimulation& S,const FObject& Quote,const TCHAR* Label,const FObject& Override=nullptr)
{
    if(!T.TestTrue(FString(Label)+TEXT(" has an authoritative host quote"),Quote.IsValid()&&Child(Quote,TEXT("payload")).IsValid()))return false;
    if(!T.TestTrue(FString(Label)+TEXT(" is allowed by the host"),Flag(Quote,TEXT("allowed"))))return false;
    const FString Result=Invoke(S,Quote,Owner,Override);return T.TestTrue(FString(Label)+TEXT(": ")+Result,Accepted(Result));
}
inline bool Raise(FAutomationTestBase& T,FBYMSimulation& S,const TCHAR* Type=TEXT("G1"))
{return Do(T,S,Child(Choice(S,Type),TEXT("raise")),TEXT("Source champion raising"));}
inline FObject BuildingType(const FObject& Y,int32 Type)
{for(const auto& V:Array(Y,TEXT("buildings")))if(Number(V->AsObject(),TEXT("type"))==Type)return V->AsObject();return nullptr;}
inline void SetTown(const FObject& Y,int32 Level)
{const auto Town=BuildingType(Y,14);Town->SetNumberField(TEXT("level"),Level);Town->SetNumberField(TEXT("targetLevel"),Level);Town->SetNumberField(TEXT("hp"),4000);}
inline void AddBuilding(const FObject& Y,const FString& Id,int32 Type,int32 X,int32 Z,double Health)
{auto Bs=Array(Y,TEXT("buildings"));Bs.Add(MakeShared<FJsonValueObject>(Building(Id,Type,X,Z,Health)));Y->SetArrayField(TEXT("buildings"),Bs);}
inline FObject Homes(FAutomationTestBase& T,bool Cage=true,bool Chamber=true,int32 Town=4,bool Juicer=true)
{
    FBYMSimulation Seed;if(!Load(T,Seed,nullptr))return nullptr;FString E;
    if(!Seed.AddPlayer(Owner,Owner,E)||!Seed.AddPlayer(Other,Other,E)){T.AddError(E);return nullptr;}
    const auto Save=Seed.Serialize();
    for(const FString& Id:{Owner,Other})
    {
        const auto Y=Yard(Save,Id);SetTown(Y,Town);Child(Y,TEXT("economy"))->SetArrayField(TEXT("mushrooms"),FArray());Child(Y,TEXT("economy"))->SetNumberField(TEXT("shiny"),1000000);
        if(Cage)AddBuilding(Y,Id+TEXT("-cage"),114,2,2,10000);
        if(Chamber)AddBuilding(Y,Id+TEXT("-chamber"),119,16,2,16000);
        if(Juicer)AddBuilding(Y,Id+TEXT("-juicer"),9,24,2,16000);
        for(const TCHAR* Type:{TEXT("C1"),TEXT("C2"),TEXT("C3"),TEXT("C4"),TEXT("C6"),TEXT("C7"),TEXT("C8"),TEXT("C9"),TEXT("C10")}){Child(Y,TEXT("army"))->SetNumberField(Type,1000);Child(Y,TEXT("monsterLevels"))->SetNumberField(Type,1);}
    }
    return Save;
}
inline double Now(const FBYMSimulation& S){return Number(OwnSnapshot(S),TEXT("now"));}
inline void Until(FBYMSimulation& S,double Time){const double Before=Now(S);if(Time>Before)S.Tick(Time,1.f);}
inline void Elapse(FBYMSimulation& S,double Seconds){Until(S,Now(S)+Seconds);}
inline double Shiny(const FBYMSimulation& S){return Number(Child(Yard(S.Serialize(),Owner),TEXT("economy")),TEXT("shiny"));}
inline double Army(const FBYMSimulation& S,const TCHAR* Type){return Number(Child(Yard(S.Serialize(),Owner),TEXT("army")),Type);}
inline FObject SavedChampions(const FObject& Save,const FString& Id=Owner){return Child(Yard(Save,Id),TEXT("champions"));}
inline FObject SavedChampion(const FObject& Save,const FString& Type=FString(),const FString& Id=Owner)
{for(const auto& V:Array(SavedChampions(Save,Id),TEXT("entries")))if(Type.IsEmpty()||String(V->AsObject(),TEXT("type"))==Type)return V->AsObject();return nullptr;}
inline FObject RaisedSave(FAutomationTestBase& T,const TCHAR* Type=TEXT("G1"))
{FBYMSimulation S;const auto Save=Homes(T);if(!Save||!Load(T,S,Save)||!Raise(T,S,Type))return nullptr;return S.Serialize();}
}
