#include "BYMSimulation.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "BYMSettings.h"
#include "Dom/JsonValue.h"
#include "Misc/AutomationTest.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"
namespace BYMManagementTests
{
using O=TSharedPtr<FJsonObject>;using A=TArray<TSharedPtr<FJsonValue>>;
O Obj(){return MakeShared<FJsonObject>();}
O Decode(const FString& T){O V;FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(T),V);return V;}
FString Encode(const O& V){FString T;FJsonSerializer::Serialize(V.ToSharedRef(),TJsonWriterFactory<>::Create(&T));return T;}
O Clone(const O& V){return Decode(Encode(V));}
O Child(const O& V,const TCHAR* K){const O* F=nullptr;return V&&V->TryGetObjectField(K,F)&&F?*F:O();}
A Array(const O& V,const TCHAR* K){const A* F=nullptr;return V&&V->TryGetArrayField(K,F)&&F?*F:A();}
double N(const O& V,const TCHAR* K){double R=0;if(V)V->TryGetNumberField(K,R);return R;}
FString S(const O& V,const TCHAR* K){FString R;if(V)V->TryGetStringField(K,R);return R;}
bool Ok(const FString& T){bool R=false;const O V=Decode(T);return V&&V->TryGetBoolField(TEXT("ok"),R)&&R;}
O Home(const FBYMSimulation& Sim,const FString& Id){return Child(Decode(Sim.Snapshot(Id,FString())),TEXT("home"));}
O View(const FBYMSimulation& Sim,const FString& Id){return Child(Decode(Sim.Snapshot(Id,FString())),TEXT("yard"));}
double Now(const FBYMSimulation& Sim,const FString& Id){return N(Decode(Sim.Snapshot(Id,FString())),TEXT("now"));}
O Yard(const O& Save,const FString& Id){for(const auto& V:Array(Save,TEXT("yards")))if(S(V->AsObject(),TEXT("id"))==Id)return V->AsObject();return nullptr;}
double LastArrival(const A& Values){double At=0;for(const auto& V:Values)At=FMath::Max(At,N(V->AsObject(),TEXT("arrivalAt")));return At;}
O Building(const O& Y,int32 Type){for(const auto& V:Array(Y,TEXT("buildings")))if(N(V->AsObject(),TEXT("type"))==Type)return V->AsObject();return nullptr;}
// These bot fixtures exercise ordinary advanced monster management.
struct Guard
{
 UBYMSettings* V=GetMutableDefault<UBYMSettings>();const int32 Bots=V->RivalBotCount,BeginnerPercent=V->BeginnerRivalPercent,Floor=V->ResourceStorageFloor,Start=V->StartingResources,Cells=V->YardCells;
 const float Production=V->ResourceProductionMultiplier,Training=V->TrainingTimeMultiplier;
 Guard(){V->RivalBotCount=0;V->BeginnerRivalPercent=0;V->ResourceStorageFloor=1000000;V->StartingResources=1000000;V->YardCells=100;V->ResourceProductionMultiplier=0;V->TrainingTimeMultiplier=1;}
 ~Guard(){V->RivalBotCount=Bots;V->BeginnerRivalPercent=BeginnerPercent;V->ResourceStorageFloor=Floor;V->StartingResources=Start;V->YardCells=Cells;V->ResourceProductionMultiplier=Production;V->TrainingTimeMultiplier=Training;}
};
bool Load(FAutomationTestBase& T,FBYMSimulation& Sim,const O& Save){FString Error;if(Sim.Initialize(Save,Error))return true;T.AddError(Error);return false;}
O Seed(FAutomationTestBase& T,const FString& Id)
{
 FBYMSimulation Sim;FString Error;if(!Sim.Initialize(nullptr,Error)||!Sim.AddPlayer(Id,Id,Error)){T.AddError(Error);return nullptr;}
 O Save=Sim.Serialize(),Y=Yard(Save,Id);Child(Y,TEXT("economy"))->SetArrayField(TEXT("mushrooms"),A());
 Child(Y,TEXT("monsterLevels"))->SetNumberField(TEXT("C2"),1);return Save;
}
O Add(const O& Y,int32 Type,const FString& Id,int32 X,int32 PosY)
{
 O B=Clone(Building(Y,13));B->SetStringField(TEXT("id"),Id);B->SetNumberField(TEXT("type"),Type);B->SetNumberField(TEXT("x"),X);B->SetNumberField(TEXT("y"),PosY);
 B->SetNumberField(TEXT("hp"),Type==16?64000:Type==9?16000:Type==22?10000:4000);B->SetObjectField(TEXT("garrison"),Obj());
 A List=Array(Y,TEXT("buildings"));List.Add(MakeShared<FJsonValueObject>(B));Y->SetArrayField(TEXT("buildings"),List);
 if(Type==13){O H=Obj();H->SetStringField(TEXT("building"),Id);H->SetObjectField(TEXT("active"),Obj());H->SetArrayField(TEXT("queue"),A());A HS=Array(Y,TEXT("hatcheries"));HS.Add(MakeShared<FJsonValueObject>(H));Y->SetArrayField(TEXT("hatcheries"),HS);}
 return B;
}
O Train(const FString& Type,int32 Count){O P=Obj();P->SetStringField(TEXT("type"),Type);P->SetNumberField(TEXT("count"),Count);return P;}
O Juice(int32 Count,int32 Expected,int32 Level=1,const FString& Type=TEXT("C1"))
{
 O P=Obj(),Selection=Obj(),Counts=Obj();P->SetStringField(TEXT("building"),TEXT("juicer"));P->SetNumberField(TEXT("expectedLevel"),Level);
 Selection->SetNumberField(Type,Count);Counts->SetNumberField(Type,Expected);P->SetObjectField(TEXT("selection"),Selection);P->SetObjectField(TEXT("expected"),Counts);return P;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMHCCFIFOTest,"BackyardMMO.MonsterManagement.HCCFIFOParallelAndBounds",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMHCCFIFOTest::RunTest(const FString& Parameters)
{
 Guard G;const FString Id=TEXT("management-hcc");O Save=Seed(*this,Id);if(!Save)return false;O Y=Yard(Save,Id);
 Add(Y,16,TEXT("hcc"),80,80);Add(Y,13,TEXT("h2"),70,80);Add(Y,13,TEXT("h3"),60,80);
 for(const auto& V:Array(Y,TEXT("buildings")))if(N(V->AsObject(),TEXT("type"))==13)V->AsObject()->SetNumberField(TEXT("hp"),0);
 FBYMSimulation Sim;if(!Load(*this,Sim,Save))return false;
 TestTrue(TEXT("HCC accepts prepaid work with damaged individual Hatcheries"),Ok(Sim.Execute(Id,TEXT("train"),Encode(Train(TEXT("C1"),20)))));
 TestTrue(TEXT("Second species forms next group"),Ok(Sim.Execute(Id,TEXT("train"),Encode(Train(TEXT("C2"),1)))));
 TestTrue(TEXT("Returning to first species creates another FIFO group"),Ok(Sim.Execute(Id,TEXT("train"),Encode(Train(TEXT("C1"),1)))));
 O Center=Child(Home(Sim,Id),TEXT("hcc"));TestEqual(TEXT("Nonadjacent same-species groups never merge"),Array(Center,TEXT("queue")).Num(),3);
 for(int32 Index=0;Index<4;++Index)TestTrue(TEXT("Fill distinct FIFO groups"),Ok(Sim.Execute(Id,TEXT("train"),Encode(Train(Index%2==0?TEXT("C2"):TEXT("C1"),1)))));
 TestFalse(TEXT("An eighth distinct group is rejected"),Ok(Sim.Execute(Id,TEXT("train"),Encode(Train(TEXT("C2"),1)))));
 TestTrue(TEXT("The seventh matching tail can grow to twenty"),Ok(Sim.Execute(Id,TEXT("train"),Encode(Train(TEXT("C1"),19)))));
 TestFalse(TEXT("A full seventh group cannot overflow"),Ok(Sim.Execute(Id,TEXT("train"),Encode(Train(TEXT("C1"),1)))));
 Save=Sim.Serialize();Y=Yard(Save,Id);for(const auto& V:Array(Y,TEXT("buildings")))if(N(V->AsObject(),TEXT("type"))==13)V->AsObject()->SetNumberField(TEXT("hp"),4000);
 FBYMSimulation Running;if(!Load(*this,Running,Save))return false;const double At=Now(Running,Id);Running.Tick(At,0.f);
 int32 Active=0;for(const auto& V:Array(Home(Running,Id),TEXT("hatcheries")))if(S(Child(V->AsObject(),TEXT("active")),TEXT("type"))==TEXT("C1"))++Active;
 TestEqual(TEXT("Three Hatcheries consume the FIFO head independently"),Active,3);
 Running.Tick(At+15,0.f);TestEqual(TEXT("Three parallel incubators complete three monsters"),N(Child(Home(Running,Id),TEXT("army")),TEXT("C1")),3.0);
 O Current=Child(Home(Running,Id),TEXT("hcc")),Entry=Array(Current,TEXT("queue"))[0]->AsObject(),Cancel=Obj();
 Cancel->SetStringField(TEXT("building"),TEXT("hcc"));Cancel->SetStringField(TEXT("entry"),S(Entry,TEXT("id")));Cancel->SetNumberField(TEXT("expectedCount"),N(Entry,TEXT("count")));
 const double Goo=N(Child(Home(Running,Id),TEXT("resources")),TEXT("goo"));
 TestTrue(TEXT("HCC removal refunds one current creature"),Ok(Running.Execute(Id,TEXT("cancelTraining"),Encode(Cancel))));
 TestEqual(TEXT("Full current Goo refund"),N(Child(Home(Running,Id),TEXT("resources")),TEXT("goo")),Goo+250.);
 TestFalse(TEXT("Duplicate cancellation cannot remove another creature"),Ok(Running.Execute(Id,TEXT("cancelTraining"),Encode(Cancel))));
 O Corrupt=Clone(Running.Serialize()),State=Child(Yard(Corrupt,Id),TEXT("monsterManagement"));A Groups=Array(State,TEXT("hccQueue"));Groups.Add(Groups[0]);State->SetArrayField(TEXT("hccQueue"),Groups);
 FBYMSimulation Invalid;FString Error;TestFalse(TEXT("Oversized or duplicate HCC save is rejected"),Invalid.Initialize(Corrupt,Error));
 return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMHCCFinishTest,"BackyardMMO.MonsterManagement.HCCFinishHousingAndReplay",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMHCCFinishTest::RunTest(const FString& Parameters)
{
 Guard G;const FString Id=TEXT("management-finish");O Save=Seed(*this,Id);if(!Save)return false;O Y=Yard(Save,Id);Add(Y,16,TEXT("hcc"),80,80);
 Child(Y,TEXT("army"))->SetNumberField(TEXT("C1"),24);FBYMSimulation Sim;if(!Load(*this,Sim,Save))return false;
 TestTrue(TEXT("Queue over housing without reserving space"),Ok(Sim.Execute(Id,TEXT("train"),Encode(Train(TEXT("C1"),5)))));
 O C=Child(Home(Sim,Id),TEXT("hcc"));TestEqual(TEXT("Only one creature fits the quoted finish"),N(C,TEXT("finishCount")),1.);
 TestEqual(TEXT("Finish reports additional housing"),N(C,TEXT("finishHousing")),10.);TestEqual(TEXT("Original nonfree time cost times four"),N(C,TEXT("finishCost")),4.);
 O P=Obj();P->SetStringField(TEXT("building"),TEXT("hcc"));P->SetStringField(TEXT("token"),S(C,TEXT("finishToken")));P->SetNumberField(TEXT("maxCost"),4);
 const double Shiny=N(Home(Sim,Id),TEXT("shiny"));TestTrue(TEXT("Quoted finish succeeds"),Ok(Sim.Execute(Id,TEXT("hccFinish"),Encode(P))));
 TestEqual(TEXT("Finished monster enters housing once"),N(Child(Home(Sim,Id),TEXT("army")),TEXT("C1")),25.);
 TestEqual(TEXT("Exactly quoted Shiny spent"),N(Home(Sim,Id),TEXT("shiny")),Shiny-4.);
 TestFalse(TEXT("Finish replay cannot spend twice"),Ok(Sim.Execute(Id,TEXT("hccFinish"),Encode(P))));
 TestEqual(TEXT("Unfitting creatures remain paid and queued"),N(Child(Home(Sim,Id),TEXT("hcc")),TEXT("queuedCount")),3.);
 FBYMSimulation Reload;if(!Load(*this,Reload,Sim.Serialize()))return false;
 TestEqual(TEXT("Reload retains full army"),N(Child(Home(Reload,Id),TEXT("army")),TEXT("C1")),25.);
 O Legacy=Seed(*this,TEXT("legacy-management"));Yard(Legacy,TEXT("legacy-management"))->RemoveField(TEXT("monsterManagement"));FBYMSimulation Old;TestTrue(TEXT("Older schema5 without management extension still loads"),Load(*this,Old,Legacy));
 return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMHCCActivationTest,"BackyardMMO.MonsterManagement.HCCConstructionRefundsWaitingOnly",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMHCCActivationTest::RunTest(const FString& Parameters)
{
 Guard G;const FString Id=TEXT("management-activation");O Save=Seed(*this,Id);if(!Save)return false;FBYMSimulation Before;if(!Load(*this,Before,Save))return false;
 TestTrue(TEXT("Preexisting individual Hatchery queue"),Ok(Before.Execute(Id,TEXT("train"),Encode(Train(TEXT("C1"),41)))));
 Save=Before.Serialize();O Y=Yard(Save,Id),Center=Add(Y,16,TEXT("hcc"),80,80);
 Center->SetNumberField(TEXT("level"),0);Center->SetNumberField(TEXT("targetLevel"),1);Center->SetNumberField(TEXT("workRemaining"),1);Center->SetStringField(TEXT("jobId"),TEXT("hcc-construction"));Y->RemoveField(TEXT("workerState"));
 FBYMSimulation Sim;if(!Load(*this,Sim,Save))return false;const double At=Now(Sim,Id),Goo=N(Child(Home(Sim,Id),TEXT("resources")),TEXT("goo"));
 Sim.Tick(At+2,0.f);TestEqual(TEXT("HCC completion refunds forty waiting units"),N(Child(Home(Sim,Id),TEXT("resources")),TEXT("goo")),Goo+10000.);
 TestEqual(TEXT("Active creature retained"),S(Child(Array(Home(Sim,Id),TEXT("hatcheries"))[0]->AsObject(),TEXT("active")),TEXT("type")),FString(TEXT("C1")));
 TestEqual(TEXT("Independent waiting queue cleared"),Array(Array(Home(Sim,Id),TEXT("hatcheries"))[0]->AsObject(),TEXT("queue")).Num(),0);
 Sim.Tick(At+3,0.f);TestEqual(TEXT("Completion refund is idempotent"),N(Child(Home(Sim,Id),TEXT("resources")),TEXT("goo")),Goo+10000.);
 return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMJuicerArrivalTest,"BackyardMMO.MonsterManagement.JuicerArrivalPersistenceAndRates",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMJuicerArrivalTest::RunTest(const FString& Parameters)
{
 Guard G;
 for(int32 Level=1;Level<=3;++Level)
 {
  const FString Id=TEXT("management-juice-")+FString::FromInt(Level);O Save=Seed(*this,Id);if(!Save)return false;O Y=Yard(Save,Id),J=Add(Y,9,TEXT("juicer"),80,80);
  J->SetNumberField(TEXT("level"),Level);J->SetNumberField(TEXT("targetLevel"),Level);J->SetNumberField(TEXT("hp"),Level==1?16000:Level==2?32000:64000);
  Child(Y,TEXT("army"))->SetNumberField(TEXT("C1"),5);Child(Y,TEXT("resources"))->SetNumberField(TEXT("goo"),100000);
  FBYMSimulation Sim;if(!Load(*this,Sim,Save))return false;
  const FString Request=Encode(Juice(2,5,Level));TestTrue(TEXT("Owned ready units reserved"),Ok(Sim.Execute(Id,TEXT("juice"),Request)));
  TestEqual(TEXT("Reserved units removed from deployable army"),N(Child(Home(Sim,Id),TEXT("army")),TEXT("C1")),3.);
  TestEqual(TEXT("Original housing releases immediately"),N(Home(Sim,Id),TEXT("housingUsed")),30.);
  TestEqual(TEXT("No payout before arrival"),N(Child(Home(Sim,Id),TEXT("resources")),TEXT("goo")),100000.);
  TestFalse(TEXT("Stale request cannot reserve duplicate units"),Ok(Sim.Execute(Id,TEXT("juice"),Request)));
  const A& Pending=Array(View(Sim,Id),TEXT("juicerJourneys"));if(!TestEqual(TEXT("Both reserved journeys visible"),Pending.Num(),2))return false;
  O FirstPoint=Array(Pending[0]->AsObject(),TEXT("route"))[0]->AsObject(),SecondPoint=Array(Pending[1]->AsObject(),TEXT("route"))[0]->AsObject();
  TestTrue(TEXT("Reserved residents have distinct saved starting positions"),N(FirstPoint,TEXT("x"))!=N(SecondPoint,TEXT("x"))||N(FirstPoint,TEXT("y"))!=N(SecondPoint,TEXT("y")));
  TestTrue(TEXT("Individual true path lengths produce distinct arrival clocks"),N(Pending[0]->AsObject(),TEXT("arrivalAt"))!=N(Pending[1]->AsObject(),TEXT("arrivalAt")));
  const double Arrival=LastArrival(Pending);const FString FirstId=S(Pending[0]->AsObject(),TEXT("id"));
  FBYMSimulation Reload;if(!Load(*this,Reload,Sim.Serialize()))return false;
  TestEqual(TEXT("Journey identity survives restart"),S(Array(View(Reload,Id),TEXT("juicerJourneys"))[0]->AsObject(),TEXT("id")),FirstId);
  Reload.Tick(Arrival+.001,0.f);TestEqual(TEXT("Arrival applies the original conversion rate"),N(Child(Home(Reload,Id),TEXT("resources")),TEXT("goo")),100000.+2*(100+50*Level));
  TestEqual(TEXT("Consumed journeys removed atomically"),Array(View(Reload,Id),TEXT("juicerJourneys")).Num(),0);
  FBYMSimulation Again;if(!Load(*this,Again,Reload.Serialize()))return false;Again.Tick(Arrival+20,0.f);
  TestEqual(TEXT("Reload cannot pay arrived units twice"),N(Child(Home(Again,Id),TEXT("resources")),TEXT("goo")),100000.+2*(100+50*Level));
 }
 return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMJuicerAuthorityTest,"BackyardMMO.MonsterManagement.JuicerGatesAtomicityAndCorruptSave",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMJuicerAuthorityTest::RunTest(const FString& Parameters)
{
 Guard G;const FString Id=TEXT("management-juice-guards");O Save=Seed(*this,Id);if(!Save)return false;O Y=Yard(Save,Id),J=Add(Y,9,TEXT("juicer"),80,80);
 Child(Y,TEXT("army"))->SetNumberField(TEXT("C1"),5);const double Capacity=N(Y,TEXT("storageCapacity"));Child(Y,TEXT("resources"))->SetNumberField(TEXT("goo"),Capacity-100);J->SetNumberField(TEXT("hp"),8000);
 FBYMSimulation Half;if(!Load(*this,Half,Save))return false;TestFalse(TEXT("Exactly half-health Juicer rejects orders"),Ok(Half.Execute(Id,TEXT("juice"),Encode(Juice(2,5)))));
 J->SetNumberField(TEXT("hp"),8001);FBYMSimulation Sim;if(!Load(*this,Sim,Save))return false;
 O Mixed=Juice(2,5);Child(Mixed,TEXT("selection"))->SetNumberField(TEXT("C2"),1);Child(Mixed,TEXT("expected"))->SetNumberField(TEXT("C2"),1);
 TestFalse(TEXT("Mixed owned and unavailable selection rejects whole transaction"),Ok(Sim.Execute(Id,TEXT("juice"),Encode(Mixed))));
 TestEqual(TEXT("Rejected transaction preserves valid stock"),N(Child(Home(Sim,Id),TEXT("army")),TEXT("C1")),5.);
 TestTrue(TEXT("Strictly above half health is functional"),Ok(Sim.Execute(Id,TEXT("juice"),Encode(Juice(2,5)))));
 O Corrupt=Clone(Sim.Serialize()),State=Child(Yard(Corrupt,Id),TEXT("monsterManagement"));A Pending=Array(State,TEXT("journeys"));Pending.Add(Pending[0]);State->SetArrayField(TEXT("journeys"),Pending);
 FString Error;FBYMSimulation Bad;TestFalse(TEXT("Duplicate reserved journey identity rejected"),Bad.Initialize(Corrupt,Error));
 const double Arrival=LastArrival(Array(View(Sim,Id),TEXT("juicerJourneys")));
 Save=Sim.Serialize();Building(Yard(Save,Id),9)->SetNumberField(TEXT("hp"),0);FBYMSimulation Damaged;if(!Load(*this,Damaged,Save))return false;
 Damaged.Tick(Arrival+.001,0.f);TestEqual(TEXT("Reserved source death-run still pays after machine is damaged, capped by storage"),N(Child(Home(Damaged,Id),TEXT("resources")),TEXT("goo")),Capacity);
 TestEqual(TEXT("No reserved creature was silently lost or duplicated"),N(Child(Home(Damaged,Id),TEXT("army")),TEXT("C1")),3.);
 return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMJuicerBunkerTest,"BackyardMMO.MonsterManagement.BunkerJuiceOwnershipAndFallback",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMJuicerBunkerTest::RunTest(const FString& Parameters)
{
 Guard G;const FString Id=TEXT("management-bunker");O Save=Seed(*this,Id);if(!Save)return false;O Y=Yard(Save,Id);
 Add(Y,9,TEXT("juicer"),80,80);O B=Add(Y,22,TEXT("bunker"),70,80);Child(B,TEXT("garrison"))->SetNumberField(TEXT("C1"),4);
 Child(Y,TEXT("army"))->SetNumberField(TEXT("C1"),3);Child(Y,TEXT("resources"))->SetNumberField(TEXT("goo"),500);
 FBYMSimulation Sim;if(!Load(*this,Sim,Save))return false;O P=Juice(2,4);P->SetStringField(TEXT("bunker"),TEXT("foreign-bunker"));
 TestFalse(TEXT("Foreign Bunker identity rejected"),Ok(Sim.Execute(Id,TEXT("bunkerJuice"),Encode(P))));
 P->SetStringField(TEXT("bunker"),TEXT("bunker"));TestTrue(TEXT("Stored monsters start authoritative Juicer journey"),Ok(Sim.Execute(Id,TEXT("bunkerJuice"),Encode(P))));
 TestEqual(TEXT("Ready army is independent of Bunker juice"),N(Child(Home(Sim,Id),TEXT("army")),TEXT("C1")),3.);
 TestEqual(TEXT("Only reserved garrison is removed"),N(Child(Building(Yard(Sim.Serialize(),Id),22),TEXT("garrison")),TEXT("C1")),2.);
 TestEqual(TEXT("Bunker reservation also pays on arrival only"),N(Child(Home(Sim,Id),TEXT("resources")),TEXT("goo")),500.);
 TestFalse(TEXT("Bunker juice replay rejected"),Ok(Sim.Execute(Id,TEXT("bunkerJuice"),Encode(P))));
 O D=Obj();D->SetStringField(TEXT("building"),TEXT("bunker"));D->SetStringField(TEXT("type"),TEXT("C1"));D->SetNumberField(TEXT("count"),1);D->SetNumberField(TEXT("expectedStored"),2);
 TestFalse(TEXT("Old discard command cannot bypass existing Juicer"),Ok(Sim.Execute(Id,TEXT("bunkerDismiss"),Encode(D))));
 const double Arrival=LastArrival(Array(View(Sim,Id),TEXT("juicerJourneys")));Sim.Tick(Arrival+.001,0.f);
 TestEqual(TEXT("Bunker juice uses the same source sixty percent rate"),N(Child(Home(Sim,Id),TEXT("resources")),TEXT("goo")),800.);
 Save=Sim.Serialize();Building(Yard(Save,Id),9)->SetNumberField(TEXT("hp"),8000);FBYMSimulation Broken;if(!Load(*this,Broken,Save))return false;
 P=Juice(1,2);P->SetStringField(TEXT("bunker"),TEXT("bunker"));TestFalse(TEXT("Broken Juicer does not become a Bunker discard fallback"),Ok(Broken.Execute(Id,TEXT("bunkerJuice"),Encode(P))));
 TestEqual(TEXT("Failed conversion retains garrison"),N(Child(Building(Yard(Broken.Serialize(),Id),22),TEXT("garrison")),TEXT("C1")),2.);
 return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMJuicerCapacityTest,"BackyardMMO.MonsterManagement.JuicerBoundedPresentationAndFullBatch",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMJuicerCapacityTest::RunTest(const FString& Parameters)
{
 Guard G;const FString Id=TEXT("management-capacity");O Save=Seed(*this,Id);if(!Save)return false;O Y=Yard(Save,Id);Add(Y,9,TEXT("juicer"),80,80);
 Child(Y,TEXT("army"))->SetNumberField(TEXT("C1"),1001);Child(Y,TEXT("resources"))->SetNumberField(TEXT("goo"),10000);
 FBYMSimulation Sim;if(!Load(*this,Sim,Save))return false;
 TestTrue(TEXT("Source all can reserve a thousand units without truncating ownership"),Ok(Sim.Execute(Id,TEXT("juice"),Encode(Juice(1000,1001)))));
 TestEqual(TEXT("Public presentation has a fifty-actor maximum"),Array(View(Sim,Id),TEXT("juicerJourneys")).Num(),50);
 TestFalse(TEXT("Private home summary does not duplicate public routes"),Home(Sim,Id)->HasField(TEXT("juicerJourneys")));
 TestFalse(TEXT("Public yard does not duplicate private management options"),View(Sim,Id)->HasField(TEXT("juicer")));
 TestEqual(TEXT("Private pending status retains full batch"),N(Child(Home(Sim,Id),TEXT("juicer")),TEXT("pendingCount")),1000.);
 TestFalse(TEXT("Full pending limit rejects additional reservation"),Ok(Sim.Execute(Id,TEXT("juice"),Encode(Juice(1,1)))));
 TestEqual(TEXT("Unreserved unit remains owned"),N(Child(Home(Sim,Id),TEXT("army")),TEXT("C1")),1.);
 const O State=Child(Yard(Sim.Serialize(),Id),TEXT("monsterManagement"));TestEqual(TEXT("Save retains every pending journey"),Array(State,TEXT("journeys")).Num(),1000);
 O Corrupt=Clone(Sim.Serialize());O Journey=Array(Child(Yard(Corrupt,Id),TEXT("monsterManagement")),TEXT("journeys"))[0]->AsObject();
 A Route=Array(Journey,TEXT("route"));Route.Last()->AsObject()->SetNumberField(TEXT("x"),0);FString Error;FBYMSimulation Bad;
 TestFalse(TEXT("Save rejects route whose arrival does not match machine"),Bad.Initialize(Corrupt,Error));
 FBYMSimulation Reload;if(!Load(*this,Reload,Sim.Serialize()))return false;
 const double Arrival=LastArrival(Array(State,TEXT("journeys")));Reload.Tick(Arrival+.001,0.f);
 TestEqual(TEXT("All thousand arrivals pay, not only fifty rendered ones"),N(Child(Home(Reload,Id),TEXT("resources")),TEXT("goo")),160000.);
 TestEqual(TEXT("All authoritative reservations consumed once"),N(Child(Home(Reload,Id),TEXT("juicer")),TEXT("pendingCount")),0.);
 return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMManagementBotTest,"BackyardMMO.MonsterManagement.RivalsUsePaidQueuesAndArrivalJuice",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMManagementBotTest::RunTest(const FString& Parameters)
{
 Guard G;const FString Id=TEXT("management-rival");O Save=Seed(*this,Id);if(!Save)return false;O Y=Yard(Save,Id);
 Y->SetBoolField(TEXT("bot"),true);Y->SetNumberField(TEXT("layoutRevision"),1);Y->SetNumberField(TEXT("decisions"),1);Y->SetNumberField(TEXT("nextDecision"),0);
 Add(Y,16,TEXT("hcc"),80,80);Add(Y,9,TEXT("juicer"),70,80);G.V->RivalBotCount=1;
 FBYMSimulation Sim;if(!Load(*this,Sim,Save))return false;const double At=Now(Sim,Id);const double Goo=N(Child(Home(Sim,Id),TEXT("resources")),TEXT("goo"));
 Sim.Tick(At+.01,60.f);TestTrue(TEXT("Rival queues through its Control Center"),N(Child(Home(Sim,Id),TEXT("hcc")),TEXT("queuedCount"))>0);
 TestTrue(TEXT("Rival pays real Goo for its queued monsters"),N(Child(Home(Sim,Id),TEXT("resources")),TEXT("goo"))<Goo);
 Save=Sim.Serialize();Y=Yard(Save,Id);Y->SetNumberField(TEXT("decisions"),37);Y->SetNumberField(TEXT("nextDecision"),0);
 Child(Y,TEXT("army"))->SetNumberField(TEXT("C1"),25);Child(Y,TEXT("resources"))->SetNumberField(TEXT("goo"),1000);
 FBYMSimulation Retire;if(!Load(*this,Retire,Save))return false;Retire.Tick(Now(Retire,Id)+.01,60.f);
 TestEqual(TEXT("Rival retires three surplus starter monsters via same reservation"),N(Child(Home(Retire,Id),TEXT("army")),TEXT("C1")),22.);
 TestEqual(TEXT("Bot receives no immediate Juicer payment"),N(Child(Home(Retire,Id),TEXT("resources")),TEXT("goo")),1000.);
 TestEqual(TEXT("Bot journeys persist with same private queue contract"),N(Child(Home(Retire,Id),TEXT("juicer")),TEXT("pendingCount")),3.);
 return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMHCCDamageTest,"BackyardMMO.MonsterManagement.HCCHealthAndDestructionRefund",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMHCCDamageTest::RunTest(const FString& Parameters)
{
 Guard G;const FString Id=TEXT("management-destroyed"),Enemy=TEXT("management-attacker");O Save=Seed(*this,Id);if(!Save)return false;
 O Y=Yard(Save,Id),Center=Add(Y,16,TEXT("hcc"),4,4);Center->SetNumberField(TEXT("hp"),10);
 FBYMSimulation Ten;if(!Load(*this,Ten,Save))return false;TestFalse(TEXT("HCC at exactly ten HP cannot accept work"),Ok(Ten.Execute(Id,TEXT("train"),Encode(Train(TEXT("C1"),4)))));
 Center->SetNumberField(TEXT("hp"),11);FBYMSimulation Eleven;if(!Load(*this,Eleven,Save))return false;
 TestTrue(TEXT("HCC at eleven HP accepts source queue"),Ok(Eleven.Execute(Id,TEXT("train"),Encode(Train(TEXT("C1"),4)))));
 FString Error;if(!TestTrue(TEXT("Create invader"),Eleven.AddPlayer(Enemy,Enemy,Error)))return false;Save=Eleven.Serialize();Y=Yard(Save,Id);
 O Hatch=Building(Y,13);Hatch->SetNumberField(TEXT("x"),70);Hatch->SetNumberField(TEXT("y"),80);Center=Building(Y,16);Center->SetNumberField(TEXT("hp"),1);
 A Structures;Structures.Add(MakeShared<FJsonValueObject>(Building(Y,14)));Structures.Add(MakeShared<FJsonValueObject>(Hatch));Structures.Add(MakeShared<FJsonValueObject>(Center));Y->SetArrayField(TEXT("buildings"),Structures);Y->RemoveField(TEXT("workerState"));
 O Active=Child(Array(Y,TEXT("hatcheries"))[0]->AsObject(),TEXT("active"));Active->SetNumberField(TEXT("remaining"),1000);Active->SetNumberField(TEXT("total"),1000);
 Child(Yard(Save,Enemy),TEXT("army"))->SetNumberField(TEXT("C1"),1);
 FBYMSimulation Battle;if(!Load(*this,Battle,Save))return false;const double At=Now(Battle,Id),Goo=N(Child(Home(Battle,Id),TEXT("resources")),TEXT("goo"));
 O P=Obj();P->SetStringField(TEXT("target"),Id);if(!TestTrue(TEXT("Invade HCC yard"),Ok(Battle.Execute(Enemy,TEXT("invade"),Encode(P)))))return false;
 P=Train(TEXT("C1"),1);P->SetNumberField(TEXT("x"),0);P->SetNumberField(TEXT("y"),4);if(!TestTrue(TEXT("Deploy beside exposed HCC"),Ok(Battle.Execute(Enemy,TEXT("deploy"),Encode(P)))))return false;
 bool Destroyed=false;for(int32 Step=1;Step<=600;++Step){Battle.Tick(At+Step*.1,.1f);if(N(Building(View(Battle,Id),16),TEXT("hp"))<=0){Destroyed=true;break;}}
 if(!TestTrue(TEXT("Real combat destroys Control Center"),Destroyed))return false;
 TestEqual(TEXT("HCC destruction refunds ceil seventy-five percent of three waiting units"),N(Child(Home(Battle,Id),TEXT("resources")),TEXT("goo")),Goo+563.);
 TestEqual(TEXT("Only HCC waiting queue cleared"),N(Child(Home(Battle,Id),TEXT("hcc")),TEXT("queuedCount")),0.);
 TestEqual(TEXT("Dispatched incubating unit stays with its Hatchery"),S(Child(Array(Home(Battle,Id),TEXT("hatcheries"))[0]->AsObject(),TEXT("active")),TEXT("type")),FString(TEXT("C1")));
 Battle.Tick(At+120,0.f);TestEqual(TEXT("HCC destruction cannot refund twice"),N(Child(Home(Battle,Id),TEXT("resources")),TEXT("goo")),Goo+563.);
 return true;
}
} // namespace BYMManagementTests
#endif
