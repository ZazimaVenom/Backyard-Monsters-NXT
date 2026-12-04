#include "BYMSimulation.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "BYMSettings.h"
#include "Dom/JsonValue.h"
#include "Misc/AutomationTest.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"
#include <cmath>

namespace BYMStoreConsumablesTests
{
using FObject=TSharedPtr<FJsonObject>;
using FArray=TArray<TSharedPtr<FJsonValue>>;
const FString Owner(TEXT("store-consumables"));
// These bot fixtures exercise ordinary paid shop decisions.
struct FSettingsGuard
{
    UBYMSettings* S=GetMutableDefault<UBYMSettings>();
    const int32 Bots=S->RivalBotCount,BeginnerPercent=S->BeginnerRivalPercent,Cells=S->YardCells,Starting=S->StartingResources,Floor=S->ResourceStorageFloor;
    const float Training=S->TrainingTimeMultiplier,Production=S->ResourceProductionMultiplier,Construction=S->ConstructionTimeMultiplier;
    FSettingsGuard(){S->RivalBotCount=0;S->BeginnerRivalPercent=0;S->YardCells=100;S->StartingResources=5000;S->ResourceStorageFloor=100031;S->TrainingTimeMultiplier=100;S->ResourceProductionMultiplier=0;S->ConstructionTimeMultiplier=1;}
    ~FSettingsGuard(){S->RivalBotCount=Bots;S->BeginnerRivalPercent=BeginnerPercent;S->YardCells=Cells;S->StartingResources=Starting;S->ResourceStorageFloor=Floor;S->TrainingTimeMultiplier=Training;S->ResourceProductionMultiplier=Production;S->ConstructionTimeMultiplier=Construction;}
};
FObject Obj(){return MakeShared<FJsonObject>();}
FObject Decode(const FString& Text){FObject O;FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text),O);return O;}
FString Encode(const FObject& O){FString Text;FJsonSerializer::Serialize(O.ToSharedRef(),TJsonWriterFactory<>::Create(&Text));return Text;}
FObject Clone(const FObject& O){return Decode(Encode(O));}
FObject Child(const FObject& O,const TCHAR* K){const FObject* P=nullptr;return O&&O->TryGetObjectField(K,P)&&P?*P:FObject();}
const FArray& Array(const FObject& O,const TCHAR* K){static FArray Empty;const FArray* A=nullptr;return O&&O->TryGetArrayField(K,A)&&A?*A:Empty;}
double Num(const FObject& O,const TCHAR* K,double F=0){double N=F;if(O)O->TryGetNumberField(K,N);return N;}
FString Str(const FObject& O,const TCHAR* K){FString V;if(O)O->TryGetStringField(K,V);return V;}
bool Flag(const FObject& O,const TCHAR* K){bool B=false;if(O)O->TryGetBoolField(K,B);return B;}
bool Accepted(const FString& R){return Flag(Decode(R),TEXT("ok"));}
FObject Snapshot(const FBYMSimulation& S){return Decode(S.Snapshot(Owner,FString()));}
FObject Home(const FBYMSimulation& S){return Child(Snapshot(S),TEXT("home"));}
FObject Shop(const FBYMSimulation& S){return Child(Home(S),TEXT("shop"));}
FObject Yard(const FObject& S){for(const auto& V:Array(S,TEXT("yards")))if(Str(V->AsObject(),TEXT("id"))==Owner)return V->AsObject();return nullptr;}
FObject Building(const FObject& Y,int32 T){for(const auto& V:Array(Y,TEXT("buildings")))if(Num(V->AsObject(),TEXT("type"))==T)return V->AsObject();return nullptr;}
FObject Hatchery(const FObject& Y,const FString& Id=FString()){for(const auto& V:Array(Y,TEXT("hatcheries")))if(Id.IsEmpty()||Str(V->AsObject(),TEXT("building"))==Id)return V->AsObject();return nullptr;}
FObject Product(const FBYMSimulation& S,const FString& Code){const FObject Store=Shop(S);for(const auto& V:Array(Store,TEXT("products")))if(Str(V->AsObject(),TEXT("code"))==Code)return V->AsObject();return nullptr;}
FObject Request(const FObject& P){FObject R=Obj();R->SetStringField(TEXT("code"),Str(P,TEXT("code")));R->SetNumberField(TEXT("revision"),Num(P,TEXT("revision")));R->SetNumberField(TEXT("maxPrice"),Num(P,TEXT("price")));if(Str(P,TEXT("kind"))==TEXT("resource")){R->SetNumberField(TEXT("maxQuantity"),Num(P,TEXT("quantity")));R->SetNumberField(TEXT("capacity"),Num(P,TEXT("capacity")));}return R;}
bool Buy(FBYMSimulation& S,const FString& Code){return Accepted(S.Execute(Owner,TEXT("shopBuy"),Encode(Request(Product(S,Code)))));}
bool Load(FAutomationTestBase& T,FBYMSimulation& S,const FObject& Save){FString Error;if(!S.Initialize(Save,Error)){T.AddError(Error);return false;}return true;}
FObject Fixture(FAutomationTestBase& T,bool Parallel=false,bool Center=false)
{
    FBYMSimulation Seed;FString E;if(!Seed.Initialize(nullptr,E)||!Seed.AddPlayer(Owner,Owner,E)){T.AddError(E);return nullptr;}
    FObject Save=Seed.Serialize(),Y=Yard(Save);Child(Y,TEXT("economy"))->SetArrayField(TEXT("mushrooms"),FArray());Child(Y,TEXT("economy"))->SetNumberField(TEXT("shiny"),100000);
    FArray Buildings=Array(Y,TEXT("buildings"));FObject Store=Clone(Building(Y,13));Store->SetStringField(TEXT("id"),TEXT("fixture-store"));Store->SetNumberField(TEXT("type"),12);Store->SetNumberField(TEXT("x"),1);Store->SetNumberField(TEXT("y"),1);Store->SetNumberField(TEXT("hp"),4000);Buildings.Add(MakeShared<FJsonValueObject>(Store));
    if(Parallel){FObject H=Clone(Building(Y,13));H->SetStringField(TEXT("id"),TEXT("second-hatchery"));H->SetNumberField(TEXT("x"),8);H->SetNumberField(TEXT("y"),1);Buildings.Add(MakeShared<FJsonValueObject>(H));FObject State=Obj();State->SetStringField(TEXT("building"),TEXT("second-hatchery"));State->SetObjectField(TEXT("active"),Obj());State->SetArrayField(TEXT("queue"),FArray());FArray States=Array(Y,TEXT("hatcheries"));States.Add(MakeShared<FJsonValueObject>(State));Y->SetArrayField(TEXT("hatcheries"),States);}
    if(Center){FObject H=Clone(Store);H->SetStringField(TEXT("id"),TEXT("fixture-hcc"));H->SetNumberField(TEXT("type"),16);H->SetNumberField(TEXT("x"),15);H->SetNumberField(TEXT("hp"),64000);Buildings.Add(MakeShared<FJsonValueObject>(H));}
    Y->SetArrayField(TEXT("buildings"),Buildings);return Save;
}
bool Train(FBYMSimulation& S,int32 Count=1,const FString& Id=FString(),const FString& Type=TEXT("C1"))
{FObject P=Obj();P->SetStringField(TEXT("type"),Type);P->SetNumberField(TEXT("count"),Count);P->SetStringField(TEXT("building"),Id.IsEmpty()?Str(Hatchery(Home(S)),TEXT("building")):Id);return Accepted(S.Execute(Owner,TEXT("train"),Encode(P)));}
double Remaining(const FBYMSimulation& S,const FString& Id=FString()){return Num(Child(Hatchery(Home(S),Id),TEXT("active")),TEXT("remaining"));}
void SetExpiries(const FObject& Y,double A,double B,double C)
{FObject P=Child(Child(Y,TEXT("economy")),TEXT("storePurchases"));FArray E;for(double V:{A,B,C})E.Add(MakeShared<FJsonValueNumber>(V));P->SetArrayField(TEXT("overdriveExpires"),E);}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMResourceBundlesTest,"BackyardMMO.StoreConsumables.AllOriginalResourceBundles",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMResourceBundlesTest::RunTest(const FString& Parameters)
{
    FSettingsGuard Guard;FObject Save=Fixture(*this);if(!Save)return false;static const TCHAR* Keys[]={TEXT("twigs"),TEXT("pebbles"),TEXT("putty"),TEXT("goo")};
    for(const TCHAR* K:Keys)Child(Yard(Save),TEXT("resources"))->SetNumberField(K,0);
    bool FractionalExperienceWitness=false;
    for(int32 Resource=0;Resource<4;++Resource)for(int32 Size=1;Size<=3;++Size)
    {
        FBYMSimulation S;if(!Load(*this,S,Save))return false;FString Code=FString::Printf(TEXT("BR%d%d"),Resource+1,Size);FObject P=Product(S,Code),R=Request(P);
        double Cap=Num(P,TEXT("capacity")),Raw=Cap*(Size==1?.1:(Size==2?.5:1.));double Price=std::ceil(std::pow(std::sqrt(Raw/2.),.75));double XP=std::ceil(Raw*.3);double BeforeXP=Num(Yard(S.Serialize()),TEXT("earnedExperience"));
        TestEqual(TEXT("Source bundle price uses raw capacity fraction"),Num(P,TEXT("price")),Price);TestEqual(TEXT("Source Fund receives ceiling of raw bundle"),Num(P,TEXT("quantity")),std::ceil(Raw));TestEqual(TEXT("Source XP rounds the raw amount independently"),Num(P,TEXT("xp")),XP);FractionalExperienceWitness=FractionalExperienceWitness||XP!=std::ceil(std::ceil(Raw)*.3);
        TestTrue(TEXT("Every original main-yard bundle executes on the host"),Accepted(S.Execute(Owner,TEXT("shopBuy"),Encode(R))));TestEqual(TEXT("Bundle charges source Shiny once"),Num(Shop(S),TEXT("shiny")),100000.-Price);TestEqual(TEXT("Bundle credits only its resource"),Num(Child(Home(S),TEXT("resources")),Keys[Resource]),std::ceil(Raw));TestEqual(TEXT("Bundle grants source experience"),Num(Yard(S.Serialize()),TEXT("earnedExperience")),BeforeXP+XP);
        TestFalse(TEXT("Replaying purchased quote cannot pay or award again"),Accepted(S.Execute(Owner,TEXT("shopBuy"),Encode(R))));TestEqual(TEXT("Replay retains wallet"),Num(Shop(S),TEXT("shiny")),100000.-Price);
        for(int32 Other=0;Other<4;++Other)if(Other!=Resource)TestEqual(TEXT("Other resource banks stay unchanged"),Num(Child(Home(S),TEXT("resources")),Keys[Other]),0.);
    }
    TestTrue(TEXT("Fractional fixture distinguishes raw XP from rounded Fund XP"),FractionalExperienceWitness);return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMResourceQuotesTest,"BackyardMMO.StoreConsumables.StrictCapacityQuotesAndPersistence",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMResourceQuotesTest::RunTest(const FString& Parameters)
{
    FSettingsGuard Guard;Guard.S->ResourceStorageFloor=100000;FObject Save=Fixture(*this);if(!Save)return false;FBYMSimulation Seed;if(!Load(*this,Seed,Save))return false;const double Cap=Num(Home(Seed),TEXT("storageCapacity"));
    for(int32 Size=1;Size<=2;++Size){FObject F=Clone(Save);Child(Yard(F),TEXT("resources"))->SetNumberField(TEXT("twigs"),Cap*(Size==1?.9:.5));FBYMSimulation S;if(!Load(*this,S,F))return false;FString Code=FString::Printf(TEXT("BR1%d"),Size);TestFalse(TEXT("10/50 bundle is unavailable at exact capacity"),Flag(Product(S,Code),TEXT("canBuy")));TestFalse(TEXT("Host rejects exact-cap bundle"),Buy(S,Code));TestTrue(TEXT("Fill still accepts exactly missing storage"),Buy(S,TEXT("BR13")));TestEqual(TEXT("Fill reaches exact capacity"),Num(Child(Home(S),TEXT("resources")),TEXT("twigs")),Cap);TestFalse(TEXT("Full storage cannot be bought again"),Buy(S,TEXT("BR13")));}
    Child(Yard(Save),TEXT("resources"))->SetNumberField(TEXT("twigs"),0);FBYMSimulation S;if(!Load(*this,S,Save))return false;FObject P=Product(S,TEXT("BR13")),RequestOriginal=Request(P);
    FObject Bad=Clone(RequestOriginal);Bad->SetNumberField(TEXT("maxPrice"),0);TestFalse(TEXT("Forged client zero price cannot change host charge"),Accepted(S.Execute(Owner,TEXT("shopBuy"),Encode(Bad))));Bad=Clone(RequestOriginal);Bad->SetNumberField(TEXT("capacity"),Cap+1);TestFalse(TEXT("Changed capacity rejects old quote"),Accepted(S.Execute(Owner,TEXT("shopBuy"),Encode(Bad))));Bad=Clone(RequestOriginal);Bad->SetNumberField(TEXT("maxQuantity"),1);TestFalse(TEXT("Host amount cannot exceed confirmed quantity"),Accepted(S.Execute(Owner,TEXT("shopBuy"),Encode(Bad))));Bad=Clone(RequestOriginal);Bad->SetNumberField(TEXT("revision"),.5);TestFalse(TEXT("Fractional revision rejects without rounding"),Accepted(S.Execute(Owner,TEXT("shopBuy"),Encode(Bad))));
    FObject Cheaper=S.Serialize();Child(Yard(Cheaper),TEXT("resources"))->SetNumberField(TEXT("twigs"),Cap/2);FBYMSimulation Changed;if(!Load(*this,Changed,Cheaper))return false;double ActualPrice=Num(Product(Changed,TEXT("BR13")),TEXT("price"));TestTrue(TEXT("Passive collection can lower a confirmed fill amount and price"),Accepted(Changed.Execute(Owner,TEXT("shopBuy"),Encode(RequestOriginal))));TestEqual(TEXT("Host charges only the new lower price"),Num(Shop(Changed),TEXT("shiny")),100000.-ActualPrice);
    FBYMSimulation Reload;if(!Load(*this,Reload,Changed.Serialize()))return false;TestFalse(TEXT("Revision survives reload and rejects replay"),Accepted(Reload.Execute(Owner,TEXT("shopBuy"),Encode(RequestOriginal))));TestEqual(TEXT("Filled wallet persists"),Num(Child(Home(Reload),TEXT("resources")),TEXT("twigs")),Cap);return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMOverdriveTiersTest,"BackyardMMO.StoreConsumables.OverdriveTiersAndExpiryFallback",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMOverdriveTiersTest::RunTest(const FString& Parameters)
{
    FSettingsGuard Guard;FBYMSimulation S;FObject Save=Fixture(*this);if(!Save||!Load(*this,S,Save))return false;double Start=Num(Snapshot(S),TEXT("now"));FObject Original=Request(Product(S,TEXT("HOD3")));
    TestTrue(TEXT("Stage three buys at original100Shiny"),Accepted(S.Execute(Owner,TEXT("shopBuy"),Encode(Original))));TestEqual(TEXT("Stage three effective rate is10"),Num(Child(Shop(S),TEXT("overdrive")),TEXT("multiplier")),10.);TestEqual(TEXT("Stage three expiry isonehour"),Num(Product(S,TEXT("HOD3")),TEXT("expiresAt")),Start+3600.);TestFalse(TEXT("Active same tier cannot be extended"),Buy(S,TEXT("HOD3")));TestFalse(TEXT("Original request cannot replay"),Accepted(S.Execute(Owner,TEXT("shopBuy"),Encode(Original))));
    S.Tick(Start+100,0);TestTrue(TEXT("Lower tier may coexist with a stronger active tier"),Buy(S,TEXT("HOD2")));S.Tick(Start+200,0);TestTrue(TEXT("Stage one may coexist with both stronger tiers"),Buy(S,TEXT("HOD")));TestEqual(TEXT("All three charge original30/50/100prices"),Num(Shop(S),TEXT("shiny")),99820.);
    S.Tick(Start+3600,0);TestEqual(TEXT("Higher expiry falls back to still-active sixfold tier"),Num(Child(Shop(S),TEXT("overdrive")),TEXT("multiplier")),6.);S.Tick(Start+3700,0);TestEqual(TEXT("Middle expiry falls back to still-active fourfold tier"),Num(Child(Shop(S),TEXT("overdrive")),TEXT("multiplier")),4.);S.Tick(Start+3800,0);TestEqual(TEXT("Final expiry restores normal speed"),Num(Child(Shop(S),TEXT("overdrive")),TEXT("multiplier")),1.);TestTrue(TEXT("An expired tier can be bought anew"),Buy(S,TEXT("HOD")));return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMOverdriveWorkTest,"BackyardMMO.StoreConsumables.OverdriveRunningParallelAndExpiryWork",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMOverdriveWorkTest::RunTest(const FString& Parameters)
{
    FSettingsGuard Guard;FBYMSimulation S;FObject Save=Fixture(*this,true);if(!Save)return false;Child(Yard(Save),TEXT("monsterLevels"))->SetNumberField(TEXT("C7"),1);if(!Load(*this,S,Save))return false;double Start=Num(Snapshot(S),TEXT("now"));TestTrue(TEXT("First hatchery begins base work"),Train(S,1,FString(),TEXT("C7")));TestTrue(TEXT("Independent second hatchery starts its own job"),Train(S,1,TEXT("second-hatchery"),TEXT("C7")));TestEqual(TEXT("Native countdown retains22500rawseconds"),Remaining(S),22500.);
    S.Tick(Start+100,0);TestTrue(TEXT("Overdrive can be applied to already running jobs"),Buy(S,TEXT("HOD")));TestEqual(TEXT("New boost never rewinds already elapsed time"),Remaining(S),22400.);FObject Active=Child(Hatchery(Home(S)),TEXT("active"));TestEqual(TEXT("ETA integrates3600boosted seconds then8000normal seconds"),Num(Active,TEXT("wallRemaining")),11600.);TestEqual(TEXT("ETA readyAt usesexpiry-awarewalltime"),Num(Active,TEXT("readyAt")),Start+11700.);
    S.Tick(Start+3700,0);TestEqual(TEXT("Exactly14400basework elapsed before boost expiry"),Remaining(S),8000.);TestEqual(TEXT("Parallel incubator receives the same local boost"),Remaining(S,TEXT("second-hatchery")),8000.);S.Tick(Start+11699,0);TestEqual(TEXT("After expiry one second advances one base second"),Remaining(S),1.);S.Tick(Start+11700,0);TestEqual(TEXT("Both monsters finish at correct wallclock time"),Num(Child(Home(S),TEXT("army")),TEXT("C7")),2.);return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMOverdriveSaveTest,"BackyardMMO.StoreConsumables.OverdriveOfflinePauseAndSaveValidation",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMOverdriveSaveTest::RunTest(const FString& Parameters)
{
    FSettingsGuard Guard;FBYMSimulation Seed;FObject Save=Fixture(*this);if(!Save||!Load(*this,Seed,Save))return false;TestTrue(TEXT("Fixture begins paid hatching"),Train(Seed));double Now=Num(Snapshot(Seed),TEXT("now"));Save=Seed.Serialize();FObject Y=Yard(Save);Y->SetNumberField(TEXT("lastEconomy"),Now-100);SetExpiries(Y,Now-50,0,0);
    FBYMSimulation Offline;if(!Load(*this,Offline,Save))return false;Offline.Tick(Now,0);TestEqual(TEXT("Offline catchup crosses50boosted and50normal seconds"),Remaining(Offline),1250.-FMath::Max(0.,Num(Snapshot(Offline),TEXT("now"))-Now));
    FObject Paused=Clone(Save);Building(Yard(Paused),13)->SetNumberField(TEXT("hp"),1000);FBYMSimulation Damage;if(!Load(*this,Damage,Paused))return false;Damage.Tick(Now,0);TestEqual(TEXT("Damage pause cannot consume boosted work"),Remaining(Damage),1500.);TestEqual(TEXT("Boost expires even while hatching is paused"),Num(Child(Shop(Damage),TEXT("overdrive")),TEXT("multiplier")),1.);TestEqual(TEXT("Paused hatchery has no promised readyAt"),Num(Child(Hatchery(Home(Damage)),TEXT("active")),TEXT("readyAt")),0.);
    FObject Legacy=Clone(Save);Child(Yard(Legacy),TEXT("economy"))->RemoveField(TEXT("storePurchases"));FBYMSimulation Old;if(!Load(*this,Old,Legacy))return false;TestEqual(TEXT("Old saves default to normal hatchery speed"),Num(Child(Shop(Old),TEXT("overdrive")),TEXT("multiplier")),1.);
    for(int32 Case=0;Case<5;++Case){FObject Bad=Clone(Save),P=Child(Child(Yard(Bad),TEXT("economy")),TEXT("storePurchases"));if(Case==0)P->SetNumberField(TEXT("revision"),.5);if(Case==1)P->SetNumberField(TEXT("revision"),-1);if(Case==2)P->SetArrayField(TEXT("overdriveExpires"),FArray());if(Case==3)SetExpiries(Yard(Bad),Now+3601,0,0);if(Case==4){FArray Exp=Array(P,TEXT("overdriveExpires"));Exp[0]=MakeShared<FJsonValueString>(TEXT("free"));P->SetArrayField(TEXT("overdriveExpires"),Exp);}FBYMSimulation Invalid;FString Error;TestFalse(TEXT("Malformed optional consumable state fails closed"),Invalid.Initialize(Bad,Error));}
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMOverdriveHCCTest,"BackyardMMO.StoreConsumables.OverdriveHCCDispatchAndFinishQuote",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMOverdriveHCCTest::RunTest(const FString& Parameters)
{
    FSettingsGuard Guard;Guard.S->TrainingTimeMultiplier=100;FBYMSimulation S;FObject Save=Fixture(*this,true,true);if(!Save||!Load(*this,S,Save))return false;double Start=Num(Snapshot(S),TEXT("now"));TestTrue(TEXT("Control center accepts a paid global queue"),Train(S,8,TEXT("fixture-hcc")));FObject Before=Child(Home(S),TEXT("hcc"));const double OriginalCost=Num(Before,TEXT("finishCost"));TestTrue(TEXT("Finish Now fixture has a nonzero paid source quote"),OriginalCost>0);TestTrue(TEXT("HCC receives original stageone boost"),Buy(S,TEXT("HOD")));FObject After=Child(Home(S),TEXT("hcc"));TestEqual(TEXT("HCC Finish Now keeps source unboosted price units"),Num(After,TEXT("finishCost")),OriginalCost);S.Tick(Start+1500,0);TestEqual(TEXT("Both hatcheries pull all eight HCC monsters atfourfoldspeed"),Num(Child(Home(S),TEXT("army")),TEXT("C1")),8.);return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMOverdriveEligibilityBoundariesTest,"BackyardMMO.StoreConsumables.RepairAndUpgradeBoundariesWithExpiry",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMOverdriveEligibilityBoundariesTest::RunTest(const FString& Parameters)
{
    FSettingsGuard Guard;FBYMSimulation Seed;FObject Save=Fixture(*this);if(!Save||!Load(*this,Seed,Save))return false;TestTrue(TEXT("Paid queue exists before repair and upgrade fixtures"),Train(Seed));double Start=Num(Snapshot(Seed),TEXT("now"));Save=Seed.Serialize();
    FObject Repair=Clone(Save),R=Yard(Repair);FObject H=Building(R,13);H->SetNumberField(TEXT("hp"),1000);H->SetBoolField(TEXT("repairing"),true);SetExpiries(R,Start+20,0,0);
    FBYMSimulation Healing;if(!Load(*this,Healing,Repair))return false;Healing.Tick(Start+30,0);const double Work=4.*(20.-1000./67.)+10.;TestTrue(TEXT("Hatching consumes only post-half-health boosted work, then normal work after expiry"),std::abs(Remaining(Healing)-(1500.-Work))<.00001);TestTrue(TEXT("Repair still advances at its unboosted source rate"),std::abs(Num(Building(Child(Snapshot(Healing),TEXT("yard")),13),TEXT("hp"))-3010.)<.00001);
    FObject Upgrade=Clone(Save),U=Yard(Upgrade);H=Building(U,13);H->SetNumberField(TEXT("targetLevel"),2);H->SetStringField(TEXT("jobId"),TEXT("boost-upgrade-fixture"));H->SetNumberField(TEXT("workRemaining"),20);H->SetNumberField(TEXT("readyAt"),Start+20);U->RemoveField(TEXT("workerState"));SetExpiries(U,Start+10,0,0);
    FBYMSimulation Upgrading;if(!Load(*this,Upgrading,Upgrade))return false;Upgrading.Tick(Start+9,0);TestEqual(TEXT("Overdrive does not shorten construction work"),Num(Building(Child(Snapshot(Upgrading),TEXT("yard")),13),TEXT("workRemaining")),11.);TestEqual(TEXT("Upgrade pauses all boosted incubation"),Remaining(Upgrading),1500.);Upgrading.Tick(Start+25,0);TestEqual(TEXT("Only five unboosted seconds count after upgrade completion and boost expiry"),Remaining(Upgrading),1495.);return true;
}


IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMStoreConsumableBotPolicyTest,
    "BackyardMMO.StoreConsumables.RivalsPurchaseThroughBoundedHostPolicy",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FBYMStoreConsumableBotPolicyTest::RunTest(const FString& Parameters)
{
    FSettingsGuard Guard;
    FObject Base = Fixture(*this);
    if (!Base) return false;
    FBYMSimulation TrainingSeed;
    if (!Load(*this, TrainingSeed, Base)) return false;
    TestTrue(TEXT("Rival fixture starts with a genuinely paid eligible incubation"), Train(TrainingSeed));
    const FObject Trained = TrainingSeed.Serialize();
    Guard.S->RivalBotCount = 1;

    auto AsRival = [&](const FObject& Source, double Shiny, int32 Decision)
    {
        FObject Save = Clone(Source), Y = Yard(Save);
        Y->SetBoolField(TEXT("bot"), true);
        Y->SetNumberField(TEXT("layoutRevision"), 1);
        Y->SetNumberField(TEXT("decisions"), Decision);
        Y->SetNumberField(TEXT("nextDecision"), 0);
        Child(Y, TEXT("economy"))->SetNumberField(TEXT("shiny"), Shiny);
        Child(Y, TEXT("resources"))->SetNumberField(TEXT("twigs"), 0);
        return Save;
    };
    auto Revision = [&](const FBYMSimulation& S)
    { return Num(Child(Child(Yard(S.Serialize()), TEXT("economy")), TEXT("storePurchases")), TEXT("revision")); };
    auto Act = [&](FBYMSimulation& S)
    { S.Tick(Num(Snapshot(S), TEXT("now")) + .01, 60.f); };

    FBYMSimulation ResourceRival;
    if (!Load(*this, ResourceRival, AsRival(Base, 280, 40))) return false;
    FObject ResourceOffer = Product(ResourceRival, TEXT("BR11"));
    const double Cost = Num(ResourceOffer, TEXT("price"));
    const double Quantity = Num(ResourceOffer, TEXT("quantity"));
    const double XP = Num(ResourceOffer, TEXT("xp"));
    const double BeforeXP = Num(Yard(ResourceRival.Serialize()), TEXT("earnedExperience"));
    TestTrue(TEXT("Resource policy fixture offers a source bundle within the30Shiny budget"), Cost > 0 && Cost <= 30);
    Act(ResourceRival);
    TestEqual(TEXT("The real rival scheduler reaches decision41"), Num(Yard(ResourceRival.Serialize()), TEXT("decisions")), 41.);
    TestEqual(TEXT("Rival purchase charges the same host source price"), Num(Shop(ResourceRival), TEXT("shiny")), 280. - Cost);
    TestEqual(TEXT("Rival receives exactly the quoted original bundle"), Num(Child(Home(ResourceRival), TEXT("resources")), TEXT("twigs")), Quantity);
    TestEqual(TEXT("Rival receives the same source experience award"), Num(Yard(ResourceRival.Serialize()), TEXT("earnedExperience")), BeforeXP + XP);
    TestEqual(TEXT("Rival uses one ordinary purchase revision"), Revision(ResourceRival), 1.);
    TestTrue(TEXT("Resource policy preserves at least250Shiny"), Num(Shop(ResourceRival), TEXT("shiny")) >= 250.);
    TestFalse(TEXT("A pre-turn quote cannot replay the rival's completed purchase"), Accepted(ResourceRival.Execute(Owner, TEXT("shopBuy"), Encode(Request(ResourceOffer)))));
    FBYMSimulation ResourceReload;
    if (!Load(*this, ResourceReload, ResourceRival.Serialize())) return false;
    TestEqual(TEXT("Rival resource purchase survives save/load"), Num(Child(Home(ResourceReload), TEXT("resources")), TEXT("twigs")), Quantity);
    TestEqual(TEXT("Rival purchase revision persists once"), Revision(ResourceReload), 1.);

    FBYMSimulation BoostRival;
    if (!Load(*this, BoostRival, AsRival(Trained, 280, 40))) return false;
    Act(BoostRival);
    TestEqual(TEXT("Eligible long-job rival buys only the30Shiny first stage"), Num(Shop(BoostRival), TEXT("shiny")), 250.);
    TestEqual(TEXT("Rival boost activates the ordinary4x host effect"), Num(Child(Shop(BoostRival), TEXT("overdrive")), TEXT("multiplier")), 4.);
    TestEqual(TEXT("Rival boost has the same absolute one-hour expiry"), Num(Product(BoostRival, TEXT("HOD")), TEXT("expiresAt")), Num(Snapshot(BoostRival), TEXT("now")) + 3600.);
    TestEqual(TEXT("Only one consumable is bought on an eligible turn"), Revision(BoostRival), 1.);
    TestEqual(TEXT("Boost selection does not also refill the resource shortage"), Num(Child(Home(BoostRival), TEXT("resources")), TEXT("twigs")), 0.);
    FBYMSimulation BoostReload;
    if (!Load(*this, BoostReload, BoostRival.Serialize())) return false;
    TestEqual(TEXT("Rival active boost persists without buying again"), Num(Product(BoostReload, TEXT("HOD")), TEXT("expiresAt")), Num(Product(BoostRival, TEXT("HOD")), TEXT("expiresAt")));
    TestEqual(TEXT("Rival boost wallet persists"), Num(Shop(BoostReload), TEXT("shiny")), 250.);
    TestEqual(TEXT("Rival boost revision persists"), Revision(BoostReload), 1.);

    FBYMSimulation ReserveRival;
    if (!Load(*this, ReserveRival, AsRival(Trained, 279, 40))) return false;
    Act(ReserveRival);
    TestEqual(TEXT("Below-policy budget never consumes the rival's Shiny reserve"), Num(Shop(ReserveRival), TEXT("shiny")), 279.);
    TestEqual(TEXT("Below-policy budget grants no free consumable"), Revision(ReserveRival), 0.);
    TestEqual(TEXT("Below-policy budget grants no free overdrive"), Num(Child(Shop(ReserveRival), TEXT("overdrive")), TEXT("multiplier")), 1.);

    FBYMSimulation CadenceRival;
    if (!Load(*this, CadenceRival, AsRival(Base, 280, 39))) return false;
    Act(CadenceRival);
    TestEqual(TEXT("Adjacent ordinary decision does not purchase a consumable"), Revision(CadenceRival), 0.);
    TestEqual(TEXT("Adjacent ordinary decision retains Shiny"), Num(Shop(CadenceRival), TEXT("shiny")), 280.);

    Guard.S->ResourceStorageFloor = 1000000;
    FBYMSimulation PriceRival;
    if (!Load(*this, PriceRival, AsRival(Base, 100000, 40))) return false;
    TestTrue(TEXT("Large storage fixture exceeds the bounded resource price"), Num(Product(PriceRival, TEXT("BR11")), TEXT("price")) > 30);
    Act(PriceRival);
    TestEqual(TEXT("Rival refuses resource bundles above its30Shiny policy cap"), Revision(PriceRival), 0.);
    TestEqual(TEXT("Bounded policy cannot burn the whole available wallet"), Num(Shop(PriceRival), TEXT("shiny")), 100000.);
    return true;
}

}
#endif
