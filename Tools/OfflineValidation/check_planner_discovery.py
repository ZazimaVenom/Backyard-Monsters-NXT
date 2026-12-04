#!/usr/bin/env python3
"""Exercise the actual Planner discovery, command, persistence and transport path.

The production simulation and codec compile intact. Controller enrichment,
command allowlist and small HUD action methods are extracted verbatim. Engine
APIs and the HUD command sink are explicit substitutes, not a native Slate run.
"""
from __future__ import annotations
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import tempfile

from run import PRODUCTION
from check_construction_discovery import (
    ROOT, RUNTIME, ADAPTERS, CONTROLLER, HUD, PRELUDE,
    controller_fields, production_parts,
)
from check_mission_discovery import member, command_allowlist, input_paths as common_input_paths


def planner_methods() -> str:
    source = (RUNTIME / 'Private/SBYMYardPlanner.cpp').read_text()
    helpers = source[source.index('namespace BYMPlannerDrawing'):source.index('void SBYMYardPlanner::Construct(')]
    signatures = [
        'float SBYMYardPlanner::GetZoom() const',
        'void SBYMYardPlanner::ZoomIn()',
        'void SBYMYardPlanner::ZoomOut()',
        'void SBYMYardPlanner::ToggleRanges()',
        'void SBYMYardPlanner::CancelSelection()',
        'void SBYMYardPlanner::SetCommandResult(',
        'TSharedPtr<FJsonObject> SBYMYardPlanner::Building(',
        'void SBYMYardPlanner::ClampCenter()',
        'FVector2D SBYMYardPlanner::WorldFromPointer(',
        'FString SBYMYardPlanner::BuildingAt(',
        'FString SBYMYardPlanner::PlacementReason()',
        'bool SBYMYardPlanner::IsPreviewValid()',
        'void SBYMYardPlanner::UpdatePreview(',
        'void SBYMYardPlanner::ClickAt(',
    ]
    return helpers + LEAF_CLASS + '\n'.join(member(source, signature) for signature in signatures)


LEAF_CLASS = r'''
// Explicit adapters for the narrow leaf methods below: no paint, Slate tree,
// focus, capture, viewport or native layout is run by this executable.
inline bool operator!=(const FVector2D& A,const FVector2D& B){return A.X!=B.X||A.Y!=B.Y;}
enum class EInvalidateWidgetReason{Paint};
template<class T>struct TPlannerAttribute{T Value;T Get()const{return Value;}};
struct FGeometry{
 FVector2D LocalSize,Origin;double Scale;
 FVector2D AbsoluteToLocal(const FVector2D& P)const{return (P-Origin)/Scale;}
 FVector2D GetLocalSize()const{return LocalSize;}
};
struct FPlannerMoveSink{
 std::function<void(const FString&,int32,int32,int32,int32)> Callback;
 void ExecuteIfBound(const FString& Id,int32 X,int32 Y,int32 FromX,int32 FromY){if(Callback)Callback(Id,X,Y,FromX,FromY);}
};
class SBYMYardPlanner{
public:
 TPlannerAttribute<TSharedPtr<FJsonObject>> YardData,PlannerData;
 TPlannerAttribute<bool> CanInteract{true};
 FPlannerMoveSink OnMove;
 FString SelectedId,Status;
 FVector2D Center=FVector2D::ZeroVector,LastSize=FVector2D(565.,425.);
 FVector2D PickupOffset=FVector2D::ZeroVector,OriginalPosition=FVector2D::ZeroVector,PreviewPosition=FVector2D::ZeroVector;
 int32 ZoomIndex=0;bool bShowRanges=false;
 void Invalidate(EInvalidateWidgetReason){}
 float GetZoom()const;void ZoomIn();void ZoomOut();void ToggleRanges();void CancelSelection();void SetCommandResult(const FString& Message);
 TSharedPtr<FJsonObject> Building(const FString& Id)const;
 void ClampCenter();FVector2D WorldFromPointer(const FGeometry& Geometry,const FVector2D& ScreenPosition)const;
 FString BuildingAt(const FVector2D& Position)const;FString PlacementReason()const;bool IsPreviewValid()const;
 void UpdatePreview(const FVector2D& Position);void ClickAt(const FVector2D& Position);
};
'''


def hud_methods() -> str:
    source = HUD.read_text()
    signatures = [
        '    TSharedPtr<FJsonObject> Yard()const',
        '    TSharedPtr<FJsonObject> Home()const',
        '    TSharedPtr<FJsonObject> Shop()const',
        '    TSharedPtr<FJsonObject> Battle()const',
        '    bool ViewingHome()const',
        '    bool IsAttacking()const',
        '    TSharedPtr<FJsonObject> PlannerState()const',
        '    bool PlannerAvailable()const',
        '    void ShowPlanner()',
        '    void OpenPlannerExpansion()',
        '    void ReturnToPlannerFromStore()',
        '    void ShowPopup(const FString& Name)',
        '    void ClosePopup()',
        '    void SendPlannerMove(',
        '    TSharedPtr<FJsonObject> Decoration(int32 Type)const',
    ]
    dialog = member(source, '    TSharedRef<SWidget> PlannerDialog()')
    bindings = {}
    for attribute in ('YardData', 'PlannerData', 'CanInteract'):
        binding = re.search(r'\.' + attribute + r'_Lambda\(\[this\]\(\)\{(.*?)\}\)', dialog, re.S)
        if not binding:
            raise RuntimeError('PlannerDialog ' + attribute + ' binding changed; inspect the actual widget data source')
        bindings[attribute] = binding.group(1)
    on_move = re.search(r'\.OnMove_Lambda\(\[this\]\(const FString& Id,int32 X,int32 Y,int32 ExpectedX,int32 ExpectedY\)\{(.*?)\}\)', dialog, re.S)
    if not on_move:
        raise RuntimeError('PlannerDialog move delegate binding changed')
    attack_transition = member(source, '        if(Attacking!=bWasAttacking)')
    return '\n'.join(member(source, signature) for signature in signatures) + '\n' + '\n'.join([
        'TSharedPtr<FJsonObject> PlannerCanvasYard()const{' + bindings['YardData'] + '}',
        'TSharedPtr<FJsonObject> PlannerCanvasState()const{' + bindings['PlannerData'] + '}',
        'bool PlannerCanvasCanInteract()const{' + bindings['CanInteract'] + '}',
        'void DispatchPlannerMove(const FString& Id,int32 X,int32 Y,int32 ExpectedX,int32 ExpectedY){' + on_move.group(1) + '}',
        'void RefreshAttackTransition(){const bool Attacking=IsAttacking();\n' + attack_transition + '}',
    ])


CLASSES = r'''
class ABYMPlayerController {
__LOCAL_FIELDS__
public:
 FString StatusMessage;
 FString EnrichSnapshotLocally(const FString& Json);
};
struct FPlannerRpcSink {
 FString SentOperation,SentPayload,StatusMessage,PlacementMode,PendingProtectionOperation;
 bool bAuthenticated=true,bSendAccepted=true,bWorldMapOpen=false,bHostAdminOpen=false,bChampionNameOpen=false;
 // Planner harness substitutes controller tool cancellation; actual Catapult
 // cancellation/arm identity is exercised separately by Catapult discovery.
 void CancelPlacement(){PlacementMode.Empty();}
 void CancelProtectionAction(){PendingProtectionOperation.Empty();}
 void RequestLadder(int32){}
 bool SendCommand(const FString& Operation,const FString& Payload){
  if(!bSendAccepted)return false;SentOperation=Operation;SentPayload=Payload;return true;
 }
};
struct FPlatformTime{static double Seconds(){return 0.;}};
struct FPlannerMenus {
 TSharedPtr<FJsonObject> Snapshot,StorePurchaseQuote,LabQuote,ChampionQuote;
__CHAOS_QUOTE_FIELD__
 // Champion popup services are isolated in the dedicated champion UI check.
 TSharedPtr<int> ChampionRenameInput;bool bNameNewChampionWhenReady=false;
 TSharedPtr<SBYMYardPlanner> PlannerCanvas;
 TSharedPtr<FPlannerRpcSink> PC=MakeShared<FPlannerRpcSink>();
 FString& SentOperation=PC->SentOperation;
 FString& SentPayload=PC->SentPayload;
 FString Popup,SelectedProduct;
 bool bIdle=true,bRefreshPopup=false,bPlannerStoreReturn=false,bWasAttacking=false;
 int32 StoreCategory=0,LadderPage=0,DeploymentRefreshes=0;
 double NextMapRefresh=0.,NextAdminPoll=0.;
 // Admin console is isolated here; its guarded interaction runs in admin checks.
 bool AdminAvailable()const{return false;}
 void ResetAdminView(){}
 void PollAdminSnapshot(){}
 int32 BuildGroup=2,BuildPage=0,DecorationCategory=0;
 // Explicit substitute for owned-controller RPC queue state and command sink.
 bool Idle()const{return bIdle;}
 void RequestMap(){}
 // Rivals transport is exercised separately by beginner discovery.
 void RequestRivalsPage(int32){}
 void RefreshDeployment(){++DeploymentRefreshes;}
 void Command(const FString& Operation,const TSharedRef<FJsonObject>& Request){
   SentOperation=Operation;SentPayload=WriteJson(Request);
 }
 void ClearCommand(){SentOperation.Empty();SentPayload.Empty();}
__HUD_METHODS__
 TArray<int32> ConstructionCards(){using namespace BYMUI;
__CONSTRUCTION__
 }
};
'''


TESTS = r'''
using FObject=TSharedPtr<FJsonObject>;
using FArray=TArray<TSharedPtr<FJsonValue>>;
static int Assertions=0,TransportFrames=0;
#define EXPECT(value) do{++Assertions;if(!(value)){std::cerr<<"Assertion "<<Assertions<<" failed at line "<<__LINE__<<": "<<#value<<'\n';return 1;}}while(false)
static bool Accepted(const FString& Reply){return BYMUI::Bool(ReadJson(Reply),TEXT("ok"));}
static FObject SavedYard(const FObject& Save,const FString& Id){
 for(const auto& V:BYMUI::Array(Save,TEXT("yards")))if(BYMUI::String(V->AsObject(),TEXT("id"))==Id)return V->AsObject();return nullptr;
}
static FObject Building(const FObject& Yard,int32 Type,const FString& Id=FString()){
 for(const auto& V:BYMUI::Array(Yard,TEXT("buildings"))){const auto B=V->AsObject();
  if((Type==0||BYMUI::Number(B,TEXT("type"))==Type)&&(Id.IsEmpty()||BYMUI::String(B,TEXT("id"))==Id))return B;}
 return nullptr;
}
static void ContentPath(const FString& Path){
#if defined(_WIN32)
 _putenv_s("BYM_OFFLINE_CONTENT",*Path);
#else
 setenv("BYM_OFFLINE_CONTENT",*Path,1);
#endif
}
static FObject RoundTrip(const FString& Raw,FString& Baseline,std::ofstream& Frames){
 BYMNetworkSnapshot::FEncoded Frame;FString Error,Decoded=Baseline;
 if(!BYMNetworkSnapshot::Encode(Raw,Baseline,true,true,Frame,Error))throw std::runtime_error("Actual Planner state encode failed");
 if(Frame.bHasUpdate&&!BYMNetworkSnapshot::Decode(Frame,Baseline,Decoded,Error))throw std::runtime_error("Actual Planner state decode failed");
 FObject Row=MakeShared<FJsonObject>();Row->SetStringField(TEXT("before"),Raw);Row->SetStringField(TEXT("after"),Decoded);
 Row->SetNumberField(TEXT("encodedBytes"),Frame.Bytes.Num());Frames<<*WriteJson(Row.ToSharedRef())<<'\n';
 Baseline=Raw;++TransportFrames;return ReadJson(Decoded);
}
static void Refresh(FPlannerMenus& UI,ABYMPlayerController& Controller,const FObject& Raw){UI.Snapshot=ReadJson(Controller.EnrichSnapshotLocally(WriteJson(Raw.ToSharedRef())));}
static FObject Move(const FString& Id,double X,double Y,double ExpectedX,double ExpectedY){
 FObject P=MakeShared<FJsonObject>();P->SetStringField(TEXT("building"),Id);
 P->SetNumberField(TEXT("x"),X);P->SetNumberField(TEXT("y"),Y);
 P->SetNumberField(TEXT("expectedX"),ExpectedX);P->SetNumberField(TEXT("expectedY"),ExpectedY);return P;
}
int main(int argc,char** argv){
 if(argc!=5)return 2;
 using namespace BYMUI;
 std::ofstream Frames(argv[1]);const FString OriginalContent=std::getenv("BYM_OFFLINE_CONTENT");
 GetMutableDefault<UBYMSettings>()->RivalBotCount=0;
 GetMutableDefault<UBYMSettings>()->ConstructionTimeMultiplier=.01f;
 GetMutableDefault<UBYMSettings>()->ResourceProductionMultiplier=0.f;
 const FString Owner=TEXT("planner-owner"),Rival=TEXT("planner-rival");
 FBYMSimulation Seed;FString Error;
 EXPECT(Seed.Initialize(nullptr,Error));EXPECT(Seed.AddPlayer(Owner,TEXT("Planner owner"),Error));EXPECT(Seed.AddPlayer(Rival,TEXT("Planner rival"),Error));
 FString Baseline;auto Raw=RoundTrip(Seed.Snapshot(Owner,FString()),Baseline,Frames);
 ABYMPlayerController Controller;FPlannerMenus UI;Refresh(UI,Controller,Raw);
 EXPECT(Controller.StatusMessage.IsEmpty());EXPECT(!UI.PlannerAvailable());
 UI.ShowPlanner();EXPECT(UI.Popup.IsEmpty());
 UI.OpenPlannerExpansion();EXPECT(UI.Popup.IsEmpty());EXPECT(!UI.bPlannerStoreReturn);EXPECT(UI.SelectedProduct.IsEmpty());
 EXPECT(!Bool(Object(Object(Raw,TEXT("home")),TEXT("planner")),TEXT("available")));
 EXPECT(!String(UI.PlannerState(),TEXT("reason")).IsEmpty());
 EXPECT(!Object(Object(Raw,TEXT("yard")),TEXT("planner")).IsValid());
 const auto Cards=UI.ConstructionCards();EXPECT(Cards.Num()==10);EXPECT(Cards.Contains(10));
 UI.BuildPage=1;const auto SecondPage=UI.ConstructionCards();EXPECT(SecondPage.Num()==5);EXPECT(SecondPage[0]==26);EXPECT(SecondPage[1]==51);EXPECT(SecondPage[2]==116);EXPECT(SecondPage[3]==133);EXPECT(SecondPage[4]==134);UI.BuildPage=0;
 const auto Option=Object(Object(Raw,TEXT("buildOptions")),TEXT("10"));EXPECT(Option.IsValid());EXPECT(!Bool(Option,TEXT("canBuild")));EXPECT(!String(Option,TEXT("reason")).IsEmpty());
 EXPECT(Object(UI.PlannerState(),TEXT("ui")).IsValid());EXPECT(Object(UI.PlannerState(),TEXT("presentation")).IsValid());
 const auto InitialFlinger=Building(Object(Raw,TEXT("yard")),5);EXPECT(InitialFlinger.IsValid());
 UI.SendPlannerMove(String(InitialFlinger,TEXT("id")),1,1,static_cast<int32>(Number(InitialFlinger,TEXT("x"))),static_cast<int32>(Number(InitialFlinger,TEXT("y"))));EXPECT(UI.SentOperation.IsEmpty());
 EXPECT(!Accepted(Seed.Execute(Owner,TEXT("plannerMove"),WriteJson(Move(String(InitialFlinger,TEXT("id")),1,1,Number(InitialFlinger,TEXT("x")),Number(InitialFlinger,TEXT("y"))).ToSharedRef()))));
 // Grant only the source Town Hall prerequisite and required resources in this
 // explicit fixture. The Planner itself must be constructed through the real
 // host operation, worker travel and construction completion path.
 auto Save=Seed.Serialize();auto OwnerSave=SavedYard(Save,Owner);EXPECT(OwnerSave.IsValid());
 auto Town=Building(OwnerSave,14);EXPECT(Town.IsValid());Town->SetNumberField(TEXT("level"),3);Town->SetNumberField(TEXT("targetLevel"),3);Town->SetNumberField(TEXT("hp"),20000);
 auto Resources=Object(OwnerSave,TEXT("resources"));EXPECT(Resources.IsValid());Resources->SetNumberField(TEXT("twigs"),500000);Resources->SetNumberField(TEXT("pebbles"),500000);
 auto Economy=Object(OwnerSave,TEXT("economy"));EXPECT(Economy.IsValid());Economy->SetArrayField(TEXT("mushrooms"),FArray());
 FBYMSimulation Sim;EXPECT(Sim.Initialize(Save,Error));Raw=RoundTrip(Sim.Snapshot(Owner,FString()),Baseline,Frames);Refresh(UI,Controller,Raw);
 EXPECT(Bool(Object(Object(Raw,TEXT("buildOptions")),TEXT("10")),TEXT("canBuild")));EXPECT(!UI.PlannerAvailable());
 bool Built=false;const auto Yard=Object(Raw,TEXT("yard"));
 for(int32 Y=static_cast<int32>(Number(Yard,TEXT("minY")));Y<Number(Yard,TEXT("maxY"))&&!Built;++Y)
  for(int32 X=static_cast<int32>(Number(Yard,TEXT("minX")));X<Number(Yard,TEXT("maxX"))&&!Built;++X){
   FObject P=MakeShared<FJsonObject>();P->SetNumberField(TEXT("type"),10);P->SetNumberField(TEXT("x"),X);P->SetNumberField(TEXT("y"),Y);
   Built=Accepted(Sim.Execute(Owner,TEXT("build"),WriteJson(P.ToSharedRef())));
  }
 EXPECT(Built);Raw=RoundTrip(Sim.Snapshot(Owner,FString()),Baseline,Frames);Refresh(UI,Controller,Raw);
 const auto WorkingPlanner=Building(Object(Raw,TEXT("yard")),10);EXPECT(WorkingPlanner.IsValid());EXPECT(Number(WorkingPlanner,TEXT("level"))==0);EXPECT(!UI.PlannerAvailable());
 EXPECT(Number(Object(Object(Raw,TEXT("home")),TEXT("resources")),TEXT("twigs"))==250000);
 EXPECT(Number(Object(Object(Raw,TEXT("home")),TEXT("resources")),TEXT("pebbles"))==250000);
 Sim.Tick(Number(Raw,TEXT("now"))+2000.,0.f);Raw=RoundTrip(Sim.Snapshot(Owner,FString()),Baseline,Frames);Refresh(UI,Controller,Raw);
 const auto ReadyPlanner=Building(Object(Raw,TEXT("yard")),10);EXPECT(ReadyPlanner.IsValid());EXPECT(Number(ReadyPlanner,TEXT("level"))==1);
 EXPECT(UI.PlannerAvailable());EXPECT(String(UI.PlannerState(),TEXT("building"))==String(ReadyPlanner,TEXT("id")));
 UI.CarnageAttackQuote=MakeShared<FJsonObject>();UI.ChaosQuote=MakeShared<FJsonObject>();UI.PC->PlacementMode=TEXT("building");UI.ShowPlanner();EXPECT(!UI.CarnageAttackQuote);EXPECT(!UI.ChaosQuote);EXPECT(UI.Popup==TEXT("YardPlanner"));EXPECT(UI.PC->bWorldMapOpen);EXPECT(UI.PC->PlacementMode.IsEmpty());
 UI.OpenPlannerExpansion();EXPECT(UI.Popup==TEXT("Store"));EXPECT(UI.bPlannerStoreReturn);EXPECT(UI.SelectedProduct==TEXT("ENL"));EXPECT(UI.StoreCategory==0);
 UI.ReturnToPlannerFromStore();EXPECT(UI.Popup==TEXT("YardPlanner"));EXPECT(!UI.bPlannerStoreReturn);EXPECT(UI.PC->bWorldMapOpen);
 EXPECT(Array(UI.Home(),TEXT("buildings")).IsEmpty());
 EXPECT(Array(UI.PlannerCanvasYard(),TEXT("buildings")).Num()==Array(UI.Yard(),TEXT("buildings")).Num());
 EXPECT(Array(UI.PlannerCanvasYard(),TEXT("buildings")).Num()>0);EXPECT(UI.PlannerCanvasCanInteract());
 EXPECT(!String(Building(UI.Yard(),10),TEXT("plannerIconTexture")).IsEmpty());
 EXPECT(String(Building(UI.Yard(),10),TEXT("plannerClass"))==TEXT("special"));
 EXPECT(Number(Building(UI.Yard(),10),TEXT("plannerRange"))==0);
 // Original tower ranges come from the current level in local source data and
 // do not enlarge the recurring host payload with static Planner presentation.
 const auto Tower=Building(UI.Yard(),20);EXPECT(Tower.IsValid());EXPECT(Number(Tower,TEXT("plannerRange"))==160.); // Original level-one Cannon Tower source pixels.
 EXPECT(!Building(Object(Raw,TEXT("yard")),20)->HasField(TEXT("plannerRange")));
 EXPECT(!Object(Object(Raw,TEXT("home")),TEXT("planner"))->HasField(TEXT("presentation")));
 const FString ReadyRaw=WriteJson(Raw.ToSharedRef());
 auto Moving=Building(UI.Yard(),5);EXPECT(Moving.IsValid());const FString MovingId=String(Moving,TEXT("id"));
 const int32 OldX=static_cast<int32>(Number(Moving,TEXT("x"))),OldY=static_cast<int32>(Number(Moving,TEXT("y")));
 // Execute the actual leaf pickup, snap, collision, zoom and inverse-transform
 // methods. The small geometry adapter explicitly supplies layout coordinates;
 // these checks make no claim about native Slate layout or mouse capture.
 UI.PlannerCanvas=MakeShared<SBYMYardPlanner>();auto& Leaf=*UI.PlannerCanvas;
 Leaf.YardData.Value=UI.PlannerCanvasYard();Leaf.PlannerData.Value=UI.PlannerCanvasState();Leaf.CanInteract.Value=UI.PlannerCanvasCanInteract();
 Leaf.OnMove.Callback=[&](const FString& Id,int32 X,int32 Y,int32 ExpectedX,int32 ExpectedY){UI.DispatchPlannerMove(Id,X,Y,ExpectedX,ExpectedY);};
 EXPECT(FMath::Abs(Leaf.GetZoom()-.3f)<.00001);Leaf.ZoomIn();EXPECT(FMath::Abs(Leaf.GetZoom()-.75f)<.00001);Leaf.ZoomIn();EXPECT(FMath::Abs(Leaf.GetZoom()-1.2f)<.00001);Leaf.ZoomIn();EXPECT(Leaf.ZoomIndex==2);
 Leaf.ZoomOut();Leaf.ZoomOut();Leaf.ZoomOut();EXPECT(Leaf.ZoomIndex==0);EXPECT(!Leaf.bShowRanges);Leaf.ToggleRanges();EXPECT(Leaf.bShowRanges);Leaf.ToggleRanges();EXPECT(!Leaf.bShowRanges);
 for(int32 Zoom=0;Zoom<3;++Zoom)for(double DPI:{.75,1.,1.5,2.})for(const FVector2D Size:{FVector2D(565.,425.),FVector2D(420.,280.),FVector2D(800.,500.)}){
  Leaf.ZoomIndex=Zoom;Leaf.LastSize=Size;Leaf.Center=FVector2D(-10000.,10000.);Leaf.ClampCenter();
  const double MinX=Number(UI.Yard(),TEXT("minX")),MinY=Number(UI.Yard(),TEXT("minY")),Width=Number(UI.Yard(),TEXT("width")),Height=Number(UI.Yard(),TEXT("height"));
  const auto Half=Size/(40.*Leaf.GetZoom());
  if(Half.X*2.>=Width+4.)EXPECT(FMath::Abs(Leaf.Center.X-(MinX+Width*.5))<.000001);else{EXPECT(Leaf.Center.X>=MinX-2.+Half.X-.000001);EXPECT(Leaf.Center.X<=MinX+Width+2.-Half.X+.000001);}
  if(Half.Y*2.>=Height+4.)EXPECT(FMath::Abs(Leaf.Center.Y-(MinY+Height*.5))<.000001);else{EXPECT(Leaf.Center.Y>=MinY-2.+Half.Y-.000001);EXPECT(Leaf.Center.Y<=MinY+Height+2.-Half.Y+.000001);}
  const FGeometry Geometry{Size,FVector2D(83.,47.),DPI};const auto Target=Leaf.Center+FVector2D(3.25,-2.75);
  const auto Local=(Target-Leaf.Center)*(20.*Leaf.GetZoom())+Size*.5;
  const auto Inverse=Leaf.WorldFromPointer(Geometry,Geometry.Origin+Local*DPI);EXPECT(Inverse.Equals(Target,.000001));
 }
 Leaf.ZoomIndex=0;
 const FVector2D Pick(OldX+.5,OldY+.5);EXPECT(Leaf.BuildingAt(Pick)==MovingId);Leaf.ClickAt(Pick);EXPECT(Leaf.SelectedId==MovingId);
 Leaf.UpdatePreview(FVector2D(OldX+3.9,OldY+4.9));EXPECT(Leaf.PreviewPosition.X==OldX+3);EXPECT(Leaf.PreviewPosition.Y==OldY+4);
 Leaf.CancelSelection();EXPECT(Leaf.SelectedId.IsEmpty());EXPECT(UI.SentOperation.IsEmpty());
 Leaf.ClickAt(Pick);EXPECT(!Leaf.SelectedId.IsEmpty());UI.OpenPlannerExpansion();EXPECT(Leaf.SelectedId.IsEmpty());
 UI.ReturnToPlannerFromStore();Leaf.ClickAt(Pick);UI.ClosePopup();EXPECT(Leaf.SelectedId.IsEmpty());EXPECT(UI.Popup.IsEmpty());EXPECT(!UI.PC->bWorldMapOpen);EXPECT(!UI.bPlannerStoreReturn);UI.Popup=TEXT("ProtectionConfirm");UI.PC->PendingProtectionOperation=TEXT("invade");UI.ClosePopup();EXPECT(UI.PC->PendingProtectionOperation.IsEmpty());UI.ShowPlanner();
 const auto Block=Building(UI.Yard(),10);Leaf.ClickAt(Pick);Leaf.ClickAt(FVector2D(Number(Block,TEXT("x"))+.5,Number(Block,TEXT("y"))+.5));EXPECT(Leaf.SelectedId.IsEmpty());EXPECT(!Leaf.Status.IsEmpty());EXPECT(UI.SentOperation.IsEmpty());
 EXPECT(Number(Building(UI.Yard(),0,MovingId),TEXT("x"))==OldX);EXPECT(Number(Building(UI.Yard(),0,MovingId),TEXT("y"))==OldY);
 // Check the actual client preview against the actual host movement validator
 // at both borders, occupied footprints and multiple free cells. Restore each
 // accepted trial immediately through the same host command.
 int32 ComparedPlacements=0;
 for(int32 Candidate=0;Candidate<18;++Candidate){
  const int32 X=Candidate==0?static_cast<int32>(Number(UI.Yard(),TEXT("minX"))):Candidate==1?static_cast<int32>(Number(UI.Yard(),TEXT("maxX"))):Candidate==2?static_cast<int32>(Number(Block,TEXT("x"))):2+(Candidate*11)%static_cast<int32>(Number(UI.Yard(),TEXT("width")));
  const int32 Y=Candidate<2?OldY:Candidate==2?static_cast<int32>(Number(Block,TEXT("y"))):2+(Candidate*7)%static_cast<int32>(Number(UI.Yard(),TEXT("height")));
  Leaf.CancelSelection();Leaf.ClickAt(Pick);Leaf.UpdatePreview(FVector2D(X+.5,Y+.5));const bool ClientAccepts=Leaf.IsPreviewValid();
  const bool HostAccepts=Accepted(Sim.Execute(Owner,TEXT("plannerMove"),WriteJson(Move(MovingId,X,Y,OldX,OldY).ToSharedRef())));
  EXPECT(ClientAccepts==HostAccepts);++ComparedPlacements;
  if(HostAccepts)EXPECT(Accepted(Sim.Execute(Owner,TEXT("plannerMove"),WriteJson(Move(MovingId,OldX,OldY,X,Y).ToSharedRef()))));
 }
 Leaf.CancelSelection();Leaf.SetCommandResult(TEXT("Host rejected this position"));EXPECT(Leaf.SelectedId.IsEmpty());EXPECT(Leaf.Status==TEXT("Host rejected this position"));
 UI.PC->bSendAccepted=false;UI.PC->StatusMessage=TEXT("Local command pacing requires a moment");
 UI.SendPlannerMove(MovingId,OldX,OldY,OldX,OldY);EXPECT(UI.SentOperation.IsEmpty());EXPECT(Leaf.Status==UI.PC->StatusMessage);
 UI.PC->bAuthenticated=false;UI.SendPlannerMove(MovingId,OldX,OldY,OldX,OldY);EXPECT(UI.SentOperation.IsEmpty());EXPECT(Leaf.Status.Contains(TEXT("Reconnect")));
 UI.PC->bAuthenticated=true;UI.PC->bSendAccepted=true;
 UI.bIdle=false;UI.SendPlannerMove(MovingId,1,1,OldX,OldY);EXPECT(UI.SentOperation.IsEmpty());UI.bIdle=true;
 bool Moved=false;int32 NewX=0,NewY=0;FString AcceptedPayload;
 for(int32 Y=static_cast<int32>(Number(UI.Yard(),TEXT("minY")));Y<Number(UI.Yard(),TEXT("maxY"))&&!Moved;++Y)
  for(int32 X=static_cast<int32>(Number(UI.Yard(),TEXT("minX")));X<Number(UI.Yard(),TEXT("maxX"))&&!Moved;++X){
   if(X==OldX&&Y==OldY)continue;UI.ClearCommand();Leaf.ClickAt(Pick);Leaf.UpdatePreview(FVector2D(X+.5,Y+.5));
   if(!Leaf.IsPreviewValid()){Leaf.CancelSelection();continue;}Leaf.ClickAt(FVector2D(X+.5,Y+.5));
   EXPECT(UI.SentOperation==TEXT("plannerMove"));EXPECT(HostOperationAllowed(UI.SentOperation));
   const auto Payload=ReadJson(UI.SentPayload);EXPECT(String(Payload,TEXT("building"))==MovingId);
   EXPECT(Number(Payload,TEXT("expectedX"))==OldX);EXPECT(Number(Payload,TEXT("expectedY"))==OldY);
   if(Accepted(Sim.Execute(Owner,UI.SentOperation,UI.SentPayload))){Moved=true;NewX=X;NewY=Y;AcceptedPayload=UI.SentPayload;}
  }
 EXPECT(Moved);Raw=RoundTrip(Sim.Snapshot(Owner,FString()),Baseline,Frames);Refresh(UI,Controller,Raw);
 Moving=Building(UI.Yard(),0,MovingId);EXPECT(Number(Moving,TEXT("x"))==NewX);EXPECT(Number(Moving,TEXT("y"))==NewY);
 EXPECT(!Accepted(Sim.Execute(Owner,TEXT("plannerMove"),AcceptedPayload))); // Old pickup coordinates cannot replay.
 EXPECT(!Accepted(Sim.Execute(Owner,TEXT("plannerMove"),WriteJson(Move(MovingId,NewX+.25,NewY,NewX,NewY).ToSharedRef()))));
 EXPECT(!Accepted(Sim.Execute(Owner,TEXT("plannerMove"),WriteJson(Move(MovingId,-100000,NewY,NewX,NewY).ToSharedRef()))));
 EXPECT(!Accepted(Sim.Execute(Owner,TEXT("plannerMove"),WriteJson(Move(TEXT("foreign-building"),OldX,OldY,NewX,NewY).ToSharedRef()))));
 auto MissingExpected=Move(MovingId,OldX,OldY,NewX,NewY);MissingExpected->RemoveField(TEXT("expectedX"));EXPECT(!Accepted(Sim.Execute(Owner,TEXT("plannerMove"),WriteJson(MissingExpected.ToSharedRef()))));
 auto PlannerBlock=Building(UI.Yard(),10);EXPECT(!Accepted(Sim.Execute(Owner,TEXT("plannerMove"),WriteJson(Move(MovingId,Number(PlannerBlock,TEXT("x")),Number(PlannerBlock,TEXT("y")),NewX,NewY).ToSharedRef()))));
 EXPECT(!Accepted(Sim.Execute(Rival,TEXT("plannerMove"),WriteJson(Move(MovingId,OldX,OldY,NewX,NewY).ToSharedRef()))));
 auto AfterRejected=Building(Object(ReadJson(Sim.Snapshot(Owner,FString())),TEXT("yard")),0,MovingId);EXPECT(Number(AfterRejected,TEXT("x"))==NewX);EXPECT(Number(AfterRejected,TEXT("y"))==NewY);
 const double BeforeReloadNow=Number(Raw,TEXT("now"));FBYMSimulation Reloaded;EXPECT(Reloaded.Initialize(Sim.Serialize(),Error));
 // The fixture accelerated construction into the future. Continue its same
 // clock after reload rather than testing a different host-clock rollback.
 Reloaded.Tick(BeforeReloadNow,0.f);Raw=RoundTrip(Reloaded.Snapshot(Owner,FString()),Baseline,Frames);Refresh(UI,Controller,Raw);
 EXPECT(UI.PlannerAvailable());Moving=Building(UI.Yard(),0,MovingId);EXPECT(Number(Moving,TEXT("x"))==NewX);EXPECT(Number(Moving,TEXT("y"))==NewY);
 EXPECT(!SavedYard(Reloaded.Serialize(),Owner)->HasField(TEXT("planner"))); // Existing building positions are the persisted state.
 UI.ClearCommand();Refresh(UI,Controller,ReadJson(Reloaded.Snapshot(Owner,Rival)));EXPECT(!UI.PlannerAvailable());UI.SendPlannerMove(MovingId,OldX,OldY,NewX,NewY);EXPECT(UI.SentOperation.IsEmpty());
 Refresh(UI,Controller,Raw);UI.Snapshot->SetObjectField(TEXT("battle"),MakeShared<FJsonObject>());EXPECT(!UI.PlannerAvailable());UI.SendPlannerMove(MovingId,OldX,OldY,NewX,NewY);EXPECT(UI.SentOperation.IsEmpty());
 Refresh(UI,Controller,Raw);UI.ShowPlanner();Leaf.YardData.Value=UI.PlannerCanvasYard();Leaf.PlannerData.Value=UI.PlannerCanvasState();
 Leaf.ClickAt(FVector2D(NewX+.5,NewY+.5));EXPECT(!Leaf.SelectedId.IsEmpty());EXPECT(UI.PC->bWorldMapOpen);
 const FString BeforeAttackUI=WriteJson(Raw.ToSharedRef());UI.PC->PlacementMode=TEXT("stale-preview-mode");
 EXPECT(Accepted(Reloaded.Execute(Owner,TEXT("train"),TEXT("{\"type\":\"C1\",\"count\":1}"))));Reloaded.Tick(Number(Raw,TEXT("now"))+60.,0.f);
 FObject Invasion=MakeShared<FJsonObject>();Invasion->SetStringField(TEXT("target"),Rival);const FString InvasionReply=Reloaded.Execute(Owner,TEXT("invade"),WriteJson(Invasion.ToSharedRef()));
 if(!Accepted(InvasionReply))std::cerr<<"Invasion fixture reply: "<<*InvasionReply<<'\n';
 EXPECT(Accepted(InvasionReply));
 Raw=RoundTrip(Reloaded.Snapshot(Owner,FString()),Baseline,Frames);Refresh(UI,Controller,Raw);EXPECT(!UI.PlannerAvailable());
 UI.RefreshAttackTransition();EXPECT(UI.bWasAttacking);EXPECT(UI.Popup.IsEmpty());EXPECT(Leaf.SelectedId.IsEmpty());
 EXPECT(!UI.PC->bWorldMapOpen);EXPECT(UI.PC->PlacementMode.IsEmpty());EXPECT(!UI.bPlannerStoreReturn);EXPECT(UI.DeploymentRefreshes==1);
 UI.RefreshAttackTransition();EXPECT(UI.DeploymentRefreshes==1); // Stable combat snapshots do not retrigger navigation.
 // The same actual transition must also clear a Planner-originated store
 // return context when an invasion arrives while its store page is open.
 UI.bWasAttacking=false;Refresh(UI,Controller,ReadJson(BeforeAttackUI));UI.ShowPlanner();UI.OpenPlannerExpansion();
 EXPECT(UI.Popup==TEXT("Store"));EXPECT(UI.bPlannerStoreReturn);Refresh(UI,Controller,Raw);UI.RefreshAttackTransition();
 EXPECT(UI.Popup.IsEmpty());EXPECT(!UI.bPlannerStoreReturn);EXPECT(!UI.PC->bWorldMapOpen);
 EXPECT(!Accepted(Reloaded.Execute(Owner,TEXT("plannerMove"),WriteJson(Move(MovingId,OldX,OldY,NewX,NewY).ToSharedRef()))));
 // Exercise the actual local file loader and one-time error behavior. Missing
 // or hostile presentation cannot grant server access or alter source positions.
 for(int Index=2;Index<=3;++Index){ContentPath(FString(argv[Index]));ABYMPlayerController Missing;FPlannerMenus MissingUI;
  Refresh(MissingUI,Missing,ReadJson(ReadyRaw));EXPECT(!MissingUI.PlannerAvailable());EXPECT(!String(MissingUI.PlannerState(),TEXT("reason")).IsEmpty());
  EXPECT(Missing.StatusMessage==String(MissingUI.PlannerState(),TEXT("reason")));MissingUI.SendPlannerMove(MovingId,OldX,OldY,NewX,NewY);EXPECT(MissingUI.SentOperation.IsEmpty());
  Missing.StatusMessage=TEXT("Later command response");Missing.EnrichSnapshotLocally(ReadyRaw);EXPECT(Missing.StatusMessage==TEXT("Later command response"));
 }
 ContentPath(FString(argv[4]));ABYMPlayerController Altered;FPlannerMenus AlteredUI;Refresh(AlteredUI,Altered,ReadJson(ReadyRaw));
 EXPECT(AlteredUI.PlannerAvailable());EXPECT(String(AlteredUI.PlannerState(),TEXT("building"))==String(ReadyPlanner,TEXT("id")));
 const auto AlteredMove=Building(AlteredUI.Yard(),0,MovingId);EXPECT(Number(AlteredMove,TEXT("x"))==OldX);EXPECT(Number(AlteredMove,TEXT("y"))==OldY);
 EXPECT(Bool(AlteredMove,TEXT("canMove"))==Bool(Building(Object(ReadJson(ReadyRaw),TEXT("yard")),0,MovingId),TEXT("canMove")));
 ContentPath(OriginalContent);
 std::cout<<"Fresh host -> construction discovery -> actual build -> real controller enrichment -> actual HUD move -> host validator -> codec -> save/reload passed.\n";
 std::cout<<"Missing presentation, stale replay, busy UI, rival view, real battle, invalid coordinates and rejected overlaps covered.\n";
 std::cout<<"Actual Planner leaf pickup/placement and "<<ComparedPlacements<<" client-preview/host-validator comparisons; inverse pointer transforms across 3 zooms, 4 layout scales and 3 viewport sizes.\n";
 std::cout<<"PLANNER_DISCOVERY "<<Assertions<<' '<<TransportFrames<<" 0\n";return 0;
}
'''


def input_paths() -> set[Path]:
    paths = common_input_paths()
    paths.update({Path(__file__).resolve(), Path(__file__).with_name('check_mission_discovery.py')})
    paths.update((RUNTIME / 'Private').glob('SBYMYardPlanner.*'))
    return paths


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--cxx', default=os.environ.get('CXX', 'g++'))
    parser.add_argument('--record', action='store_true')
    args = parser.parse_args()
    paths = input_paths()
    def hashes(): return {str(p.relative_to(ROOT)): hashlib.sha256(p.read_bytes()).hexdigest() for p in sorted(paths)}
    before = hashes()
    helpers, ui_helpers, enrichment, construction = production_parts()
    # ShowPopup/ClosePopup own this real field and clear it when navigating.
    # Extract its production declaration instead of stubbing quote cleanup.
    chaos_field = re.search(r'^\s*TSharedPtr<FJsonObject>\s+ChaosQuote\s*;', HUD.read_text(), re.M)
    if not chaos_field:
        raise RuntimeError('Chaos quote declaration changed; inspect real popup cleanup dependencies')
    carnage_field = re.search(r'^\s*TSharedPtr<FJsonObject>\s+CarnageAttackQuote\s*;', HUD.read_text(), re.M)
    if not carnage_field:
        raise RuntimeError('Event quote declaration changed; inspect popup cleanup dependencies')
    classes = CLASSES.replace('__LOCAL_FIELDS__', controller_fields()).replace('__HUD_METHODS__', hud_methods()).replace('__CONSTRUCTION__', construction).replace('__CHAOS_QUOTE_FIELD__', chaos_field.group(0)+carnage_field.group(0))
    source = PRELUDE + '#include "BYMNetworkSnapshot.h"\n#include <fstream>\n' + helpers + '\nnamespace BYMUI {\n' + ui_helpers + '}\n' + planner_methods() + classes + enrichment + '\n' + command_allowlist() + TESTS
    fields = re.findall(r'^\s*((?:FString|int32|float|bool)\s+\w+\s*=\s*[^;]+;)', (RUNTIME / 'Public/BYMSettings.h').read_text(), re.M)
    with tempfile.TemporaryDirectory(prefix='bym-planner-discovery-') as directory:
        build = Path(directory)
        (build / 'BYMSettings.h').write_text('#pragma once\n#include "CoreMinimal.h"\nstruct UBYMSettings {\n' + '\n'.join(fields) + '\n};\ntemplate<class T>T* GetMutableDefault(){static T Value;return &Value;}\ntemplate<class T>const T* GetDefault(){return GetMutableDefault<T>();}\n')
        (build / 'main.cpp').write_text(source)
        content = ROOT / 'Plugins/BackyardMMO/Content'
        controls = [build / 'missing-rules', build / 'missing-art', build / 'hostile-presentation']
        for control in controls:
            (control / 'Data').mkdir(parents=True)
            for filename in ('catalog.json', 'missions-rules.json', 'mission-art.json', 'planner-rules.json', 'planner-art.json', 'store-rules.json', 'lab-rules.json', 'lab-art.json', 'catapult-rules.json', 'catapult-art.json', 'traps-rules.json', 'traps-art.json', 'railgun-rules.json', 'railgun-art.json', 'champions-rules.json', 'champions-art.json', 'chaos-rules.json', 'chaos-art.json', 'inferno-rules.json', 'inferno-art.json'):
                shutil.copy2(content / 'Data' / filename, control / 'Data' / filename)
        (controls[0] / 'Data/planner-rules.json').unlink()
        (controls[1] / 'Data/planner-art.json').unlink()
        for filename in ('planner-rules.json', 'planner-art.json'):
            altered = json.loads((controls[2] / 'Data' / filename).read_text())
            altered.update(available=False, reason='Forged local access', building='foreign-building', x=9999, y=9999, canMove=False)
            altered.setdefault('ui', {}).update(available=False, reason='Forged local access', building='foreign-building', x=9999, y=9999, canMove=False)
            (controls[2] / 'Data' / filename).write_text(json.dumps(altered))
        compiler = subprocess.run([args.cxx, '--version'], text=True, capture_output=True, check=True).stdout.splitlines()[0]
        command = [args.cxx, '-std=c++17', '-O1', '-Wall', '-Wextra', '-Wshadow', '-Werror', '-Wno-unused-parameter', '-Wno-misleading-indentation']
        if 'clang' not in compiler.lower(): command += ['-Wno-dangling-reference', '-Wno-error=range-loop-construct']
        command += ['-I' + str(build), '-I' + str(ADAPTERS), '-I' + str(RUNTIME / 'Public'), str(build / 'main.cpp')]
        command += [str(RUNTIME / 'Private' / name) for name in PRODUCTION] + ['-lz', '-o', str(build / 'discovery')]
        print('Compiling actual Planner simulation, codec, controller enrichment and HUD command bodies with explicit substitutes...', flush=True)
        compiled = subprocess.run(command)
        if compiled.returncode: return compiled.returncode
        frames = build / 'frames.jsonl'
        env = os.environ.copy(); env['BYM_OFFLINE_CONTENT'] = str(content)
        executed = subprocess.run([str(build / 'discovery'), str(frames), *map(str, controls)], env=env, text=True, capture_output=True)
        print(executed.stdout, end=''); print(executed.stderr, end='')
        result = executed.returncode
        compared = 0
        for line in frames.read_text().splitlines():
            frame = json.loads(line)
            if json.loads(frame['before']) != json.loads(frame['after']):
                raise RuntimeError('Planner state changed through the actual transport codec')
            compared += 1
        summary = re.search(r'PLANNER_DISCOVERY (\d+) (\d+) (\d+)', executed.stdout)
        if not summary or int(summary[2]) != compared: result = result or 1
        after = hashes()
        changed = [name for name, digest in before.items() if after.get(name) != digest]
        if changed:
            print('Validation dependencies changed during the run: ' + ', '.join(changed))
            result = result or 3
        report = {
            'result': 'PASS' if result == 0 else 'FAIL', 'compiler': compiler,
            'assertions': int(summary[1]) if summary else 0, 'real_snapshots_independently_compared': compared,
            'scope': 'Actual production simulation/codec, verbatim controller enrichment/command allowlist, HUD Planner availability/move and leaf pickup/placement/geometry methods with explicit Unreal adapters, layout coordinates and RPC sink. Includes real construction completion, missing-file controls, client-preview/host-validator comparisons and host save/reload. Not Unreal UHT/UBT, Slate rendering or Windows packaging.',
            'output': executed.stdout + executed.stderr, 'inputs_changed_during_run': changed, 'sha256': before,
        }
        if args.record: Path(__file__).with_name('planner-discovery-results.json').write_text(json.dumps(report, indent=2) + '\n')
        print(json.dumps({key: value for key, value in report.items() if key not in {'sha256', 'output'}}, indent=2))
        return result


if __name__ == '__main__': raise SystemExit(main())
