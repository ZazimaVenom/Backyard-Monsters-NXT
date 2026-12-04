#include "BYMSimulation.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "BYMBuildingAnimation.h"
#include "BYMSettings.h"
#include "Dom/JsonValue.h"
#include "Misc/AutomationTest.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"
#include <cmath>
namespace BYMProductionOverdriveTests
{
using FObject=TSharedPtr<FJsonObject>;using FArray=TArray<TSharedPtr<FJsonValue>>;
const FString Owner(TEXT("production-overdrive"));
const TCHAR* Keys[]={TEXT("twigs"),TEXT("pebbles"),TEXT("putty"),TEXT("goo")};
// These bot fixtures exercise ordinary paid production boosts.
struct FSettingsGuard
{
    UBYMSettings* S=GetMutableDefault<UBYMSettings>();
    const int32 Bots=S->RivalBotCount,BeginnerPercent=S->BeginnerRivalPercent,Cells=S->YardCells,Floor=S->ResourceStorageFloor;
    const float Production=S->ResourceProductionMultiplier;
    FSettingsGuard(){S->RivalBotCount=0;S->BeginnerRivalPercent=0;S->YardCells=100;S->ResourceStorageFloor=100000;S->ResourceProductionMultiplier=1;}
    ~FSettingsGuard(){S->RivalBotCount=Bots;S->BeginnerRivalPercent=BeginnerPercent;S->YardCells=Cells;S->ResourceStorageFloor=Floor;S->ResourceProductionMultiplier=Production;}
};
FObject Obj(){return MakeShared<FJsonObject>();}
FObject Decode(const FString& Text){FObject O;FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text),O);return O;}
FString Encode(const FObject& O){FString Text;FJsonSerializer::Serialize(O.ToSharedRef(),TJsonWriterFactory<>::Create(&Text));return Text;}
FObject Clone(const FObject& O){return Decode(Encode(O));}
FObject Child(const FObject& O,const TCHAR* K){const FObject* P=nullptr;return O&&O->TryGetObjectField(K,P)&&P?*P:FObject();}
const FArray& Array(const FObject& O,const TCHAR* K){static FArray Empty;const FArray* A=nullptr;return O&&O->TryGetArrayField(K,A)&&A?*A:Empty;}
double Num(const FObject& O,const TCHAR* K){double N=0;if(O)O->TryGetNumberField(K,N);return N;}
FString Str(const FObject& O,const TCHAR* K){FString V;if(O)O->TryGetStringField(K,V);return V;}
bool Flag(const FObject& O,const TCHAR* K){bool B=false;if(O)O->TryGetBoolField(K,B);return B;}
FObject Snapshot(const FBYMSimulation& S){return Decode(S.Snapshot(Owner,FString()));}
FObject Home(const FBYMSimulation& S){return Child(Snapshot(S),TEXT("home"));}
FObject Yard(const FObject& Save){for(const auto& V:Array(Save,TEXT("yards")))if(Str(V->AsObject(),TEXT("id"))==Owner)return V->AsObject();return nullptr;}
FObject Building(const FObject& Y,int32 Type){for(const auto& V:Array(Y,TEXT("buildings")))if(Num(V->AsObject(),TEXT("type"))==Type)return V->AsObject();return nullptr;}
FObject Visible(const FBYMSimulation& S,int32 Type){return Building(Child(Snapshot(S),TEXT("yard")),Type);}
FObject Shop(const FBYMSimulation& S){return Child(Home(S),TEXT("shop"));}
FObject Product(const FBYMSimulation& S){const FObject Store=Shop(S);for(const auto& V:Array(Store,TEXT("products")))if(Str(V->AsObject(),TEXT("code"))==TEXT("POD"))return V->AsObject();return nullptr;}
FObject Request(const FBYMSimulation& S){FObject R=Obj(),P=Product(S);R->SetStringField(TEXT("code"),TEXT("POD"));R->SetNumberField(TEXT("revision"),Num(P,TEXT("revision")));R->SetNumberField(TEXT("maxPrice"),Num(P,TEXT("price")));return R;}
bool Buy(FBYMSimulation& S,const FObject& R=FObject()){return Flag(Decode(S.Execute(Owner,TEXT("shopBuy"),Encode(R?R:Request(S)))),TEXT("ok"));}
bool Load(FAutomationTestBase& T,FBYMSimulation& S,const FObject& Save)
{FString Error;if(!S.Initialize(Save,Error)){T.AddError(Error);return false;}S.Tick(Num(Yard(Save),TEXT("lastEconomy")),0);return true;}
FObject Fixture(FAutomationTestBase& T,bool MapReady=false)
{
    FBYMSimulation Seed;FString Error;if(!Seed.Initialize(nullptr,Error)||!Seed.AddPlayer(Owner,Owner,Error)){T.AddError(Error);return nullptr;}
    FObject Save=Seed.Serialize(),Y=Yard(Save);const double Anchor=Num(Y,TEXT("lastEconomy"))+120.;Y->SetNumberField(TEXT("lastEconomy"),Anchor);
    for(const auto& P:Array(Child(Save,TEXT("worldMap")),TEXT("players")))P->AsObject()->SetNumberField(TEXT("productionAt"),Anchor);
    Child(Y,TEXT("economy"))->SetArrayField(TEXT("mushrooms"),FArray());Child(Y,TEXT("economy"))->SetNumberField(TEXT("shiny"),1000);
    for(const TCHAR* Key:Keys)Child(Y,TEXT("resources"))->SetNumberField(Key,0);
    FArray Buildings=Array(Y,TEXT("buildings"));FObject Store=Clone(Building(Y,13));Store->SetStringField(TEXT("id"),TEXT("pod-store"));Store->SetNumberField(TEXT("type"),12);Store->SetNumberField(TEXT("x"),1);Store->SetNumberField(TEXT("y"),1);Store->SetNumberField(TEXT("hp"),4000);Buildings.Add(MakeShared<FJsonValueObject>(Store));
    if(MapReady)
    {
        FObject Town=Building(Y,14);Town->SetNumberField(TEXT("level"),6);Town->SetNumberField(TEXT("targetLevel"),6);Town->SetNumberField(TEXT("hp"),200000);
        FObject Room=Clone(Store);Room->SetStringField(TEXT("id"),TEXT("pod-map-room"));Room->SetNumberField(TEXT("type"),11);Room->SetNumberField(TEXT("level"),2);Room->SetNumberField(TEXT("targetLevel"),2);Room->SetNumberField(TEXT("hp"),10000);Room->SetNumberField(TEXT("x"),40);Room->SetNumberField(TEXT("y"),1);Buildings.Add(MakeShared<FJsonValueObject>(Room));
    }
    Y->SetArrayField(TEXT("buildings"),Buildings);
    for(int32 Type=1;Type<=4;++Type){FObject B=Building(Y,Type);B->SetNumberField(TEXT("stored"),0);B->SetNumberField(TEXT("productionRemaining"),10);}return Save;
}
void Expiry(const FObject& Save,double At){Child(Child(Yard(Save),TEXT("economy")),TEXT("storePurchases"))->SetNumberField(TEXT("productionExpiresAt"),At);}
FObject Map(FBYMSimulation& S,const FString& Selected=FString())
{FObject P=Obj();P->SetNumberField(TEXT("x"),-1);P->SetNumberField(TEXT("y"),-1);P->SetNumberField(TEXT("radius"),15);P->SetStringField(TEXT("selected"),Selected);return Child(Decode(S.Execute(Owner,TEXT("mapView"),Encode(P))),TEXT("map"));}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMPODPurchaseTest,"BackyardMMO.ProductionOverdrive.SourcePurchaseAndAuthority",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMPODPurchaseTest::RunTest(const FString& Parameters)
{
    FSettingsGuard Guard;FObject Save=Fixture(*this);if(!Save)return false;FBYMSimulation S;if(!Load(*this,S,Save))return false;
    const double Start=Num(Snapshot(S),TEXT("now"));FObject P=Product(S),Original=Request(S);
    TestEqual(TEXT("Original POD price is200Shiny"),Num(P,TEXT("price")),200.);TestEqual(TEXT("Original POD duration is twelve hours"),Num(P,TEXT("durationSeconds")),43200.);TestEqual(TEXT("Original POD doubles output"),Num(P,TEXT("multiplier")),2.);
    FObject Bad=Clone(Original);Bad->SetNumberField(TEXT("maxPrice"),199);TestFalse(TEXT("Below-quote price cannot buy the boost"),Buy(S,Bad));Bad=Clone(Original);Bad->SetNumberField(TEXT("revision"),.5);TestFalse(TEXT("Fractional revision cannot buy the boost"),Buy(S,Bad));
    Bad=Clone(Original);Bad->SetNumberField(TEXT("multiplier"),999);Bad->SetNumberField(TEXT("durationSeconds"),9999999);TestTrue(TEXT("Host accepts valid purchase while ignoring forged effect values"),Buy(S,Bad));TestEqual(TEXT("Host charges exactly200Shiny"),Num(Shop(S),TEXT("shiny")),800.);TestEqual(TEXT("Only host twelve-hour expiry applies"),Num(Product(S),TEXT("expiresAt")),Start+43200.);TestEqual(TEXT("Only original multiplier applies"),Num(Child(Shop(S),TEXT("productionOverdrive")),TEXT("multiplier")),2.);
    TestFalse(TEXT("Active boost cannot be extended"),Buy(S));TestFalse(TEXT("Same quote cannot replay"),Buy(S,Original));FBYMSimulation Reload;if(!Load(*this,Reload,S.Serialize()))return false;TestEqual(TEXT("Expiry persists without restarting timer"),Num(Product(Reload),TEXT("expiresAt")),Start+43200.);TestFalse(TEXT("Purchase revision survives host reload"),Buy(Reload,Original));
    S.Tick(Start+43200.,0);TestFalse(TEXT("At expiry active flag clears"),Flag(Product(S),TEXT("active")));TestEqual(TEXT("At expiry multiplier returns to one"),Num(Child(Shop(S),TEXT("productionOverdrive")),TEXT("multiplier")),1.);TestTrue(TEXT("Expired POD may be bought anew"),Buy(S));return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMPODBatchesTest,"BackyardMMO.ProductionOverdrive.AllCollectorsBatchClockAndCapacity",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMPODBatchesTest::RunTest(const FString& Parameters)
{
    FSettingsGuard Guard;FObject Save=Fixture(*this);if(!Save)return false;FBYMSimulation S;if(!Load(*this,S,Save))return false;const double Start=Num(Snapshot(S),TEXT("now"));double Base[4]={},Cycles[4]={};for(int32 T=1;T<=4;++T){Base[T-1]=Num(Visible(S,T),TEXT("productionBatch"));Cycles[T-1]=Num(Visible(S,T),TEXT("productionCycleSeconds"));}
    S.Tick(Start+5,0);TestTrue(TEXT("Running collector can receive POD"),Buy(S));
    for(int32 T=1;T<=4;++T){TestEqual(TEXT("Purchase does not accelerate existing countdown"),Num(Visible(S,T),TEXT("productionRemaining")),5.);TestEqual(TEXT("Displayed original batch doubles"),Num(Visible(S,T),TEXT("productionBatch")),Base[T-1]*2);TestEqual(TEXT("Cycle length is unchanged"),Num(Visible(S,T),TEXT("productionCycleSeconds")),Cycles[T-1]);TestEqual(TEXT("Collector art receives original two-frame increment"),Num(Visible(S,T),TEXT("activityFrameStep")),2.);}
    S.Tick(Start+10,0);for(int32 T=1;T<=4;++T)TestEqual(TEXT("Each collector receives one doubled completed batch"),Num(Visible(S,T),TEXT("stored")),Base[T-1]*2);
    FObject Capped=S.Serialize();for(int32 T=1;T<=4;++T){FObject B=Building(Yard(Capped),T);B->SetNumberField(TEXT("stored"),Num(Visible(S,T),TEXT("collectorCapacity"))-1);B->SetNumberField(TEXT("productionRemaining"),1);}FBYMSimulation Full;if(!Load(*this,Full,Capped))return false;Full.Tick(Start+11,0);
    for(int32 T=1;T<=4;++T){TestEqual(TEXT("Doubled batch clamps to collector capacity"),Num(Visible(Full,T),TEXT("stored")),Num(Visible(Full,T),TEXT("collectorCapacity")));TestEqual(TEXT("Full boosted collector stops countdown"),Num(Visible(Full,T),TEXT("productionRemaining")),0.);}return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMPODExpiryTest,"BackyardMMO.ProductionOverdrive.ExpiryOfflinePartitionAndPausedClock",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMPODExpiryTest::RunTest(const FString& Parameters)
{
    FSettingsGuard Guard;FObject Save=Fixture(*this);if(!Save)return false;const double Start=Num(Yard(Save),TEXT("lastEconomy"));Expiry(Save,Start+10);FBYMSimulation Whole,Split;if(!Load(*this,Whole,Save)||!Load(*this,Split,Save))return false;
    Whole.Tick(Start+20,0);Split.Tick(Start+9,0);Split.Tick(Start+10,0);Split.Tick(Start+11,0);Split.Tick(Start+20,0);
    for(int32 T=1;T<=4;++T){const double Base=Num(Visible(Whole,T),TEXT("productionBatch"));TestEqual(TEXT("At-expiry batch follows online source order then next batch is normal"),Num(Visible(Whole,T),TEXT("stored")),Base*3);TestEqual(TEXT("Tick partition preserves expiry payout"),Num(Visible(Split,T),TEXT("stored")),Num(Visible(Whole,T),TEXT("stored")));}
    FBYMSimulation Half;if(!Load(*this,Half,Save))return false;Half.Tick(Start+7,0);FBYMSimulation Reload;if(!Load(*this,Reload,Half.Serialize()))return false;Reload.Tick(Start+20,0);TestEqual(TEXT("Restart retains countdown and expiry boundary"),Num(Visible(Reload,1),TEXT("stored")),Num(Visible(Whole,1),TEXT("stored")));
    FObject Paused=Clone(Save);Building(Yard(Paused),1)->SetNumberField(TEXT("hp"),1);FBYMSimulation Damaged;if(!Load(*this,Damaged,Paused))return false;Damaged.Tick(Start+20,0);TestEqual(TEXT("Damage pauses production while POD expires"),Num(Visible(Damaged,1),TEXT("stored")),0.);TestEqual(TEXT("Paused collector retains base countdown"),Num(Visible(Damaged,1),TEXT("productionRemaining")),10.);TestEqual(TEXT("Damage cannot pause the boost timer"),Num(Child(Shop(Damaged),TEXT("productionOverdrive")),TEXT("multiplier")),1.);
    Guard.S->ResourceProductionMultiplier=0;FBYMSimulation Disabled;if(!Load(*this,Disabled,Save))return false;Disabled.Tick(Start+20,0);TestEqual(TEXT("Admin production pause cannot be bypassed"),Num(Visible(Disabled,1),TEXT("stored")),0.);return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMPODSaveTest,"BackyardMMO.ProductionOverdrive.OptionalSaveValidationAndPrivacy",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMPODSaveTest::RunTest(const FString& Parameters)
{
    FSettingsGuard Guard;FObject Save=Fixture(*this);if(!Save)return false;Child(Child(Yard(Save),TEXT("economy")),TEXT("storePurchases"))->RemoveField(TEXT("productionExpiresAt"));FBYMSimulation Old;if(!Load(*this,Old,Save))return false;TestEqual(TEXT("Previous store saves load without production boost field"),Num(Child(Shop(Old),TEXT("productionOverdrive")),TEXT("multiplier")),1.);
    for(int32 Case=0;Case<3;++Case){FObject Bad=Clone(Save),P=Child(Child(Yard(Bad),TEXT("economy")),TEXT("storePurchases"));if(Case==0)P->SetNumberField(TEXT("productionExpiresAt"),-1);if(Case==1)P->SetNumberField(TEXT("productionExpiresAt"),Num(Yard(Bad),TEXT("lastEconomy"))+43201);if(Case==2)P->SetStringField(TEXT("productionExpiresAt"),TEXT("forever"));FBYMSimulation Invalid;FString Error;TestFalse(TEXT("Malformed boost expiry refuses saved state"),Invalid.Initialize(Bad,Error));}
    TestTrue(TEXT("Old-save owner can buy new POD"),Buy(Old));FString Error;TestTrue(TEXT("Another real player enters privacy fixture"),Old.AddPlayer(TEXT("pod-other"),TEXT("Other"),Error));FObject Rival=Child(Decode(Old.Snapshot(TEXT("pod-other"),Owner)),TEXT("yard"));TestFalse(TEXT("Public rival yard hides private shop"),Rival->HasField(TEXT("shop")));TestFalse(TEXT("Public rival yard hides purchase ledger"),Rival->HasField(TEXT("storePurchases")));TestEqual(TEXT("Visible public art may show boost factor"),Num(Building(Rival,1),TEXT("activityFrameStep")),2.);return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMPODMapTest,"BackyardMMO.ProductionOverdrive.EmpireIncomeExpiryOwnershipAndFraction",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMPODMapTest::RunTest(const FString& Parameters)
{
    FSettingsGuard Guard;Guard.S->ResourceProductionMultiplier=0;FObject Save=Fixture(*this,true);if(!Save)return false;FBYMSimulation Seed;if(!Load(*this,Seed,Save))return false;FObject Resource;
    const FObject View=Map(Seed);for(const auto& V:Array(View,TEXT("cells")))if(Num(V->AsObject(),TEXT("kind"))==102){Resource=Child(Map(Seed,Str(V->AsObject(),TEXT("id"))),TEXT("selected"));break;}
    if(!TestTrue(TEXT("Real source map supplies a resource outpost"),Resource.IsValid()))return false;
    Save=Seed.Serialize();const FString CellId=Str(Resource,TEXT("id"));const double Rate=Num(Resource,TEXT("productionPerSecond"));FObject World=Child(Save,TEXT("worldMap")),Cell=Obj();Cell->SetStringField(TEXT("id"),CellId);Cell->SetStringField(TEXT("yard"),Str(Resource,TEXT("yardId")));Cell->SetStringField(TEXT("parent"),Str(Resource,TEXT("parentId")));for(const TCHAR* K:{TEXT("x"),TEXT("y"),TEXT("kind"),TEXT("level")})Cell->SetNumberField(K,Num(Resource,K));Cell->SetBoolField(TEXT("homeDefense"),false);Cell->SetNumberField(TEXT("shieldUntil"),0);Cell->SetNumberField(TEXT("destroyedUntil"),0);Cell->SetStringField(TEXT("owner"),Owner);Cell->SetNumberField(TEXT("revision"),1);FArray Cells=Array(World,TEXT("cells"));Cells.Add(MakeShared<FJsonValueObject>(Cell));World->SetArrayField(TEXT("cells"),Cells);
    FObject Site=Obj();Site->SetStringField(TEXT("cell"),CellId);Site->SetStringField(TEXT("buildingEncoding"),TEXT("source-delta-v1"));Site->SetArrayField(TEXT("buildings"),FArray());Site->SetNumberField(TEXT("lastEconomy"),Num(Yard(Save),TEXT("lastEconomy")));FObject EmptyWallet=Obj();for(const TCHAR* K:Keys)EmptyWallet->SetNumberField(K,0);Site->SetObjectField(TEXT("resources"),EmptyWallet);Site->SetObjectField(TEXT("army"),Obj());FArray Sites=Array(World,TEXT("sites"));Sites.Add(MakeShared<FJsonValueObject>(Site));World->SetArrayField(TEXT("sites"),Sites);
    const double Start=Num(Yard(Save),TEXT("lastEconomy"));Expiry(Save,Start+1);FBYMSimulation Whole,Split;if(!Load(*this,Whole,Save)||!Load(*this,Split,Save))return false;TestEqual(TEXT("Map displays doubled empire income"),Num(Map(Whole),TEXT("resourceProductionPerSecond")),Rate*2);
    Whole.Tick(Start+2,0);for(int32 I=1;I<=20;++I)Split.Tick(Start+I*.1,0);
    for(const TCHAR* K:Keys){TestEqual(TEXT("Boosted then normal second credit three source batches"),Num(Child(Home(Whole),TEXT("resources")),K),Rate*3);TestEqual(TEXT("Fractional world ticks preserve expiry income"),Num(Child(Home(Split),TEXT("resources")),K),Num(Child(Home(Whole),TEXT("resources")),K));}
    TestEqual(TEXT("Displayed map income returns to normal"),Num(Map(Whole),TEXT("resourceProductionPerSecond")),Rate);TestTrue(TEXT("Owner can buy new boost before abandoning"),Buy(Whole));FObject Selected=Child(Map(Whole,CellId),TEXT("selected")),Abandon=Obj();Abandon->SetStringField(TEXT("cell"),CellId);Abandon->SetNumberField(TEXT("expectedRevision"),Num(Selected,TEXT("attackRevision")));TestTrue(TEXT("Real territory abandonment succeeds"),Flag(Decode(Whole.Execute(Owner,TEXT("mapAbandon"),Encode(Abandon))),TEXT("ok")));const double Before=Num(Child(Home(Whole),TEXT("resources")),TEXT("twigs"));Whole.Tick(Start+3,0);TestEqual(TEXT("Active POD cannot create income after ownership loss"),Num(Child(Home(Whole),TEXT("resources")),TEXT("twigs")),Before);return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMPODRivalTest,"BackyardMMO.ProductionOverdrive.RivalsPayThroughBoundedPolicy",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMPODRivalTest::RunTest(const FString& Parameters)
{
    FSettingsGuard Guard;FObject Save=Fixture(*this);if(!Save)return false;FObject Y=Yard(Save);Y->SetBoolField(TEXT("bot"),true);Y->SetNumberField(TEXT("layoutRevision"),1);Y->SetNumberField(TEXT("decisions"),96);Y->SetNumberField(TEXT("nextDecision"),0);Child(Y,TEXT("economy"))->SetNumberField(TEXT("shiny"),450);Guard.S->RivalBotCount=1;FBYMSimulation S;if(!Load(*this,S,Save))return false;const double Start=Num(Snapshot(S),TEXT("now"));S.Tick(Start+.01,60.f);TestEqual(TEXT("Eligible rival pays original price"),Num(Shop(S),TEXT("shiny")),250.);TestEqual(TEXT("Rival receives twelve-hour host boost"),Num(Product(S),TEXT("expiresAt")),Start+.01+43200.);TestEqual(TEXT("Rival uses ordinary purchase revision"),Num(Product(S),TEXT("revision")),1.);
    FBYMSimulation Reload;if(!Load(*this,Reload,S.Serialize()))return false;TestEqual(TEXT("Rival boost persists through normal save"),Num(Product(Reload),TEXT("expiresAt")),Num(Product(S),TEXT("expiresAt")));
    Child(Y,TEXT("economy"))->SetNumberField(TEXT("shiny"),449);FBYMSimulation Poor;if(!Load(*this,Poor,Save))return false;Poor.Tick(Start+.01,60.f);TestEqual(TEXT("Rival preserves250Shiny reserve"),Num(Shop(Poor),TEXT("shiny")),449.);TestEqual(TEXT("Budget refusal grants no free boost"),Num(Product(Poor),TEXT("revision")),0.);return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMPODAnimationTest,"BackyardMMO.ProductionOverdrive.OriginalAnimationIncrementAndWrap",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMPODAnimationTest::RunTest(const FString& Parameters)
{
    using namespace BYMBuildingAnimation;
    for(int32 Cycle:{20,21,25,26,34})for(bool Slow:{false,true})
    {
        FClock Clock;int32 Next=3,Shown=3;
        for(int32 Tick=0;Tick<800;++Tick){const int32 Step=Tick<300?2:1;const bool Working=Tick<100||Tick>=140;if(Working&&(Tick%10==0||(!Slow&&Tick%3==0))){Shown=Next;Next+=Step;if(Next>=Cycle)Next=0;}const int32 Actual=SelectFrame(Clock,Tick/40.+1.e-10,40,3,10,Cycle,Working,Slow,false,3,0,Step);if(!TestEqual(TEXT("Boosted source display resets overshoot to zero"),Actual,Shown))return false;if(!TestEqual(TEXT("Pause and expiry preserve next-frame counter"),Clock.NextOrdinal,Next))return false;}
        FClock Bulk,Every;SelectFrame(Bulk,0,40,3,10,Cycle,true,Slow,false,3,0,2);SelectFrame(Bulk,60,40,3,10,Cycle,true,Slow,false,3,0,2);for(int32 Tick=0;Tick<=2400;++Tick)SelectFrame(Every,Tick/40.+1.e-10,40,3,10,Cycle,true,Slow,false,3,0,2);TestEqual(TEXT("Bulk render catch-up preserves boosted displayed frame"),Bulk.DisplayedOrdinal,Every.DisplayedOrdinal);TestEqual(TEXT("Bulk render catch-up preserves boosted next frame"),Bulk.NextOrdinal,Every.NextOrdinal);
    }
    FClock Clock;SelectFrame(Clock,1,40,3,10,21,true,false,false,0,0,2);const FClock Before=Clock;for(int32 Invalid:{0,3,-1}){SelectFrame(Clock,2,40,3,10,21,true,false,false,0,0,Invalid);TestEqual(TEXT("Invalid increment preserves display clock"),Clock.DisplayTick,Before.DisplayTick);TestEqual(TEXT("Invalid increment preserves frame"),Clock.DisplayedOrdinal,Before.DisplayedOrdinal);}return true;
}
}
#endif
