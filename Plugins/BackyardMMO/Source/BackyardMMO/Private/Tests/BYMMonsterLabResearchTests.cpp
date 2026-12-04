#include "BYMSimulation.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "BYMSettings.h"
#include "Dom/JsonValue.h"
#include "Misc/AutomationTest.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"
#include <cmath>

namespace BYMMonsterLabResearchTests
{
using FObject = TSharedPtr<FJsonObject>; using FArray = TArray<TSharedPtr<FJsonValue>>;
const FString Owner(TEXT("lab-research-owner")), Other(TEXT("lab-research-other"));
const TCHAR* Types[] = {TEXT("C3"),TEXT("C4"),TEXT("C7"),TEXT("C8"),TEXT("C5"),TEXT("C9"),TEXT("C11"),TEXT("C13"),TEXT("C14"),TEXT("C12")};
const int32 Costs[10][3] = {{48000,72000,108000},{96000,128000,144000},{1000000,1500000,2000000},{2000000,3000000,4500000},{3560000,4120000,5120000},{3000000,4500000,6000000},{8000000,12000000,18000000},{10000000,15000000,22500000},{12000000,18000000,27000000},{15000000,22500000,33750000}};
const int32 Hours[10][3] = {{24,24,24},{30,30,30},{32,32,32},{36,36,36},{48,54,60},{48,48,48},{72,72,72},{96,96,96},{120,120,120},{144,144,144}};
// These bot fixtures exercise ordinary paid Monster Lab progression.
struct FSettingsGuard
{
    UBYMSettings* S = GetMutableDefault<UBYMSettings>();
    const int32 Bots = S->RivalBotCount, BeginnerPercent = S->BeginnerRivalPercent, Cells = S->YardCells, Floor = S->ResourceStorageFloor;
    const float Production = S->ResourceProductionMultiplier, Progression = S->MonsterProgressionTimeMultiplier, Construction = S->ConstructionTimeMultiplier;
    FSettingsGuard() { S->RivalBotCount=0; S->BeginnerRivalPercent = 0; S->YardCells=100; S->ResourceStorageFloor=500000000; S->ResourceProductionMultiplier=0; S->MonsterProgressionTimeMultiplier=1; S->ConstructionTimeMultiplier=1; }
    ~FSettingsGuard() { S->RivalBotCount=Bots; S->BeginnerRivalPercent = BeginnerPercent; S->YardCells=Cells; S->ResourceStorageFloor=Floor; S->ResourceProductionMultiplier=Production; S->MonsterProgressionTimeMultiplier=Progression; S->ConstructionTimeMultiplier=Construction; }
};
FObject Obj() { return MakeShared<FJsonObject>(); }
FObject Decode(const FString& Text) { FObject O; FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), O); return O; }
FString Encode(const FObject& O) { FString Text; FJsonSerializer::Serialize(O.ToSharedRef(), TJsonWriterFactory<>::Create(&Text)); return Text; }
FObject Clone(const FObject& O) { return Decode(Encode(O)); }
FObject Child(const FObject& O, const TCHAR* Key) { const FObject* P=nullptr; return O&&O->TryGetObjectField(Key,P)&&P?*P:FObject(); }
const FArray& Array(const FObject& O, const TCHAR* Key) { static FArray Empty; const FArray* A=nullptr; return O&&O->TryGetArrayField(Key,A)&&A?*A:Empty; }
double Num(const FObject& O,const TCHAR* Key) { double N=0; if(O)O->TryGetNumberField(Key,N); return N; }
FString Str(const FObject& O,const TCHAR* Key) { FString V; if(O)O->TryGetStringField(Key,V); return V; }
bool Flag(const FObject& O,const TCHAR* Key) { bool V=false; if(O)O->TryGetBoolField(Key,V); return V; }
bool Accepted(const FString& R) { return Flag(Decode(R),TEXT("ok")); }
FObject SavedYard(const FObject& Save,const FString& Id=Owner) { for(const auto& V:Array(Save,TEXT("yards")))if(Str(V->AsObject(),TEXT("id"))==Id)return V->AsObject();return nullptr; }
FObject Building(const FObject& Y,int32 Type) { for(const auto& V:Array(Y,TEXT("buildings")))if(Num(V->AsObject(),TEXT("type"))==Type)return V->AsObject();return nullptr; }
FObject Snapshot(const FBYMSimulation& S,const FString& Id=Owner,const FString& View=FString()) { return Decode(S.Snapshot(Id,View)); }
FObject Home(const FBYMSimulation& S) { return Child(Snapshot(S),TEXT("home")); }
FObject Lab(const FBYMSimulation& S) { return Child(Home(S),TEXT("lab")); }
FObject Power(const FBYMSimulation& S,const FString& Type) { const FObject L=Lab(S); for(const auto& V:Array(L,TEXT("powers")))if(Str(V->AsObject(),TEXT("type"))==Type)return V->AsObject();return nullptr; }
FObject Job(const FBYMSimulation& S) { return Child(Lab(S),TEXT("job")); }
double Putty(const FBYMSimulation& S) { return Num(Child(Home(S),TEXT("resources")),TEXT("putty")); }
double Shiny(const FBYMSimulation& S) { return Num(Child(Home(S),TEXT("shop")),TEXT("shiny")); }
FObject Request(const FBYMSimulation& S,const FString& Type=TEXT("C3"))
{
    const FObject L=Lab(S),P=Power(S,Type),J=Child(L,TEXT("job"));FObject R=Obj();
    R->SetStringField(TEXT("building"),Str(L,TEXT("building")));R->SetNumberField(TEXT("revision"),Num(L,TEXT("revision")));
    R->SetStringField(TEXT("type"),Type);R->SetNumberField(TEXT("targetLevel"),Num(P,TEXT("targetLevel")));R->SetNumberField(TEXT("maxPutty"),Num(P,TEXT("putty")));
    R->SetNumberField(TEXT("maxPrice"),Str(J,TEXT("id")).IsEmpty()?Num(P,TEXT("instantPrice")):Num(J,TEXT("finishPrice")));
    R->SetStringField(TEXT("job"),Str(J,TEXT("id")));R->SetNumberField(TEXT("minRefund"),Num(J,TEXT("refundPutty")));return R;
}
bool Do(FBYMSimulation& S,const TCHAR* Op,const FObject& P=FObject()) { return Accepted(S.Execute(Owner,Op,Encode(P?P:Request(S)))); }
bool Load(FAutomationTestBase& T,FBYMSimulation& S,const FObject& Save)
{ FString Error;if(!S.Initialize(Save,Error)){T.AddError(Error);return false;}S.Tick(Num(SavedYard(Save),TEXT("lastEconomy")),0);return true; }
FObject Fixture(FAutomationTestBase& T,int32 LabLevel=3)
{
    FBYMSimulation Seed;FString Error;
    if(!Seed.Initialize(nullptr,Error)||!Seed.AddPlayer(Owner,Owner,Error)||!Seed.AddPlayer(Other,Other,Error)){T.AddError(Error);return nullptr;}
    FObject Save=Seed.Serialize(),Y=SavedYard(Save);const double Epoch=Num(Snapshot(Seed),TEXT("now"))+600.;
    for(const auto& V:Array(Save,TEXT("yards"))){V->AsObject()->SetNumberField(TEXT("lastEconomy"),Epoch);V->AsObject()->SetNumberField(TEXT("shieldUntil"),0);Child(V->AsObject(),TEXT("economy"))->SetArrayField(TEXT("mushrooms"),FArray());}
    Child(Y,TEXT("economy"))->SetNumberField(TEXT("shiny"),1000000);Child(Y,TEXT("resources"))->SetNumberField(TEXT("putty"),500000000);
    for(const TCHAR* Type:Types)Child(Y,TEXT("monsterLevels"))->SetNumberField(Type,4);
    FObject L=Clone(Building(Y,13));L->SetStringField(TEXT("id"),TEXT("research-lab"));L->SetNumberField(TEXT("type"),116);L->SetNumberField(TEXT("level"),LabLevel);L->SetNumberField(TEXT("targetLevel"),LabLevel);
    L->SetNumberField(TEXT("x"),1);L->SetNumberField(TEXT("y"),1);L->SetNumberField(TEXT("hp"),LabLevel==3?24000:(LabLevel==2?16000:9000));
    FArray Bs=Array(Y,TEXT("buildings"));Bs.Add(MakeShared<FJsonValueObject>(L));Y->SetArrayField(TEXT("buildings"),Bs);return Save;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMLabAllPowersResearchTest,"BackyardMMO.MonsterLab.AllThirtySourceResearchLevels",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMLabAllPowersResearchTest::RunTest(const FString& Parameters)
{
    FSettingsGuard Guard;FObject Save=Fixture(*this);if(!Save)return false;FBYMSimulation S;if(!Load(*this,S,Save))return false;
    TestEqual(TEXT("All ten original powers are discoverable"),Array(Lab(S),TEXT("powers")).Num(),10);
    const double XP=Num(SavedYard(S.Serialize()),TEXT("earnedExperience"));
    for(int32 I=0;I<10;++I)for(int32 Level=1;Level<=3;++Level)
    {
        const FObject P=Power(S,Types[I]);const double Before=Putty(S),Now=Num(Snapshot(S),TEXT("now"));
        TestEqual(TEXT("Original source Putty price"),Num(P,TEXT("putty")),static_cast<double>(Costs[I][Level-1]));
        TestEqual(TEXT("Original source duration"),Num(P,TEXT("seconds")),static_cast<double>(Hours[I][Level-1]*3600));
        TestEqual(TEXT("Monster training requirement"),Num(P,TEXT("requiredMonsterLevel")),static_cast<double>(Level+1));
        const FObject Old=Request(S,Types[I]);if(!TestTrue(TEXT("Host starts one real power job"),Do(S,TEXT("labStart"),Old)))return false;
        TestEqual(TEXT("Host charges source Putty once"),Putty(S),Before-Costs[I][Level-1]);
        TestEqual(TEXT("Research starts with absolute source expiry"),Num(Job(S),TEXT("readyAt")),Now+Hours[I][Level-1]*3600.);
        TestFalse(TEXT("Same start request cannot replay"),Do(S,TEXT("labStart"),Old));
        S.Tick(Num(Job(S),TEXT("readyAt"))-.01,0);TestEqual(TEXT("Power not granted before expiry"),Num(Power(S,Types[I]),TEXT("level")),static_cast<double>(Level-1));
        S.Tick(Num(Job(S),TEXT("readyAt")),0);TestEqual(TEXT("Power granted at exact expiry"),Num(Power(S,Types[I]),TEXT("level")),static_cast<double>(Level));
        TestTrue(TEXT("Completed job clears exactly once"),Str(Job(S),TEXT("id")).IsEmpty());
    }
    TestEqual(TEXT("Power research never awards building XP"),Num(SavedYard(S.Serialize()),TEXT("earnedExperience")),XP);
    for(const TCHAR* Type:Types)TestFalse(TEXT("Level3 has no fourth power purchase"),Flag(Power(S,Type),TEXT("canStart")));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMLabAuthorityTest,"BackyardMMO.MonsterLab.AuthorityPrerequisitesAndSingleJob",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMLabAuthorityTest::RunTest(const FString& Parameters)
{
    FSettingsGuard Guard;FObject Save=Fixture(*this,1);if(!Save)return false;FObject Y=SavedYard(Save);
    // Make Lab level2 genuinely affordable and unlocked before testing that
    // active research, rather than an unrelated prerequisite, blocks upgrading.
    FObject Town=Building(Y,14);Town->SetNumberField(TEXT("level"),6);Town->SetNumberField(TEXT("targetLevel"),6);Town->SetNumberField(TEXT("hp"),200000);
    FObject Locker=Building(Y,8);Locker->SetNumberField(TEXT("level"),4);Locker->SetNumberField(TEXT("targetLevel"),4);Locker->SetNumberField(TEXT("hp"),64000);
    FObject Academy=Clone(Building(Y,13));Academy->SetStringField(TEXT("id"),TEXT("lab-prerequisite-academy"));Academy->SetNumberField(TEXT("type"),26);Academy->SetNumberField(TEXT("level"),3);Academy->SetNumberField(TEXT("targetLevel"),3);Academy->SetNumberField(TEXT("hp"),14000);Academy->SetNumberField(TEXT("x"),8);Academy->SetNumberField(TEXT("y"),1);
    FArray Buildings=Array(Y,TEXT("buildings"));Buildings.Add(MakeShared<FJsonValueObject>(Academy));Y->SetArrayField(TEXT("buildings"),Buildings);
    Child(Y,TEXT("resources"))->SetNumberField(TEXT("twigs"),400000);Child(Y,TEXT("resources"))->SetNumberField(TEXT("pebbles"),400000);
    Child(Y,TEXT("monsterLevels"))->RemoveField(TEXT("C3"));FBYMSimulation Locked;if(!Load(*this,Locked,Save))return false;
    TestFalse(TEXT("Locked species cannot research"),Do(Locked,TEXT("labStart")));TestFalse(TEXT("Shiny cannot bypass Locker unlock"),Do(Locked,TEXT("labInstant")));
    Child(Y,TEXT("monsterLevels"))->SetNumberField(TEXT("C3"),1);FBYMSimulation Untrained;if(!Load(*this,Untrained,Save))return false;
    TestFalse(TEXT("Power requires monster training level2"),Do(Untrained,TEXT("labStart")));TestFalse(TEXT("Shiny cannot bypass training prerequisite"),Do(Untrained,TEXT("labInstant")));
    Child(Y,TEXT("monsterLevels"))->SetNumberField(TEXT("C3"),4);FBYMSimulation S;if(!Load(*this,S,Save))return false;
    TestTrue(TEXT("Lab upgrade is otherwise affordable and unlocked"),Flag(Building(Child(Snapshot(S),TEXT("yard")),116),TEXT("canUpgrade")));
    const double Before=Putty(S);FObject P=Request(S);P->SetStringField(TEXT("building"),TEXT("someone-elses-lab"));TestFalse(TEXT("Another Lab identity rejected"),Do(S,TEXT("labStart"),P));
    P=Request(S);P->SetNumberField(TEXT("revision"),.5);TestFalse(TEXT("Fractional revision rejected"),Do(S,TEXT("labStart"),P));
    P=Request(S);P->SetNumberField(TEXT("targetLevel"),3);TestFalse(TEXT("Power levels cannot be skipped"),Do(S,TEXT("labStart"),P));
    P=Request(S);P->SetNumberField(TEXT("maxPutty"),47999);TestFalse(TEXT("Price cap below source cost rejected"),Do(S,TEXT("labStart"),P));
    P=Request(S);P->SetStringField(TEXT("type"),TEXT("C1"));TestFalse(TEXT("Unsupported species cannot research"),Do(S,TEXT("labStart"),P));
    TestEqual(TEXT("Rejected actions never spend Putty"),Putty(S),Before);
    TestTrue(TEXT("Owner can start valid first power"),Do(S,TEXT("labStart")));const FString JobId=Str(Job(S),TEXT("id"));
    TestFalse(TEXT("Second power cannot replace the paid job"),Do(S,TEXT("labStart"),Request(S,TEXT("C4"))));
    TestFalse(TEXT("Instant power cannot discard a paid job"),Do(S,TEXT("labInstant"),Request(S,TEXT("C4"))));TestEqual(TEXT("Paid job identity survives rejection"),Str(Job(S),TEXT("id")),JobId);
    FObject Upgrade=Obj();Upgrade->SetStringField(TEXT("building"),TEXT("research-lab"));const FObject Rejection=Decode(S.Execute(Owner,TEXT("upgrade"),Encode(Upgrade)));TestFalse(TEXT("Active research blocks Lab building upgrade"),Flag(Rejection,TEXT("ok")));TestTrue(TEXT("Research itself is the upgrade rejection"),Str(Rejection,TEXT("error")).Contains(TEXT("research")));
    TestTrue(TEXT("Paid active power can finish explicitly"),Do(S,TEXT("labFinish")));TestFalse(TEXT("Lab1 cannot start power2"),Do(S,TEXT("labStart")));TestFalse(TEXT("Shiny cannot bypass Lab level"),Do(S,TEXT("labInstant")));
    const FObject Foreign=Child(Snapshot(S,Other,Owner),TEXT("yard"));TestFalse(TEXT("Scouts do not receive private Lab research"),Foreign->HasField(TEXT("lab")));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMLabInstantTest,"BackyardMMO.MonsterLab.InstantUsesOriginalFormulaAndOnlyBypassesPutty",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMLabInstantTest::RunTest(const FString& Parameters)
{
    FSettingsGuard Guard;FObject Save=Fixture(*this);if(!Save)return false;Child(SavedYard(Save),TEXT("resources"))->SetNumberField(TEXT("putty"),0);FBYMSimulation S;if(!Load(*this,S,Save))return false;
    for(int32 I=0;I<10;++I)for(int32 Level=1;Level<=3;++Level)
    {
        const double Seconds=Hours[I][Level-1]*3600.;const double Expected=FMath::Min(std::ceil(Seconds*20./3600.),std::floor(std::sqrt(Seconds*.8)))+std::ceil(std::pow(std::sqrt(Costs[I][Level-1]/2.),.75));
        TestEqual(TEXT("Original full-time plus Putty instant formula"),Num(Power(S,Types[I]),TEXT("instantPrice")),Expected);
        TestFalse(TEXT("No Putty means ordinary research is unavailable"),Flag(Power(S,Types[I]),TEXT("canStart")));TestTrue(TEXT("Instant offer bypasses only missing Putty"),Flag(Power(S,Types[I]),TEXT("canInstant")));
        FObject P=Request(S,Types[I]);P->SetNumberField(TEXT("maxPrice"),Expected-1);TestFalse(TEXT("Instant price cap is enforced"),Do(S,TEXT("labInstant"),P));P=Request(S,Types[I]);const double Before=Shiny(S);
        TestTrue(TEXT("Original instant purchase succeeds"),Do(S,TEXT("labInstant"),P));TestEqual(TEXT("Shiny charged exactly once"),Shiny(S),Before-Expected);TestEqual(TEXT("Instant research spends no Putty"),Putty(S),0.);TestEqual(TEXT("Instant completes the requested level"),Num(Power(S,Types[I]),TEXT("level")),static_cast<double>(Level));TestTrue(TEXT("Instant does not start a background job"),Str(Job(S),TEXT("id")).IsEmpty());TestFalse(TEXT("Instant request cannot replay"),Do(S,TEXT("labInstant"),P));
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMLabCancelTest,"BackyardMMO.MonsterLab.CancelRefundIdentityAndStorageConsent",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMLabCancelTest::RunTest(const FString& Parameters)
{
    FSettingsGuard Guard;FObject Save=Fixture(*this);if(!Save)return false;FBYMSimulation S;if(!Load(*this,S,Save))return false;
    const double Before=Putty(S),XP=Num(SavedYard(S.Serialize()),TEXT("earnedExperience"));TestTrue(TEXT("Start paid research"),Do(S,TEXT("labStart")));
    FObject P=Request(S),Bad=Clone(P);Bad->SetStringField(TEXT("job"),TEXT("obsolete-job"));TestFalse(TEXT("Cancellation rejects wrong job"),Do(S,TEXT("labCancel"),Bad));
    TestTrue(TEXT("Current job cancellation succeeds"),Do(S,TEXT("labCancel"),P));TestEqual(TEXT("Original full Putty refund"),Putty(S),Before);TestEqual(TEXT("Cancellation grants no power"),Num(Power(S,TEXT("C3")),TEXT("level")),0.);TestFalse(TEXT("Refund cannot replay"),Do(S,TEXT("labCancel"),P));
    TestTrue(TEXT("A new paid job can start"),Do(S,TEXT("labStart")));P=Request(S);const double Capacity=Num(Home(S),TEXT("storageCapacity"));Save=S.Serialize();Child(SavedYard(Save),TEXT("resources"))->SetNumberField(TEXT("putty"),Capacity-10);FBYMSimulation Full;if(!Load(*this,Full,Save))return false;
    TestEqual(TEXT("Quote shows refund fitting storage"),Num(Job(Full),TEXT("refundPutty")),10.);TestEqual(TEXT("Quote discloses Putty overflow"),Num(Job(Full),TEXT("lostPutty")),47990.);
    TestFalse(TEXT("Old full-refund consent cannot lose more Putty"),Do(Full,TEXT("labCancel"),P));TestTrue(TEXT("New explicit limited-refund consent succeeds"),Do(Full,TEXT("labCancel")));TestEqual(TEXT("Refund remains inside storage"),Putty(Full),Capacity);TestEqual(TEXT("Cancelled research still has no XP"),Num(SavedYard(Full.Serialize()),TEXT("earnedExperience")),XP);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMLabFinishTest,"BackyardMMO.MonsterLab.FinishQuoteIntegerBoundaryAndReplay",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMLabFinishTest::RunTest(const FString& Parameters)
{
    FSettingsGuard Guard;FObject Save=Fixture(*this);if(!Save)return false;FBYMSimulation S;if(!Load(*this,S,Save))return false;TestTrue(TEXT("Start source research"),Do(S,TEXT("labStart")));
    const double Deadline=Num(Job(S),TEXT("readyAt"));S.Tick(Deadline-301.01,0);TestEqual(TEXT("301 source seconds has a paid quote"),Num(Job(S),TEXT("finishPrice")),2.);
    FObject P=Request(S);P->SetNumberField(TEXT("maxPrice"),0);TestFalse(TEXT("Paid finish cannot forge free price"),Do(S,TEXT("labFinish"),P));S.Tick(Deadline-300.99,0);TestEqual(TEXT("Source integer remaining300 receives free finish"),Num(Job(S),TEXT("finishPrice")),0.);
    const double Before=Shiny(S);P=Request(S);TestTrue(TEXT("Free SP4 finish succeeds"),Do(S,TEXT("labFinish"),P));TestEqual(TEXT("Free finish spends no Shiny"),Shiny(S),Before);TestEqual(TEXT("Free finish grants exactly one power level"),Num(Power(S,TEXT("C3")),TEXT("level")),1.);TestFalse(TEXT("Finished job cannot replay"),Do(S,TEXT("labFinish"),P));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMLabClockTest,"BackyardMMO.MonsterLab.AbsoluteClockDamageBattleAndReload",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMLabClockTest::RunTest(const FString& Parameters)
{
    FSettingsGuard Guard;Guard.S->MonsterProgressionTimeMultiplier=.01f;FObject Save=Fixture(*this);if(!Save)return false;FBYMSimulation S;if(!Load(*this,S,Save))return false;TestTrue(TEXT("Start research using configured clock"),Do(S,TEXT("labStart")));
    const double Deadline=Num(Job(S),TEXT("readyAt"));Save=S.Serialize();Building(SavedYard(Save),116)->SetNumberField(TEXT("hp"),0);FBYMSimulation Damaged;if(!Load(*this,Damaged,Save))return false;
    TestFalse(TEXT("Destroyed Lab cannot open its commands"),Flag(Lab(Damaged),TEXT("canOpen")));TestFalse(TEXT("Destroyed Lab cannot cancel"),Do(Damaged,TEXT("labCancel")));TestEqual(TEXT("Reload preserves absolute deadline"),Num(Job(Damaged),TEXT("readyAt")),Deadline);
    Damaged.Tick(Deadline,0);TestEqual(TEXT("Existing power completes despite destroyed Lab"),Num(Power(Damaged,TEXT("C3")),TEXT("level")),1.);TestTrue(TEXT("Damaged expiry clears job"),Str(Job(Damaged),TEXT("id")).IsEmpty());
    FBYMSimulation Reload;if(!Load(*this,Reload,Damaged.Serialize()))return false;TestEqual(TEXT("Completed power survives reload"),Num(Power(Reload,TEXT("C3")),TEXT("level")),1.);
    Save=Fixture(*this);if(!Save)return false;Child(SavedYard(Save),TEXT("army"))->SetNumberField(TEXT("C1"),1);FBYMSimulation Battling;if(!Load(*this,Battling,Save))return false;TestTrue(TEXT("Research can start before invasion"),Do(Battling,TEXT("labStart")));FObject Invade=Obj();Invade->SetStringField(TEXT("target"),Other);TestTrue(TEXT("Owner can begin an ordinary invasion"),Accepted(Battling.Execute(Owner,TEXT("invade"),Encode(Invade))));
    TestFalse(TEXT("Battle blocks changing current research"),Do(Battling,TEXT("labCancel")));Battling.Tick(Num(Job(Battling),TEXT("readyAt")),0);TestEqual(TEXT("Research clock still completes through battle"),Num(Power(Battling,TEXT("C3")),TEXT("level")),1.);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMLabSaveTest,"BackyardMMO.MonsterLab.OptionalSchemaStrictJobsAndPrivacy",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMLabSaveTest::RunTest(const FString& Parameters)
{
    FSettingsGuard Guard;FObject Save=Fixture(*this);if(!Save)return false;SavedYard(Save)->RemoveField(TEXT("lab"));FBYMSimulation Old;if(!Load(*this,Old,Save))return false;TestEqual(TEXT("Previous schema5 saves start without granted powers"),Num(Power(Old,TEXT("C3")),TEXT("level")),0.);TestTrue(TEXT("Old yard starts new research"),Do(Old,TEXT("labStart")));Save=Old.Serialize();
    const double Deadline=Num(Job(Old),TEXT("readyAt"));FBYMSimulation Roundtrip;if(!Load(*this,Roundtrip,Save))return false;TestEqual(TEXT("Paid job ID survives saved state"),Str(Job(Roundtrip),TEXT("id")),Str(Job(Old),TEXT("id")));TestEqual(TEXT("Paid expiry survives saved state"),Num(Job(Roundtrip),TEXT("readyAt")),Deadline);
    for(int32 Case=0;Case<13;++Case)
    {
        FObject Bad=Clone(Save),Y=SavedYard(Bad),State=Child(Y,TEXT("lab")),J=Child(State,TEXT("job"));
        if(Case==0)State->SetNumberField(TEXT("version"),2);if(Case==1)State->SetNumberField(TEXT("revision"),.5);if(Case==2)Child(State,TEXT("powers"))->SetNumberField(TEXT("C1"),1);
        if(Case==3)Child(State,TEXT("powers"))->SetNumberField(TEXT("C4"),4);if(Case==4)J->SetStringField(TEXT("building"),TEXT("foreign-lab"));if(Case==5)J->SetNumberField(TEXT("puttyPaid"),1);
        if(Case==6)J->SetNumberField(TEXT("targetLevel"),2);if(Case==7)J->SetNumberField(TEXT("readyAt"),Num(J,TEXT("startedAt")));if(Case==8)J->SetStringField(TEXT("readyAt"),TEXT("forever"));
        if(Case==9)J->SetStringField(TEXT("id"),TEXT(""));if(Case==10)Child(Y,TEXT("monsterLevels"))->SetNumberField(TEXT("C3"),1);if(Case==11)J->SetNumberField(TEXT("readyAt"),Num(J,TEXT("startedAt"))+86400.*101.);if(Case==12)J->SetNumberField(TEXT("readyAt"),Num(J,TEXT("startedAt"))+1.);
        FBYMSimulation Invalid;FString Error;TestFalse(TEXT("Malformed optional Lab state refuses world startup"),Invalid.Initialize(Bad,Error));TestTrue(TEXT("Rejected Lab state reports its cause"),Error.Contains(TEXT("Monster Lab")));TestFalse(TEXT("Failed initialization never enables Lab authority"),Accepted(Invalid.Execute(Owner,TEXT("labStart"),Encode(Request(Old)))));
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMLabConstructionTest,"BackyardMMO.MonsterLab.SourceConstructionAndThreeBuildingLevels",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMLabConstructionTest::RunTest(const FString& Parameters)
{
    FSettingsGuard Guard;FObject Save=Fixture(*this,1);if(!Save)return false;FObject Y=SavedYard(Save);
    FArray Buildings;for(const auto& V:Array(Y,TEXT("buildings")))if(Num(V->AsObject(),TEXT("type"))!=116)Buildings.Add(V);Y->SetArrayField(TEXT("buildings"),Buildings);
    FObject Academy=Clone(Building(Y,13));Academy->SetStringField(TEXT("id"),TEXT("lab-construction-academy"));Academy->SetNumberField(TEXT("type"),26);Academy->SetNumberField(TEXT("x"),8);Academy->SetNumberField(TEXT("y"),1);Buildings.Add(MakeShared<FJsonValueObject>(Academy));Y->SetArrayField(TEXT("buildings"),Buildings);
    Child(Y,TEXT("resources"))->SetNumberField(TEXT("twigs"),1000000);Child(Y,TEXT("resources"))->SetNumberField(TEXT("pebbles"),1000000);
    auto SetLevel=[](const FObject& Yard,int32 Type,int32 Level,double HP){FObject B=Building(Yard,Type);B->SetNumberField(TEXT("level"),Level);B->SetNumberField(TEXT("targetLevel"),Level);B->SetNumberField(TEXT("hp"),HP);};
    SetLevel(Y,14,4,42000);SetLevel(Y,8,3,32000);SetLevel(Y,26,2,10000);
    FObject Build=Obj();Build->SetNumberField(TEXT("type"),116);Build->SetNumberField(TEXT("x"),1);Build->SetNumberField(TEXT("y"),1);
    FBYMSimulation S;if(!Load(*this,S,Save))return false;
    TestFalse(TEXT("Original Lab cannot be built before Town Hall5"),Accepted(S.Execute(Owner,TEXT("build"),Encode(Build))));
    TestFalse(TEXT("An unavailable Lab is not silently placed"),Building(SavedYard(S.Serialize()),116).IsValid());
    SetLevel(Y,14,5,94000);if(!Load(*this,S,Save))return false;
    const int32 Prices[3]={100000,300000,600000},Seconds[3]={10800,43200,86400},Health[3]={9000,16000,24000};
    FString LabId;
    for(int32 Level=1;Level<=3;++Level)
    {
        FObject Command=Level==1?Build:Obj();if(Level>1)Command->SetStringField(TEXT("building"),LabId);
        if(Level>1)
        {
            TestFalse(TEXT("Next Lab level enforces its original prerequisites"),Accepted(S.Execute(Owner,TEXT("upgrade"),Encode(Command))));
            Save=S.Serialize();Y=SavedYard(Save);SetLevel(Y,14,Level+4,Level==2?200000:300000);
            if(!Load(*this,S,Save))return false;
            TestFalse(TEXT("Town Hall alone does not bypass Locker or Academy requirements"),Accepted(S.Execute(Owner,TEXT("upgrade"),Encode(Command))));
            if(Level==2)
            {
                SetLevel(Y,8,4,64000);if(!Load(*this,S,Save))return false;
                TestFalse(TEXT("Original Academy3 gate remains after Locker4"),Accepted(S.Execute(Owner,TEXT("upgrade"),Encode(Command))));
            }
            SetLevel(Y,26,Level+1,Level==2?14000:20000);if(!Load(*this,S,Save))return false;
        }
        const double Twigs=Num(Child(Home(S),TEXT("resources")),TEXT("twigs")),Pebbles=Num(Child(Home(S),TEXT("resources")),TEXT("pebbles"));
        if(!TestTrue(TEXT("Eligible original Lab action starts through host build/upgrade command"),Accepted(S.Execute(Owner,Level==1?TEXT("build"):TEXT("upgrade"),Encode(Command)))))return false;
        FObject LabBuilding=Building(Child(Snapshot(S),TEXT("yard")),116);LabId=Str(LabBuilding,TEXT("id"));
        TestEqual(TEXT("Original Twigs charge is exact"),Num(Child(Home(S),TEXT("resources")),TEXT("twigs")),Twigs-Prices[Level-1]);
        TestEqual(TEXT("Original Pebbles charge is exact"),Num(Child(Home(S),TEXT("resources")),TEXT("pebbles")),Pebbles-Prices[Level-1]);
        TestEqual(TEXT("Source duration is retained in real paid work"),Num(LabBuilding,TEXT("workRemaining")),static_cast<double>(Seconds[Level-1]));
        TestEqual(TEXT("Construction does not grant the target level early"),Num(LabBuilding,TEXT("level")),static_cast<double>(Level-1));
        TestFalse(TEXT("Unfinished Lab cannot open research"),Flag(Lab(S),TEXT("canOpen")));TestFalse(TEXT("Research command cannot bypass unfinished construction"),Do(S,TEXT("labStart")));
        const FObject Workers=Child(Child(Snapshot(S),TEXT("yard")),TEXT("workers"));FObject Assigned;
        for(const auto& V:Array(Workers,TEXT("entries")))if(Str(V->AsObject(),TEXT("task"))==LabId)Assigned=V->AsObject();
        if(!TestTrue(TEXT("Original building work has an actual assigned worker"),Assigned.IsValid()))return false;
        const double Arrival=Num(Assigned,TEXT("arrivalAt")),Ready=Num(LabBuilding,TEXT("workReadyAt"));
        TestEqual(TEXT("Worker travel precedes the complete original work duration"),Ready,FMath::Max(Num(Snapshot(S),TEXT("now")),Arrival)+Seconds[Level-1]);
        S.Tick(Ready-.01,0);TestEqual(TEXT("Lab does not complete just before its worker deadline"),Num(Building(Child(Snapshot(S),TEXT("yard")),116),TEXT("level")),static_cast<double>(Level-1));
        S.Tick(Ready,0);LabBuilding=Building(Child(Snapshot(S),TEXT("yard")),116);
        TestEqual(TEXT("Actual worker completes the next source Lab level"),Num(LabBuilding,TEXT("level")),static_cast<double>(Level));
        TestEqual(TEXT("Completed Lab has its original full health"),Num(LabBuilding,TEXT("hp")),static_cast<double>(Health[Level-1]));
        TestTrue(TEXT("Completed Lab opens its real management UI"),Flag(Lab(S),TEXT("canOpen")));
        TestTrue(TEXT("The completed Lab permits its next trained power"),Flag(Power(S,TEXT("C3")),TEXT("canStart")));
        TestTrue(TEXT("A real power purchase works on the newly completed Lab"),Do(S,TEXT("labInstant")));
        TestEqual(TEXT("New Lab grants only the chosen researched power level"),Num(Power(S,TEXT("C3")),TEXT("level")),static_cast<double>(Level));
        FObject Second=Clone(Build);Second->SetNumberField(TEXT("x"),20);const FObject Reply=Decode(S.Execute(Owner,TEXT("build"),Encode(Second)));
        TestFalse(TEXT("Original single-Lab limit survives construction completion"),Flag(Reply,TEXT("ok")));TestTrue(TEXT("Second Lab is refused by quantity, not a busy worker"),Str(Reply,TEXT("error")).Contains(TEXT("quantity")));
        TestEqual(TEXT("Lab completion releases the construction worker"),Num(Child(Child(Snapshot(S),TEXT("yard")),TEXT("workers")),TEXT("busy")),0.);
    }
    TestFalse(TEXT("The three-level source Lab has no fourth upgrade"),Flag(Building(Child(Snapshot(S),TEXT("yard")),116),TEXT("upgradeAvailable")));
    TestEqual(TEXT("Actually constructed Lab3 is written to host world save"),Num(Building(SavedYard(S.Serialize()),116),TEXT("level")),3.);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMLabRivalTest,"BackyardMMO.MonsterLab.RivalsUsePaidResearchAndReserve",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMLabRivalTest::RunTest(const FString& Parameters)
{
    FSettingsGuard Guard;FObject Save=Fixture(*this);if(!Save)return false;FObject Y=SavedYard(Save);Y->SetBoolField(TEXT("bot"),true);Y->SetNumberField(TEXT("layoutRevision"),1);Y->SetNumberField(TEXT("decisions"),30);Y->SetNumberField(TEXT("nextDecision"),0);
    for(const TCHAR* Type:Types)Child(Y,TEXT("monsterLevels"))->SetNumberField(Type,FString(Type)==TEXT("C3")?2:1);
    Child(Y,TEXT("resources"))->SetNumberField(TEXT("putty"),64000);Guard.S->RivalBotCount=1;FBYMSimulation S;if(!Load(*this,S,Save))return false;const double Start=Num(Snapshot(S),TEXT("now"));S.Tick(Start+.01,60.f);
    TestEqual(TEXT("Rival starts an eligible real source power"),Str(Job(S),TEXT("type")),FString(TEXT("C3")));TestEqual(TEXT("Rival pays48000Putty leavingquarterreserve"),Putty(S),16000.);TestEqual(TEXT("Rival ordinary revision increments"),Num(Lab(S),TEXT("revision")),1.);
    FBYMSimulation Reload;if(!Load(*this,Reload,S.Serialize()))return false;TestEqual(TEXT("Rival research persists with ordinary job identity"),Str(Job(Reload),TEXT("id")),Str(Job(S),TEXT("id")));
    Child(Y,TEXT("resources"))->SetNumberField(TEXT("putty"),63999);FBYMSimulation Poor;if(!Load(*this,Poor,Save))return false;Poor.Tick(Start+.01,60.f);TestTrue(TEXT("Rival refuses research belowquarterreserve"),Str(Job(Poor),TEXT("id")).IsEmpty());TestEqual(TEXT("Reserve refusal does not grant a power"),Num(Power(Poor,TEXT("C3")),TEXT("level")),0.);
    return true;
}
}
#endif
