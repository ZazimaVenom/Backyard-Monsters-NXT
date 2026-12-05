#!/usr/bin/env python3
"""Actual trap host snapshots -> codec -> native HUD actions -> controller placement.

Uses production simulation/codec and verbatim controller/HUD method bodies with
explicit engine, locale, popup and RPC sinks. This is not a native Unreal build,
Slate rendering, network play or Windows packaging check.
"""
from __future__ import annotations
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import subprocess
import tempfile
from run import PRODUCTION
from check_construction_discovery import ROOT, RUNTIME, ADAPTERS, CONTROLLER, HUD, PRELUDE, controller_fields, hud_domain_helpers, production_parts, check_sparse_layout_contract
from check_mission_discovery import member, command_allowlist, input_paths as common_input_paths
from check_lab_discovery import TEXT_ADAPTER

HUD_METHODS = [
    '    TSharedPtr<FJsonObject> Yard()const',
    '    TSharedPtr<FJsonObject> Home()const',
    '    TSharedPtr<FJsonObject> Battle()const',
    '    bool ViewingHome()const',
    '    TSharedPtr<FJsonObject> BuildOption(int32 Type)const',
    '    TSharedPtr<FJsonObject> Shop()const',
    '    TSharedPtr<FJsonObject> Definition(int32 Type)const',
    '    TSharedPtr<FJsonObject> Building(const FString& Id)const',
    '    TSharedPtr<FJsonObject> Decoration(int32 Type)const',
    '    void SelectBuildingBlueprint(int32 Type)',
    '    bool CanBeginBuildingPlacement(int32 Type)const',
    '    void BeginBuildingPlacement(int32 Type)',
    '    FString TrapRulesText(const TSharedPtr<FJsonObject>& Trap)const',
    '    FString TrapStatusText(const FString& Id)const',
    '    bool Idle()const',
    '    void BeginTrapRecycling(const FString& Id)',
    '    bool TrapRecycleQuoteCurrent()const',
    '    FString TrapRecycleRefundText()const',
    '    void ConfirmTrapRecycling()',
]


def binding_contract(source: str) -> dict[str, bool]:
    construction = member(source, '    TSharedRef<SWidget> Construction()')
    blueprint = member(source, '    TSharedRef<SWidget> BlueprintDialog()')
    building = member(source, '    TSharedRef<SWidget> BuildingDialog()')
    return {
        'actual card enters the real blueprint helper': '[this,Type](){SelectBuildingBlueprint(Type);return FReply::Handled();}' in construction,
        'actual Build action starts the real placement helper': '[this,Type](){BeginBuildingPlacement(Type);}' in blueprint,
        'actual Build button checks current host availability': '[this,Type](){return CanBeginBuildingPlacement(Type);}' in blueprint,
        'blueprint describes authoritative trap stats': 'TrapRulesText(Object(BuildOption(Type),TEXT("trap")))' in blueprint,
        'owned building displays authoritative trap status': 'TrapStatusText(Id)' in building,
        'owned building describes actual trap stats': 'TrapRulesText(Object(Building(Id),TEXT("trap")))' in building,
        'single-use traps do not offer ordinary repairs': 'if(!IsTrap)Details->AddSlot()' in building,
        'single-use traps do not offer upgrades': '!Object(Building(Id),TEXT("trap"))&&String(Building(Id),TEXT("jobKind")' in building,
        'owner can still move a trap through normal placement': 'TEXT("Move trap")' in building and 'PC->PlacementMode=TEXT("move")' in building,
        'owner recycle action opens quote confirmation': 'BeginTrapRecycling(Id);' in building,
        'recycling is a separate responsive confirmation': 'ConfirmTrapRecycling();' in member(source, '    TSharedRef<SWidget> RecycleTrapDialog()') and 'TrapRecycleQuoteCurrent()' in member(source, '    TSharedRef<SWidget> RecycleTrapDialog()'),
        'blueprint actions remain outside scrolling details': 'Body->AddSlot().AutoHeight()[Actions]' in blueprint,
    }


def check_bindings() -> int:
    source = HUD.read_text()
    checks = binding_contract(source)
    if not all(checks.values()): raise RuntimeError('Trap UI binding failed: ' + ', '.join(k for k, v in checks.items() if not v))
    controls = ['SelectBuildingBlueprint(Type);', 'BeginBuildingPlacement(Type);', 'CanBeginBuildingPlacement(Type);', 'TrapStatusText(Id)', 'if(!IsTrap)Details->AddSlot()']
    for fragment in controls:
        if all(binding_contract(source.replace(fragment, 'removed_binding')).values()): raise RuntimeError('Trap UI negative control failed: ' + fragment)
    return len(checks) + len(controls) + check_sparse_layout_contract()


CLASSES = r'''
struct FSlateApplication {static bool IsInitialized(){return false;}static FSlateApplication&Get(){static FSlateApplication V;return V;}void SetAllUserFocusToGameViewport(){}};
struct FPlatformTime {static double Seconds(){return 1000.;}};
struct FBoardSink {void ClearHover(){}};
class ABYMPlayerController {
__LOCAL_FIELDS__
public:
 FString StatusMessage,LastSnapshot,PlacementMode,SelectedBuilding,SelectedMonsterType=TEXT("C1"),SentOperation,SentPayload;
 TSharedPtr<FJsonObject> GetSnapshotObject() const { return ReadJson(LastSnapshot); }
 int32 SelectedBuildingType=0,SelectedMonsterCount=1,Sent=0,CommandRevision=0;
 FString PendingProtectionOperation,PendingProtectionPayload,PendingProtectionSelf,PendingProtectionYard,PendingProtectionBattle;
 double PendingProtectionUntil=0,CatapultSnapshotTime=0,CatapultSnapshotClock=0;
 void CancelProtectionAction();
 FString PendingOperation,LastCommandOperation;bool bLastCommandSucceeded=false,bCatapultArmAccepted=false;
 void ReconcileCatapultSelection(){} void ClearCatapultSelection(){}
 bool bCatapultAwaitingArm=false,bCatapultSelectionCancelled=false;
 FString SelectedCatapultArm,SelectedCatapultBattle,QueuedCatapultCancelBattle,QueuedCatapultCancelArm,QueuedCatapultReturnBattle;
 TSharedPtr<FBoardSink> Board=MakeShared<FBoardSink>();
 void FlushCatapultCancellation(){}
 bool HasCatapultSelection()const{return false;}
 void ViewYard(const FString&){}
 void CancelPlacement();void ReturnHome();
 bool RefreshTrapPlacement();
 void ClientCommandResult_Implementation(const FString& Operation,bool bSuccess,const FString& Message);
 bool bAuthenticated=false,bHostAdminOpen=false,bChampionNameOpen=false;
 // Champion services are outside this focused trap/Railgun fixture.
 void ClearChaosSelection(){}void ClearChampionDeploymentSelection(){}void ReconcileChampionDeploymentSelection(){}bool IsChampionDeploymentSelected()const{return false;}
 FString EnrichSnapshotLocally(const FString& Json);
 bool IsCommandPending()const{return !PendingOperation.IsEmpty();}
 double LastLocalCommandAt=0;
 std::function<void(const FString&,const FString&)> CommandDispatchForAutomation;
 void HandleBoardClick(int32 X,int32 Y,const FString& BuildingId=TEXT(""));
 // RPC transport is a capture sink; gameplay runs through the actual host below.
 bool SendCommand(const FString& Op,const FString& Payload);
 void ServerCommand(const FString& Op,const FString& Payload){SentOperation=Op;SentPayload=Payload;++Sent;}
};
struct FTrapMenus {
 TSharedPtr<FJsonObject> Snapshot;
 TSharedPtr<ABYMPlayerController> PC=MakeShared<ABYMPlayerController>();
 FString Popup,SelectedBuilding,RecycleTrapId;TSharedPtr<FJsonObject> RecycleTrapQuote;
 bool StoreFixtureAction=false,MenuFixtureAction=false,bStoreFixtureBusy=false,bMenuFixtureBusy=false;
 void ShowPopup(const FString& Name){Popup=Name;PC->CancelPlacement();}
 int32 Blueprint=0,BuildGroup=3,BuildPage=0,DecorationCategory=0;bool bRefreshPopup=false;
 void ClosePopup(){Popup.Empty();}
__METHODS__
 TArray<int32> Cards(){using namespace BYMUI;
__SELECTION__
 }
};
'''

TESTS = r'''
using FObject=TSharedPtr<FJsonObject>;
static int Assertions=0,TransportFrames=0;
#define EXPECT(value) do {++Assertions;if(!(value)){std::cerr<<"Assertion "<<Assertions<<" failed at line "<<__LINE__<<": "<<#value<<'\n';return 1;}}while(false)
static bool Accepted(const FString& Reply){return BYMUI::Bool(ReadJson(Reply),TEXT("ok"));}
static FObject SavedYard(const FObject& S,const FString& Id){for(const auto& V:BYMUI::Array(S,TEXT("yards")))if(BYMUI::String(V->AsObject(),TEXT("id"))==Id)return V->AsObject();return nullptr;}
static FObject FindBuilding(const FObject& Y,int32 Type){for(const auto& V:BYMUI::Array(Y,TEXT("buildings")))if(BYMUI::Number(V->AsObject(),TEXT("type"))==Type)return V->AsObject();return nullptr;}
static FObject RoundTrip(const FString& Raw,FString& Baseline,std::ofstream& Frames){
 BYMNetworkSnapshot::FEncoded Frame;FString Error,Decoded=Baseline;
 if(!BYMNetworkSnapshot::Encode(Raw,Baseline,true,true,Frame,Error))throw std::runtime_error("Actual trap encode failed");
 if(Frame.bHasUpdate&&!BYMNetworkSnapshot::Decode(Frame,Baseline,Decoded,Error))throw std::runtime_error("Actual trap decode failed");
 const auto Row=MakeShared<FJsonObject>();Row->SetStringField(TEXT("before"),Raw);Row->SetStringField(TEXT("after"),Decoded);
 Frames<<*WriteJson(Row.ToSharedRef())<<'\n';Baseline=Raw;++TransportFrames;return ReadJson(Decoded);
}
static void Refresh(FTrapMenus& UI,const FObject& Raw){UI.PC->LastSnapshot=UI.PC->EnrichSnapshotLocally(WriteJson(Raw.ToSharedRef()));UI.Snapshot=ReadJson(UI.PC->LastSnapshot);UI.PC->RefreshTrapPlacement();}
static void Acknowledge(FTrapMenus& UI,const FString& Op,const FString& Raw){const auto R=ReadJson(Raw);UI.PC->ClientCommandResult_Implementation(Op,BYMUI::Bool(R,TEXT("ok")),BYMUI::String(R,BYMUI::Bool(R,TEXT("ok"))?TEXT("message"):TEXT("error")));UI.PC->LastLocalCommandAt=0;}
static bool Load(FBYMSimulation& Sim,const FObject& Save){FString Error;const bool Ok=Sim.Initialize(Save,Error);if(!Ok)std::cerr<<*Error<<'\n';return Ok;}
static double Wallet(const FObject& Snapshot,const TCHAR* Resource){return BYMUI::Number(BYMUI::Object(BYMUI::Object(Snapshot,TEXT("home")),TEXT("resources")),Resource);}
int main(int argc,char** argv){
 if(argc!=2)return 2;using namespace BYMUI;std::ofstream Frames(argv[1]);FString Baseline,Error;
 auto Settings=GetMutableDefault<UBYMSettings>();Settings->RivalBotCount=0;Settings->YardCells=40;Settings->ResourceProductionMultiplier=0;
 const FString Owner=TEXT("trap-discovery-owner"),Visitor=TEXT("trap-discovery-visitor");FBYMSimulation Fresh;
 EXPECT(Fresh.Initialize(nullptr,Error));EXPECT(Fresh.AddPlayer(Owner,TEXT("Trap builder"),Error));EXPECT(Fresh.AddPlayer(Visitor,TEXT("Visitor"),Error));
 FTrapMenus UI;UI.PC->bAuthenticated=true;Refresh(UI,RoundTrip(Fresh.Snapshot(Owner,Owner),Baseline,Frames));
 const auto Cards=UI.Cards();EXPECT(Cards.Contains(24));EXPECT(Cards.Contains(117));EXPECT(Cards.Contains(20));
 EXPECT(HostOperationAllowed(TEXT("build")));EXPECT(HostOperationAllowed(TEXT("move")));EXPECT(!HostOperationAllowed(TEXT("rearmTrap")));EXPECT(HostOperationAllowed(TEXT("recycleTrap")));
 for(const int32 Type:{24,117}){
  const auto Definition=UI.Definition(Type),Offer=UI.BuildOption(Type),Trap=Object(Offer,TEXT("trap"));
  EXPECT(Definition.IsValid());EXPECT(Offer.IsValid());EXPECT(Trap.IsValid());
  EXPECT(Number(Definition,TEXT("group"))==3);EXPECT(Number(Definition,TEXT("size"))==1);
  EXPECT(String(Definition,TEXT("menuTexture"))==TEXT("buildingbuttons/")+FString::FromInt(Type)+TEXT(".jpg"));
  EXPECT(!String(Definition,TEXT("requirementsText")).IsEmpty());EXPECT(!Bool(Offer,TEXT("canBuild")));
  EXPECT(Number(Trap,TEXT("triggerRadiusPixels"))==20);EXPECT(Number(Trap,TEXT("blastRadiusPixels"))==(Type==24?50:90));
  EXPECT(Number(Trap,TEXT("damage"))==(Type==24?1000:10000));EXPECT(Bool(Trap,TEXT("singleUse")));
  const FString Rules=UI.TrapRulesText(Trap);EXPECT(Rules.Contains(TEXT("Single use")));EXPECT(Rules.Contains(TEXT("Hidden from visitors and attackers")));
  EXPECT(Type==24?Rules.Contains(TEXT("ground monsters only")):Rules.Contains(TEXT("Crabatron, Project X or D.A.V.E."))&&Rules.Contains(TEXT("50% damage")));
  UI.SelectBuildingBlueprint(Type);EXPECT(UI.Blueprint==Type);EXPECT(UI.Popup==TEXT("Blueprint"));
  EXPECT(!UI.CanBeginBuildingPlacement(Type));UI.BeginBuildingPlacement(Type);EXPECT(UI.PC->PlacementMode.IsEmpty());EXPECT(UI.PC->Sent==0);
 }
 const int32 Selected=UI.Blueprint;UI.SelectBuildingBlueprint(99999);EXPECT(UI.Blueprint==Selected);
 const auto Seed=Fresh.Serialize(),Progressed=SavedYard(Seed,Owner),Hall=FindBuilding(Progressed,14);
 Object(SavedYard(Seed,Visitor),TEXT("army"))->SetNumberField(TEXT("C1"),1);
 Hall->SetNumberField(TEXT("level"),4);Hall->SetNumberField(TEXT("targetLevel"),4);Hall->SetNumberField(TEXT("hp"),1);
 for(const TCHAR* Resource:{TEXT("twigs"),TEXT("pebbles"),TEXT("putty"),TEXT("goo")})Object(Progressed,TEXT("resources"))->SetNumberField(Resource,100000);
 Object(Progressed,TEXT("economy"))->SetArrayField(TEXT("mushrooms"),TArray<TSharedPtr<FJsonValue>>());
 FBYMSimulation Sim;EXPECT(Load(Sim,Seed));FString BoobyId;
 for(const int32 Type:{24,117}){
  Refresh(UI,RoundTrip(Sim.Snapshot(Owner,Owner),Baseline,Frames));const auto Offer=UI.BuildOption(Type),Costs=Object(Offer,TEXT("costs"));
  EXPECT(Bool(Offer,TEXT("canBuild")));EXPECT(Number(Offer,TEXT("time"))==5);
  const double BeforeTwigs=Wallet(UI.Snapshot,TEXT("twigs")),BeforePebbles=Wallet(UI.Snapshot,TEXT("pebbles")),BeforePutty=Wallet(UI.Snapshot,TEXT("putty"));
  EXPECT(Number(Costs,TEXT("twigs"))==(Type==24?1000:50000));EXPECT(Number(Costs,TEXT("pebbles"))==Number(Costs,TEXT("twigs")));EXPECT(Number(Costs,TEXT("putty"))==Number(Costs,TEXT("twigs")));
  UI.SelectBuildingBlueprint(Type);EXPECT(UI.CanBeginBuildingPlacement(Type));UI.BeginBuildingPlacement(Type);
  EXPECT(UI.Popup.IsEmpty());EXPECT(UI.PC->PlacementMode==TEXT("build"));EXPECT(UI.PC->SelectedBuildingType==Type);
  EXPECT(UI.PC->StatusMessage.Contains(String(UI.Definition(Type),TEXT("name"))));
  UI.PC->HandleBoardClick(Type==24?1:3,1);EXPECT(UI.PC->SentOperation==TEXT("build"));
  const auto Payload=ReadJson(UI.PC->SentPayload);EXPECT(Number(Payload,TEXT("type"))==Type);EXPECT(Number(Payload,TEXT("x"))==(Type==24?1:3));EXPECT(Number(Payload,TEXT("y"))==1);
  const FString Placement=UI.PC->SentPayload;const FString Reply=Sim.Execute(Owner,UI.PC->SentOperation,Placement);if(!Accepted(Reply))std::cerr<<*Reply<<'\n';EXPECT(Accepted(Reply));Acknowledge(UI,TEXT("build"),Reply);EXPECT(UI.PC->PlacementMode==TEXT("build"));
  Refresh(UI,RoundTrip(Sim.Snapshot(Owner,Owner),Baseline,Frames));
  EXPECT(Wallet(UI.Snapshot,TEXT("twigs"))==BeforeTwigs-Number(Costs,TEXT("twigs")));EXPECT(Wallet(UI.Snapshot,TEXT("pebbles"))==BeforePebbles-Number(Costs,TEXT("pebbles")));EXPECT(Wallet(UI.Snapshot,TEXT("putty"))==BeforePutty-Number(Costs,TEXT("putty")));
  EXPECT(!Accepted(Sim.Execute(Owner,TEXT("build"),Placement)));const auto Placed=FindBuilding(UI.Yard(),Type);EXPECT(Placed.IsValid());
  const FString Id=String(Placed,TEXT("id"));EXPECT(UI.TrapStatusText(Id).Contains(TEXT("Under construction")));
  const auto VisitorState=RoundTrip(Sim.Snapshot(Visitor,Owner),Baseline,Frames);EXPECT(!FindBuilding(Object(VisitorState,TEXT("yard")),Type));
  double Now=Number(UI.Snapshot,TEXT("now"));for(int32 I=0;I<20;++I){Now+=10.;Sim.Tick(Now,1.f);}
  Refresh(UI,RoundTrip(Sim.Snapshot(Owner,Owner),Baseline,Frames));const auto Armed=FindBuilding(UI.Yard(),Type);
  EXPECT(Armed.IsValid());EXPECT(Number(Armed,TEXT("level"))==1);EXPECT(String(Object(Armed,TEXT("trap")),TEXT("state"))==TEXT("armed"));
  EXPECT(UI.TrapStatusText(Id).Contains(TEXT("Armed")));EXPECT(Bool(Armed,TEXT("canMove")));EXPECT(!Bool(Armed,TEXT("canUpgrade")));EXPECT(!Bool(Armed,TEXT("canRepair")));
  EXPECT(Number(UI.BuildOption(Type),TEXT("owned"))==1);if(Type==24)BoobyId=Id;
  const auto AfterReplay=ReadJson(Sim.Snapshot(Owner,Owner));EXPECT(Wallet(AfterReplay,TEXT("twigs"))==BeforeTwigs-Number(Costs,TEXT("twigs")));
 }
 // Repeated paid placement uses the current tool after the first host acknowledgment.
 Refresh(UI,RoundTrip(Sim.Snapshot(Owner,Owner),Baseline,Frames));UI.SelectBuildingBlueprint(24);UI.BeginBuildingPlacement(24);
 UI.PC->HandleBoardClick(5,1);EXPECT(UI.PC->SentOperation==TEXT("build"));const FString SecondPayload=UI.PC->SentPayload;
 const FString SecondReply=Sim.Execute(Owner,TEXT("build"),SecondPayload);EXPECT(Accepted(SecondReply));Acknowledge(UI,TEXT("build"),SecondReply);
 EXPECT(UI.PC->PlacementMode==TEXT("build"));Refresh(UI,RoundTrip(Sim.Snapshot(Owner,Owner),Baseline,Frames));
 const int32 BusySends=UI.PC->Sent;UI.PC->HandleBoardClick(7,1);EXPECT(UI.PC->Sent==BusySends);EXPECT(UI.PC->PlacementMode==TEXT("build"));
 EXPECT(UI.PC->StatusMessage.Contains(TEXT("workers are busy")));
 double NextNow=Number(UI.Snapshot,TEXT("now"));for(int32 I=0;I<20;++I){NextNow+=10.;Sim.Tick(NextNow,1.f);}Refresh(UI,RoundTrip(Sim.Snapshot(Owner,Owner),Baseline,Frames));
 const double BeforeRepeat=Wallet(UI.Snapshot,TEXT("twigs"));UI.PC->HandleBoardClick(7,1);
 EXPECT(UI.PC->Sent==BusySends+1);const FString ThirdReply=Sim.Execute(Owner,TEXT("build"),UI.PC->SentPayload);EXPECT(Accepted(ThirdReply));
 // Escape before reliable success prevents the result resurrecting the cursor.
 UI.PC->CancelPlacement();Acknowledge(UI,TEXT("build"),ThirdReply);EXPECT(UI.PC->PlacementMode.IsEmpty());
 Refresh(UI,RoundTrip(Sim.Snapshot(Owner,Owner),Baseline,Frames));EXPECT(Wallet(UI.Snapshot,TEXT("twigs"))==BeforeRepeat-1000);
 for(int32 I=0;I<20;++I){NextNow+=10.;Sim.Tick(NextNow,1.f);}Refresh(UI,RoundTrip(Sim.Snapshot(Owner,Owner),Baseline,Frames));
 UI.BeginBuildingPlacement(24);UI.PC->ReturnHome();Acknowledge(UI,TEXT("build"),ThirdReply);EXPECT(UI.PC->PlacementMode.IsEmpty());
 // Exhausting a real host quota ends repeated placement without another debit.
 FBYMSimulation Quota;EXPECT(Load(Quota,Seed));FTrapMenus Q;Q.PC->bAuthenticated=true;Refresh(Q,RoundTrip(Quota.Snapshot(Owner,Owner),Baseline,Frames));
 Q.SelectBuildingBlueprint(24);Q.BeginBuildingPlacement(24);const int32 Limit=static_cast<int32>(Number(Q.BuildOption(24),TEXT("limit")));EXPECT(Limit==20);
 double QuotaNow=Number(Q.Snapshot,TEXT("now"));
 for(int32 I=0;I<Limit;++I){
  EXPECT(Q.PC->PlacementMode==TEXT("build"));Q.PC->HandleBoardClick(I+1,1);
  const FString R=Quota.Execute(Owner,Q.PC->SentOperation,Q.PC->SentPayload);EXPECT(Accepted(R));Acknowledge(Q,TEXT("build"),R);
  for(int32 Step=0;Step<20;++Step){QuotaNow+=10.;Quota.Tick(QuotaNow,1.f);}Refresh(Q,RoundTrip(Quota.Snapshot(Owner,Owner),Baseline,Frames));
 }
 EXPECT(Q.PC->PlacementMode.IsEmpty());EXPECT(Number(Q.BuildOption(24),TEXT("owned"))==Limit);EXPECT(Q.PC->StatusMessage.Contains(TEXT("quantity limit")));
 const int32 QuotaSends=Q.PC->Sent;const double QuotaMoney=Wallet(Q.Snapshot,TEXT("twigs"));Q.PC->HandleBoardClick(25,1);EXPECT(Q.PC->Sent==QuotaSends);
 EXPECT(!Accepted(Quota.Execute(Owner,TEXT("build"),TEXT("{\"type\":24,\"x\":25,\"y\":1}"))));EXPECT(Wallet(ReadJson(Quota.Snapshot(Owner,Owner)),TEXT("twigs"))==QuotaMoney);
 // The same source tool stops after an exactly affordable final trap.
 const auto PoorSeed=Fresh.Serialize(),PoorYard=SavedYard(PoorSeed,Owner),PoorHall=FindBuilding(PoorYard,14);
 PoorHall->SetNumberField(TEXT("level"),2);PoorHall->SetNumberField(TEXT("targetLevel"),2);PoorHall->SetNumberField(TEXT("hp"),1);
 for(const TCHAR* Resource:{TEXT("twigs"),TEXT("pebbles"),TEXT("putty"),TEXT("goo")})Object(PoorYard,TEXT("resources"))->SetNumberField(Resource,1000);
 Object(PoorYard,TEXT("economy"))->SetArrayField(TEXT("mushrooms"),TArray<TSharedPtr<FJsonValue>>());
 FBYMSimulation Poor;EXPECT(Load(Poor,PoorSeed));FTrapMenus P;P.PC->bAuthenticated=true;Refresh(P,RoundTrip(Poor.Snapshot(Owner,Owner),Baseline,Frames));
 P.SelectBuildingBlueprint(24);P.BeginBuildingPlacement(24);P.PC->HandleBoardClick(1,1);const FString PoorReply=Poor.Execute(Owner,P.PC->SentOperation,P.PC->SentPayload);
 EXPECT(Accepted(PoorReply));Acknowledge(P,TEXT("build"),PoorReply);Refresh(P,RoundTrip(Poor.Snapshot(Owner,Owner),Baseline,Frames));
 EXPECT(P.PC->PlacementMode.IsEmpty());EXPECT(P.PC->StatusMessage.Contains(TEXT("Not enough resources")));EXPECT(Wallet(P.Snapshot,TEXT("twigs"))==0);EXPECT(!P.CanBeginBuildingPlacement(24));
 // The real controller also gates clicks from an unauthenticated connection.
 const int32 Sent=UI.PC->Sent;UI.PC->bAuthenticated=false;UI.PC->HandleBoardClick(8,8);EXPECT(UI.PC->Sent==Sent);UI.PC->bAuthenticated=true;
 FBYMSimulation Reload;EXPECT(Load(Reload,Sim.Serialize()));Refresh(UI,RoundTrip(Reload.Snapshot(Owner,Owner),Baseline,Frames));
 EXPECT(FindBuilding(UI.Yard(),24));EXPECT(FindBuilding(UI.Yard(),117));EXPECT(String(FindBuilding(UI.Yard(),24),TEXT("id"))==BoobyId);
 const auto Public=RoundTrip(Reload.Snapshot(Visitor,Owner),Baseline,Frames);Refresh(UI,Public);
 EXPECT(!FindBuilding(UI.Yard(),24));EXPECT(!FindBuilding(UI.Yard(),117));EXPECT(!UI.CanBeginBuildingPlacement(24));
 const FString InvadeReply=Reload.Execute(Visitor,TEXT("invade"),TEXT("{\"target\":\"trap-discovery-owner\"}"));if(!Accepted(InvadeReply))std::cerr<<*InvadeReply<<'\n';EXPECT(Accepted(InvadeReply));
 const auto Invasion=RoundTrip(Reload.Snapshot(Visitor,Owner),Baseline,Frames);Refresh(UI,Invasion);
 EXPECT(UI.Battle());EXPECT(!FindBuilding(UI.Yard(),24));EXPECT(!FindBuilding(UI.Yard(),117));EXPECT(!UI.CanBeginBuildingPlacement(24));
 EXPECT(Accepted(Reload.Execute(Visitor,TEXT("retreat"),TEXT("{}"))));
 // Changing local decoration/description data cannot replace the host's rules.
 Refresh(UI,RoundTrip(Reload.Snapshot(Owner,Owner),Baseline,Frames));UI.Definition(24)->SetStringField(TEXT("description"),TEXT("forged free reusable trap"));
 EXPECT(UI.TrapRulesText(Object(UI.BuildOption(24),TEXT("trap"))).Contains(TEXT("Single use")));EXPECT(Number(Object(UI.BuildOption(24),TEXT("costs")),TEXT("twigs"))==1000);
 // An original completed trap refund goes through an identity/quote-bound native action.
 const auto RefundSeed=Reload.Serialize(),RefundYard=SavedYard(RefundSeed,Owner);
 for(const TCHAR* Resource:{TEXT("twigs"),TEXT("pebbles"),TEXT("putty"),TEXT("goo")})Object(RefundYard,TEXT("resources"))->SetNumberField(Resource,1000);
 FBYMSimulation RefundHost;EXPECT(Load(RefundHost,RefundSeed));FTrapMenus R;R.PC->bAuthenticated=true;Refresh(R,RoundTrip(RefundHost.Snapshot(Owner,Owner),Baseline,Frames));
 R.SelectedBuilding=String(FindBuilding(R.Yard(),24),TEXT("id"));const double RefundBefore=Wallet(R.Snapshot,TEXT("twigs"));const int32 RecycleBeforeSends=R.PC->Sent;
 R.BeginTrapRecycling(R.SelectedBuilding);EXPECT(R.Popup==TEXT("RecycleTrap"));EXPECT(R.TrapRecycleQuoteCurrent());EXPECT(R.PC->Sent==RecycleBeforeSends);
 EXPECT(Number(R.RecycleTrapQuote,TEXT("twigs"))==500);EXPECT(R.TrapRecycleRefundText().Contains(TEXT("50%")));
 const FString RecycledId=R.SelectedBuilding;R.ConfirmTrapRecycling();EXPECT(R.PC->SentOperation==TEXT("recycleTrap"));EXPECT(R.Popup==TEXT("Building"));
 EXPECT(R.Building(RecycledId));const FString RecyclePayload=R.PC->SentPayload;const FString RecycleReply=RefundHost.Execute(Owner,TEXT("recycleTrap"),RecyclePayload);
 EXPECT(Accepted(RecycleReply));Acknowledge(R,TEXT("recycleTrap"),RecycleReply);Refresh(R,RoundTrip(RefundHost.Snapshot(Owner,Owner),Baseline,Frames));
 EXPECT(!R.Building(RecycledId));EXPECT(Wallet(R.Snapshot,TEXT("twigs"))==RefundBefore+500);
 EXPECT(!Accepted(RefundHost.Execute(Owner,TEXT("recycleTrap"),RecyclePayload)));EXPECT(Wallet(ReadJson(RefundHost.Snapshot(Owner,Owner)),TEXT("twigs"))==RefundBefore+500);
 const FString HeavyId=String(FindBuilding(R.Yard(),117),TEXT("id"));R.BeginTrapRecycling(HeavyId);EXPECT(R.TrapRecycleQuoteCurrent());
 const auto OldQuote=R.RecycleTrapQuote;EXPECT(Number(OldQuote,TEXT("twigs"))>0);const auto FullSeed=RefundHost.Serialize();
 for(const TCHAR* Resource:{TEXT("twigs"),TEXT("pebbles"),TEXT("putty"),TEXT("goo")})Object(SavedYard(FullSeed,Owner),TEXT("resources"))->SetNumberField(Resource,100000);
 FBYMSimulation FullHost;EXPECT(Load(FullHost,FullSeed));Refresh(R,RoundTrip(FullHost.Snapshot(Owner,Owner),Baseline,Frames));
 EXPECT(!R.TrapRecycleQuoteCurrent());const int32 BeforeStale=R.PC->Sent;R.ConfirmTrapRecycling();EXPECT(R.PC->Sent==BeforeStale);
 const auto Stale=MakeShared<FJsonObject>();Stale->SetStringField(TEXT("building"),HeavyId);Stale->SetObjectField(TEXT("expectedRefund"),OldQuote);
 EXPECT(!Accepted(FullHost.Execute(Owner,TEXT("recycleTrap"),WriteJson(Stale.ToSharedRef()))));
 EXPECT(Wallet(ReadJson(FullHost.Snapshot(Owner,Owner)),TEXT("twigs"))==100000);EXPECT(R.Building(HeavyId));
 R.BeginTrapRecycling(HeavyId);EXPECT(R.TrapRecycleQuoteCurrent());EXPECT(R.TrapRecycleRefundText().Contains(TEXT("0 resources")));EXPECT(R.TrapRecycleRefundText().Contains(TEXT("excess refund will be lost")));
 R.ConfirmTrapRecycling();const FString FullReply=FullHost.Execute(Owner,TEXT("recycleTrap"),R.PC->SentPayload);EXPECT(Accepted(FullReply));
 Acknowledge(R,TEXT("recycleTrap"),FullReply);Refresh(R,RoundTrip(FullHost.Snapshot(Owner,Owner),Baseline,Frames));
 EXPECT(!R.Building(HeavyId));EXPECT(Wallet(R.Snapshot,TEXT("twigs"))==100000);
 std::cout<<"Actual locked/ready Defensive cards, original art, one-cell placement, paid host construction, repeated placement/quota/funds/cancel, owner status, concealed visits/invasions and quote-bound recycling/refund/replay/overflow passed.\n";
 std::cout<<"TRAP_DISCOVERY "<<Assertions<<' '<<TransportFrames<<" 0\n";return 0;
}
'''


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--cxx', default=os.environ.get('CXX', 'g++'))
    parser.add_argument('--record', action='store_true')
    args = parser.parse_args()
    paths = common_input_paths() | {Path(__file__).resolve(), Path(__file__).with_name('check_lab_discovery.py'), RUNTIME / 'Public/BYMUILayoutTestFixture.h'}
    native = ROOT / 'Plugins/BackyardMMO/Source/BackyardMMOEditor/Private/Tests/BYMTrapUILayoutTests.cpp'
    if native.is_file(): paths.add(native)
    def hashes(): return {str(p.relative_to(ROOT)): hashlib.sha256(p.read_bytes()).hexdigest() for p in sorted(paths)}
    before = hashes(); bindings = check_bindings()
    helpers, ui_helpers, enrichment, selection = production_parts()
    methods = hud_domain_helpers(member) + '\n' + '\n'.join(member(HUD.read_text(), signature) for signature in HUD_METHODS)
    classes = CLASSES.replace('__LOCAL_FIELDS__', controller_fields()).replace('__METHODS__', methods).replace('__SELECTION__', selection)
    count = member(HUD.read_text(), '    FString Count(double Value)') + member(HUD.read_text(), '    FString Cost(const TSharedPtr<FJsonObject>& Obj)')
    click = member(CONTROLLER.read_text(), 'void ABYMPlayerController::HandleBoardClick(int32 X, int32 Y, const FString& BuildingId)')
    controller_actions = '\n'.join(member(CONTROLLER.read_text(), sig) for sig in ('void ABYMPlayerController::CancelProtectionAction()', 'void ABYMPlayerController::CancelPlacement()', 'void ABYMPlayerController::ReturnHome()', 'bool ABYMPlayerController::RefreshTrapPlacement()', 'bool ABYMPlayerController::SendCommand(const FString& Op, const FString& Payload)', 'void ABYMPlayerController::ClientCommandResult_Implementation(const FString& Operation, bool bSuccess, const FString& Message)'))
    source = PRELUDE + '#include "BYMNetworkSnapshot.h"\n#include <fstream>\n' + TEXT_ADAPTER + helpers + '\nnamespace BYMUI {\n' + ui_helpers + count + '}\n' + classes + enrichment + click + controller_actions + command_allowlist() + TESTS
    fields = re.findall(r'^\s*((?:FString|int32|float|bool)\s+\w+\s*=\s*[^;]+;)', (RUNTIME / 'Public/BYMSettings.h').read_text(), re.M)
    with tempfile.TemporaryDirectory(prefix='bym-trap-discovery-') as directory:
        build = Path(directory)
        (build / 'BYMSettings.h').write_text('#pragma once\n#include "CoreMinimal.h"\nstruct UBYMSettings {\n' + '\n'.join(fields) + '\n};\ntemplate<class T>T* GetMutableDefault(){static T Value;return &Value;}\ntemplate<class T>const T* GetDefault(){return GetMutableDefault<T>();}\n')
        (build / 'main.cpp').write_text(source)
        compiler = subprocess.run([args.cxx, '--version'], text=True, capture_output=True, check=True).stdout.splitlines()[0]
        command = [args.cxx, '-std=c++17', '-O1', '-Wall', '-Wextra', '-Wshadow', '-Werror', '-Wno-unused-parameter', '-Wno-misleading-indentation']
        if 'clang' not in compiler.lower(): command += ['-Wno-dangling-reference', '-Wno-error=range-loop-construct']
        command += ['-I' + str(build), '-I' + str(ADAPTERS), '-I' + str(RUNTIME / 'Public'), str(build / 'main.cpp')]
        command += [str(RUNTIME / 'Private' / name) for name in PRODUCTION] + ['-lz', '-o', str(build / 'discovery')]
        print('Compiling actual trap host/codec, controller metadata/grid-click and HUD selection/action methods with explicit substitutes...', flush=True)
        compiled = subprocess.run(command)
        if compiled.returncode: return compiled.returncode
        frames = build / 'frames.jsonl'; env = os.environ.copy(); env['BYM_OFFLINE_CONTENT'] = str(ROOT / 'Plugins/BackyardMMO/Content')
        executed = subprocess.run([str(build / 'discovery'), str(frames)], env=env, text=True, capture_output=True)
        print(executed.stdout, end=''); print(executed.stderr, end=''); result = executed.returncode
        compared = 0
        if frames.exists():
            for line in frames.read_text().splitlines():
                frame = json.loads(line)
                if json.loads(frame['before']) != json.loads(frame['after']): raise RuntimeError('Trap snapshot changed through actual codec')
                compared += 1
        summary = re.search(r'TRAP_DISCOVERY (\d+) (\d+) (\d+)', executed.stdout)
        if not summary or int(summary[2]) != compared: result = result or 1
        after = hashes(); changed = [name for name, digest in before.items() if after.get(name) != digest]
        if changed: print('Validation inputs changed during run: ' + ', '.join(changed)); result = result or 3
        report = {'result': 'PASS' if result == 0 else 'FAIL', 'compiler': compiler, 'assertions': int(summary[1]) if summary else 0,
                  'wiring_source_assertions': bindings, 'real_snapshots_independently_compared': compared,
                  'scope': 'Actual production simulation/codec, controller catalog enrichment/grid-click/command/acknowledgment/repeat/cancel/ReturnHome bodies, native HUD selection/placement/rules/status/recycle quote/confirmation bodies with explicit engine/locale/clock/Board/Slate/popup/RPC substitutes. Locked and ready Defensive cards, source artwork, one-cell footprint, paid/repeated construction, worker/quota/funds gating, late acknowledgments after Escape/Home, saved traps, visitor/invasion concealment and500-resource/stale/replayed/zero-overflow refund checks. Native Slate rendering, UHT/UBT, sockets and Windows packaging are not executed.',
                  'output': executed.stdout + executed.stderr, 'inputs_changed_during_run': changed, 'sha256': before}
        if args.record: Path(__file__).with_name('trap-discovery-results.json').write_text(json.dumps(report, indent=2) + '\n')
        return result


if __name__ == '__main__': raise SystemExit(main())
