#pragma once
#include "BYMSimulation.h"
#include "BYMSettings.h"
#include "Dom/JsonValue.h"
#include "Misc/AutomationTest.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"

namespace BYMChaosTests
{
using FObject = TSharedPtr<FJsonObject>; using FArray = TArray<TSharedPtr<FJsonValue>>;
const FString Owner(TEXT("chaos-owner")), Other(TEXT("chaos-rival"));
inline const TCHAR* ResourceNames[4] = {TEXT("bones"), TEXT("coal"), TEXT("sulfur"), TEXT("magma")};
inline const TCHAR* CanonicalResources[4] = {TEXT("twigs"), TEXT("pebbles"), TEXT("putty"), TEXT("goo")};
struct FSettingsGuard
{
    UBYMSettings* S = GetMutableDefault<UBYMSettings>();
    const int32 Bots = S->RivalBotCount, Beginners = S->BeginnerRivalPercent, Cells = S->YardCells, Floor = S->ResourceStorageFloor;
    const float Production = S->ResourceProductionMultiplier, Progression = S->MonsterProgressionTimeMultiplier, Construction = S->ConstructionTimeMultiplier;
    FSettingsGuard() { S->RivalBotCount = 0; S->BeginnerRivalPercent = 0; S->YardCells = 100; S->ResourceStorageFloor = 500000000; S->ResourceProductionMultiplier = 0; S->MonsterProgressionTimeMultiplier = 1; S->ConstructionTimeMultiplier = 1; }
    ~FSettingsGuard() { S->RivalBotCount = Bots; S->BeginnerRivalPercent = Beginners; S->YardCells = Cells; S->ResourceStorageFloor = Floor; S->ResourceProductionMultiplier = Production; S->MonsterProgressionTimeMultiplier = Progression; S->ConstructionTimeMultiplier = Construction; }
};
inline FObject Obj() { return MakeShared<FJsonObject>(); }
inline FObject Decode(const FString& Text) { FObject O; FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), O); return O; }
inline FString Encode(const FObject& O) { FString Text; FJsonSerializer::Serialize(O.ToSharedRef(), TJsonWriterFactory<>::Create(&Text)); return Text; }
inline FObject Clone(const FObject& O) { return Decode(Encode(O)); }
inline FObject Child(const FObject& O, const TCHAR* Key) { const FObject* P = nullptr; return O && O->TryGetObjectField(Key, P) && P ? *P : FObject(); }
inline FArray Array(const FObject& O, const TCHAR* Key) { const FArray* A = nullptr; return O && O->TryGetArrayField(Key, A) && A ? *A : FArray(); }
inline double Num(const FObject& O, const TCHAR* Key) { double N = 0; if (O) O->TryGetNumberField(Key, N); return N; }
inline FString Str(const FObject& O, const TCHAR* Key) { FString V; if (O) O->TryGetStringField(Key, V); return V; }
inline bool Flag(const FObject& O, const TCHAR* Key) { bool V = false; if (O) O->TryGetBoolField(Key, V); return V; }
inline bool Accepted(const FString& R) { return Flag(Decode(R), TEXT("ok")); }
inline FObject SavedYard(const FObject& Save, const FString& Id = Owner)
{ for (const auto& V : Array(Save, TEXT("yards"))) if (Str(V->AsObject(), TEXT("id")) == Id) return V->AsObject(); return nullptr; }
inline FObject SavedInferno(const FObject& Save, const FString& Id = Owner)
{ for (const auto& V : Array(Child(Save, TEXT("inferno")), TEXT("yards"))) if (Str(V->AsObject(), TEXT("ownerId")) == Id) return V->AsObject(); return nullptr; }
inline FObject Building(const FObject& Y, int32 Type)
{ for (const auto& V : Array(Y, TEXT("buildings"))) if (Num(V->AsObject(), TEXT("type")) == Type) return V->AsObject(); return nullptr; }
inline FObject Snapshot(const FBYMSimulation& S, const FString& Id = Owner, const FString& View = FString()) { return Decode(S.Snapshot(Id, View)); }
inline FObject Home(const FBYMSimulation& S) { return Child(Snapshot(S), TEXT("home")); }
inline FObject ChaosView(const FBYMSimulation& S) { return Child(Home(S), TEXT("chaos")); }
inline FObject Weapon(const FBYMSimulation& S, const FString& Type)
{ for (const auto& V : Array(ChaosView(S), TEXT("weapons"))) if (Str(V->AsObject(), TEXT("type")) == Type) return V->AsObject(); return nullptr; }
inline FObject Job(const FBYMSimulation& S, bool bResearch = true) { return Child(Child(ChaosView(S), bResearch ? TEXT("lab") : TEXT("factory")), TEXT("job")); }
inline double Balance(const FBYMSimulation& S, int32 I) { return Num(Child(ChaosView(S), TEXT("resources")), ResourceNames[I]); }
inline FObject StartRequest(const FBYMSimulation& S, const FString& Type = TEXT("decoy"), bool bResearch = true, bool bMissing = false)
{
    const FObject C = ChaosView(S), W = Weapon(S, Type), Q = Child(W, bResearch ? TEXT("research") : TEXT("production"));
    FObject P = Obj(); P->SetStringField(TEXT("building"), Str(Child(C, bResearch ? TEXT("lab") : TEXT("factory")), TEXT("building")));
    P->SetStringField(TEXT("type"), Type); P->SetNumberField(TEXT("targetLevel"), Num(Q, TEXT("targetLevel")));
    P->SetNumberField(TEXT("revision"), Num(C, TEXT("revision"))); P->SetObjectField(TEXT("maxCost"), Clone(Child(Q, TEXT("cost"))));
    P->SetNumberField(TEXT("maxPrice"), Num(Q, bMissing ? TEXT("missingPrice") : TEXT("instantPrice"))); return P;
}
inline FObject JobRequest(const FBYMSimulation& S, bool bResearch = true)
{
    const FObject C = ChaosView(S), J = Job(S, bResearch); FObject P = Obj();
    P->SetStringField(TEXT("kind"), bResearch ? TEXT("research") : TEXT("production")); P->SetStringField(TEXT("building"), Str(J, TEXT("building")));
    P->SetStringField(TEXT("job"), Str(J, TEXT("id"))); P->SetNumberField(TEXT("revision"), Num(C, TEXT("revision")));
    P->SetObjectField(TEXT("minRefund"), Child(J, TEXT("refund")) ? Clone(Child(J, TEXT("refund"))) : Obj()); P->SetNumberField(TEXT("maxPrice"), Num(J, TEXT("finishPrice"))); return P;
}
inline bool Do(FBYMSimulation& S, const TCHAR* Op, const FObject& P)
{ return Accepted(S.Execute(Owner, Op, Encode(P))); }
inline bool Load(FAutomationTestBase& T, FBYMSimulation& S, const FObject& Save)
{ FString Error; if (!S.Initialize(Save, Error)) { T.AddError(Error); return false; } if (Array(Save, TEXT("battles")).IsEmpty()) S.Tick(Num(SavedYard(Save), TEXT("lastEconomy")), 0); return true; }
inline FObject MakeBuilding(const FObject& Template, const FString& Id, int32 Type, int32 Level, double HP, double X, double Y)
{
    FObject B = Clone(Template); B->SetStringField(TEXT("id"), Id); B->SetNumberField(TEXT("type"), Type);
    B->SetNumberField(TEXT("level"), Level); B->SetNumberField(TEXT("targetLevel"), Level); B->SetNumberField(TEXT("hp"), HP);
    B->SetNumberField(TEXT("x"), X); B->SetNumberField(TEXT("y"), Y); B->SetNumberField(TEXT("workRemaining"), 0);
    B->SetStringField(TEXT("jobId"), TEXT("")); B->SetBoolField(TEXT("repairing"), false); B->SetNumberField(TEXT("stored"), 0);
    B->SetNumberField(TEXT("productionRemaining"), 0); B->SetNumberField(TEXT("fortification"), 0); B->SetObjectField(TEXT("garrison"), Obj()); return B;
}
inline FObject Fixture(FAutomationTestBase& T, int32 LabLevel = 10)
{
    FBYMSimulation Seed; FString Error;
    if (!Seed.Initialize(nullptr, Error) || !Seed.AddPlayer(Owner, Owner, Error) || !Seed.AddPlayer(Other, Other, Error)) { T.AddError(Error); return nullptr; }
    FObject Save = Seed.Serialize(), Y = SavedYard(Save); const double Epoch = Num(Snapshot(Seed), TEXT("now")) + 600.;
    for (const auto& V : Array(Save, TEXT("yards")))
    {
        const FObject Entry = V->AsObject(); Entry->SetNumberField(TEXT("lastEconomy"), Epoch); Entry->SetNumberField(TEXT("shieldUntil"), 0);
        Child(Entry, TEXT("economy"))->SetArrayField(TEXT("mushrooms"), FArray());
    }
    Child(Y, TEXT("economy"))->SetNumberField(TEXT("shiny"), 1000000);
    FObject TH = Building(Y, 14); TH->SetNumberField(TEXT("level"), 5); TH->SetNumberField(TEXT("targetLevel"), 5); TH->SetNumberField(TEXT("hp"), 94000);
    FObject Progress = Obj(); Progress->SetNumberField(TEXT("schema"), 1); Progress->SetNumberField(TEXT("portalLevel"), 5);
    Progress->SetNumberField(TEXT("portalNextAt"), 0); Progress->SetNumberField(TEXT("descentCompleted"), 13); Y->SetObjectField(TEXT("infernoProgress"), Progress);
    const FObject Template = Building(Y, 13); const int32 LabHP[] = {10000, 14400, 19200, 26100, 35300, 43200, 52000, 60000, 72000, 84000};
    FArray Buildings = Array(Y, TEXT("buildings"));
    Buildings.Add(MakeShared<FJsonValueObject>(MakeBuilding(Template, TEXT("chaos-lab"), 134, LabLevel, LabHP[LabLevel - 1], 1, 1)));
    Buildings.Add(MakeShared<FJsonValueObject>(MakeBuilding(Template, TEXT("chaos-factory"), 133, 1, 10000, 7, 1))); Y->SetArrayField(TEXT("buildings"), Buildings);
    // A normal host save with the owner's completed original Descent, Under Hall
    // and Inferno silos. No runtime admin API or free unlock path is introduced.
    FObject InfernoYard = Clone(Y); InfernoYard->SetStringField(TEXT("id"), FString(TEXT("inferno:")) + Owner);
    InfernoYard->SetStringField(TEXT("ownerId"), Owner); InfernoYard->SetBoolField(TEXT("inferno"), true); InfernoYard->SetBoolField(TEXT("bot"), false);
    InfernoYard->SetNumberField(TEXT("rp"), 0); InfernoYard->SetNumberField(TEXT("earnedExperience"), 0); InfernoYard->SetNumberField(TEXT("baseValue"), 0);
    Child(InfernoYard, TEXT("economy"))->SetNumberField(TEXT("shiny"), 0); InfernoYard->RemoveField(TEXT("chaos")); InfernoYard->RemoveField(TEXT("infernoProgress"));
    InfernoYard->SetObjectField(TEXT("army"), Obj());
    FObject InfernoLevels = Obj(); InfernoLevels->SetNumberField(TEXT("IC1"), 1); InfernoYard->SetObjectField(TEXT("monsterLevels"), InfernoLevels);
    InfernoYard->SetArrayField(TEXT("queue"), FArray()); InfernoYard->SetArrayField(TEXT("hatcheries"), FArray());
    for (const TCHAR* Field : {TEXT("missions"), TEXT("champions"), TEXT("lab"), TEXT("monsterManagement"), TEXT("workerState"), TEXT("workers")}) InfernoYard->RemoveField(Field);
    Child(InfernoYard, TEXT("economy"))->SetNumberField(TEXT("purchasedWorkers"), 0);
    FArray InfernoBuildings;
    InfernoBuildings.Add(MakeShared<FJsonValueObject>(MakeBuilding(Template, TEXT("inferno-underhall"), 14, 6, 200000, 2, 2)));
    for (int32 I = 0; I < 5; ++I) InfernoBuildings.Add(MakeShared<FJsonValueObject>(MakeBuilding(Template, FString::Printf(TEXT("inferno-silo-%d"), I), 6, 10, 190000, 2 + I * 8, 20)));
    InfernoYard->SetArrayField(TEXT("buildings"), InfernoBuildings);
    for (const TCHAR* Resource : CanonicalResources) Child(InfernoYard, TEXT("resources"))->SetNumberField(Resource, 500000000);
    FObject Inferno = Obj(); Inferno->SetNumberField(TEXT("schema"), 1); Inferno->SetArrayField(TEXT("yards"), FArray{MakeShared<FJsonValueObject>(InfernoYard)});
    Inferno->SetArrayField(TEXT("sites"), FArray()); Inferno->SetArrayField(TEXT("raiders"), FArray()); Save->SetObjectField(TEXT("inferno"), Inferno);
    return Save;
}
}
