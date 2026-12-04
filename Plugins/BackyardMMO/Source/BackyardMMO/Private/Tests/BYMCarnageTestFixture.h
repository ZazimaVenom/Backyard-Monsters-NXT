#pragma once
#include "BYMTrapTestFixture.h"
#include "../BYMEventCalendar.h"

namespace BYMCarnageTests
{
using namespace BYMTrapTests;
struct FEventGuard : BYMTrapTests::FSettingsGuard
{
    const bool Enabled = S->bCreatureCarnageEnabled;
    const int32 Weekday = S->CreatureCarnageStartWeekday, Hour = S->CreatureCarnageStartHour, Days = S->CreatureCarnageDurationDays;
    FEventGuard() { S->bCreatureCarnageEnabled = true; S->CreatureCarnageStartWeekday = 0; S->CreatureCarnageStartHour = 0; S->CreatureCarnageDurationDays = 6; }
    ~FEventGuard() { S->bCreatureCarnageEnabled = Enabled; S->CreatureCarnageStartWeekday = Weekday; S->CreatureCarnageStartHour = Hour; S->CreatureCarnageDurationDays = Days; }
};
inline FObject Info(FBYMSimulation& S, const FString& Id = Owner) { return Child(Decode(S.Execute(Id, TEXT("eventInfo"), TEXT("{}"))), TEXT("events")); }
inline FObject Entry(FBYMSimulation& S, int32 Stage = 1, const FString& Id = Owner)
{ for (const auto& V : Array(Info(S, Id), TEXT("entries"))) if (Number(V->AsObject(), TEXT("stage")) == Stage) return V->AsObject(); return nullptr; }
inline FObject Request(FBYMSimulation& S, int32 Stage = 1, const FString& Id = Owner)
{
    const FObject E = Entry(S, Stage, Id), P = Obj(); if (!E) return nullptr;
    P->SetStringField(TEXT("event"), TEXT("creatureCarnage")); P->SetStringField(TEXT("target"), String(E, TEXT("target")));
    for (const TCHAR* K : {TEXT("stage"), TEXT("generation"), TEXT("runStart"), TEXT("attackerShieldUntil")}) P->SetNumberField(K, Number(E, K));
    P->SetNumberField(TEXT("acceptedShieldUntil"), Number(E, TEXT("attackerShieldUntil"))); return P;
}
inline bool Command(FBYMSimulation& S, const TCHAR* Op, const FObject& P, const FString& Id = Owner)
{ return P && Accepted(S.Execute(Id, Op, Encode(P))); }
inline FObject Progress(const FObject& Save, const FString& Id = Owner)
{ for (const auto& V : Array(Child(Save, TEXT("events")), TEXT("owners"))) if (String(V->AsObject(), TEXT("owner")) == Id) return V->AsObject(); return nullptr; }
inline FObject Camp(const FObject& Save, int32 Stage = 1, const FString& Id = Owner)
{ for (const auto& V : Array(Progress(Save, Id), TEXT("camps"))) if (Number(V->AsObject(), TEXT("stage")) == Stage) return V->AsObject(); return nullptr; }
inline FObject Fixture(FAutomationTestBase& Test)
{
    FObject Save = Homes(Test, 3); if (!Save) return nullptr;
    for (const FString& Id : {Owner, Other})
    {
        FObject Y = Yard(Save, Id); FArray Bs = Array(Y, TEXT("buildings")); Bs.Add(MakeShared<FJsonValueObject>(Building(TEXT("carnage-test-map"), 11, 80, 70, 5000)));
        Y->SetArrayField(TEXT("buildings"), Bs); Child(Y, TEXT("army"))->SetNumberField(TEXT("C1"), 30);
        Y->SetNumberField(TEXT("shieldUntil"), 0); for (const TCHAR* K : {TEXT("twigs"), TEXT("pebbles"), TEXT("putty"), TEXT("goo")}) Child(Y, TEXT("resources"))->SetNumberField(K, 0);
    }
    return Save;
}
inline bool Open(FAutomationTestBase& Test, FBYMSimulation& S, const FObject& Save)
{
    if (!Load(Test, S, Save)) return false;
    const auto W = BYMEventCalendar::Resolve(Number(OwnSnapshot(S), TEXT("now")), true, 0, 0, 6);
    S.Tick(W.Start + 60., 0.f); return true;
}
inline bool Deploy(FAutomationTestBase& Test, FBYMSimulation& S, const TCHAR* Type = TEXT("C1"))
{
    FObject P = Obj(); P->SetStringField(TEXT("type"), Type); P->SetNumberField(TEXT("count"), 1); P->SetNumberField(TEXT("acceptedShieldUntil"), 0);
    const FObject V = Child(OwnSnapshot(S), TEXT("yard")); const int32 X = static_cast<int32>(Number(V, TEXT("minX"))), Y = static_cast<int32>(Number(V, TEXT("minY")));
    P->SetNumberField(TEXT("y"), Y);
    for (int32 I = X; I < X + Number(V, TEXT("width")); ++I) { P->SetNumberField(TEXT("x"), I); if (Command(S, TEXT("deploy"), P)) return true; }
    Test.AddError(TEXT("No Creature Carnage perimeter cell accepted a real deployed monster.")); return false;
}
inline FObject CampBuilding(const FObject& Save, int32 Stage, const FString& Id = TEXT("source-0"))
{ return Find(Array(Child(Camp(Save, Stage), TEXT("state")), TEXT("buildings")), Id); }
}
