#include "BYMSimulation.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "BYMSettings.h"
#include "Dom/JsonValue.h"
#include "Misc/AutomationTest.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"

namespace BYMBeginnerStoreBoostMigrationTests
{
using FObject = TSharedPtr<FJsonObject>;
using FArray = TArray<TSharedPtr<FJsonValue>>;
const FString Beginner(TEXT("bot-000001")), Ordinary(TEXT("bot-000002")), Player(TEXT("boost-migration-player"));
struct FSettingsGuard
{
    UBYMSettings* S = GetMutableDefault<UBYMSettings>();
    const int32 Bots=S->RivalBotCount, Percent=S->BeginnerRivalPercent, Cells=S->YardCells;
    const float Shield=S->ShieldSeconds, Decision=S->BotDecisionSeconds, Production=S->ResourceProductionMultiplier;
    FSettingsGuard() { S->RivalBotCount=2; S->BeginnerRivalPercent=0; S->YardCells=40; S->ShieldSeconds=3600; S->BotDecisionSeconds=86400; S->ResourceProductionMultiplier=0; }
    ~FSettingsGuard() { S->RivalBotCount=Bots; S->BeginnerRivalPercent=Percent; S->YardCells=Cells; S->ShieldSeconds=Shield; S->BotDecisionSeconds=Decision; S->ResourceProductionMultiplier=Production; }
};
FObject Obj() { return MakeShared<FJsonObject>(); }
FObject Decode(const FString& Text) { FObject O; FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text),O); return O; }
FString Encode(const FObject& O) { FString Text; FJsonSerializer::Serialize(O.ToSharedRef(),TJsonWriterFactory<>::Create(&Text)); return Text; }
FObject Clone(const FObject& O) { return Decode(Encode(O)); }
FObject Child(const FObject& O,const TCHAR* K) { const FObject* V=nullptr; return O&&O->TryGetObjectField(K,V)&&V?*V:FObject(); }
const FArray& Array(const FObject& O,const TCHAR* K) { static FArray Empty; const FArray* V=nullptr; return O&&O->TryGetArrayField(K,V)&&V?*V:Empty; }
double Num(const FObject& O,const TCHAR* K) { double V=0; if(O)O->TryGetNumberField(K,V); return V; }
FString Str(const FObject& O,const TCHAR* K) { FString V; if(O)O->TryGetStringField(K,V); return V; }
FObject Yard(const FObject& Save,const FString& Id) { for(const auto& V:Array(Save,TEXT("yards")))if(Str(V->AsObject(),TEXT("id"))==Id)return V->AsObject(); return nullptr; }
FObject Boosts(const FObject& Y) { return Child(Child(Child(Y,TEXT("economy")),TEXT("storePurchases")),TEXT("timedBoosts")); }
FObject Building(const FObject& Y,int32 Type) { for(const auto& V:Array(Y,TEXT("buildings")))if(Num(V->AsObject(),TEXT("type"))==Type)return V->AsObject(); return nullptr; }
bool Load(FAutomationTestBase& T,FBYMSimulation& S,const FObject& Save=nullptr) { FString Error; if(S.Initialize(Save,Error))return true; T.AddError(Error); return false; }
void SetBoosts(const FObject& Y,double Now,bool PaidProtection)
{
    FObject B=Obj(); B->SetNumberField(TEXT("version"),1); FArray Expiries;
    for(int32 I=0;I<8;++I)Expiries.Add(MakeShared<FJsonValueNumber>(I<3&&!PaidProtection?0.:Now+1000.));
    B->SetArrayField(TEXT("expires"),Expiries); Child(Child(Y,TEXT("economy")),TEXT("storePurchases"))->SetObjectField(TEXT("timedBoosts"),B);
}
void NoBoosts(FAutomationTestBase& T,const FObject& Y)
{
    const FArray& Values=Array(Boosts(Y),TEXT("expires"));
    T.TestEqual(TEXT("Beginner persistence still has all eight explicit product slots"),Values.Num(),8);
    for(const auto& V:Values)T.TestEqual(TEXT("No paid protection, combat or tools modifier remains on a beginner"),V->AsNumber(),0.);
    T.TestEqual(TEXT("The selected bot has a completed starter migration"),Num(Y,TEXT("beginnerVersion")),1.);
    T.TestEqual(TEXT("Beginner Pokeys remain at original level one"),Num(Child(Y,TEXT("monsterLevels")),TEXT("C1")),1.);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMBeginnerPaidBoostMigrationTest,"BackyardMMO.BeginnerRivals.StoreBoostMigrationClearsLongPaidProtectionOnly",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMBeginnerPaidBoostMigrationTest::RunTest(const FString& Parameters)
{
    FSettingsGuard Guard; FBYMSimulation Seed; if(!Load(*this,Seed))return false;
    FString Error; if(!Seed.AddPlayer(Player,Player,Error)){AddError(Error);return false;}
    const double Now=Num(Decode(Seed.Snapshot(Beginner,FString())),TEXT("now")); FObject Save=Seed.Serialize();
    for(const FString& Id:{Beginner,Ordinary,Player})
    {
        const FObject Y=Yard(Save,Id); SetBoosts(Y,Now,true); Y->SetNumberField(TEXT("shieldUntil"),Now+30.*86400.);
        Child(Y,TEXT("economy"))->SetNumberField(TEXT("shiny"),1234); Y->SetNumberField(TEXT("rp"),321);
    }
    // First prove this is accepted saved Store state before changing the cohort.
    FBYMSimulation Before; if(!Load(*this,Before,Save))return false; Save=Before.Serialize();
    Guard.S->BeginnerRivalPercent=15; FBYMSimulation Migrated; if(!Load(*this,Migrated,Save))return false;
    const FObject AfterSave=Migrated.Serialize(), After=Yard(AfterSave,Beginner); NoBoosts(*this,After);
    TestEqual(TEXT("Known paid multi-day protection cannot hide a permanent starter rival"),Num(After,TEXT("shieldUntil")),0.);
    TestEqual(TEXT("Clearing modifiers does not refund or erase owned Shiny"),Num(Child(After,TEXT("economy")),TEXT("shiny")),1234.);
    TestEqual(TEXT("Migration retains the rival's actual ranking points"),Num(After,TEXT("rp")),321.);
    for(const FString& Id:{Ordinary,Player})
    {
        TestEqual(TEXT("Nonselected rival and human modifiers remain unchanged"),Encode(Boosts(Yard(AfterSave,Id))),Encode(Boosts(Yard(Save,Id))));
        TestEqual(TEXT("Nonselected rival and human protection remains unchanged"),Num(Yard(AfterSave,Id),TEXT("shieldUntil")),Num(Yard(Save,Id),TEXT("shieldUntil")));
    }
    FObject ReloadSave=Clone(AfterSave), Damaged=Yard(ReloadSave,Beginner);
    Building(Damaged,20)->SetNumberField(TEXT("hp"),1234); Child(Damaged,TEXT("resources"))->SetNumberField(TEXT("goo"),123);
    const FString Cannon=Str(Building(Damaged,20),TEXT("id")); FBYMSimulation Reload; if(!Load(*this,Reload,ReloadSave))return false;
    const FObject Again=Yard(Reload.Serialize(),Beginner); NoBoosts(*this,Again);
    TestEqual(TEXT("A later load retains the cleared paid shield"),Num(Again,TEXT("shieldUntil")),0.);
    TestEqual(TEXT("Repeat loading cannot recreate a fresh undamaged beginner yard"),Num(Building(Again,20),TEXT("hp")),1234.);
    TestEqual(TEXT("Repeat loading preserves original building identity"),Str(Building(Again,20),TEXT("id")),Cannon);
    TestEqual(TEXT("Repeat loading cannot refill spent resources"),Num(Child(Again,TEXT("resources")),TEXT("goo")),123.);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMBeginnerShortShieldMigrationTest,"BackyardMMO.BeginnerRivals.StoreBoostMigrationPreservesDamageAndUnknownProtection",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMBeginnerShortShieldMigrationTest::RunTest(const FString& Parameters)
{
    FSettingsGuard Guard; Guard.S->BeginnerRivalPercent=15; FBYMSimulation Seed; if(!Load(*this,Seed))return false;
    const FObject Base=Seed.Serialize(); const double Now=Num(Decode(Seed.Snapshot(Beginner,FString())),TEXT("now"));
    for(int32 Case=0;Case<3;++Case)
    {
        FObject Save=Clone(Base), Y=Yard(Save,Beginner); const double Shield=Now+(Case==0?1800.:(Case==1?3600.:30.*86400.));
        SetBoosts(Y,Now,Case!=2); Y->SetNumberField(TEXT("shieldUntil"),Shield);
        FBYMSimulation S; if(!Load(*this,S,Save))return false; const FObject After=Yard(S.Serialize(),Beginner);
        NoBoosts(*this,After);
        TestEqual(TEXT("An already migrated beginner cannot retain newly loaded active modifiers"),Num(After,TEXT("beginnerVersion")),1.);
        TestEqual(TEXT("Short damage protection or protection without a paid marker is preserved conservatively"),Num(After,TEXT("shieldUntil")),Shield);
    }
    return true;
}
} // namespace BYMBeginnerStoreBoostMigrationTests
#endif
