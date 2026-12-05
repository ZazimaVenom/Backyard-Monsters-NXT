#!/usr/bin/env python3
"""Actual Railgun host snapshots -> codec -> native HUD actions -> controller placement.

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
    '    FString RailgunRulesText(const TSharedPtr<FJsonObject>& Railgun)const',
    '    FString RailgunStatsText(const TSharedPtr<FJsonObject>& Railgun)const',
    '    FString RailgunUpgradeText(const FString& Id)const',
    '    bool Idle()const',
    '    bool CanUpgradeBuilding(const FString& Id)const',
    '    void BeginBuildingUpgrade(const FString& Id)',
    '    void Command(const FString& Operation,const TSharedRef<FJsonObject>& Request)',
    '    void BuildingCommand(const FString& Operation,const FString& Id)',
]


def binding_contract(source: str) -> dict[str, bool]:
    construction = member(source, '    TSharedRef<SWidget> Construction()')
    blueprint = member(source, '    TSharedRef<SWidget> BlueprintDialog()')
    building = member(source, '    TSharedRef<SWidget> BuildingDialog()')
    return {
        'card enters real blueprint helper': '[this,Type](){SelectBuildingBlueprint(Type);return FReply::Handled();}' in construction,
        'Build starts real placement helper': '[this,Type](){BeginBuildingPlacement(Type);}' in blueprint,
        'Build checks current host availability': '[this,Type](){return CanBeginBuildingPlacement(Type);}' in blueprint,
        'blueprint describes host-owned railgun stats': 'RailgunStatsText(Object(BuildOption(Type),TEXT("railgun")))' in blueprint,
        'blueprint describes piercing rules': 'RailgunRulesText(Object(BuildOption(Type),TEXT("railgun")))' in blueprint,
        'placed building displays current host stats': 'RailgunStatsText(Object(Building(Id),TEXT("railgun")))' in building,
        'next level displays host stats': 'RailgunUpgradeText(Id)' in building,
        'Upgrade uses guarded production action': '[this,Id](){BeginBuildingUpgrade(Id);}' in building,
        'Upgrade availability uses production guard': '[this,Id](){return CanUpgradeBuilding(Id);}' in building,
        'blueprint footer stays outside scrolling details': 'Body->AddSlot().AutoHeight()[Actions]' in blueprint,
        'building details remain scrollable': 'SNew(SScrollBox)+SScrollBox::Slot()[Details]' in building,
    }


def check_bindings() -> int:
    source=HUD.read_text();checks=binding_contract(source)
    if not all(checks.values()): raise RuntimeError('Railgun UI binding failed: '+', '.join(k for k,v in checks.items() if not v))
    controls=['SelectBuildingBlueprint(Type);','BeginBuildingPlacement(Type);','RailgunStatsText(Object(BuildOption(Type),TEXT("railgun")))','RailgunUpgradeText(Id)','BeginBuildingUpgrade(Id);','CanUpgradeBuilding(Id);']
    for fragment in controls:
        if all(binding_contract(source.replace(fragment,'removed_binding')).values()):raise RuntimeError('Railgun negative control failed: '+fragment)
    return len(checks)+len(controls)+check_sparse_layout_contract()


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
struct FRailgunMenus {
 TSharedPtr<FJsonObject> Snapshot;
 TSharedPtr<ABYMPlayerController> PC=MakeShared<ABYMPlayerController>();
 FString Popup,SelectedBuilding,RecycleTrapId;TSharedPtr<FJsonObject> RecycleTrapQuote;
 TSharedPtr<FString> StoreFixtureAction;bool MenuFixtureAction=false,bStoreFixtureBusy=false,bMenuFixtureBusy=false;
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
int64 RailgunUITestNow=1806278400;
static int Assertions=0,TransportFrames=0;
#define EXPECT(value) do {++Assertions;if(!(value)){std::cerr<<"Assertion "<<Assertions<<" failed at line "<<__LINE__<<": "<<#value<<'\n';return 1;}}while(false)
static bool Accepted(const FString& Reply){return BYMUI::Bool(ReadJson(Reply),TEXT("ok"));}
static FObject SavedYard(const FObject& S,const FString& Id){for(const auto& V:BYMUI::Array(S,TEXT("yards")))if(BYMUI::String(V->AsObject(),TEXT("id"))==Id)return V->AsObject();return nullptr;}
static FObject FindBuilding(const FObject& Y,int32 Type){for(const auto& V:BYMUI::Array(Y,TEXT("buildings")))if(BYMUI::Number(V->AsObject(),TEXT("type"))==Type)return V->AsObject();return nullptr;}
static FObject RoundTrip(const FString& Raw,FString& Baseline,std::ofstream& Frames){
 BYMNetworkSnapshot::FEncoded Frame;FString Error,Decoded=Baseline;
 if(!BYMNetworkSnapshot::Encode(Raw,Baseline,true,true,Frame,Error))throw std::runtime_error("Actual Railgun encode failed");
 if(Frame.bHasUpdate&&!BYMNetworkSnapshot::Decode(Frame,Baseline,Decoded,Error))throw std::runtime_error("Actual Railgun decode failed");
 const auto Row=MakeShared<FJsonObject>();Row->SetStringField(TEXT("before"),Raw);Row->SetStringField(TEXT("after"),Decoded);
 Frames<<*WriteJson(Row.ToSharedRef())<<'\n';Baseline=Raw;++TransportFrames;return ReadJson(Decoded);
}
static void Refresh(FRailgunMenus& UI,const FObject& Raw){UI.PC->LastSnapshot=UI.PC->EnrichSnapshotLocally(WriteJson(Raw.ToSharedRef()));UI.Snapshot=ReadJson(UI.PC->LastSnapshot);UI.PC->RefreshTrapPlacement();}
static void Acknowledge(FRailgunMenus& UI,const FString& Op,const FString& Raw){const auto R=ReadJson(Raw);UI.PC->ClientCommandResult_Implementation(Op,BYMUI::Bool(R,TEXT("ok")),BYMUI::String(R,BYMUI::Bool(R,TEXT("ok"))?TEXT("message"):TEXT("error")));UI.PC->LastLocalCommandAt=0;}
static bool Load(FBYMSimulation& Sim,const FObject& Save){FString Error;const bool Ok=Sim.Initialize(Save,Error);if(!Ok)std::cerr<<*Error<<'\n';return Ok;}
static double Wallet(const FObject& Snapshot,const TCHAR* Resource){return BYMUI::Number(BYMUI::Object(BYMUI::Object(Snapshot,TEXT("home")),TEXT("resources")),Resource);}
static void FinishWork(FBYMSimulation& Sim,const FString& Owner){double Now=BYMUI::Number(ReadJson(Sim.Snapshot(Owner,Owner)),TEXT("now"));for(int I=0;I<16;++I){Now+=86400.;RailgunUITestNow=static_cast<int64>(Now);Sim.Tick(Now,1.f);}}
static void Progress(const FObject& Save,const FString& Owner,int HallLevel){using namespace BYMUI;const auto Yard=SavedYard(Save,Owner),Hall=FindBuilding(Yard,14);Hall->SetNumberField(TEXT("level"),HallLevel);Hall->SetNumberField(TEXT("targetLevel"),HallLevel);Hall->SetNumberField(TEXT("hp"),1);for(const TCHAR* Resource:{TEXT("twigs"),TEXT("pebbles"),TEXT("putty"),TEXT("goo")})Object(Yard,TEXT("resources"))->SetNumberField(Resource,500000000);Object(Yard,TEXT("economy"))->SetArrayField(TEXT("mushrooms"),TArray<TSharedPtr<FJsonValue>>());}
int main(int argc,char** argv){
 if(argc!=2)return 2;using namespace BYMUI;std::ofstream Frames(argv[1]);FString Baseline,Error;
 auto Settings=GetMutableDefault<UBYMSettings>();Settings->RivalBotCount=0;Settings->YardCells=40;Settings->ResourceProductionMultiplier=0;
 const FString Owner=TEXT("railgun-discovery-owner"),Visitor=TEXT("railgun-discovery-visitor");FBYMSimulation Fresh;
 EXPECT(Fresh.Initialize(nullptr,Error));EXPECT(Fresh.AddPlayer(Owner,TEXT("Railgun builder"),Error));EXPECT(Fresh.AddPlayer(Visitor,TEXT("Visitor"),Error));
 FRailgunMenus UI;UI.PC->bAuthenticated=true;Refresh(UI,RoundTrip(Fresh.Snapshot(Owner,Owner),Baseline,Frames));
 const auto Cards=UI.Cards();EXPECT(Cards.Num()==10);EXPECT(Cards.Contains(24));EXPECT(Cards.Contains(117));EXPECT(Cards.Contains(20));EXPECT(Cards.Contains(114));
 // Original Cage/Chamber expand Defensive into a second page. Railgun stays discoverable there.
 UI.BuildPage=1;const auto SecondDefensivePage=UI.Cards();EXPECT(SecondDefensivePage.Contains(118));EXPECT(SecondDefensivePage.Contains(119));UI.BuildPage=0;
 EXPECT(HostOperationAllowed(TEXT("build")));EXPECT(HostOperationAllowed(TEXT("upgrade")));EXPECT(!HostOperationAllowed(TEXT("fireRailgun")));
 const auto Definition=UI.Definition(118),Offer=UI.BuildOption(118),Railgun=Object(Offer,TEXT("railgun"));
 EXPECT(Definition.IsValid());EXPECT(Offer.IsValid());EXPECT(Railgun.IsValid());EXPECT(Number(Definition,TEXT("group"))==3);EXPECT(Number(Definition,TEXT("size"))==4);
 EXPECT(String(Definition,TEXT("menuTexture"))==TEXT("buildingbuttons/118.jpg"));EXPECT(!String(Definition,TEXT("requirementsText")).IsEmpty());
 EXPECT(!Bool(Offer,TEXT("canBuild")));EXPECT(Number(Railgun,TEXT("baseDamage"))==400);EXPECT(Number(Railgun,TEXT("acquisitionRangePixels"))==300);EXPECT(Number(Railgun,TEXT("beamLengthPixels"))==1600);
 EXPECT(Number(Railgun,TEXT("maxLevel"))==8);EXPECT(std::abs(Number(Railgun,TEXT("attackIntervalSeconds"))-320./72.)<1e-8);
 EXPECT(UI.RailgunRulesText(Railgun).Contains(TEXT("visible ground monsters")));EXPECT(UI.RailgunRulesText(Railgun).Contains(TEXT("cannot hit flying")));
 EXPECT(UI.RailgunRulesText(Railgun).Contains(TEXT("hidden monsters")));EXPECT(UI.RailgunStatsText(Railgun).Contains(TEXT("400")));EXPECT(UI.RailgunStatsText(Railgun).Contains(TEXT("300")));EXPECT(UI.RailgunStatsText(Railgun).Contains(TEXT("1600")));EXPECT(!UI.RailgunStatsText(Railgun).Contains(TEXT("DPS")));
 UI.SelectBuildingBlueprint(118);EXPECT(UI.Blueprint==118);EXPECT(UI.Popup==TEXT("Blueprint"));UI.BeginBuildingPlacement(118);EXPECT(UI.PC->PlacementMode.IsEmpty());EXPECT(UI.PC->Sent==0);
 const auto Seed=Fresh.Serialize();Object(SavedYard(Seed,Visitor),TEXT("army"))->SetNumberField(TEXT("C1"),1);
 for(int Hall:{4,5,6}){
  auto Gate=ReadJson(WriteJson(Seed.ToSharedRef()));Progress(Gate,Owner,Hall);FBYMSimulation Host;EXPECT(Load(Host,Gate));
  Refresh(UI,RoundTrip(Host.Snapshot(Owner,Owner),Baseline,Frames));EXPECT(Bool(UI.BuildOption(118),TEXT("canBuild"))==(Hall>=5));
  EXPECT(Number(UI.BuildOption(118),TEXT("limit"))==(Hall<5?0:(Hall==5?2:3)));
 }
 // A real insufficient-funds offer remains inspectable but cannot enter placement or debit.
 const auto PoorSeed=ReadJson(WriteJson(Seed.ToSharedRef()));Progress(PoorSeed,Owner,5);Object(SavedYard(PoorSeed,Owner),TEXT("resources"))->SetNumberField(TEXT("twigs"),1999999);
 FBYMSimulation Poor;EXPECT(Load(Poor,PoorSeed));Refresh(UI,RoundTrip(Poor.Snapshot(Owner,Owner),Baseline,Frames));
 EXPECT(!UI.CanBeginBuildingPlacement(118));EXPECT(Number(UI.BuildOption(118),TEXT("limit"))==2);EXPECT(!String(UI.BuildOption(118),TEXT("reason")).IsEmpty());
 const int PoorSends=UI.PC->Sent;UI.BeginBuildingPlacement(118);EXPECT(UI.PC->PlacementMode.IsEmpty());EXPECT(UI.PC->Sent==PoorSends);
 EXPECT(!Accepted(Poor.Execute(Owner,TEXT("build"),TEXT("{\"type\":118,\"x\":1,\"y\":1}"))));EXPECT(Wallet(ReadJson(Poor.Snapshot(Owner,Owner)),TEXT("twigs"))==1999999);
 Progress(Seed,Owner,10);FBYMSimulation Sim;EXPECT(Load(Sim,Seed));Refresh(UI,RoundTrip(Sim.Snapshot(Owner,Owner),Baseline,Frames));
 EXPECT(UI.CanBeginBuildingPlacement(118));const auto Costs=Object(UI.BuildOption(118),TEXT("costs"));
 EXPECT(Number(Costs,TEXT("twigs"))==2000000);EXPECT(Number(Costs,TEXT("pebbles"))==2400000);EXPECT(Number(Costs,TEXT("putty"))==1600000);EXPECT(Number(Costs,TEXT("goo"))==0);EXPECT(Number(UI.BuildOption(118),TEXT("time"))==43200);
 const double Before=Wallet(UI.Snapshot,TEXT("twigs"));UI.BeginBuildingPlacement(118);EXPECT(UI.PC->SelectedBuildingType==118);EXPECT(UI.PC->PlacementMode==TEXT("build"));
 UI.PC->HandleBoardClick(1,1);EXPECT(UI.PC->SentOperation==TEXT("build"));const FString Payload=UI.PC->SentPayload;
 EXPECT(Number(ReadJson(Payload),TEXT("type"))==118);EXPECT(Number(ReadJson(Payload),TEXT("x"))==1);
 const FString PlacedReply=Sim.Execute(Owner,TEXT("build"),Payload);if(!Accepted(PlacedReply))std::cerr<<*PlacedReply<<'\n';EXPECT(Accepted(PlacedReply));Acknowledge(UI,TEXT("build"),PlacedReply);
 EXPECT(UI.PC->PlacementMode.IsEmpty());Refresh(UI,RoundTrip(Sim.Snapshot(Owner,Owner),Baseline,Frames));
 const auto Placed=FindBuilding(UI.Yard(),118);EXPECT(Placed);const FString Id=String(Placed,TEXT("id"));UI.SelectedBuilding=Id;
 EXPECT(Wallet(UI.Snapshot,TEXT("twigs"))==Before-2000000);EXPECT(String(Placed,TEXT("jobKind"))==TEXT("construction"));EXPECT(!UI.CanUpgradeBuilding(Id));
 const int PendingSends=UI.PC->Sent;UI.BeginBuildingUpgrade(Id);EXPECT(UI.PC->Sent==PendingSends);
 EXPECT(!Accepted(Sim.Execute(Owner,TEXT("build"),Payload)));EXPECT(!Accepted(Sim.Execute(Visitor,TEXT("upgrade"),TEXT("{\"building\":\"")+Id+TEXT("\"}"))));
 FinishWork(Sim,Owner);Refresh(UI,RoundTrip(Sim.Snapshot(Owner,Owner),Baseline,Frames));EXPECT(Number(UI.Building(Id),TEXT("level"))==1);EXPECT(Number(UI.Building(Id),TEXT("hp"))==17640);
 const double Damage[]={400,600,900,1200,1600,2000,2200,2500},Range[]={300,315,330,345,360,380,390,400};
 for(int Level=1;Level<=8;++Level){
  const auto B=UI.Building(Id),Stats=Object(B,TEXT("railgun"));EXPECT(Number(B,TEXT("level"))==Level);EXPECT(Number(Stats,TEXT("baseDamage"))==Damage[Level-1]);EXPECT(Number(Stats,TEXT("healthScaledDamage"))==Damage[Level-1]);EXPECT(Number(Stats,TEXT("acquisitionRangePixels"))==Range[Level-1]);
  EXPECT(UI.RailgunStatsText(Stats).Contains(Count(Damage[Level-1])));EXPECT(UI.RailgunStatsText(Stats).Contains(Count(Range[Level-1])));EXPECT(Bool(B,TEXT("canMove")));
  if(Level==8){EXPECT(!UI.CanUpgradeBuilding(Id));EXPECT(!Object(B,TEXT("nextRailgun")));EXPECT(UI.RailgunUpgradeText(Id).IsEmpty());break;}
  const auto Next=Object(B,TEXT("nextRailgun"));EXPECT(Next);EXPECT(Number(Next,TEXT("baseDamage"))==Damage[Level]);EXPECT(Number(Next,TEXT("acquisitionRangePixels"))==Range[Level]);EXPECT(UI.RailgunUpgradeText(Id).Contains(Count(Damage[Level])));EXPECT(UI.CanUpgradeBuilding(Id));
  const auto Price=Object(B,TEXT("upgradeCosts"));const double Money=Wallet(UI.Snapshot,TEXT("twigs")),Pebbles=Wallet(UI.Snapshot,TEXT("pebbles")),Putty=Wallet(UI.Snapshot,TEXT("putty"));
  UI.PC->PendingOperation=TEXT("other");const int BusySends=UI.PC->Sent;EXPECT(!UI.CanUpgradeBuilding(Id));UI.BeginBuildingUpgrade(Id);EXPECT(UI.PC->Sent==BusySends);UI.PC->PendingOperation.Empty();
  UI.BeginBuildingUpgrade(Id);EXPECT(UI.PC->SentOperation==TEXT("upgrade"));EXPECT(String(ReadJson(UI.PC->SentPayload),TEXT("building"))==Id);const FString Upgrade=UI.PC->SentPayload;
  const FString Reply=Sim.Execute(Owner,TEXT("upgrade"),Upgrade);if(!Accepted(Reply))std::cerr<<*Reply<<'\n';EXPECT(Accepted(Reply));Acknowledge(UI,TEXT("upgrade"),Reply);Refresh(UI,RoundTrip(Sim.Snapshot(Owner,Owner),Baseline,Frames));
  EXPECT(Wallet(UI.Snapshot,TEXT("twigs"))==Money-Number(Price,TEXT("twigs")));EXPECT(Wallet(UI.Snapshot,TEXT("pebbles"))==Pebbles-Number(Price,TEXT("pebbles")));EXPECT(Wallet(UI.Snapshot,TEXT("putty"))==Putty-Number(Price,TEXT("putty")));
  EXPECT(!UI.CanUpgradeBuilding(Id));EXPECT(!Accepted(Sim.Execute(Owner,TEXT("upgrade"),Upgrade)));EXPECT(Wallet(ReadJson(Sim.Snapshot(Owner,Owner)),TEXT("twigs"))==Money-Number(Price,TEXT("twigs")));
  // An in-progress paid upgrade survives a host restart without a second debit.
  FBYMSimulation Reload;EXPECT(Load(Reload,Sim.Serialize()));FinishWork(Reload,Owner);EXPECT(Load(Sim,Reload.Serialize()));Refresh(UI,RoundTrip(Sim.Snapshot(Owner,Owner),Baseline,Frames));
 }
 const int MaxSends=UI.PC->Sent;UI.BeginBuildingUpgrade(Id);EXPECT(UI.PC->Sent==MaxSends);
 const auto DamagedSave=Sim.Serialize(),Damaged=FindBuilding(SavedYard(DamagedSave,Owner),118);Damaged->SetNumberField(TEXT("hp"),55000);
 FBYMSimulation DamagedHost;EXPECT(Load(DamagedHost,DamagedSave));Refresh(UI,RoundTrip(DamagedHost.Snapshot(Owner,Owner),Baseline,Frames));
 EXPECT(Number(Object(UI.Building(Id),TEXT("railgun")),TEXT("healthScaledDamage"))==1875);EXPECT(UI.RailgunStatsText(Object(UI.Building(Id),TEXT("railgun"))).Contains(TEXT("1875")));
 EXPECT(Bool(UI.Building(Id),TEXT("canRepair")));UI.BuildingCommand(TEXT("repair"),Id);EXPECT(UI.PC->SentOperation==TEXT("repair"));
 const FString RepairReply=DamagedHost.Execute(Owner,TEXT("repair"),UI.PC->SentPayload);EXPECT(Accepted(RepairReply));Acknowledge(UI,TEXT("repair"),RepairReply);FinishWork(DamagedHost,Owner);Refresh(UI,RoundTrip(DamagedHost.Snapshot(Owner,Owner),Baseline,Frames));
 EXPECT(Number(Object(UI.Building(Id),TEXT("railgun")),TEXT("healthScaledDamage"))==2500);EXPECT(Number(UI.Building(Id),TEXT("hp"))==110000);
 Refresh(UI,RoundTrip(DamagedHost.Snapshot(Visitor,Owner),Baseline,Frames));EXPECT(FindBuilding(UI.Yard(),118));EXPECT(Object(FindBuilding(UI.Yard(),118),TEXT("railgun")));EXPECT(!UI.CanBeginBuildingPlacement(118));EXPECT(!UI.CanUpgradeBuilding(Id));
 const int VisitorSends=UI.PC->Sent;UI.BeginBuildingUpgrade(Id);EXPECT(UI.PC->Sent==VisitorSends);
 const FString Invade=DamagedHost.Execute(Visitor,TEXT("invade"),TEXT("{\"target\":\"railgun-discovery-owner\"}"));if(!Accepted(Invade))std::cerr<<*Invade<<'\n';EXPECT(Accepted(Invade));
 Refresh(UI,RoundTrip(DamagedHost.Snapshot(Owner,Owner),Baseline,Frames));EXPECT(UI.Battle());EXPECT(!UI.CanBeginBuildingPlacement(118));EXPECT(!UI.CanUpgradeBuilding(Id));EXPECT(Accepted(DamagedHost.Execute(Visitor,TEXT("retreat"),TEXT("{}"))));
 Refresh(UI,RoundTrip(DamagedHost.Snapshot(Owner,Owner),Baseline,Frames));
 // Local descriptions cannot override host-owned current attack numbers.
 UI.Definition(118)->SetNumberField(TEXT("damage"),99999999);EXPECT(Number(Object(UI.Building(Id),TEXT("railgun")),TEXT("baseDamage"))==2500);EXPECT(!UI.RailgunStatsText(Object(UI.Building(Id),TEXT("railgun"))).Contains(TEXT("99999999")));
 EXPECT(UI.RailgunRulesText(nullptr).IsEmpty());EXPECT(UI.RailgunStatsText(nullptr).IsEmpty());
 std::cout<<"Actual locked Defensive discovery, original art, paid construction and all eight levels, host stats, busy/stale/ownership controls, paid upgrade reload and health/repair display passed.\n";
 std::cout<<"RAILGUN_DISCOVERY "<<Assertions<<' '<<TransportFrames<<" 0\n";return 0;
}
'''


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--cxx', default=os.environ.get('CXX', 'g++'))
    parser.add_argument('--record', action='store_true')
    args = parser.parse_args()
    paths = common_input_paths() | {Path(__file__).resolve(), Path(__file__).with_name('check_lab_discovery.py'), RUNTIME / 'Public/BYMUILayoutTestFixture.h'}
    native = ROOT / 'Plugins/BackyardMMO/Source/BackyardMMOEditor/Private/Tests/BYMRailgunUILayoutTests.cpp'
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
    with tempfile.TemporaryDirectory(prefix='bym-railgun-discovery-') as directory:
        build = Path(directory)
        (build / 'Misc').mkdir()
        (build / 'Misc/DateTime.h').write_text('#pragma once\n#include "CoreMinimal.h"\nextern int64 RailgunUITestNow;\nstruct FDateTime{static FDateTime UtcNow(){return {};}int64 ToUnixTimestamp()const{return RailgunUITestNow;}};\n')
        (build / 'BYMSettings.h').write_text('#pragma once\n#include "CoreMinimal.h"\nstruct UBYMSettings {\n' + '\n'.join(fields) + '\n};\ntemplate<class T>T* GetMutableDefault(){static T Value;return &Value;}\ntemplate<class T>const T* GetDefault(){return GetMutableDefault<T>();}\n')
        (build / 'main.cpp').write_text(source)
        compiler = subprocess.run([args.cxx, '--version'], text=True, capture_output=True, check=True).stdout.splitlines()[0]
        command = [args.cxx, '-std=c++17', '-O1', '-Wall', '-Wextra', '-Wshadow', '-Werror', '-Wno-unused-parameter', '-Wno-misleading-indentation']
        if 'clang' not in compiler.lower(): command += ['-Wno-dangling-reference', '-Wno-error=range-loop-construct']
        command += ['-I' + str(build), '-I' + str(ADAPTERS), '-I' + str(RUNTIME / 'Public'), str(build / 'main.cpp')]
        command += [str(RUNTIME / 'Private' / name) for name in PRODUCTION] + ['-lz', '-o', str(build / 'discovery')]
        print('Compiling actual Railgun host/codec, controller metadata/grid-click and HUD selection/action methods with explicit substitutes...', flush=True)
        compiled = subprocess.run(command)
        if compiled.returncode: return compiled.returncode
        frames = build / 'frames.jsonl'; env = os.environ.copy(); env['BYM_OFFLINE_CONTENT'] = str(ROOT / 'Plugins/BackyardMMO/Content')
        executed = subprocess.run([str(build / 'discovery'), str(frames)], env=env, text=True, capture_output=True)
        print(executed.stdout, end=''); print(executed.stderr, end=''); result = executed.returncode
        compared = 0
        if frames.exists():
            for line in frames.read_text().splitlines():
                frame = json.loads(line)
                if json.loads(frame['before']) != json.loads(frame['after']): raise RuntimeError('Railgun snapshot changed through actual codec')
                compared += 1
        summary = re.search(r'RAILGUN_DISCOVERY (\d+) (\d+) (\d+)', executed.stdout)
        if not summary or int(summary[2]) != compared: result = result or 1
        after = hashes(); changed = [name for name, digest in before.items() if after.get(name) != digest]
        if changed: print('Validation inputs changed during run: ' + ', '.join(changed)); result = result or 3
        report = {'result': 'PASS' if result == 0 else 'FAIL', 'compiler': compiler, 'assertions': int(summary[1]) if summary else 0,
                  'wiring_source_assertions': bindings, 'real_snapshots_independently_compared': compared,
                  'scope': 'Actual production simulation/codec, controller enrichment/grid-click/command/acknowledgment and native HUD discovery/placement/upgrade/rules/stats bodies with explicit engine, locale, advancing wall-clock, popup, Board and RPC substitutes. Original locked Defensive card/art; paid construction and seven upgrades to level8; authoritative current/next values; busy/replayed/ownership guards; upgrade save/reload and damage/repair stats. Native Slate geometry, rendering, UHT/UBT, sockets and Windows packaging are not executed.',
                  'output': executed.stdout + executed.stderr, 'inputs_changed_during_run': changed, 'sha256': before}
        if args.record: Path(__file__).with_name('railgun-discovery-results.json').write_text(json.dumps(report, indent=2) + '\n')
        return result


if __name__ == '__main__': raise SystemExit(main())
