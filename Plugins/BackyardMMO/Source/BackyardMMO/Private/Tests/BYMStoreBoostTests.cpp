#include "BYMSimulation.h"
#include "BYMStoreBoostTiming.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "BYMSettings.h"
#include "Dom/JsonValue.h"
#include "Misc/AutomationTest.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"
#include <cmath>
namespace BYMStoreBoostTests
{
using FObject=TSharedPtr<FJsonObject>;using FArray=TArray<TSharedPtr<FJsonValue>>;
FString CohortOwner()
{ for(int32 I=0;I<10000;++I){const FString Candidate=FString::Printf(TEXT("store-boost-%d"),I);if(GetTypeHash(Candidate)%20U==0U)return Candidate;}return TEXT("store-boost"); }
const FString Owner=CohortOwner();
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
FObject Product(const FBYMSimulation& S,const FString& Code){const FObject Store=Shop(S);for(const auto& V:Array(Store,TEXT("products")))if(Str(V->AsObject(),TEXT("code"))==Code)return V->AsObject();return nullptr;}
FObject Request(const FBYMSimulation& S,const FString& Code){FObject R=Obj(),P=Product(S,Code);R->SetStringField(TEXT("code"),Code);for(const TCHAR* K:{TEXT("revision"),TEXT("expiresAt"),TEXT("expectedShieldUntil")})if(P->HasField(K))R->SetNumberField(K,Num(P,K));R->SetNumberField(TEXT("maxPrice"),Num(P,TEXT("price")));return R;}
bool Buy(FBYMSimulation& S,const FString& Code,const FObject& R=FObject()){return Flag(Decode(S.Execute(Owner,TEXT("shopBuy"),Encode(R?R:Request(S,Code)))),TEXT("ok"));}
bool Load(FAutomationTestBase& T,FBYMSimulation& S,const FObject& Save)
{FString Error;if(!S.Initialize(Save,Error)){T.AddError(Error);return false;}S.Tick(Num(Yard(Save),TEXT("lastEconomy")),0);return true;}
FObject Fixture(FAutomationTestBase& T,bool MapReady=false)
{
    FBYMSimulation Seed;FString Error;if(!Seed.Initialize(nullptr,Error)||!Seed.AddPlayer(Owner,Owner,Error)){T.AddError(Error);return nullptr;}
    FObject Save=Seed.Serialize(),Y=Yard(Save);const double Anchor=Num(Y,TEXT("lastEconomy"))+120.;Y->SetNumberField(TEXT("lastEconomy"),Anchor);
    for(const auto& P:Array(Child(Save,TEXT("worldMap")),TEXT("players")))P->AsObject()->SetNumberField(TEXT("productionAt"),Anchor);
    Child(Y,TEXT("economy"))->SetArrayField(TEXT("mushrooms"),FArray());Child(Y,TEXT("economy"))->SetNumberField(TEXT("shiny"),100000);
    for(const TCHAR* Key:Keys)Child(Y,TEXT("resources"))->SetNumberField(Key,0);
    FArray Buildings=Array(Y,TEXT("buildings"));FObject Store=Clone(Building(Y,13));Store->SetStringField(TEXT("id"),TEXT("boost-store"));Store->SetNumberField(TEXT("type"),12);Store->SetNumberField(TEXT("x"),1);Store->SetNumberField(TEXT("y"),1);Store->SetNumberField(TEXT("hp"),4000);Buildings.Add(MakeShared<FJsonValueObject>(Store));
    if(MapReady)
    {
        FObject Town=Building(Y,14);Town->SetNumberField(TEXT("level"),6);Town->SetNumberField(TEXT("targetLevel"),6);Town->SetNumberField(TEXT("hp"),200000);
        FObject Room=Clone(Store);Room->SetStringField(TEXT("id"),TEXT("boost-map-room"));Room->SetNumberField(TEXT("type"),11);Room->SetNumberField(TEXT("level"),2);Room->SetNumberField(TEXT("targetLevel"),2);Room->SetNumberField(TEXT("hp"),10000);Room->SetNumberField(TEXT("x"),40);Room->SetNumberField(TEXT("y"),1);Buildings.Add(MakeShared<FJsonValueObject>(Room));
    }
    Y->SetArrayField(TEXT("buildings"),Buildings);
    for(int32 Type=1;Type<=4;++Type){FObject B=Building(Y,Type);B->SetNumberField(TEXT("stored"),0);B->SetNumberField(TEXT("productionRemaining"),10);}return Save;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMStoreBoostPurchaseTest,"BackyardMMO.StoreBoosts.SourceProductsQuotesAndExpiry",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMStoreBoostPurchaseTest::RunTest(const FString&)
{
    FSettingsGuard Guard;FObject Save=Fixture(*this);if(!Save)return false;FBYMSimulation S;if(!Load(*this,S,Save))return false;
    const TCHAR* Codes[]={TEXT("PRO1"),TEXT("PRO2"),TEXT("PRO3"),TEXT("MOD"),TEXT("MDOD"),TEXT("MSOD"),TEXT("TOD"),TEXT("BST")};
    const double Prices[]={32,250,1100,500,500,500,600,225};const double Durations[]={86400,604800,2419200,84600,86400,86400,86400,604800};
    const double At=Num(Yard(Save),TEXT("lastEconomy"));double ExpectedShiny=100000,ExpectedProtection=At;
    for(int32 I=0;I<8;++I)
    {
        FObject Quote=Request(S,Codes[I]),Forged=Clone(Quote);Forged->SetNumberField(TEXT("maxPrice"),Prices[I]-1);
        TestFalse(TEXT("Price ceiling rejected without debit"),Buy(S,Codes[I],Forged));
        Forged=Clone(Quote);Forged->SetNumberField(TEXT("durationSeconds"),999999999);Forged->SetNumberField(TEXT("multiplier"),99999);
        TestTrue(TEXT("Valid host quote ignores forged effect"),Buy(S,Codes[I],Forged));ExpectedShiny-=Prices[I];
        TestEqual(TEXT("Exact original price"),Num(Shop(S),TEXT("shiny")),ExpectedShiny);
        TestEqual(TEXT("Exact source duration"),Num(Product(S,Codes[I]),TEXT("expiresAt")),At+Durations[I]);
        TestFalse(TEXT("Receipt cannot be replayed"),Buy(S,Codes[I],Quote));
        TestFalse(TEXT("Active product cannot be bought twice"),Buy(S,Codes[I]));
        if(I<3){ExpectedProtection+=Durations[I];TestEqual(TEXT("Distinct protection products stack"),Num(Home(S),TEXT("shieldUntil")),ExpectedProtection);}
    }
    TestEqual(TEXT("MOD source catalog uses84600 seconds"),Num(Product(S,TEXT("MOD")),TEXT("durationSeconds")),84600.);
    S.Tick(At+84600.,0);TestFalse(TEXT("MOD expires exactly on deadline"),Flag(Product(S,TEXT("MOD")),TEXT("active")));
    TestTrue(TEXT("Expired MOD can be repurchased"),Buy(S,TEXT("MOD")));return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMStoreBoostSaveTest,"BackyardMMO.StoreBoosts.StrictOptionalSaveAndPrivacy",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMStoreBoostSaveTest::RunTest(const FString&)
{
    FSettingsGuard Guard;FObject Save=Fixture(*this);if(!Save)return false;FBYMSimulation S;if(!Load(*this,S,Save))return false;TestTrue(TEXT("Purchase before restart"),Buy(S,TEXT("BST")));
    FObject Saved=S.Serialize();FBYMSimulation Reload;if(!Load(*this,Reload,Saved))return false;TestTrue(TEXT("Paid boost survives restart"),Flag(Product(Reload,TEXT("BST")),TEXT("active")));
    FObject Purchases=Child(Child(Yard(Saved),TEXT("economy")),TEXT("storePurchases"));Purchases->RemoveField(TEXT("timedBoosts"));FBYMSimulation Legacy;if(!Load(*this,Legacy,Saved))return false;TestFalse(TEXT("Old saves have no invented boost"),Flag(Product(Legacy,TEXT("BST")),TEXT("active")));
    for(int32 Mode=0;Mode<5;++Mode)
    {
        FObject Bad=Clone(S.Serialize()),B=Child(Child(Child(Yard(Bad),TEXT("economy")),TEXT("storePurchases")),TEXT("timedBoosts"));
        FArray A=Array(B,TEXT("expires"));if(Mode==0)A.RemoveAt(0);else if(Mode==1)A[0]=MakeShared<FJsonValueString>(TEXT("100"));else if(Mode==2)A[0]=MakeShared<FJsonValueNumber>(-1);else if(Mode==3)A[0]=MakeShared<FJsonValueNumber>(Num(Yard(Bad),TEXT("lastEconomy"))+86401.);else B->SetNumberField(TEXT("version"),2);
        B->SetArrayField(TEXT("expires"),A);FBYMSimulation Broken;FString Error;TestFalse(TEXT("Malformed purchased boost rejected atomically"),Broken.Initialize(Bad,Error));
    }
    FString Error;TestTrue(TEXT("Rival account"),S.AddPlayer(TEXT("boost-rival"),TEXT("Rival"),Error));
    FObject RivalView=Child(Decode(S.Snapshot(TEXT("boost-rival"),Owner)),TEXT("yard"));
    TestFalse(TEXT("Rival shop has no private products"),Child(RivalView,TEXT("shop")).IsValid());
    TestFalse(TEXT("Rival economy has no private combat expiries"),Child(RivalView,TEXT("economy"))->HasField(TEXT("combatBoosts")));return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMStoreBoostToolsTest,"BackyardMMO.StoreBoosts.SharperToolsOnlyNewJobs",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMStoreBoostToolsTest::RunTest(const FString&)
{
    TestEqual(TEXT("Odd source duration truncates before host scaling"),BYMStoreBoostTiming::NewJobSeconds(7.,.5,true),2.5);
    TestEqual(TEXT("Unboosted fractional host clock is preserved"),BYMStoreBoostTiming::NewJobSeconds(7.,.5,false),3.5);
    TestEqual(TEXT("Minimum native positive work remains one second"),BYMStoreBoostTiming::NewJobSeconds(1.,1.,true),1.);
    FSettingsGuard Guard;FObject Save=Fixture(*this);if(!Save)return false;for(const TCHAR* K:Keys)Child(Yard(Save),TEXT("resources"))->SetNumberField(K,100000);
    FBYMSimulation Normal,Boosted;if(!Load(*this,Normal,Save)||!Load(*this,Boosted,Save))return false;
    TestTrue(TEXT("Buy Sharper Tools"),Buy(Boosted,TEXT("BST")));FObject P=Obj();P->SetStringField(TEXT("building"),Str(Building(Yard(Save),1),TEXT("id")));
    TestTrue(TEXT("Normal upgrade starts"),Flag(Decode(Normal.Execute(Owner,TEXT("upgrade"),Encode(P))),TEXT("ok")));
    TestTrue(TEXT("Boosted upgrade starts"),Flag(Decode(Boosted.Execute(Owner,TEXT("upgrade"),Encode(P))),TEXT("ok")));
    const double NormalWork=Num(Building(Yard(Normal.Serialize()),1),TEXT("workRemaining"));const double BoostedWork=Num(Building(Yard(Boosted.Serialize()),1),TEXT("workRemaining"));
    TestTrue(TEXT("New upgrade receives20percentheadstart"),FMath::Abs(BoostedWork-FMath::Max(1.,NormalWork*.8))<.0001);
    TestTrue(TEXT("Tools purchased after job starts"),Buy(Normal,TEXT("BST")));TestEqual(TEXT("Already started work unchanged"),Num(Building(Yard(Normal.Serialize()),1),TEXT("workRemaining")),NormalWork);
    TestTrue(TEXT("Native worker hat timer present"),Num(Child(Home(Boosted),TEXT("workers")),TEXT("toolsExpiresAt"))>0.);return true;
}

FObject HomeCell(const FObject& Save)
{for(const auto& V:Array(Child(Save,TEXT("worldMap")),TEXT("cells")))if(Num(V->AsObject(),TEXT("kind"))==101&&Str(V->AsObject(),TEXT("owner"))==Owner)return V->AsObject();return nullptr;}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMStoreProtectionConsentTest,"BackyardMMO.StoreBoosts.ProtectionConsentLegacyAndMR3",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMStoreProtectionConsentTest::RunTest(const FString&)
{
    FSettingsGuard Guard;
    for(int32 Mode=0;Mode<2;++Mode)
    {
        FObject Save=Fixture(*this,Mode==1);if(!Save)return false;
        for(const TCHAR* K:Keys)Child(Yard(Save),TEXT("resources"))->SetNumberField(K,100000);
        Child(Yard(Save),TEXT("army"))->SetNumberField(TEXT("C1"),5);
        FBYMSimulation S;if(!Load(*this,S,Save))return false;
        TestTrue(TEXT("Buy paid protection"),Buy(S,TEXT("PRO1")));const double Shield=Num(Home(S),TEXT("shieldUntil"));
        TestEqual(TEXT("Home map protection matches purchased shield"),Num(HomeCell(S.Serialize()),TEXT("shieldUntil")),Shield);
        FObject Invade=Obj();FString Operation(TEXT("invade"));
        if(Mode==0)
        {
            FString Error;TestTrue(TEXT("Add unprotected rival"),S.AddPlayer(TEXT("shield-rival"),TEXT("Rival"),Error));Invade->SetStringField(TEXT("target"),TEXT("shield-rival"));
        }
        else
        {
            Operation=TEXT("mapInvade");FObject P=Obj();P->SetNumberField(TEXT("radius"),15);
            FObject Map=Child(Decode(S.Execute(Owner,TEXT("mapView"),Encode(P))),TEXT("map"));FObject Selected;
            for(const auto& V:Array(Map,TEXT("cells")))
            {
                const FObject C=V->AsObject();const int32 Kind=static_cast<int32>(Num(C,TEXT("kind")));
                if(Kind!=1&&Kind!=102&&Kind!=103&&Kind!=104)continue;
                P->SetStringField(TEXT("selected"),Str(C,TEXT("id")));FObject Choice=Child(Child(Decode(S.Execute(Owner,TEXT("mapView"),Encode(P))),TEXT("map")),TEXT("selected"));
                if(Flag(Choice,TEXT("canAttack"))){Selected=Choice;break;}
            }
            if(!Selected){AddError(TEXT("MR3 fixture has no eligible territory"));return false;}
            Invade->SetStringField(TEXT("cell"),Str(Selected,TEXT("id")));Invade->SetStringField(TEXT("expectedOwner"),Str(Selected,TEXT("owner")));Invade->SetNumberField(TEXT("expectedRevision"),Num(Selected,TEXT("revision")));Invade->SetObjectField(TEXT("maxCost"),Child(Selected,TEXT("attackCost")));
        }
        TestTrue(TEXT("Unconsented scouting may start without breaking shield"),Flag(Decode(S.Execute(Owner,Operation,Encode(Invade))),TEXT("ok")));
        TestEqual(TEXT("Scouting preserves protection"),Num(Home(S),TEXT("shieldUntil")),Shield);
        FObject BattleSave=S.Serialize();
        for(const auto& SavedBattle:Array(BattleSave,TEXT("battles"))) SavedBattle->AsObject()->RemoveField(TEXT("shieldConsentUntil"));
        if(!Load(*this,S,BattleSave))return false;
        TestEqual(TEXT("Old battle save defaults to unconsented shield"),Num(Array(S.Serialize(),TEXT("battles"))[0]->AsObject(),TEXT("shieldConsentUntil")),0.);
        const FArray& Battles=Array(BattleSave,TEXT("battles"));if(Battles.IsEmpty()){AddError(TEXT("No scouting battle"));return false;}
        const FString Defender=Str(Battles[0]->AsObject(),TEXT("defender"));FObject Target=Child(Decode(S.Snapshot(Owner,Defender)),TEXT("yard"));
        FObject Deploy=Obj();Deploy->SetStringField(TEXT("type"),TEXT("C1"));Deploy->SetNumberField(TEXT("count"),1);Deploy->SetNumberField(TEXT("x"),Num(Target,TEXT("minX")));Deploy->SetNumberField(TEXT("y"),Num(Target,TEXT("minY")));
        TestFalse(TEXT("Missing hostile consent rejects without spending troop"),Flag(Decode(S.Execute(Owner,TEXT("deploy"),Encode(Deploy))),TEXT("ok")));
        TestEqual(TEXT("Rejected hostile action preserves shield"),Num(Home(S),TEXT("shieldUntil")),Shield);
        Deploy->SetNumberField(TEXT("acceptedShieldUntil"),Shield-1.);TestFalse(TEXT("Stale protection consent rejected"),Flag(Decode(S.Execute(Owner,TEXT("deploy"),Encode(Deploy))),TEXT("ok")));
        Deploy->SetNumberField(TEXT("acceptedShieldUntil"),Shield);Deploy->SetNumberField(TEXT("count"),0);
        TestFalse(TEXT("Invalid deployment with valid consent preserves shield"),Flag(Decode(S.Execute(Owner,TEXT("deploy"),Encode(Deploy))),TEXT("ok")));TestEqual(TEXT("No premature shield loss"),Num(Home(S),TEXT("shieldUntil")),Shield);
        Deploy->SetNumberField(TEXT("count"),1);TestTrue(TEXT("Consented valid deployment starts combat"),Flag(Decode(S.Execute(Owner,TEXT("deploy"),Encode(Deploy))),TEXT("ok")));
        TestEqual(TEXT("Hostile action clears yard shield"),Num(Home(S),TEXT("shieldUntil")),0.);TestEqual(TEXT("No phantom MR3 home shield"),Num(HomeCell(S.Serialize()),TEXT("shieldUntil")),0.);
        TestFalse(TEXT("Paid product availability cleared after hostile action"),Flag(Product(S,TEXT("PRO1")),TEXT("active")));
        FBYMSimulation Reload;if(!Load(*this,Reload,S.Serialize()))return false;TestEqual(TEXT("Reload cannot revive map protection"),Num(HomeCell(Reload.Serialize()),TEXT("shieldUntil")),0.);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMStoreBoostBotPolicyTest,"BackyardMMO.StoreBoosts.RivalsPayReserveAndShieldBounds",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMStoreBoostBotPolicyTest::RunTest(const FString&)
{
    FSettingsGuard Guard;FObject Base=Fixture(*this);if(!Base)return false;Guard.S->RivalBotCount=1;
    const uint32 Seed=GetTypeHash(Owner);TestEqual(TEXT("Fixture selects real paid-shield cohort"),Seed%20U,0U);
    auto Decision=[&](int32 Divisor)
    {
        int32 N=static_cast<int32>(Seed%static_cast<uint32>(Divisor));if(N==0)N=Divisor;
        while(N%7==0||N%9==0||N%12==0||N%41==0||N%97==0||(Divisor!=997&&N%997==static_cast<int32>(Seed%997U))||(Divisor==211&&N%149==static_cast<int32>(Seed%149U)))N+=Divisor;
        return N;
    };
    struct FCase{int32 Divisor;int32 Wallet;double ShieldSeconds;const TCHAR* Code;bool Buy;};
    const FCase Cases[]={{997,282,0,TEXT("PRO1"),true},{997,281,0,TEXT("PRO1"),false},{997,282,7200,TEXT("PRO1"),false},{149,475,0,TEXT("BST"),true},{149,474,0,TEXT("BST"),false},{211,750,0,TEXT("MOD"),true}};
    for(const FCase& C:Cases)
    {
        FObject Save=Clone(Base),Y=Yard(Save);const double At=Num(Y,TEXT("lastEconomy"));Y->SetBoolField(TEXT("bot"),true);Y->SetNumberField(TEXT("layoutRevision"),1);Y->SetNumberField(TEXT("losses"),1);Y->SetNumberField(TEXT("decisions"),Decision(C.Divisor)-1);Y->SetNumberField(TEXT("nextDecision"),0);Y->SetNumberField(TEXT("shieldUntil"),C.ShieldSeconds>0?At+C.ShieldSeconds:0.);
        Child(Y,TEXT("economy"))->SetNumberField(TEXT("shiny"),C.Wallet);Child(Y,TEXT("army"))->SetNumberField(TEXT("C1"),C.Divisor==211?1:0);
        FBYMSimulation S;if(!Load(*this,S,Save))return false;S.Tick(At+.01,60.f);
        TestEqual(TEXT("Bounded bot policy pays or refuses through store authority"),Flag(Product(S,C.Code),TEXT("active")),C.Buy);
        TestEqual(TEXT("Bot retains exact250Shiny reserve"),Num(Shop(S),TEXT("shiny")),C.Buy?250.:static_cast<double>(C.Wallet));
        if(C.ShieldSeconds>0)TestEqual(TEXT("Bots never extend existing active shields"),Num(Home(S),TEXT("shieldUntil")),At+C.ShieldSeconds);
        if(C.Buy)TestEqual(TEXT("Bot purchase uses ordinary replay revision"),Num(Product(S,C.Code),TEXT("revision")),1.);
    }
    Guard.S->BeginnerRivalPercent=100;FObject Save=Clone(Base),Y=Yard(Save);Y->SetBoolField(TEXT("bot"),true);Y->SetNumberField(TEXT("layoutRevision"),1);Y->SetNumberField(TEXT("losses"),1);Y->SetNumberField(TEXT("decisions"),Decision(997)-1);Y->SetNumberField(TEXT("nextDecision"),0);Child(Y,TEXT("economy"))->SetNumberField(TEXT("shiny"),5000);
    FBYMSimulation Beginner;if(!Load(*this,Beginner,Save))return false;Beginner.Tick(Num(Y,TEXT("lastEconomy"))+.01,60.f);
    TestFalse(TEXT("Beginner rival cannot buy protection"),Flag(Product(Beginner,TEXT("PRO1")),TEXT("active")));TestEqual(TEXT("Beginner shiny remains untouched"),Num(Shop(Beginner),TEXT("shiny")),5000.);return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMStoreBoostLegacyBotConsentTest,"BackyardMMO.StoreBoosts.LegacyProtectedBotBattleResumes",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMStoreBoostLegacyBotConsentTest::RunTest(const FString&)
{
    FSettingsGuard Guard;FObject Save=Fixture(*this);if(!Save)return false;Child(Yard(Save),TEXT("army"))->SetNumberField(TEXT("C1"),5);
    FBYMSimulation Seed;if(!Load(*this,Seed,Save))return false;FString Error;
    TestTrue(TEXT("Protected host can buy the source product"),Buy(Seed,TEXT("PRO1")));
    TestTrue(TEXT("Add defender"),Seed.AddPlayer(TEXT("legacy-bot-rival"),TEXT("Rival"),Error));FObject Invade=Obj();Invade->SetStringField(TEXT("target"),TEXT("legacy-bot-rival"));
    TestTrue(TEXT("Start harmless scouting before old save"),Flag(Decode(Seed.Execute(Owner,TEXT("invade"),Encode(Invade))),TEXT("ok")));
    Save=Seed.Serialize();for(const auto& B:Array(Save,TEXT("battles")))B->AsObject()->RemoveField(TEXT("shieldConsentUntil"));
    FObject Bot=Yard(Save);Bot->SetBoolField(TEXT("bot"),true);Bot->SetNumberField(TEXT("layoutRevision"),1);Bot->SetNumberField(TEXT("nextDecision"),0);Guard.S->RivalBotCount=1;
    FBYMSimulation S;if(!Load(*this,S,Save))return false;const double At=Num(Bot,TEXT("lastEconomy"));
    TestTrue(TEXT("Legacy bot begins with paid protection"),Num(Home(S),TEXT("shieldUntil"))>At);
    S.Tick(At+.01,60.f);const FObject After=S.Serialize();const FArray& Battles=Array(After,TEXT("battles"));
    TestTrue(TEXT("Host AI resumes real deployment after legacy load"),!Battles.IsEmpty()&&Num(Battles[0]->AsObject(),TEXT("deployed"))>0);
    TestEqual(TEXT("Explicit bot consent ends the shield only on deployment"),Num(Home(S),TEXT("shieldUntil")),0.);
    TestEqual(TEXT("Bot resume also clears cached map protection"),Num(HomeCell(After),TEXT("shieldUntil")),0.);
    TestTrue(TEXT("Deployed bot monsters are actually consumed"),Num(Child(Home(S),TEXT("army")),TEXT("C1"))<5.);return true;
}
}
#endif
