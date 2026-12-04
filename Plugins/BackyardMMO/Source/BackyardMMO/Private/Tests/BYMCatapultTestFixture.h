#pragma once
#include "BYMLabCombatFixture.h"

namespace BYMCatapultTests
{
using namespace BYMLabCombatTests;
// These bot fixtures exercise ordinary paid Catapult combat.
struct FSettingsGuard : BYMLabCombatTests::FSettingsGuard
{
    const int32 Floor=S->ResourceStorageFloor,BeginnerPercent=S->BeginnerRivalPercent;
    const float Construction=S->ConstructionTimeMultiplier,BotSeconds=S->BotDecisionSeconds;
    FSettingsGuard(){S->BeginnerRivalPercent=0;S->ResourceStorageFloor=500000000;S->ConstructionTimeMultiplier=1;}
    ~FSettingsGuard(){S->BeginnerRivalPercent=BeginnerPercent;S->ResourceStorageFloor=Floor;S->ConstructionTimeMultiplier=Construction;S->BotDecisionSeconds=BotSeconds;}
};
inline FObject TypeBuilding(const FObject& Y,int32 Type)
{for(const auto& V:Array(Y,TEXT("buildings")))if(Number(V->AsObject(),TEXT("type"))==Type)return V->AsObject();return nullptr;}
inline FObject Home(const FBYMSimulation& S){return Child(Decode(S.Snapshot(Owner,Owner)),TEXT("home"));}
inline FObject OwnYard(const FBYMSimulation& S){return Child(Decode(S.Snapshot(Owner,Owner)),TEXT("yard"));}
inline FObject Catapult(const FBYMSimulation& S){return Child(Battle(S),TEXT("catapult"));}
inline FObject Offer(const FBYMSimulation& S,const FString& Item){return Find(Array(Catapult(S),TEXT("offers")),Item);}
inline FObject Base(FAutomationTestBase& T,int32 Level=4,const FArray& Enemy=FArray())
{
    FArray Targets=Enemy;
    if(Targets.IsEmpty())
    {
        Targets.Add(MakeShared<FJsonValueObject>(Building(TEXT("primary"),14,40,40,200000,6)));
        Targets.Add(MakeShared<FJsonValueObject>(Building(TEXT("remote"),9,80,80,64000,3)));
    }
    FObject Save=BYMLabCombatTests::Base(T,TEXT("C1"),0,Targets);if(!Save)return nullptr;
    FObject Y=Yard(Save,Owner);for(const TCHAR* Resource:{TEXT("twigs"),TEXT("pebbles"),TEXT("putty"),TEXT("goo")})Child(Y,TEXT("resources"))->SetNumberField(Resource,100000000);
    FObject Town=TypeBuilding(Y,14);Town->SetNumberField(TEXT("level"),6);Town->SetNumberField(TEXT("targetLevel"),6);Town->SetNumberField(TEXT("hp"),200000);
    if(Level>=0)
    {
        FArray Bs=Array(Y,TEXT("buildings"));Bs.Add(MakeShared<FJsonValueObject>(Building(TEXT("catapult"),51,70,70,Level<=1?4000:4000*(1<<(Level-1)),Level)));
        Y->SetArrayField(TEXT("buildings"),Bs);
    }
    return Save;
}
inline bool StartBattle(FAutomationTestBase& T,FBYMSimulation& S,int32 Level=4,const FArray& Enemy=FArray())
{FObject Save=Base(T,Level,Enemy);return Save&&Load(T,S,Save)&&T.TestTrue(TEXT("Catapult fixture enters an actual invasion"),Accepted(S.Execute(Owner,TEXT("invade"),TEXT("{\"target\":\"lab-defender\"}"))));}
inline FObject Request(const FBYMSimulation& S,const FString& Item)
{FObject P=Obj();P->SetStringField(TEXT("battle"),String(Battle(S),TEXT("id")));P->SetStringField(TEXT("item"),Item);P->SetNumberField(TEXT("price"),Number(Offer(S,Item),TEXT("cost")));return P;}
inline FObject Arm(FBYMSimulation& S,const FString& Item)
{return Child(Child(Decode(S.Execute(Owner,TEXT("catapultArm"),Encode(Request(S,Item)))),TEXT("catapult")),TEXT("arm"));}
inline FObject FireRequest(const FBYMSimulation& S,const FString& Item,double X=42,double Y=42)
{FObject P=Request(S,Item);P->SetStringField(TEXT("armId"),String(Child(Catapult(S),TEXT("arm")),TEXT("id")));P->SetNumberField(TEXT("x"),X);P->SetNumberField(TEXT("y"),Y);return P;}
inline bool Fire(FAutomationTestBase& T,FBYMSimulation& S,const FString& Item,double X=42,double Y=42)
{
    const FObject A=Arm(S,Item);if(!T.TestTrue(TEXT("Host accepts paid ammunition arming"),A.IsValid()&&!String(A,TEXT("id")).IsEmpty()))return false;
    double Clock=Number(Snapshot(S),TEXT("now"));for(int32 I=0;I<11;++I){Clock+=.1;S.Tick(Clock,.1f);}
    return T.TestTrue(TEXT("Host launches armed ammunition after original delay"),Accepted(S.Execute(Owner,TEXT("catapultFire"),Encode(FireRequest(S,Item,X,Y)))));
}
inline double Wallet(const FBYMSimulation& S,const TCHAR* Key){return Number(Child(Home(S),TEXT("resources")),Key);}
inline void Advance(FBYMSimulation& S,double Seconds)
{double Now=Number(Snapshot(S),TEXT("now"));for(int32 I=0;I<FMath::CeilToInt(Seconds*10);++I){Now+=.1;S.Tick(Now,.1f);}}
}
