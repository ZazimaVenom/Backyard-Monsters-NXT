#include "BYMSimulation.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "BYMSettings.h"
#include "Dom/JsonValue.h"
#include "Misc/AutomationTest.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"
namespace BYMMissionTests
{
using O=TSharedPtr<FJsonObject>;using A=TArray<TSharedPtr<FJsonValue>>;
const FString Owner=TEXT("mission-owner"),Other=TEXT("mission-other");
O Obj(){return MakeShared<FJsonObject>();}
O Decode(const FString& Text){O V;FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text),V);return V;}
FString Encode(const O& V){FString Text;FJsonSerializer::Serialize(V.ToSharedRef(),TJsonWriterFactory<>::Create(&Text));return Text;}
O Clone(const O& V){return Decode(Encode(V));}
O Child(const O& V,const TCHAR* K){const O* P=nullptr;return V&&V->TryGetObjectField(K,P)&&P?*P:O();}
A Array(const O& V,const TCHAR* K){const A* P=nullptr;return V&&V->TryGetArrayField(K,P)&&P?*P:A();}
double N(const O& V,const TCHAR* K){double R=0;if(V)V->TryGetNumberField(K,R);return R;}
FString S(const O& V,const TCHAR* K){FString R;if(V)V->TryGetStringField(K,R);return R;}
bool B(const O& V,const TCHAR* K){bool R=false;return V&&V->TryGetBoolField(K,R)&&R;}
bool Ok(const FString& Text){return B(Decode(Text),TEXT("ok"));}
O Snapshot(const FBYMSimulation& Sim,const FString& Id=Owner){return Decode(Sim.Snapshot(Id,FString()));}
O Home(const FBYMSimulation& Sim,const FString& Id=Owner){return Child(Snapshot(Sim,Id),TEXT("home"));}
O SavedYard(const O& Save,const FString& Id=Owner){for(const auto& V:Array(Save,TEXT("yards")))if(S(V->AsObject(),TEXT("id"))==Id)return V->AsObject();return nullptr;}
O Building(const O& Y,int32 Type){for(const auto& V:Array(Y,TEXT("buildings")))if(N(V->AsObject(),TEXT("type"))==Type)return V->AsObject();return nullptr;}
O Mission(const FBYMSimulation& Sim,const FString& Id){for(const auto& V:Array(Child(Home(Sim),TEXT("missions")),TEXT("entries")))if(S(V->AsObject(),TEXT("id"))==Id)return V->AsObject();return nullptr;}
O Request(const FBYMSimulation& Sim,const FString& Id,bool Partial=false){O P=Obj();P->SetStringField(TEXT("id"),Id);P->SetStringField(TEXT("token"),S(Mission(Sim,Id),TEXT("token")));P->SetBoolField(TEXT("acceptPartial"),Partial);return P;}
bool Claim(FBYMSimulation& Sim,const FString& Id,bool Partial=false){return Ok(Sim.Execute(Owner,TEXT("missionClaim"),Encode(Request(Sim,Id,Partial))));}
double State(const FBYMSimulation& Sim,const TCHAR* Id){return N(Child(Child(SavedYard(Sim.Serialize()),TEXT("missions")),TEXT("states")),Id);}
double Stat(const FBYMSimulation& Sim,const TCHAR* Id){return N(Child(Child(SavedYard(Sim.Serialize()),TEXT("missions")),TEXT("stats")),Id);}
// These bot fixtures exercise ordinary original mission progression.
struct Guard
{
 UBYMSettings* V=GetMutableDefault<UBYMSettings>();int32 Bots=V->RivalBotCount,BeginnerPercent=V->BeginnerRivalPercent,Cells=V->YardCells,Start=V->StartingResources,Floor=V->ResourceStorageFloor;
 float Production=V->ResourceProductionMultiplier,Training=V->TrainingTimeMultiplier,Construction=V->ConstructionTimeMultiplier;
 Guard(){V->RivalBotCount=0;V->BeginnerRivalPercent=0;V->YardCells=100;V->StartingResources=1000000;V->ResourceStorageFloor=1000000;V->ResourceProductionMultiplier=0;V->TrainingTimeMultiplier=1;V->ConstructionTimeMultiplier=1;}
 ~Guard(){V->RivalBotCount=Bots;V->BeginnerRivalPercent=BeginnerPercent;V->YardCells=Cells;V->StartingResources=Start;V->ResourceStorageFloor=Floor;V->ResourceProductionMultiplier=Production;V->TrainingTimeMultiplier=Training;V->ConstructionTimeMultiplier=Construction;}
};
bool Load(FAutomationTestBase& T,FBYMSimulation& Sim,const O& Save){FString Error;if(Sim.Initialize(Save,Error))return true;T.AddError(Error);return false;}
O Seed(FAutomationTestBase& T){FBYMSimulation Sim;if(!Load(T,Sim,nullptr))return nullptr;FString Error;if(!Sim.AddPlayer(Owner,Owner,Error)||!Sim.AddPlayer(Other,Other,Error)){T.AddError(Error);return nullptr;}return Sim.Serialize();}
void Level(const O& Y,int32 Type,int32 Value,double HP){O F=Building(Y,Type);F->SetNumberField(TEXT("level"),Value);F->SetNumberField(TEXT("targetLevel"),Value);F->SetNumberField(TEXT("hp"),HP);}
O Add(const O& Y,int32 Type,const FString& Id,int32 X,int32 PosY,double HP)
{O F=Clone(Building(Y,13));F->SetStringField(TEXT("id"),Id);F->SetNumberField(TEXT("type"),Type);F->SetNumberField(TEXT("x"),X);F->SetNumberField(TEXT("y"),PosY);F->SetNumberField(TEXT("hp"),HP);F->SetObjectField(TEXT("garrison"),Obj());A Buildings=Array(Y,TEXT("buildings"));Buildings.Add(MakeShared<FJsonValueObject>(F));Y->SetArrayField(TEXT("buildings"),Buildings);return F;}
bool TownReward(FAutomationTestBase& T,FBYMSimulation& Sim,const O& Save)
{Level(SavedYard(Save),14,4,42000);if(!Load(T,Sim,Save))return false;return T.TestTrue(TEXT("Claim original TownHall2 prerequisite"),Claim(Sim,TEXT("C13")))&&T.TestTrue(TEXT("Claim original TownHall3 prerequisite"),Claim(Sim,TEXT("C14")));}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMMissionMigrationTest,"BackyardMMO.Missions.OriginalMigrationVisibilityLatchingAndPrivateState",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMMissionMigrationTest::RunTest(const FString& Parameters)
{
 Guard G;O Save=Seed(*this);if(!Save)return false;O Y=SavedYard(Save);Y->RemoveField(TEXT("missions"));
 Child(Y,TEXT("economy"))->SetNumberField(TEXT("mushroomsPicked"),5);
 FBYMSimulation Sim;if(!Load(*this,Sim,Save))return false;
 TestEqual(TEXT("Existing completed Housing qualifies once"),N(Mission(Sim,TEXT("CR3")),TEXT("state")),1.);
 TestFalse(TEXT("Completed Locker remains hidden until C13 claimed"),Mission(Sim,TEXT("CR1")).IsValid());
 TestEqual(TEXT("Hidden mission readiness still latches"),State(Sim,TEXT("CR1")),1.);
 TestEqual(TEXT("No invented historical banking"),Stat(Sim,TEXT("singleclickbank")),0.);TestEqual(TEXT("No invented historical juicing"),Stat(Sim,TEXT("monstersblended")),0.);
 TestFalse(TEXT("Mission state never appears in public yard"),Child(Snapshot(Sim),TEXT("yard"))->HasField(TEXT("missions")));
 const O Visiting=Decode(Sim.Snapshot(Other,Owner));TestFalse(TEXT("Visitor cannot read target mission states"),Child(Visiting,TEXT("yard"))->HasField(TEXT("missions")));
 TestFalse(TEXT("Unavailable mission cannot be claimed"),Claim(Sim,TEXT("C13")));TestFalse(TEXT("Blocked original C8 cannot grant Shiny"),Claim(Sim,TEXT("C8")));
 Save=Sim.Serialize();Level(SavedYard(Save),14,2,8800);FBYMSimulation Upgraded;if(!Load(*this,Upgraded,Save))return false;
 TestTrue(TEXT("Actual prerequisite claim succeeds"),Claim(Upgraded,TEXT("C13")));TestEqual(TEXT("Already ready child immediately appears"),N(Mission(Upgraded,TEXT("CR1")),TEXT("state")),1.);
 Save=Upgraded.Serialize();Level(SavedYard(Save),14,1,4000);FBYMSimulation Again;if(!Load(*this,Again,Save))return false;
 TestEqual(TEXT("Historical completed level never decreases"),Stat(Again,TEXT("b14lvl")),2.);TestEqual(TEXT("Claim remains claimed after reload"),State(Again,TEXT("C13")),2.);
 return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMMissionResourceClaimTest,"BackyardMMO.Missions.ResourceOverCapacityXPReplayAndNumericLimit",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMMissionResourceClaimTest::RunTest(const FString& Parameters)
{
 Guard G;O Save=Seed(*this);if(!Save)return false;O Y=SavedYard(Save);const double Capacity=N(Y,TEXT("storageCapacity"));
 for(const TCHAR* K:{TEXT("twigs"),TEXT("pebbles"),TEXT("putty"),TEXT("goo")})Child(Y,TEXT("resources"))->SetNumberField(K,Capacity);
 FBYMSimulation Sim;if(!Load(*this,Sim,Save))return false;const O P=Request(Sim,TEXT("CR3"));const double XP=N(SavedYard(Sim.Serialize()),TEXT("earnedExperience"));
 TestTrue(TEXT("Source mission resources bypass normal storage"),Ok(Sim.Execute(Owner,TEXT("missionClaim"),Encode(P))));
 for(const TCHAR* K:{TEXT("twigs"),TEXT("pebbles"),TEXT("putty"),TEXT("goo")})TestEqual(TEXT("Every full original resource reward is accepted"),N(Child(Home(Sim),TEXT("resources")),K),Capacity+2000.);
 TestEqual(TEXT("Mission XP uses nominal resource total/50"),N(SavedYard(Sim.Serialize()),TEXT("earnedExperience")),XP+160.);
 TestFalse(TEXT("Duplicate request cannot repeat rewards"),Ok(Sim.Execute(Owner,TEXT("missionClaim"),Encode(P))));
 FBYMSimulation Reload;if(!Load(*this,Reload,Sim.Serialize()))return false;TestEqual(TEXT("Overcapacity wallet survives host reload"),N(Child(Home(Reload),TEXT("resources")),TEXT("goo")),Capacity+2000.);
 TestFalse(TEXT("Reload cannot replay reward"),Ok(Reload.Execute(Owner,TEXT("missionClaim"),Encode(P))));
 Save=Reload.Serialize();Child(SavedYard(Save),TEXT("resources"))->SetNumberField(TEXT("twigs"),1000000000);FBYMSimulation Full;if(!Load(*this,Full,Save))return false;
 TestFalse(TEXT("Hard numeric bound rejects full transaction instead of truncating"),Claim(Full,TEXT("S1")));TestEqual(TEXT("Rejected claim remains ready"),State(Full,TEXT("S1")),1.);
 return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMMissionBankTest,"BackyardMMO.Missions.SingleCollectorRecordUsesAttemptNotAcceptedOrAggregate",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMMissionBankTest::RunTest(const FString& Parameters)
{
 Guard G;O Save=Seed(*this);if(!Save)return false;O Y=SavedYard(Save);Level(Y,1,2,950);Building(Y,1)->SetNumberField(TEXT("stored"),1500);Child(Y,TEXT("resources"))->SetNumberField(TEXT("twigs"),N(Y,TEXT("storageCapacity")));
 FBYMSimulation Sim;if(!Load(*this,Sim,Save))return false;const double XP=N(SavedYard(Sim.Serialize()),TEXT("earnedExperience"));O P=Obj();P->SetStringField(TEXT("building"),S(Building(Y,1),TEXT("id")));
 TestTrue(TEXT("Host bank permits source zero-accepted attempt"),Ok(Sim.Execute(Owner,TEXT("collect"),Encode(P))));TestEqual(TEXT("Mission records attempted single collector amount"),Stat(Sim,TEXT("singleclickbank")),1500.);
 TestEqual(TEXT("Normal collector XP still uses accepted amount"),N(SavedYard(Sim.Serialize()),TEXT("earnedExperience")),XP);TestEqual(TEXT("Bank mission latches with full storage"),N(Mission(Sim,TEXT("BK1")),TEXT("state")),1.);
 Save=Seed(*this);Y=SavedYard(Save);Level(Y,1,2,950);Level(Y,2,2,950);Building(Y,1)->SetNumberField(TEXT("stored"),800);Building(Y,2)->SetNumberField(TEXT("stored"),800);
 FBYMSimulation All;if(!Load(*this,All,Save))return false;TestTrue(TEXT("Collect all succeeds"),Ok(All.Execute(Owner,TEXT("collect"),TEXT("{}"))));
 TestEqual(TEXT("Two collectors never sum into singleclickbank"),Stat(All,TEXT("singleclickbank")),800.);TestEqual(TEXT("Record below threshold does not complete BK1"),State(All,TEXT("BK1")),0.);
 return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMMissionBuildingTest,"BackyardMMO.Missions.BuildCompletionNotPurchaseAndNoRepeatedClaim",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMMissionBuildingTest::RunTest(const FString& Parameters)
{
 Guard G;O Save=Seed(*this);if(!Save)return false;FBYMSimulation Sim;if(!Load(*this,Sim,Save))return false;
 O P=Obj();P->SetStringField(TEXT("building"),S(Building(SavedYard(Save),1),TEXT("id")));
 TestTrue(TEXT("Buy real building upgrade"),Ok(Sim.Execute(Owner,TEXT("upgrade"),Encode(P))));TestEqual(TEXT("Purchased targetlevel does not complete mission"),State(Sim,TEXT("U1")),0.);
 const double Now=N(Snapshot(Sim),TEXT("now"));Sim.Tick(Now+3600,0.f);TestEqual(TEXT("Worker-completed upgrade latches source rule"),State(Sim,TEXT("U1")),1.);
 TestTrue(TEXT("Upgrade mission reward can be claimed"),Claim(Sim,TEXT("U1")));const double XP=N(SavedYard(Sim.Serialize()),TEXT("earnedExperience"));
 Sim.Tick(Now+7200,0.f);TestEqual(TEXT("Repeated advancement does not regrant mission XP"),N(SavedYard(Sim.Serialize()),TEXT("earnedExperience")),XP);
 TestEqual(TEXT("Building source high-water stat retained"),Stat(Sim,TEXT("b1lvl")),2.);
 Save=Seed(*this);Add(SavedYard(Save),12,TEXT("mission-store"),80,80,4000);FBYMSimulation Instant;if(!Load(*this,Instant,Save))return false;
 P=Obj();P->SetStringField(TEXT("building"),S(Building(SavedYard(Save),1),TEXT("id")));
 TestTrue(TEXT("Start second real upgrade for speedup path"),Ok(Instant.Execute(Owner,TEXT("upgrade"),Encode(P))));
 O Work=Building(SavedYard(Instant.Serialize()),1),Speed=Obj();Speed->SetStringField(TEXT("building"),S(Work,TEXT("id")));Speed->SetStringField(TEXT("job"),S(Work,TEXT("jobId")));
 Speed->SetStringField(TEXT("code"),TEXT("SP1"));Speed->SetNumberField(TEXT("revision"),N(Work,TEXT("speedupRevision")));Speed->SetNumberField(TEXT("maxPrice"),0);
 TestTrue(TEXT("Free source speedup directly completes building"),Ok(Instant.Execute(Owner,TEXT("shopSpeedup"),Encode(Speed))));
 TestEqual(TEXT("Direct completion latches mission before any later tick or save"),N(Mission(Instant,TEXT("U1")),TEXT("state")),1.);return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMMissionPartialTest,"BackyardMMO.Missions.MonsterPartialConsentStaleQuoteAndNominalXP",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMMissionPartialTest::RunTest(const FString& Parameters)
{
 Guard G;O Save=Seed(*this);if(!Save)return false;FBYMSimulation Sim;if(!TownReward(*this,Sim,Save))return false;
 O Q=Mission(Sim,TEXT("C15"));TestEqual(TEXT("TownHall4 gives original twenty Bandito"),N(Q,TEXT("nominalMonsters")),20.);TestEqual(TEXT("Actual free housing fits eight"),N(Q,TEXT("acceptedMonsters")),8.);
 TestEqual(TEXT("Exact loss is twelve"),N(Q,TEXT("lostMonsters")),12.);TestTrue(TEXT("Partial grant requires explicit consent"),B(Q,TEXT("requiresPartial")));
 TestFalse(TEXT("Normal collect cannot silently discard monsters"),Claim(Sim,TEXT("C15")));TestEqual(TEXT("Declined reward stays ready"),State(Sim,TEXT("C15")),1.);
 const O Stale=Request(Sim,TEXT("C15"),true);Save=Sim.Serialize();Child(SavedYard(Save),TEXT("army"))->SetNumberField(TEXT("C1"),1);FBYMSimulation Changed;if(!Load(*this,Changed,Save))return false;
 TestFalse(TEXT("Changed housing invalidates old consent even if same fit count"),Ok(Changed.Execute(Owner,TEXT("missionClaim"),Encode(Stale))));
 const double XP=N(SavedYard(Changed.Serialize()),TEXT("earnedExperience"));TestTrue(TEXT("Reviewed partial reward succeeds"),Claim(Changed,TEXT("C15"),true));
 TestEqual(TEXT("Nominal full monster value grants source XP"),N(SavedYard(Changed.Serialize()),TEXT("earnedExperience")),XP+4800.);TestEqual(TEXT("Only fitting monsters enter ready army"),N(Child(Home(Changed),TEXT("army")),TEXT("C9")),8.);
 TestEqual(TEXT("Reward does not unlock Locker species"),N(Child(SavedYard(Changed.Serialize()),TEXT("monsterLevels")),TEXT("C9")),0.);
 TestFalse(TEXT("Bonus ownership cannot train more locked creatures"),Ok(Changed.Execute(Owner,TEXT("train"),TEXT("{\"type\":\"C9\",\"count\":1}"))));
 FBYMSimulation Reload;if(!Load(*this,Reload,Changed.Serialize()))return false;TestEqual(TEXT("Accepted locked gift survives save reload"),N(Child(Home(Reload),TEXT("army")),TEXT("C9")),8.);
 Save=Seed(*this);Child(SavedYard(Save),TEXT("army"))->SetNumberField(TEXT("C1"),25);FBYMSimulation Zero;if(!TownReward(*this,Zero,Save))return false;
 TestEqual(TEXT("Full housing quote explicitly accepts zero"),N(Mission(Zero,TEXT("C15")),TEXT("acceptedMonsters")),0.);TestTrue(TEXT("Original explicit all-lost confirmation is supported"),Claim(Zero,TEXT("C15"),true));
 TestEqual(TEXT("All-lost claim creates no usable stock"),N(Child(Home(Zero),TEXT("army")),TEXT("C9")),0.);return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMMissionGiftPathsTest,"BackyardMMO.Missions.LockedGiftBunkerJuicerBattleAndForgeryBounds",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMMissionGiftPathsTest::RunTest(const FString& Parameters)
{
 Guard G;O Save=Seed(*this);if(!Save)return false;O Y=SavedYard(Save);Add(Y,9,TEXT("mission-juicer"),80,80,16000);Add(Y,22,TEXT("mission-bunker"),70,80,10000);
 FBYMSimulation Sim;if(!TownReward(*this,Sim,Save)||!TestTrue(TEXT("Collect locked Bandito reward"),Claim(Sim,TEXT("C15"),true)))return false;
 O P=Decode(TEXT("{\"building\":\"mission-bunker\"}"));
 // Real transfer uses a selected species/count; authority still prices Putty.
 P->SetStringField(TEXT("type"),TEXT("C9"));P->SetNumberField(TEXT("count"),1);
 TestTrue(TEXT("Granted locked species may use ordinary Bunker"),Ok(Sim.Execute(Owner,TEXT("bunkerTransfer"),Encode(P))));
 TestTrue(TEXT("Granted locked species may travel to Juicer"),Ok(Sim.Execute(Owner,TEXT("juice"),TEXT("{\"building\":\"mission-juicer\",\"expectedLevel\":1,\"selection\":{\"C9\":1},\"expected\":{\"C9\":7}}"))));
 TestEqual(TEXT("Source blended count advances on dispatch"),Stat(Sim,TEXT("monstersblended")),1.);
 Save=Sim.Serialize();FBYMSimulation Reload;if(!Load(*this,Reload,Save))return false;
 TestEqual(TEXT("Gift remains locked after all ownership paths reload"),N(Child(SavedYard(Reload.Serialize()),TEXT("monsterLevels")),TEXT("C9")),0.);
 O Corrupt=Clone(Save);Child(SavedYard(Corrupt),TEXT("army"))->SetNumberField(TEXT("C9"),20);FBYMSimulation Bad;FString Error;
 TestFalse(TEXT("Locked aggregate stock cannot exceed actual accepted gifts"),Bad.Initialize(Corrupt,Error));
 TestTrue(TEXT("Invade through ordinary command"),Ok(Reload.Execute(Owner,TEXT("invade"),Encode([](){O V=Obj();V->SetStringField(TEXT("target"),Other);return V;}()))));
 TestTrue(TEXT("Gift may deploy without unlocking its Locker"),Ok(Reload.Execute(Owner,TEXT("deploy"),TEXT("{\"type\":\"C9\",\"count\":1,\"x\":1,\"y\":1}"))));
 FBYMSimulation BattleReload;if(!Load(*this,BattleReload,Reload.Serialize()))return false;TestTrue(TEXT("Active deployed gift reloads"),BattleReload.HasActiveBattles());return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMMissionMalformedTest,"BackyardMMO.Missions.MalformedStateAndNoPartialMutation",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMMissionMalformedTest::RunTest(const FString& Parameters)
{
 Guard G;O Save=Seed(*this);if(!Save)return false;FString Error;
 for(int32 Case=0;Case<5;++Case)
 {
  O Bad=Clone(Save),M=Child(SavedYard(Bad),TEXT("missions"));
  if(Case==0)Child(M,TEXT("states"))->SetNumberField(TEXT("C8"),1);
  if(Case==1)Child(M,TEXT("states"))->SetNumberField(TEXT("CR3"),3);
  if(Case==2)Child(M,TEXT("stats"))->SetNumberField(TEXT("singleclickbank"),-1);
  if(Case==3)Child(M,TEXT("grants"))->SetNumberField(TEXT("C15"),1);
  if(Case==4)Child(M,TEXT("states"))->SetNumberField(TEXT("UC9"),2);
  FBYMSimulation Invalid;TestFalse(TEXT("Invalid optional mission state rejects without resetting rewards"),Invalid.Initialize(Bad,Error));
 }
 FBYMSimulation Sim;if(!Load(*this,Sim,Save))return false;O P=Request(Sim,TEXT("CR3"));P->SetStringField(TEXT("token"),TEXT("invented"));const double Before=N(Child(Home(Sim),TEXT("resources")),TEXT("goo"));
 TestFalse(TEXT("Forged quote rejected"),Ok(Sim.Execute(Owner,TEXT("missionClaim"),Encode(P))));TestEqual(TEXT("Rejected request preserves wallet"),N(Child(Home(Sim),TEXT("resources")),TEXT("goo")),Before);TestEqual(TEXT("Rejected request preserves readiness"),State(Sim,TEXT("CR3")),1.);return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMMissionFullMonsterTest,"BackyardMMO.Missions.FullMonsterRewardPaidHatcheryAndResearchQuote",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMMissionFullMonsterTest::RunTest(const FString& Parameters)
{
 Guard G;O Save=Seed(*this);if(!Save)return false;O Y=SavedYard(Save);Level(Y,15,4,43000);Child(Y,TEXT("army"))->SetNumberField(TEXT("C1"),7);
 FBYMSimulation Sim;if(!TownReward(*this,Sim,Save))return false;
 TestTrue(TEXT("An existing paid Hatchery job starts before the reward"),Ok(Sim.Execute(Owner,TEXT("train"),TEXT("{\"type\":\"C1\",\"count\":1}"))));
 TestEqual(TEXT("All twenty nominal Bandito fit"),N(Mission(Sim,TEXT("C15")),TEXT("acceptedMonsters")),20.);TestTrue(TEXT("Full monster grant requires no loss confirmation"),Claim(Sim,TEXT("C15")));
 const double Now=N(Snapshot(Sim),TEXT("now"));Sim.Tick(Now+60,0.f);TestEqual(TEXT("Mission reward occupies real Housing"),N(Home(Sim),TEXT("housingUsed")),670.);
 TestEqual(TEXT("Paid completed Hatchery output waits instead of overfilling"),N(Child(Home(Sim),TEXT("army")),TEXT("C1")),7.);
 const O Hatch=Array(Home(Sim),TEXT("hatcheries"))[0]->AsObject();TestEqual(TEXT("The paid Hatchery monster remains active"),N(Child(Hatch,TEXT("active")),TEXT("count")),1.);
 TestEqual(TEXT("Waiting output has finished its source timer"),N(Child(Hatch,TEXT("active")),TEXT("remaining")),0.);
 Save=Seed(*this);FBYMSimulation Before;if(!TownReward(*this,Before,Save))return false;O Old=Request(Before,TEXT("C15"),true);Save=Before.Serialize();
 Child(SavedYard(Save),TEXT("monsterLevels"))->SetNumberField(TEXT("C9"),2);FBYMSimulation Researched;if(!Load(*this,Researched,Save))return false;
 TestFalse(TEXT("Changed research cost invalidates previous reward quote"),Ok(Researched.Execute(Owner,TEXT("missionClaim"),Encode(Old))));
 TestEqual(TEXT("Nominal reward XP uses current researched Goo"),N(Mission(Researched,TEXT("C15")),TEXT("xp")),8100.);return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMMissionJuicerCountersTest,"BackyardMMO.Missions.JuicerPrepCountersDispatchOnceAndArrivalNoDoubleCount",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMMissionJuicerCountersTest::RunTest(const FString& Parameters)
{
 Guard G;O Save=Seed(*this);if(!Save)return false;O Y=SavedYard(Save);Add(Y,9,TEXT("mission-juicer"),80,80,16000);Child(Y,TEXT("army"))->SetNumberField(TEXT("C1"),10);
 FBYMSimulation Sim;if(!Load(*this,Sim,Save))return false;const double Goo=N(Child(Home(Sim),TEXT("resources")),TEXT("goo"));
 const FString P=TEXT("{\"building\":\"mission-juicer\",\"expectedLevel\":1,\"selection\":{\"C1\":10},\"expected\":{\"C1\":10}}");
 TestTrue(TEXT("Commit a real ten-creature dispatch"),Ok(Sim.Execute(Owner,TEXT("juice"),P)));TestEqual(TEXT("Original Prep count latches before arrival"),Stat(Sim,TEXT("monstersblended")),10.);
 TestEqual(TEXT("Original Prep Goo statistic uses ceil(currentCost*.7) per unit"),Stat(Sim,TEXT("monstersblendedgoo")),1750.);
 TestEqual(TEXT("Juicer has not yet paid Goo"),N(Child(Home(Sim),TEXT("resources")),TEXT("goo")),Goo);TestEqual(TEXT("BL1 is ready on dispatch"),N(Mission(Sim,TEXT("BL1")),TEXT("state")),1.);
 TestFalse(TEXT("Repeated dispatch cannot manufacture progress"),Ok(Sim.Execute(Owner,TEXT("juice"),P)));TestEqual(TEXT("Rejected dispatch leaves progress unchanged"),Stat(Sim,TEXT("monstersblended")),10.);
 FBYMSimulation Reload;if(!Load(*this,Reload,Sim.Serialize()))return false;const double XP=N(SavedYard(Reload.Serialize()),TEXT("earnedExperience"));
 TestTrue(TEXT("BL1 original reward claimed once"),Claim(Reload,TEXT("BL1")));TestEqual(TEXT("BL1 source reward XP"),N(SavedYard(Reload.Serialize()),TEXT("earnedExperience")),XP+40.);
 const double Now=N(Snapshot(Reload),TEXT("now"));Reload.Tick(Now+3600,0.f);TestEqual(TEXT("Arrival does not count the same monsters again"),Stat(Reload,TEXT("monstersblended")),10.);
 TestFalse(TEXT("Source BL2 threshold is still pending"),B(Mission(Reload,TEXT("BL2")),TEXT("canClaim")));return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMMissionMushroomBotTest,"BackyardMMO.Missions.ResolvedMushroomProgressAndOrdinaryRivalClaims",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMMissionMushroomBotTest::RunTest(const FString& Parameters)
{
 Guard G;O Save=Seed(*this);if(!Save)return false;O Y=SavedYard(Save),Economy=Child(Y,TEXT("economy"));
 Economy->SetNumberField(TEXT("mushroomsPicked"),4);Economy->SetNumberField(TEXT("goldenMushroomsPicked"),4);
 O Mushroom=Array(Economy,TEXT("mushrooms"))[0]->AsObject();Mushroom->SetNumberField(TEXT("reward"),3);
 FBYMSimulation Sim;if(!Load(*this,Sim,Save))return false;O P=Obj();P->SetStringField(TEXT("id"),S(Mushroom,TEXT("id")));
 TestTrue(TEXT("Start real worker mushroom pick"),Ok(Sim.Execute(Owner,TEXT("clearmushroom"),Encode(P))));TestEqual(TEXT("Starting pick is not completion"),State(Sim,TEXT("M1")),0.);
 const double Now=N(Snapshot(Sim),TEXT("now"));Sim.Tick(Now+3600,0.f);TestEqual(TEXT("Resolved pick records fifth total"),Stat(Sim,TEXT("mushroomspicked")),5.);
 TestEqual(TEXT("Golden pick advances golden subset too"),Stat(Sim,TEXT("goldmushroomspicked")),5.);TestEqual(TEXT("M1 latches on completed pick"),State(Sim,TEXT("M1")),1.);
 TestFalse(TEXT("Ready M4 stays hidden until M1 is claimed"),Mission(Sim,TEXT("M4")).IsValid());TestTrue(TEXT("Claim source mushroom prerequisite"),Claim(Sim,TEXT("M1")));
 TestEqual(TEXT("Already completed golden mission appears immediately"),N(Mission(Sim,TEXT("M4")),TEXT("state")),1.);
 Save=Seed(*this);Y=SavedYard(Save);Y->SetBoolField(TEXT("bot"),true);Y->SetNumberField(TEXT("layoutRevision"),1);Y->SetNumberField(TEXT("decisions"),6);Y->SetNumberField(TEXT("nextDecision"),0);G.V->RivalBotCount=1;
 FBYMSimulation Bot;if(!Load(*this,Bot,Save))return false;const double Before=N(SavedYard(Bot.Serialize()),TEXT("earnedExperience"));Bot.Tick(N(Snapshot(Bot),TEXT("now"))+.01,60.f);
 TestEqual(TEXT("Rival claims the same first source-ready Housing mission"),State(Bot,TEXT("CR3")),2.);TestEqual(TEXT("Rival receives ordinary source quest XP"),N(SavedYard(Bot.Serialize()),TEXT("earnedExperience")),Before+160.);return true;
}
}
#endif
