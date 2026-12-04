#include "BYMSimulation.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "BYMChaosTestFixture.h"
#include "BYMInfernoMapTestFixture.h"

namespace BYMChaosMissionTests
{
using namespace BYMChaosTests;
FObject Mission(const FBYMSimulation& Sim,const FString& Id)
{for(const auto& Entry:Array(Child(Home(Sim),TEXT("missions")),TEXT("entries")))if(Str(Entry->AsObject(),TEXT("id"))==Id)return Entry->AsObject();return nullptr;}
FObject Request(const FBYMSimulation& Sim,const FString& Id,bool Partial=false)
{FObject P=Obj();P->SetStringField(TEXT("id"),Id);P->SetStringField(TEXT("token"),Str(Mission(Sim,Id),TEXT("token")));P->SetBoolField(TEXT("acceptPartial"),Partial);return P;}
bool Claim(FBYMSimulation& Sim,const FString& Id,bool Partial=false)
{return Do(Sim,TEXT("missionClaim"),Request(Sim,Id,Partial));}
double State(const FBYMSimulation& Sim,const TCHAR* Id)
{return Num(Child(Child(SavedYard(Sim.Serialize()),TEXT("missions")),TEXT("states")),Id);}
bool Prerequisites(FAutomationTestBase& Test,FBYMSimulation& Sim)
{for(const TCHAR* Id:{TEXT("C13"),TEXT("C14"),TEXT("C16")})if(!Test.TestTrue(TEXT("Collect actual Town Hall prerequisite chain"),Claim(Sim,Id,true)))return false;return true;}
FObject Researched(FAutomationTestBase& Test,int32 Level=1)
{
    FObject Save=Fixture(Test);if(!Save)return nullptr;FObject Chaos=Child(SavedYard(Save),TEXT("chaos"));
    Chaos->SetNumberField(TEXT("revision"),31);
    for(const TCHAR* Type:{TEXT("decoy"),TEXT("vacuum"),TEXT("jars")})Child(Chaos,TEXT("levels"))->SetNumberField(Type,Level);
    return Save;
}
void EmptyPreviouslyUsedStock(const FObject& Save)
{
    const FObject Chaos=Child(SavedYard(Save),TEXT("chaos"));Chaos->SetObjectField(TEXT("stock"),Obj());
    Chaos->SetNumberField(TEXT("revision"),Num(Chaos,TEXT("revision"))+1);
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMChaosMissionMigration,"BackyardMMO.ChaosMissions.ResearchMigrationPrerequisitesAndPrivacy",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMChaosMissionMigration::RunTest(const FString& Parameters)
{
    using namespace BYMChaosMissionTests;(void)Parameters;FSettingsGuard Guard;
    FObject Save=Researched(*this,10);if(!Save)return false;FBYMSimulation Sim;if(!Load(*this,Sim,Save))return false;
    for(int32 I=4;I<=12;++I)TestEqual(TEXT("Existing researched milestone qualifies on migration"),State(Sim,*FString::Printf(TEXT("SW%d"),I)),1.);
    TestFalse(TEXT("Chaos quest stays hidden before source C16 collection"),Mission(Sim,TEXT("SW4")).IsValid());
    TestFalse(TEXT("Hidden ready quest cannot be claimed"),Claim(Sim,TEXT("SW4")));
    if(!Prerequisites(*this,Sim))return false;
    TestTrue(TEXT("First original weapon quest becomes visible"),Mission(Sim,TEXT("SW4")).IsValid());
    TestFalse(TEXT("Fifth-level quest still needs first quest collection"),Mission(Sim,TEXT("SW7")).IsValid());
    TestEqual(TEXT("Quote identifies actual current researched reward level"),Num(Mission(Sim,TEXT("SW4")),TEXT("weaponLevel")),10.);
    TestEqual(TEXT("Source completed current research is shown as progress"),Num(Child(Mission(Sim,TEXT("SW4")),TEXT("progress")),TEXT("siege_decoy_level")),10.);
    TestFalse(TEXT("Public own yard contains no private mission data"),Child(Snapshot(Sim),TEXT("yard"))->HasField(TEXT("missions")));
    TestFalse(TEXT("Visitor sees no mission state"),Child(Snapshot(Sim,Other,Owner),TEXT("yard"))->HasField(TEXT("missions")));
    FObject P=Request(Sim,TEXT("SW4"));P->SetStringField(TEXT("yard"),FString(TEXT("inferno:"))+Owner);
    TestFalse(TEXT("Surface weapon mission cannot route through Inferno"),Do(Sim,TEXT("missionClaim"),P));
    TestFalse(TEXT("Other player cannot collect owner's token"),Accepted(Sim.Execute(Other,TEXT("missionClaim"),Encode(Request(Sim,TEXT("SW4"))))));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMChaosMissionRewards,"BackyardMMO.ChaosMissions.AllNineOriginalRewardsNoCostNoXPAndReplay",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMChaosMissionRewards::RunTest(const FString& Parameters)
{
    using namespace BYMChaosMissionTests;(void)Parameters;FSettingsGuard Guard;
    FObject Save=Researched(*this,10);if(!Save)return false;FBYMSimulation Seed;if(!Load(*this,Seed,Save)||!Prerequisites(*this,Seed))return false;Save=Seed.Serialize();
    const TCHAR* Types[3]={TEXT("decoy"),TEXT("vacuum"),TEXT("jars")};
    for(int32 I=4;I<=12;++I)
    {
        FBYMSimulation Sim;if(!Load(*this,Sim,Save))return false;const FString Id=FString::Printf(TEXT("SW%d"),I);
        const FString MainWallet=Encode(Child(SavedYard(Sim.Serialize()),TEXT("resources"))),InfernoWallet=Encode(Child(SavedInferno(Sim.Serialize()),TEXT("resources")));
        const double XP=Num(SavedYard(Sim.Serialize()),TEXT("earnedExperience")),Shiny=Num(ChaosView(Sim),TEXT("shiny")),Revision=Num(ChaosView(Sim),TEXT("revision"));
        const FObject P=Request(Sim,Id);
        TestEqual(TEXT("Every source quest has zero nominal XP"),Num(Mission(Sim,Id),TEXT("xp")),0.);
        TestEqual(TEXT("Every source quest grants one completed weapon"),Num(Mission(Sim,Id),TEXT("nominalWeapons")),1.);
        if(!TestTrue(TEXT("Exact source milestone reward collected"),Do(Sim,TEXT("missionClaim"),P)))return false;
        const FObject Stock=Child(ChaosView(Sim),TEXT("stock"));const FString StockId=Str(Stock,TEXT("id"));
        TestEqual(TEXT("Source type mapping"),Str(Stock,TEXT("type")),FString(Types[(I-4)%3]));
        TestEqual(TEXT("Reward uses current level, not milestone level"),Num(Stock,TEXT("level")),10.);
        TestFalse(TEXT("Actual deployable stock has unique identity"),StockId.IsEmpty());
        TestEqual(TEXT("Claim increments Factory revision once"),Num(ChaosView(Sim),TEXT("revision")),Revision+1);
        TestEqual(TEXT("Zero XP reward does not credit XP"),Num(SavedYard(Sim.Serialize()),TEXT("earnedExperience")),XP);
        TestEqual(TEXT("No surface resource debit"),Encode(Child(SavedYard(Sim.Serialize()),TEXT("resources"))),MainWallet);
        TestEqual(TEXT("No Inferno resource debit"),Encode(Child(SavedInferno(Sim.Serialize()),TEXT("resources"))),InfernoWallet);
        TestEqual(TEXT("No Shiny debit"),Num(ChaosView(Sim),TEXT("shiny")),Shiny);
        TestFalse(TEXT("Same reward cannot be claimed twice"),Do(Sim,TEXT("missionClaim"),P));
        FBYMSimulation Reload;if(!Load(*this,Reload,Sim.Serialize()))return false;
        TestEqual(TEXT("Reward stock persists exactly"),Str(Child(ChaosView(Reload),TEXT("stock")),TEXT("id")),StockId);
        TestFalse(TEXT("Replay remains rejected after host reload"),Do(Reload,TEXT("missionClaim"),P));
        Save=Reload.Serialize();EmptyPreviouslyUsedStock(Save);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMChaosMissionFactory,"BackyardMMO.ChaosMissions.FactoryCapacityDamageAndIndependentResearch",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMChaosMissionFactory::RunTest(const FString& Parameters)
{
    using namespace BYMChaosMissionTests;(void)Parameters;FSettingsGuard Guard;
    FObject Save=Researched(*this);if(!Save)return false;FBYMSimulation Sim;if(!Load(*this,Sim,Save)||!Prerequisites(*this,Sim))return false;
    TestTrue(TEXT("Actual paid production starts"),Do(Sim,TEXT("chaosProduce"),StartRequest(Sim,TEXT("decoy"),false)));
    TestFalse(TEXT("Production blocks free gift"),Claim(Sim,TEXT("SW4")));
    TestEqual(TEXT("Blocked gift has zero accepted weapon count"),Num(Mission(Sim,TEXT("SW4")),TEXT("acceptedWeapons")),0.);
    const FString PaidJob=Str(Job(Sim,false),TEXT("id"));TestFalse(TEXT("Partial flag cannot overwrite paid production"),Claim(Sim,TEXT("SW4"),true));
    TestEqual(TEXT("Rejected reward preserves paid job"),Str(Job(Sim,false),TEXT("id")),PaidJob);
    TestTrue(TEXT("Actual production cancellation frees Factory"),Do(Sim,TEXT("chaosCancel"),JobRequest(Sim,false)));
    TestTrue(TEXT("Unrelated active Lab research starts"),Do(Sim,TEXT("chaosResearch"),StartRequest(Sim,TEXT("vacuum"),true)));
    const FString ResearchId=Str(Job(Sim),TEXT("id"));Save=Sim.Serialize();Building(SavedYard(Save),133)->SetNumberField(TEXT("hp"),0);
    FBYMSimulation Damaged;if(!Load(*this,Damaged,Save))return false;
    TestTrue(TEXT("Original reward accepted by damaged completed empty Factory"),Claim(Damaged,TEXT("SW4")));
    TestEqual(TEXT("Gift does not cancel independent research"),Str(Job(Damaged),TEXT("id")),ResearchId);
    TestFalse(TEXT("Stocked Factory blocks another weapon type"),Claim(Damaged,TEXT("SW5")));
    TestFalse(TEXT("Partial confirmation never discards existing stock"),Claim(Damaged,TEXT("SW5"),true));
    TestEqual(TEXT("Other reward remains uncollected"),State(Damaged,TEXT("SW5")),1.);
    TestEqual(TEXT("First gift remains in Factory"),Str(Child(ChaosView(Damaged),TEXT("stock")),TEXT("type")),FString(TEXT("decoy")));
    FBYMSimulation Reload;TestTrue(TEXT("Damaged Factory gift preserves strict reload invariants"),Load(*this,Reload,Damaged.Serialize()));
    Save=Sim.Serialize();FArray Buildings;for(const auto& V:Array(SavedYard(Save),TEXT("buildings")))if(Num(V->AsObject(),TEXT("type"))!=133)Buildings.Add(V);
    SavedYard(Save)->SetArrayField(TEXT("buildings"),Buildings);FBYMSimulation Missing;if(!Load(*this,Missing,Save))return false;
    TestFalse(TEXT("Missing Factory cannot silently lose the reward"),Claim(Missing,TEXT("SW4")));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMChaosMissionStale,"BackyardMMO.ChaosMissions.CurrentLevelFactoryIdentityAndRevisionConsent",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMChaosMissionStale::RunTest(const FString& Parameters)
{
    using namespace BYMChaosMissionTests;(void)Parameters;FSettingsGuard Guard;
    FObject Save=Researched(*this);if(!Save)return false;FBYMSimulation Sim;if(!Load(*this,Sim,Save)||!Prerequisites(*this,Sim))return false;
    FObject P=Request(Sim,TEXT("SW4"));
    TestTrue(TEXT("Paid research may advance beyond visible reward level"),Do(Sim,TEXT("chaosResearchInstant"),StartRequest(Sim,TEXT("decoy"))));
    TestFalse(TEXT("Earlier level quote is stale"),Do(Sim,TEXT("missionClaim"),P));
    TestEqual(TEXT("Fresh reward level reflects actual research"),Num(Mission(Sim,TEXT("SW4")),TEXT("weaponLevel")),2.);
    P=Request(Sim,TEXT("SW4"));Save=Sim.Serialize();Building(SavedYard(Save),133)->SetStringField(TEXT("id"),TEXT("replacement-factory"));
    FBYMSimulation Rebuilt;if(!Load(*this,Rebuilt,Save))return false;
    TestFalse(TEXT("Rebuilt Factory identity invalidates old consent"),Do(Rebuilt,TEXT("missionClaim"),P));
    P=Request(Rebuilt,TEXT("SW4"));TestTrue(TEXT("Starting independent production changes Factory state"),Do(Rebuilt,TEXT("chaosProduce"),StartRequest(Rebuilt,TEXT("jars"),false)));
    TestTrue(TEXT("Cancelled production becomes empty again"),Do(Rebuilt,TEXT("chaosCancel"),JobRequest(Rebuilt,false)));
    TestFalse(TEXT("Same-looking empty Factory cannot revive previous revision token"),Do(Rebuilt,TEXT("missionClaim"),P));
    TestTrue(TEXT("Fresh exact token grants upgraded reward"),Claim(Rebuilt,TEXT("SW4")));
    TestEqual(TEXT("Granted current research level remains two"),Num(Child(ChaosView(Rebuilt),TEXT("stock")),TEXT("level")),2.);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMChaosMissionRealResearch,"BackyardMMO.ChaosMissions.PaidResearchCompletionAndDeployableGift",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMChaosMissionRealResearch::RunTest(const FString& Parameters)
{
    using namespace BYMChaosMissionTests;(void)Parameters;FSettingsGuard Guard;
    FObject Save=Fixture(*this);if(!Save)return false;FBYMSimulation Sim;if(!Load(*this,Sim,Save)||!Prerequisites(*this,Sim))return false;
    TestEqual(TEXT("Unresearched weapon quest stays pending"),State(Sim,TEXT("SW4")),0.);
    TestTrue(TEXT("Start actual paid source research"),Do(Sim,TEXT("chaosResearch"),StartRequest(Sim,TEXT("decoy"))));
    const double Now=Num(Snapshot(Sim),TEXT("now"));Sim.Tick(Now+60.,0);
    TestEqual(TEXT("Purchase and unfinished timer do not complete mission"),State(Sim,TEXT("SW4")),0.);
    // Use the real paid Finish Now action so the later live-battle reload stays
    // within its wall-clock validation window. Full source timer boundaries are
    // covered independently by the existing thirty-level Chaos economy test.
    TestTrue(TEXT("Complete selected actual research through paid Finish Now"),Do(Sim,TEXT("chaosFinish"),JobRequest(Sim)));
    TestEqual(TEXT("Actual research completion marks source milestone"),State(Sim,TEXT("SW4")),1.);
    TestEqual(TEXT("Finish Now exposes ready UI state without another tick"),Num(Mission(Sim,TEXT("SW4")),TEXT("state")),1.);
    TestTrue(TEXT("Instant research completes another weapon directly"),Do(Sim,TEXT("chaosResearchInstant"),StartRequest(Sim,TEXT("jars"))));
    TestEqual(TEXT("Instant completion exposes ready UI state without another tick"),Num(Mission(Sim,TEXT("SW6")),TEXT("state")),1.);
    if(!TestTrue(TEXT("Collect playable free weapon"),Claim(Sim,TEXT("SW4"))))return false;
    const FString StockId=Str(Child(ChaosView(Sim),TEXT("stock")),TEXT("id"));
    FObject P=Obj();P->SetStringField(TEXT("target"),Other);
    if(!TestTrue(TEXT("Normal invasion starts with gifted weapon"),Do(Sim,TEXT("invade"),P)))return false;
    const FObject Q=Child(Child(Snapshot(Sim,Owner,Other),TEXT("battle")),TEXT("chaosLaunch"));P=Obj();
    for(const TCHAR* Key:{TEXT("battle"),TEXT("type"),TEXT("stockId")})P->SetStringField(Key,Str(Q,Key));
    for(const TCHAR* Key:{TEXT("level"),TEXT("revision")})P->SetNumberField(Key,Num(Q,Key));
    P->SetNumberField(TEXT("x"),1);P->SetNumberField(TEXT("y"),1);
    TestEqual(TEXT("Normal deployment uses gifted identity"),Str(Q,TEXT("stockId")),StockId);
    TestTrue(TEXT("Gift launches through normal authoritative combat"),Do(Sim,TEXT("chaosDeploy"),P));
    TestFalse(TEXT("Gift launch cannot replay"),Do(Sim,TEXT("chaosDeploy"),P));
    TestEqual(TEXT("Consumed gift remains claimed"),State(Sim,TEXT("SW4")),2.);
    FBYMSimulation Reload;TestTrue(TEXT("Live gifted weapon combat saves and reloads"),Load(*this,Reload,Sim.Serialize()));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMChaosMissionPersistence,"BackyardMMO.ChaosMissions.SaveEvidenceRealmAndPrerequisiteValidation",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMChaosMissionPersistence::RunTest(const FString& Parameters)
{
    using namespace BYMChaosMissionTests;(void)Parameters;FSettingsGuard Guard;
    FObject Save=Researched(*this);if(!Save)return false;FBYMSimulation Sim;if(!Load(*this,Sim,Save)||!Prerequisites(*this,Sim)||!Claim(Sim,TEXT("SW4")))return false;
    Save=Sim.Serialize();FString Error;
    for(int32 Case=0;Case<5;++Case)
    {
        FObject Bad=Clone(Save),Y=SavedYard(Bad),M=Child(Y,TEXT("missions"));
        if(Case==0)Child(M,TEXT("states"))->SetNumberField(TEXT("SW7"),1);
        if(Case==1)Child(M,TEXT("states"))->RemoveField(TEXT("C16"));
        if(Case==2)Child(Child(SavedInferno(Bad),TEXT("missions")),TEXT("states"))->SetNumberField(TEXT("SW4"),1);
        if(Case==3)Child(M,TEXT("grants"))->SetNumberField(TEXT("SW4"),1);
        if(Case==4)Child(M,TEXT("stats"))->SetNumberField(TEXT("siege_decoy_level"),10);
        FBYMSimulation Invalid;TestFalse(TEXT("Forged milestone, prerequisite, realm, monster-grant or research evidence rejected"),Invalid.Initialize(Bad,Error));
    }
    FBYMSimulation Valid;TestTrue(TEXT("Unmodified claimed gift save remains accepted"),Load(*this,Valid,Save));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMChaosMissionBot,"BackyardMMO.ChaosMissions.OrdinaryRivalClaimsSameGiftThroughBoundedDecision",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMChaosMissionBot::RunTest(const FString& Parameters)
{
    using namespace BYMChaosMissionTests;(void)Parameters;FSettingsGuard Guard;
    FObject Save=Researched(*this);if(!Save)return false;FBYMSimulation Sim;if(!Load(*this,Sim,Save)||!Prerequisites(*this,Sim))return false;
    for(int32 Pass=0;Pass<67;++Pass)
    {
        bool Collected=false;
        for(const auto& Entry:Array(Child(Home(Sim),TEXT("missions")),TEXT("entries")))
        {const FObject Q=Entry->AsObject();if(!Q->HasField(TEXT("weaponType"))&&Flag(Q,TEXT("canClaim"))&&!Flag(Q,TEXT("requiresPartial"))){Collected=Claim(Sim,Str(Q,TEXT("id")));break;}}
        if(!Collected)break;
    }
    Save=Sim.Serialize();const FObject Y=SavedYard(Save);Y->SetBoolField(TEXT("bot"),true);Y->SetNumberField(TEXT("layoutRevision"),1);
    SavedInferno(Save)->SetBoolField(TEXT("bot"),true);
    Y->SetNumberField(TEXT("decisions"),6);Y->SetNumberField(TEXT("nextDecision"),0);Guard.S->RivalBotCount=1;
    FBYMSimulation Bot;if(!Load(*this,Bot,Save))return false;const double Shiny=Num(ChaosView(Bot),TEXT("shiny"));
    Bot.Tick(Num(Snapshot(Bot),TEXT("now"))+.01,60.f);
    TestEqual(TEXT("Existing bounded decision claims same source quest"),State(Bot,TEXT("SW4")),2.);
    TestEqual(TEXT("Rival receives same deployable weapon"),Str(Child(ChaosView(Bot),TEXT("stock")),TEXT("type")),FString(TEXT("decoy")));
    TestEqual(TEXT("Rival reward costs no invented Shiny"),Num(ChaosView(Bot),TEXT("shiny")),Shiny);
    TestEqual(TEXT("Other original weapon reward remains pending behind occupied Factory"),State(Bot,TEXT("SW5")),1.);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMChaosMissionCrossRealm,"BackyardMMO.ChaosMissions.InfernoBattleBlocksSurfaceWeaponGrant",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMChaosMissionCrossRealm::RunTest(const FString& Parameters)
{
    using namespace BYMChaosMissionTests;(void)Parameters;FSettingsGuard Guard;
    FObject Save=BYMInfernoMapTests::TwoOwners(*this);if(!Save)return false;
    const FObject Chaos=Child(SavedYard(Save),TEXT("chaos"));Chaos->SetNumberField(TEXT("revision"),1);Child(Chaos,TEXT("levels"))->SetNumberField(TEXT("decoy"),1);
    FBYMSimulation Sim;if(!Load(*this,Sim,Save)||!Prerequisites(*this,Sim))return false;
    FObject P=Request(Sim,TEXT("SW4"));const FObject Map=BYMInfernoMapTests::Map(Sim),Camp=BYMInfernoMapTests::Entry(Map,TEXT("wild"));
    if(!TestTrue(TEXT("Actual Inferno personal camp is discoverable"),Camp.IsValid()))return false;
    if(!TestTrue(TEXT("Same account starts actual Inferno invasion"),Do(Sim,TEXT("infernoMapInvade"),BYMInfernoMapTests::Request(Camp))))return false;
    TestFalse(TEXT("Surface reward request blocked while account fights in Inferno"),Do(Sim,TEXT("missionClaim"),P));
    TestEqual(TEXT("Rejected cross-realm request leaves milestone ready"),State(Sim,TEXT("SW4")),1.);
    TestTrue(TEXT("Inferno attack returns normally"),Flag(BYMInfernoMapTests::Retreat(Sim),TEXT("ok")));
    TestTrue(TEXT("Fresh reward claim allowed after other realm battle ends"),Claim(Sim,TEXT("SW4")));
    return true;
}
#endif
