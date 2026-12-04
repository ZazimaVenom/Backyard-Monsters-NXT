#pragma once
#include "BYMChaosTestFixture.h"
namespace BYMInfernoMapTests
{
using namespace BYMChaosTests;
inline FString Realm(const FString& Id = Owner) { return TEXT("inferno:") + Id; }
inline FObject TwoOwners(FAutomationTestBase& Test)
{
    FObject Save = Fixture(Test); if (!Save) return nullptr;
    const FObject Primary = SavedYard(Save), OtherPrimary = SavedYard(Save, Other), Mine = SavedInferno(Save);
    OtherPrimary->SetObjectField(TEXT("infernoProgress"), Clone(Child(Primary, TEXT("infernoProgress"))));
    const FObject Template = Array(Mine, TEXT("buildings"))[0]->AsObject(); FArray Structures;
    const int32 Types[] = {14, 5, 6, 128}; const int32 Health[] = {4000, 4000, 750, 4000};
    for (int32 I = 0; I < 4; ++I) Structures.Add(MakeShared<FJsonValueObject>(MakeBuilding(Template, FString::Printf(TEXT("map-test-%d"), Types[I]), Types[I], 1, Health[I], 4 + I * 12, 8)));
    Mine->SetArrayField(TEXT("buildings"), Structures);
    Mine->SetNumberField(TEXT("baseValue"), 0); Mine->SetNumberField(TEXT("earnedExperience"), 0);
    Child(Mine, TEXT("army"))->SetNumberField(TEXT("IC1"), 5);
    for (const TCHAR* Resource : CanonicalResources) Child(Mine, TEXT("resources"))->SetNumberField(Resource, 10000);
    const FObject Peer = Clone(Mine); Peer->SetStringField(TEXT("id"), Realm(Other)); Peer->SetStringField(TEXT("ownerId"), Other); Peer->SetStringField(TEXT("name"), Other);
    Peer->SetObjectField(TEXT("army"), Obj());
    Child(Save, TEXT("inferno"))->SetArrayField(TEXT("yards"), FArray{MakeShared<FJsonValueObject>(Mine), MakeShared<FJsonValueObject>(Peer)});
    return Save;
}
inline FObject Map(FBYMSimulation& Sim, const FString& Id = Owner)
{ return Child(Decode(Sim.Execute(Id, TEXT("infernoMap"), TEXT("{}"))), TEXT("infernoMap")); }
inline FObject Entry(const FObject& MapObject, const FString& Kind)
{ for (const auto& V : Array(MapObject, TEXT("entries"))) if (Str(V->AsObject(), TEXT("kind")) == Kind) return V->AsObject(); return nullptr; }
inline FObject Request(const FObject& E)
{
    FObject P = Obj(); P->SetStringField(TEXT("target"), Str(E, TEXT("id"))); P->SetNumberField(TEXT("acceptedShieldUntil"), 0);
    if (E->HasField(TEXT("templateId"))) P->SetNumberField(TEXT("templateId"), Num(E, TEXT("templateId")));
    if (E->HasField(TEXT("generation"))) P->SetNumberField(TEXT("generation"), Num(E, TEXT("generation"))); return P;
}
inline FObject Battle(const FObject& Save) { const FArray A = Array(Save, TEXT("battles")); return A.IsEmpty() ? FObject() : A[0]->AsObject(); }
inline FObject WildSave(const FObject& Save) { const FArray A = Array(Child(Save, TEXT("infernoMap")), TEXT("camps")); return A.IsEmpty() ? FObject() : A[0]->AsObject(); }
inline bool Deploy(FAutomationTestBase& Test, FBYMSimulation& Sim, int32 Count = 1)
{
    const FObject View = Child(Snapshot(Sim), TEXT("yard"));
    FObject P = Obj(); P->SetStringField(TEXT("yard"), Realm()); P->SetStringField(TEXT("type"), TEXT("IC1")); P->SetNumberField(TEXT("count"), Count); P->SetNumberField(TEXT("acceptedShieldUntil"), 0);
    const int32 MinX = static_cast<int32>(Num(View, TEXT("minX"))), MinY = static_cast<int32>(Num(View, TEXT("minY")));
    for (int32 X = MinX; X < MinX + 160; ++X)
    { P->SetNumberField(TEXT("x"), X); P->SetNumberField(TEXT("y"), MinY); if (Do(Sim, TEXT("deploy"), P)) return true; }
    Test.AddError(TEXT("No Inferno edge accepted a committed monster.")); return false;
}
inline FObject Retreat(FBYMSimulation& Sim)
{ FObject P = Obj(); P->SetStringField(TEXT("yard"), Realm()); return Decode(Sim.Execute(Owner, TEXT("retreat"), Encode(P))); }
}
