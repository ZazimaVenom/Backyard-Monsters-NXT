#!/usr/bin/env python3
"""Execute production admin controller and modal camera methods with explicit substitutes.

Role, backend response/save outcome, transport, world geometry and input are substituted.
This does not execute Unreal networking, account save I/O, Slate, UHT/UBT or Windows builds.
"""
from __future__ import annotations
import argparse
import hashlib
import json
import re
import subprocess
import tempfile
from pathlib import Path

ROOT=Path(__file__).resolve().parents[2]
RUNTIME=ROOT/'Plugins/BackyardMMO/Source/BackyardMMO'
ADAPTERS=Path(__file__).resolve().parent/'Adapters'
CONTROLLER=RUNTIME/'Private/BYMPlayerController.cpp'
HEADER=RUNTIME/'Public/BYMPlayerController.h'
CAMERA=RUNTIME/'Private/BYMCameraPawn.cpp'


def member(source: str,signature: str)->str:
    start=source.index(signature);opening=source.index('{',start);depth=1;cursor=opening+1
    while depth:
        depth+=(source[cursor]=='{')-(source[cursor]=='}');cursor+=1
    return source[start:cursor]+'\n'


COMMON=r'''
#include "CoreMinimal.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonSerializer.h"
#include "Math/IntRect.h"
static int Assertions=0;
#define EXPECT(C) do{++Assertions;if(!(C)){std::cerr<<"assertion "<<Assertions<<" line "<<__LINE__<<": "<<#C<<'\n';return 1;}}while(false)
'''

CONTROLLER_ADAPTER=r'''
class ABYMPlayerController;
struct UBYMServerSubsystem {
 bool Allowed=true;mutable int GateCalls=0;int SnapshotCalls=0,CommandCalls=0;
 const ABYMPlayerController* LastCaller=nullptr;FString LastCommand,Reply=TEXT("{\"ok\":true,\"message\":\"done\"}");
 bool CanUseHostAdmin(const ABYMPlayerController*)const{++GateCalls;return Allowed;}
 FString GetHostAdminSnapshot(const ABYMPlayerController* PC){++SnapshotCalls;LastCaller=PC;return TEXT("{\"ok\":true,\"online\":3,\"maxPlayers\":100}");}
 FString ExecuteHostAdmin(const ABYMPlayerController* PC,const FString& Command){++CommandCalls;LastCaller=PC;LastCommand=Command;return Reply;}
};
struct UGameInstance { UBYMServerSubsystem* Server=nullptr;template<class T>T*GetSubsystem()const{return static_cast<T*>(Server);} };
struct ABYMPlayerController {
 FString PendingProtectionOperation;
 bool Authority=true,Local=true,LocalPlayer=true,Menu=false,bHostAdminOpen=false,bChampionNameOpen=false,bAuthenticated=true,bAuthenticationInFlight=true;
 FString AuthenticatedId=TEXT("local-host"),ConnectionKey=TEXT("current-session"),StatusMessage;
 FString PlacementMode,SelectedBuilding,SelectedMonsterType=TEXT("C1"),LastSnapshot;
 TSharedPtr<FJsonObject> GetSnapshotObject() const { return ReadJson(LastSnapshot); }
 FString SelectedCatapultBattle,SelectedCatapultItem,SelectedCatapultArm;
 double SelectedCatapultPrice=0;
 int32 SelectedBuildingType=118,SelectedMonsterCount=1;
 bool TrapReady=true,CatapultTargetable=true;int Sends=0;FString SentOperation,SentPayload;
 UGameInstance* GI=nullptr;int Leaves=0,Revokes=0,Resets=0,AuthReplies=0,Kicks=0;bool AuthReply=true;FString ReplyReason,KickReason;
 std::vector<FString> Events;
 bool HasAuthority()const{return Authority;}bool IsLocalController()const{return Local;}
 const void*GetLocalPlayer()const{return LocalPlayer?this:nullptr;}bool IsMenuWorld()const{return Menu;}
 UGameInstance*GetGameInstance()const{return GI;}
 void LeaveServer(){++Leaves;Events.push_back(TEXT("leave"));}
 void ReleaseServerSession(){++Revokes;AuthenticatedId.Empty();ConnectionKey.Empty();Events.push_back(TEXT("revoke"));}
 void ResetNetworkState(){++Resets;Events.push_back(TEXT("reset"));}
 void ClientAuthentication(bool Ok,const FString& Why){++AuthReplies;AuthReply=Ok;ReplyReason=Why;Events.push_back(TEXT("notify"));}
 void DisconnectAbusiveClient(const FString& Why){++Kicks;KickReason=Why;Events.push_back(TEXT("kick"));}
 void ReconcileChampionDeploymentSelection(){}
 bool IsChampionDeploymentSelected()const{return false;}
 bool IsChaosDeploymentSelected()const{return false;}
 bool RefreshTrapPlacement(){return TrapReady;}
 bool SendCommand(const FString& Operation,const FString& Payload){++Sends;SentOperation=Operation;SentPayload=Payload;return true;}
 bool CanTargetCatapult(const FVector2D&)const{return CatapultTargetable;}
 bool IsCatapultTargeting()const{return true;}
 FString CatapultTargetStatus()const{return TEXT("target status");}
 bool CanUseHostAdmin()const;FString GetHostAdminSnapshot();FString ExecuteHostAdminCommand(const FString&);
 void AdminDisconnect(const FString&);
 void HandleBoardClick(int32,int32,const FString& = TEXT(""));
 void HandleCatapultTargetClick(const FVector2D&);
};
'''

CONTROLLER_TESTS=r'''
static bool Ok(const FString& Json){auto V=ReadJson(Json);bool B=false;return V&&V->TryGetBoolField(TEXT("ok"),B)&&B;}
int main(){
 UBYMServerSubsystem Backend;UGameInstance GI;GI.Server=&Backend;ABYMPlayerController Host;Host.GI=&GI;
 EXPECT(Host.CanUseHostAdmin());EXPECT(Ok(Host.GetHostAdminSnapshot()));EXPECT(Backend.LastCaller==&Host);EXPECT(Backend.SnapshotCalls==1);
 const auto Snapshot=ReadJson(Host.GetHostAdminSnapshot());double Online=0,Cap=0;EXPECT(Snapshot->TryGetNumberField(TEXT("online"),Online)&&Online==3);EXPECT(Snapshot->TryGetNumberField(TEXT("maxPlayers"),Cap)&&Cap==100);
 // Every denied role must be rejected before either admin data or commands are requested.
 for(int Variant=0;Variant<8;++Variant){
  ABYMPlayerController P;P.GI=&GI;
  if(Variant==0){P.Local=false;P.LocalPlayer=false;} // Remote controller's authoritative server instance.
  if(Variant==1)P.Authority=false;                  // Ordinary local client.
  if(Variant==2)P.LocalPlayer=false;                // Dedicated/non-player local controller.
  if(Variant==3)P.Menu=true;
  if(Variant==4)P.GI=nullptr;
  if(Variant==5)P.AuthenticatedId.Empty();
  if(Variant==6)GI.Server=nullptr;
  if(Variant==7)Backend.Allowed=false;              // Backend rejects stale/mismatched session.
  const int Queries=Backend.SnapshotCalls,Commands=Backend.CommandCalls;
  EXPECT(!P.CanUseHostAdmin());EXPECT(!Ok(P.GetHostAdminSnapshot()));EXPECT(!Ok(P.ExecuteHostAdminCommand(TEXT("ban victim reason"))));
  EXPECT(Backend.SnapshotCalls==Queries);EXPECT(Backend.CommandCalls==Commands);EXPECT(P.Leaves==0);
  GI.Server=&Backend;Backend.Allowed=true;
 }
 EXPECT(Ok(Host.ExecuteHostAdminCommand(TEXT("players"))));EXPECT(Backend.LastCaller==&Host);EXPECT(Backend.LastCommand==TEXT("players"));
 const int Commands=Backend.CommandCalls;
 EXPECT(!Ok(Host.ExecuteHostAdminCommand(FString(513,'x'))));EXPECT(Backend.CommandCalls==Commands);
 EXPECT(Ok(Host.ExecuteHostAdminCommand(FString(512,'x'))));EXPECT(Backend.CommandCalls==Commands+1);EXPECT(Backend.LastCommand.Len()==512);
 // Backend outcome is explicit: failed durable save/action or malformed response never stops the host.
 for(const FString& Reply:{FString(TEXT("{\"ok\":false,\"error\":\"disk full\",\"action\":\"shutdown\"}")),FString(TEXT("{\"action\":\"shutdown\"}")),FString(TEXT("{\"ok\":true,\"action\":\"other\"}")),FString(TEXT("invalid")),FString(TEXT("{\"ok\":true}"))}){
  Backend.Reply=Reply;Host.bHostAdminOpen=true;Host.ExecuteHostAdminCommand(TEXT("shutdown confirm"));EXPECT(Host.Leaves==0);EXPECT(Host.bHostAdminOpen);
 }
 Backend.Reply=TEXT("{\"ok\":true,\"action\":\"shutdown\",\"message\":\"saved\"}");
 EXPECT(Ok(Host.ExecuteHostAdminCommand(TEXT("shutdown confirm"))));EXPECT(Host.Leaves==1);EXPECT(!Host.bHostAdminOpen);
 // Moderation cannot evict the actual host or run on a client. Remote ownership is revoked before transport teardown.
 for(int Variant=0;Variant<3;++Variant){ABYMPlayerController P;P.Authority=Variant!=1;P.Local=Variant!=2;P.AdminDisconnect(TEXT("test"));if(Variant!=2){EXPECT(P.Events.empty());EXPECT(P.bAuthenticated);EXPECT(P.bAuthenticationInFlight);}else{
  EXPECT(P.Events.size()==4);EXPECT(P.Events[0]==TEXT("revoke"));EXPECT(P.Events[1]==TEXT("reset"));EXPECT(P.Events[2]==TEXT("notify"));EXPECT(P.Events[3]==TEXT("kick"));
  EXPECT(P.AuthenticatedId.IsEmpty());EXPECT(P.ConnectionKey.IsEmpty());EXPECT(!P.bAuthenticated);EXPECT(!P.bAuthenticationInFlight);EXPECT(!P.AuthReply);EXPECT(P.KickReason==TEXT("test"));}}
 ABYMPlayerController Remote;Remote.Local=false;Remote.AdminDisconnect(FString(900,'r'));EXPECT(Remote.ReplyReason.Len()==300);EXPECT(Remote.KickReason.Len()==300);
 // Direct grid/target dispatch must be suppressed even if a game input bypasses Slate hit testing.
 ABYMPlayerController Gameplay;Gameplay.bHostAdminOpen=true;
 for(const FString& Mode:{FString(TEXT("build")),FString(TEXT("decorate")),FString(TEXT("deploy")),FString(TEXT("move")),FString(TEXT(""))}){
  Gameplay.PlacementMode=Mode;Gameplay.SelectedBuilding=TEXT("original");Gameplay.HandleBoardClick(4,5,TEXT("clicked"));EXPECT(Gameplay.Sends==0);EXPECT(Gameplay.SelectedBuilding==TEXT("original"));
 }
 Gameplay.HandleCatapultTargetClick({4.5,5.25});EXPECT(Gameplay.Sends==0);
 Gameplay.bHostAdminOpen=false;Gameplay.PlacementMode=TEXT("build");Gameplay.HandleBoardClick(4,5);EXPECT(Gameplay.Sends==1);EXPECT(Gameplay.SentOperation==TEXT("build"));
 Gameplay.HandleCatapultTargetClick({4.5,5.25});EXPECT(Gameplay.Sends==2);EXPECT(Gameplay.SentOperation==TEXT("catapultFire"));
 std::cout<<Assertions<<" admin controller assertions passed\n";return 0;
}
'''

CAMERA_ADAPTER=r'''
struct FVector{
 double X=0,Y=0,Z=0;FVector()=default;FVector(double x,double y,double z):X(x),Y(y),Z(z){}
 static const FVector ZeroVector;
 FVector operator*(double V)const{return {X*V,Y*V,Z*V};}
 bool IsNearlyZero()const{return std::abs(X)+std::abs(Y)+std::abs(Z)<1.e-6;}
 FVector GetSafeNormal()const{const double L=std::sqrt(X*X+Y*Y+Z*Z);return L>0?FVector(X/L,Y/L,Z/L):FVector();}
};inline const FVector FVector::ZeroVector={0,0,0};
struct UBYMSettings{int32 YardCells=50;float CellSize=100,CameraWidth=6200;};
template<class T>const T*GetDefault(){static T V;return &V;}
struct ABYMBoard{
 int Clears=0,Hovers=0,Targets=0,ChaosTargets=0;int32 GetGridCells()const{return 50;}float GetCellSize()const{return 100;}
 FIntRect GetYardBounds()const{return {0,0,50,50};}
 FVector GridToWorld(const FVector2D&P)const{return {P.X*100,P.Y*100,0};}
 FVector2D WorldToGrid(const FVector&P)const{return {P.X/100,P.Y/100};}
 bool GetWorkerFocusPosition(const FString&,FVector&V)const{V={200,300,0};return true;}
 FString GetBuildingAtWorld(const FVector&)const{return TEXT("picked");}
 FString GetBuildingAtCell(int32,int32)const{return TEXT("picked");}
 void ClearHover(){++Clears;}int32 GetFootprint(int32)const{return 4;}int32 GetExistingFootprint(const FString&)const{return 4;}
 bool CanPlacePreview(int32,int32,int32,const FString&)const{return true;}bool CanDeployPreview(int32,int32,int32)const{return true;}
 void SetCatapultTargetPreview(const FVector2D&,float,bool){++Targets;}
 void SetChaosTargetPreview(const FVector2D&,double,bool){++ChaosTargets;}
 void SetHoveredCell(int32,int32,int32,bool,int32,const FString&,bool){++Hovers;}
};
struct EKeys{enum Type{A,D,W,S,Left,Right,Up,Down};};
struct APlayerController{
 virtual ~APlayerController()=default;bool GetMousePosition(float&X,float&Y)const{X=200;Y=250;return true;}
 void GetViewportSize(int32&W,int32&H)const{W=1000;H=700;}
};
struct ABYMPlayerController:APlayerController{
 bool Local=true,bAuthenticated=true,bWorldMapOpen=false,bHostAdminOpen=false,bChampionNameOpen=false,bPointerOverGameUI=false,Target=false,ChaosTarget=false,KeyDown=true;
 FString PlacementMode=TEXT("build"),SelectedBuilding;int32 SelectedBuildingType=118,SelectedMonsterCount=1;
 int Cancelled=0,Clicks=0,TargetClicks=0,ChaosClicks=0;bool IsLocalController()const{return Local;}
 bool IsInputKeyDown(EKeys::Type Key)const{return KeyDown&&(Key==EKeys::D||Key==EKeys::W);}
 bool IsChampionDeploymentSelected()const{return false;}
 bool IsChaosDeploymentSelected()const{return ChaosTarget;}double ChaosTargetRadius()const{return 10;}
 bool CanTargetChaos(const FVector2D&)const{return true;}void HandleChaosTargetClick(const FVector2D&){++ChaosClicks;}
 bool IsCatapultTargeting()const{return Target;}double CatapultTargetRadius()const{return 10;}
 bool CanTargetCatapult(const FVector2D&)const{return true;}
 void CancelPlacement(){++Cancelled;PlacementMode.Empty();}
 void HandleBoardClick(int32,int32,const FString&){++Clicks;}
 void HandleCatapultTargetClick(const FVector2D&){++TargetClicks;}
};
template<class T,class U>T*Cast(U*V){return dynamic_cast<T*>(V);}
template<class T>struct TActorIterator{explicit TActorIterator(void*){}explicit operator bool()const{return false;}void operator++(){}TSharedPtr<T>operator*()const{return nullptr;}};
static bool PointerOnBoardPlane(const APlayerController*,const ABYMBoard*,FVector&Hit){Hit={400,500,0};return true;}
struct CameraComponent{float OrthoWidth=6200;};
struct Super{static void Tick(float){}};
struct ABYMCameraPawn{
 ABYMPlayerController*OwnerController=nullptr;TSharedPtr<ABYMBoard>Board=MakeShared<ABYMBoard>();TSharedPtr<CameraComponent>Camera=MakeShared<CameraComponent>();
 bool bDragging=false;int32 KnownCells=50;float KnownCellUnits=100;FVector2D LastPointer;
 int Clamps=0,Moves=0,Sets=0;FVector MockLocation;
 APlayerController*GetController()const{return OwnerController;}void*GetWorld()const{return nullptr;}
 void ClampCamera(){++Clamps;}void SetActorLocation(const FVector&V){MockLocation=V;++Sets;}
 void AddActorWorldOffset(const FVector&V){MockLocation.X+=V.X;MockLocation.Y+=V.Y;MockLocation.Z+=V.Z;++Moves;}
 void ResetCamera();void ZoomIn();void ZoomOut();bool FocusOnWorker(const FString&);void BeginDrag();void EndDrag();void CancelTool();
 bool PointerToCell(int32&,int32&)const;void ClickBoard();void Tick(float);
};
'''

CAMERA_TESTS=r'''
int main(){
 ABYMPlayerController P;ABYMCameraPawn Camera;Camera.OwnerController=&P;P.bHostAdminOpen=true;
 const float Width=Camera.Camera->OrthoWidth;int32 X=-1,Y=-1;
 Camera.ZoomIn();Camera.ZoomOut();EXPECT(Camera.Camera->OrthoWidth==Width);
 Camera.ResetCamera();EXPECT(Camera.Sets==0);EXPECT(Camera.Clamps==1);
 EXPECT(!Camera.FocusOnWorker(TEXT("worker")));EXPECT(Camera.Sets==0);
 Camera.BeginDrag();EXPECT(!Camera.bDragging);Camera.CancelTool();EXPECT(P.Cancelled==0);EXPECT(P.PlacementMode==TEXT("build"));
 EXPECT(!Camera.PointerToCell(X,Y));EXPECT(X==-1&&Y==-1);
 Camera.ClickBoard();EXPECT(P.Clicks==0);P.Target=true;Camera.ClickBoard();EXPECT(P.TargetClicks==0);
 Camera.bDragging=true;Camera.Tick(.1f);EXPECT(!Camera.bDragging);EXPECT(Camera.Moves==0);EXPECT(Camera.Board->Clears==1);EXPECT(Camera.Board->Hovers==0);EXPECT(Camera.Board->Targets==0);EXPECT(Camera.Clamps==2);
 // Closing the modal restores every original interaction; this is not a global input disable.
 P.bHostAdminOpen=false;P.Target=false;Camera.ZoomIn();EXPECT(Camera.Camera->OrthoWidth<Width);Camera.ZoomOut();EXPECT(FMath::Abs(Camera.Camera->OrthoWidth-Width)<.01f);
 Camera.BeginDrag();EXPECT(Camera.bDragging);Camera.EndDrag();EXPECT(!Camera.bDragging);
 EXPECT(Camera.FocusOnWorker(TEXT("worker")));EXPECT(Camera.Sets==1);
 Camera.ResetCamera();EXPECT(Camera.Sets==2);EXPECT(Camera.PointerToCell(X,Y));EXPECT(X==4&&Y==5);
 Camera.ClickBoard();EXPECT(P.Clicks==1);P.Target=true;Camera.ClickBoard();EXPECT(P.TargetClicks==1);
 Camera.Tick(.1f);EXPECT(Camera.Moves==1);EXPECT(Camera.Board->Targets==1);
 P.Target=false;Camera.Tick(.1f);EXPECT(Camera.Moves==2);EXPECT(Camera.Board->Hovers==1);
 Camera.CancelTool();EXPECT(P.Cancelled==1);EXPECT(P.PlacementMode.IsEmpty());
 // Retain Map Room modal behavior and deny nonlocal/no-auth camera activity.
 P.bWorldMapOpen=true;Camera.bDragging=true;Camera.Tick(.1f);EXPECT(!Camera.bDragging);EXPECT(Camera.Moves==2);EXPECT(Camera.Board->Clears==2);
 const float Before=Camera.Camera->OrthoWidth;Camera.ZoomIn();EXPECT(Camera.Camera->OrthoWidth==Before);
 P.bWorldMapOpen=false;P.Local=false;Camera.Tick(.1f);EXPECT(Camera.Moves==2);P.Local=true;P.bAuthenticated=false;Camera.Tick(.1f);EXPECT(Camera.Moves==2);
 P.bAuthenticated=true;P.ChaosTarget=true;P.bPointerOverGameUI=true;Camera.ClickBoard();EXPECT(P.ChaosClicks==0);Camera.Tick(.1f);EXPECT(Camera.Board->ChaosTargets==0);
 P.bPointerOverGameUI=false;Camera.ClickBoard();EXPECT(P.ChaosClicks==1);Camera.Tick(.1f);EXPECT(Camera.Board->ChaosTargets==1);
 P.bHostAdminOpen=true;Camera.ClickBoard();Camera.Tick(.1f);EXPECT(P.ChaosClicks==1);EXPECT(Camera.Board->ChaosTargets==1);
 std::cout<<Assertions<<" modal camera assertions passed\n";return 0;
}
'''


def source_contracts(controller: str,header: str,camera: str)->int:
    failures=[]
    for name in ('CanUseHostAdmin','GetHostAdminSnapshot','ExecuteHostAdminCommand','AdminDisconnect'):
        if re.search(r'UFUNCTION\([^)]*\)\s*(?:bool|void|FString)\s+'+name+r'\(',header):failures.append(name+' exposed as UFUNCTION/RPC')
    auth=member(controller,'void ABYMPlayerController::ServerAuthenticate_Implementation(')
    if '}, HasAuthority() && IsLocalController() && GetLocalPlayer() != nullptr);' not in auth:failures.append('auth host status is not derived locally')
    for sig in ('void ABYMPlayerController::EndPlay(', 'void ABYMPlayerController::LeaveServer()'):
        if 'bHostAdminOpen = false;' not in member(controller,sig):failures.append('modal not cleared on teardown')
    if 'ServerAdmin' in member(controller,'void ABYMPlayerController::ServerCommand_Implementation('):failures.append('admin dispatcher appears in generic RPC')
    if not re.search(r'bool bHostAdminOpen = false;',header):failures.append('missing local modal flag')
    if failures:raise RuntimeError('; '.join(failures))
    return 9


def run(cxx: str)->dict:
    paths={Path(__file__).resolve(),CONTROLLER,HEADER,CAMERA,RUNTIME/'Public/BYMCameraPawn.h'}
    paths.update(ADAPTERS.rglob('*.h'))
    def hashes():return {p.relative_to(ROOT).as_posix():hashlib.sha256(p.read_bytes()).hexdigest() for p in sorted(paths)}
    before=hashes();source=CONTROLLER.read_text();camera=CAMERA.read_text();contracts=source_contracts(source,HEADER.read_text(),camera)
    helper=''.join(member(source,sig) for sig in ('    TSharedPtr<FJsonObject> ReadJson(', '    FString WriteJson(', '    FString StringField(', '    TSharedPtr<FJsonObject> ObjectField(', '    bool CatapultFlag('))
    methods=''.join(member(source,sig) for sig in ('bool ABYMPlayerController::CanUseHostAdmin() const','FString ABYMPlayerController::GetHostAdminSnapshot()','FString ABYMPlayerController::ExecuteHostAdminCommand(', 'void ABYMPlayerController::AdminDisconnect(', 'void ABYMPlayerController::HandleBoardClick(', 'void ABYMPlayerController::HandleCatapultTargetClick('))
    cammethods=''.join(member(camera,sig) for sig in ('void ABYMCameraPawn::ResetCamera()', 'void ABYMCameraPawn::ZoomIn()', 'void ABYMCameraPawn::ZoomOut()', 'bool ABYMCameraPawn::FocusOnWorker(', 'void ABYMCameraPawn::BeginDrag()', 'void ABYMCameraPawn::EndDrag()', 'void ABYMCameraPawn::CancelTool()', 'bool ABYMCameraPawn::PointerToCell(', 'void ABYMCameraPawn::ClickBoard()', 'void ABYMCameraPawn::Tick('))
    good=COMMON+helper+CONTROLLER_ADAPTER+methods+CONTROLLER_TESTS
    camgood=COMMON+CAMERA_ADAPTER+cammethods+CAMERA_TESTS
    variants=[('controller',good,False),('camera',camgood,False)]
    mutations=[
        ('local-role',methods.replace('!IsLocalController() || !GetLocalPlayer() || ','')),
        ('authority',methods.replace('!HasAuthority() || !IsLocalController()','!IsLocalController()',1)),
        ('backend-gate',methods.replace('return Server && Server->CanUseHostAdmin(this);','return Server != nullptr;')),
        ('shutdown-success',methods.replace('Response->TryGetBoolField(TEXT("ok"), bOk) && bOk','Response->TryGetBoolField(TEXT("ok"), bOk)')),
        ('moderation-local',methods.replace('if (!HasAuthority() || IsLocalController()) { return; }','if (!HasAuthority()) { return; }')),
        ('board-modal',methods.replace(' || bHostAdminOpen','')),
        ('target-modal',methods.replace('if (bHostAdminOpen || bChampionNameOpen', 'if (false || bChampionNameOpen')),
    ]
    for name,mutated in mutations:
        if mutated==methods:raise RuntimeError('Negative mutation not applied: '+name)
        variants.append((name,COMMON+helper+CONTROLLER_ADAPTER+mutated+CONTROLLER_TESTS,True))
    camnegative=cammethods.replace('PC->bHostAdminOpen','false')
    if camnegative==cammethods:raise RuntimeError('Camera negative mutation not applied')
    variants.append(('camera-modal',COMMON+CAMERA_ADAPTER+camnegative+CAMERA_TESTS,True))
    output=[];negatives=[];counts=[]
    with tempfile.TemporaryDirectory(prefix='bym-admin-controller-') as directory:
        folder=Path(directory)
        for name,code,negative in variants:
            cpp=folder/(name+'.cpp');exe=folder/name;cpp.write_text(code)
            built=subprocess.run([cxx,'-std=c++17','-O1','-Wall','-Wextra','-Wshadow','-Werror','-Wno-unused-parameter','-I'+str(ADAPTERS),str(cpp),'-o',str(exe)],capture_output=True,text=True)
            if built.returncode:raise RuntimeError(name+' failed to compile:\n'+built.stderr)
            tested=subprocess.run([str(exe)],capture_output=True,text=True)
            if negative:
                if tested.returncode==0:raise RuntimeError('Negative control escaped: '+name)
                negatives.append(name)
            else:
                if tested.returncode:raise RuntimeError(name+' failed:\n'+tested.stdout+tested.stderr)
                counts.append(int(re.search(r'^(\d+) ',tested.stdout)[1]));output.append(tested.stdout.strip())
    after=hashes();changed=[p for p,v in before.items() if after.get(p)!=v]
    if changed:raise RuntimeError('Inputs changed during admin controller validation: '+', '.join(changed))
    return {'result':'PASS','assertions':sum(counts),'controller_assertions':counts[0],'camera_assertions':counts[1], 'source_contract_checks':contracts,'required_behavior_negative_controls':len(negatives),'negative_controls':negatives,'scope':__doc__.strip(),'output':'\n'.join(output),'inputs_changed_during_run':changed,'sha256':before}


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--cxx',default='g++');p.add_argument('--record',action='store_true');a=p.parse_args()
    result=run(a.cxx)
    if a.record:Path(__file__).with_name('admin-controller-results.json').write_text(json.dumps(result,indent=2)+'\n')
    print(json.dumps(result,indent=2))
