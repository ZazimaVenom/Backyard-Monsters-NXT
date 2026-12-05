#!/usr/bin/env python3
"""Execute current champion controller selection/dispatch and modal camera C++.

Uses explicit substitutes for network, engine input/geometry and Catapult cancellation.
Does not execute Unreal, Slate hit-testing, UHT/UBT or live multiplayer.
"""
from __future__ import annotations
import argparse, hashlib, json, re, subprocess, tempfile
from pathlib import Path
import check_admin_controller as admin
ROOT,RUNTIME,ADAPTERS=admin.ROOT,admin.RUNTIME,admin.ADAPTERS
CONTROLLER,HEADER,CAMERA=admin.CONTROLLER,admin.HEADER,admin.CAMERA
member=admin.member

ADAPTER=r'''
struct ABYMBoard {int Clears=0;void ClearHover(){++Clears;}};
struct ABYMPlayerController {
 FString PendingProtectionOperation;
 bool bAuthenticated=true,bHostAdminOpen=false,bChampionNameOpen=false,Pending=false,Catapult=false,CancelStartsPending=false,TrapReady=true;
 FString LastSnapshot,PlacementMode,SelectedBuilding,StatusMessage,SelectedChampionId,SelectedChampionBattle,SelectedMonsterType=TEXT("C1");
 TSharedPtr<FJsonObject> GetSnapshotObject() const { return ReadJson(LastSnapshot); }
 int32 SelectedBuildingType=118,SelectedMonsterCount=1;int Sends=0,Cancels=0;FString SentOperation,SentPayload;
 TSharedPtr<ABYMBoard>Board=MakeShared<ABYMBoard>();
 bool IsCommandPending()const{return Pending;}bool HasCatapultSelection()const{return Catapult;}
 bool RefreshTrapPlacement(){return TrapReady;}
 bool SendCommand(const FString&O,const FString&P){if(Pending)return false;++Sends;SentOperation=O;SentPayload=P;Pending=true;return true;}
 void CancelPlacement(){++Cancels;ClearChampionDeploymentSelection();PlacementMode.Empty();Pending=CancelStartsPending;}
 bool SelectChampionForDeployment(const FString&);bool IsChampionDeploymentSelected()const;void ClearChampionDeploymentSelection();void ReconcileChampionDeploymentSelection();
 void HandleBoardClick(int32,int32,const FString& = TEXT(""));
};
'''
TESTS=r'''
static TSharedPtr<FJsonObject> Base(){return ReadJson(TEXT(R"({"selfId":"self","yard":{"id":"rival"},"battle":{"id":"battle-1","attacker":"self","defender":"rival"},"champions":{"active":{"id":"champ-1","actions":{"deploy":{"allowed":true,"payload":{"id":"champ-1","revision":7,"quoteShiny":0,"battleId":"battle-1","feedReadyAt":250,"opaque":"retained"}}}}}})"));}
static TSharedPtr<FJsonObject> Action(const TSharedPtr<FJsonObject>&S){return ObjectField(ObjectField(ObjectField(ObjectField(S,TEXT("champions")),TEXT("active")),TEXT("actions")),TEXT("deploy"));}
static void Snapshot(ABYMPlayerController&P,const TSharedPtr<FJsonObject>&S){P.LastSnapshot=WriteJson(S);}
int main(){
 ABYMPlayerController P;auto S=Base();Snapshot(P,S);P.SelectedBuilding=TEXT("previous");
 EXPECT(P.SelectChampionForDeployment(TEXT("champ-1")));EXPECT(P.IsChampionDeploymentSelected());EXPECT(P.SelectedBuilding.IsEmpty());EXPECT(P.Cancels==1);EXPECT(P.Sends==0);
 P.HandleBoardClick(3,7);EXPECT(P.Sends==1);EXPECT(P.SentOperation==TEXT("championDeploy"));auto Request=ReadJson(P.SentPayload);double N=0;
 EXPECT(Request->TryGetNumberField(TEXT("x"),N)&&N==3);EXPECT(Request->TryGetNumberField(TEXT("y"),N)&&N==7);
 EXPECT(Request->TryGetNumberField(TEXT("revision"),N)&&N==7);EXPECT(StringField(Request,TEXT("opaque"))==TEXT("retained"));EXPECT(StringField(Request,TEXT("battleId"))==TEXT("battle-1"));EXPECT(StringField(Request,TEXT("id"))==TEXT("champ-1"));EXPECT(!Request->HasField(TEXT("type"))&&!Request->HasField(TEXT("count")));
 EXPECT(!ObjectField(Action(S),TEXT("payload"))->HasField(TEXT("x"))); // Quote itself is unchanged.
 P.HandleBoardClick(4,8);EXPECT(P.Sends==1); // Real transport substitutes a pending-request gate.
 P.Pending=false;ObjectField(Action(S),TEXT("payload"))->SetNumberField(TEXT("revision"),8);Snapshot(P,S);P.HandleBoardClick(4,8);EXPECT(P.Sends==2);EXPECT(ReadJson(P.SentPayload)->TryGetNumberField(TEXT("revision"),N)&&N==8);
 for(int V=0;V<15;++V){ABYMPlayerController D;auto J=Base();FString Id=TEXT("champ-1");
  if(V==0)D.bAuthenticated=false;if(V==1)D.bHostAdminOpen=true;if(V==2)D.bChampionNameOpen=true;if(V==3)D.Pending=true;
  if(V==4)Id.Empty();if(V==5)Id=TEXT("other");if(V==6)Action(J)->SetBoolField(TEXT("allowed"),false);
  if(V==7)J->RemoveField(TEXT("battle"));if(V==8)ObjectField(J,TEXT("battle"))->SetStringField(TEXT("attacker"),TEXT("other"));
  if(V==9)ObjectField(J,TEXT("yard"))->SetStringField(TEXT("id"),TEXT("home"));if(V==10)ObjectField(J,TEXT("battle"))->SetStringField(TEXT("id"),TEXT(""));
  if(V==11)Action(J)->RemoveField(TEXT("payload"));if(V==12)D.CancelStartsPending=true;if(V==13)D.Catapult=true;if(V==14)J->RemoveField(TEXT("champions"));
  Snapshot(D,J);EXPECT(!D.SelectChampionForDeployment(Id));EXPECT(!D.IsChampionDeploymentSelected());EXPECT(D.Sends==0);
 }
 // A snapshot revokes selection before a click can deploy a replacement instance or cross into another battle.
 for(int V=0;V<10;++V){ABYMPlayerController D;auto J=Base();Snapshot(D,J);EXPECT(D.SelectChampionForDeployment(TEXT("champ-1")));
  if(V==0)D.bAuthenticated=false;if(V==1)D.PlacementMode=TEXT("build");if(V==2)J->RemoveField(TEXT("battle"));
  if(V==3)ObjectField(J,TEXT("battle"))->SetStringField(TEXT("id"),TEXT("battle-2"));if(V==4)ObjectField(J,TEXT("battle"))->SetStringField(TEXT("attacker"),TEXT("other"));
  if(V==5)ObjectField(J,TEXT("yard"))->SetStringField(TEXT("id"),TEXT("home"));if(V==6)ObjectField(ObjectField(J,TEXT("champions")),TEXT("active"))->SetStringField(TEXT("id"),TEXT("replacement"));
  if(V==7)Action(J)->SetBoolField(TEXT("allowed"),false);if(V==8)J->RemoveField(TEXT("champions"));
  if(V==9){D.LastSnapshot=TEXT("invalid");}else Snapshot(D,J);
  D.ReconcileChampionDeploymentSelection();EXPECT(!D.IsChampionDeploymentSelected());EXPECT(D.SelectedChampionId.IsEmpty()&&D.SelectedChampionBattle.IsEmpty());EXPECT(D.Sends==0);
  if(V!=1)EXPECT(D.PlacementMode.IsEmpty());else EXPECT(D.PlacementMode==TEXT("build"));
 }
 for(int V=0;V<2;++V){ABYMPlayerController D;Snapshot(D,Base());EXPECT(D.SelectChampionForDeployment(TEXT("champ-1")));if(V==0)D.bHostAdminOpen=true;else D.bChampionNameOpen=true;D.HandleBoardClick(3,7);EXPECT(D.Sends==0);}
 ABYMPlayerController Revoked;auto J=Base();Snapshot(Revoked,J);EXPECT(Revoked.SelectChampionForDeployment(TEXT("champ-1")));Action(J)->SetBoolField(TEXT("allowed"),false);Snapshot(Revoked,J);Revoked.HandleBoardClick(3,7);EXPECT(Revoked.Sends==0&&!Revoked.IsChampionDeploymentSelected());
 ABYMPlayerController C;Snapshot(C,Base());EXPECT(C.SelectChampionForDeployment(TEXT("champ-1")));C.ClearChampionDeploymentSelection();EXPECT(C.Board->Clears==1);EXPECT(C.PlacementMode.IsEmpty());C.PlacementMode=TEXT("build");C.ClearChampionDeploymentSelection();EXPECT(C.PlacementMode==TEXT("build")&&C.Board->Clears==1);
 std::cout<<Assertions<<" champion controller assertions passed\n";return 0;
}
'''

RPC_ADAPTER=r'''
// UE supports initializer-list TSet construction; the shared portable adapter does not.
template<class T>struct FRPCSet:TSet<T>{FRPCSet(std::initializer_list<T> Items){for(const auto& I:Items)this->Add(I);}};
#define TSet FRPCSet
struct UBYMServerSubsystem {
 int Calls=0;FString Owner,Operation,Payload,Reply=TEXT("{\"ok\":true}");
 FString Execute(const FString&I,const FString&O,const FString&P){++Calls;Owner=I;Operation=O;Payload=P;return Reply;}
};
struct UGameInstance{UBYMServerSubsystem Server;template<class T>T*GetSubsystem(){return &Server;}};
struct ABYMPlayerController {
 bool Gate=true,ReplyOk=false;int GateBytes=0,Replies=0,Refreshes=0;bool RequiresAuth=false;
 bool bServerMapRequestQueued=false;void QueueNetworkPayload(int,const FString&,bool){}
 FString AuthenticatedId=TEXT("authenticated-owner"),ViewedYardId=TEXT("rival"),ReplyOperation,ReplyMessage;UGameInstance GI;
 bool AllowServerCall(int Bytes,bool Auth){GateBytes=Bytes;RequiresAuth=Auth;return Gate;}
 UGameInstance*GetGameInstance(){return &GI;}
 void ClientCommandResult(const FString&O,bool Ok,const FString&M){++Replies;ReplyOperation=O;ReplyOk=Ok;ReplyMessage=M;}
 void RefreshSnapshot(bool Force){if(Force)++Refreshes;}
 void ServerCommand_Implementation(const FString&,const FString&);
};
'''
RPC_TESTS=r'''
int main(){ABYMPlayerController P;
 const FString Payload=TEXT("{\"player\":\"forged-other-owner\",\"id\":\"champion\",\"revision\":9}");
 for(const TCHAR* Op:{TEXT("championRaise"),TEXT("championFeed"),TEXT("championEvolve"),TEXT("championHeal"),TEXT("championRename"),TEXT("championFreeze"),TEXT("championThaw"),TEXT("championRelease"),TEXT("championDeploy"),TEXT("championRetreat")}){
  const int Before=P.GI.Server.Calls,Refresh=P.Refreshes;P.ServerCommand_Implementation(Op,Payload);
  EXPECT(P.GI.Server.Calls==Before+1);EXPECT(P.GI.Server.Owner==P.AuthenticatedId);EXPECT(P.GI.Server.Operation==Op);EXPECT(P.GI.Server.Payload==Payload);
  EXPECT(P.ReplyOk&&P.ReplyOperation==Op);EXPECT(P.RequiresAuth);EXPECT(P.GateBytes==FString(Op).Len()+Payload.Len());EXPECT(P.Refreshes==Refresh+1);EXPECT(P.ViewedYardId==TEXT("rival"));
 }
 const int Before=P.GI.Server.Calls,Refresh=P.Refreshes;P.Gate=false;P.ServerCommand_Implementation(TEXT("championRaise"),Payload);EXPECT(P.GI.Server.Calls==Before);EXPECT(!P.ReplyOk);EXPECT(P.Refreshes==Refresh);
 P.Gate=true;for(const TCHAR* Op:{TEXT("championGrant"),TEXT("championAdmin"),TEXT("ServerAdmin"),TEXT("champion"),TEXT(""),TEXT("ChampionRaise")}){P.ServerCommand_Implementation(Op,Payload);EXPECT(P.GI.Server.Calls==Before);EXPECT(!P.ReplyOk);EXPECT(P.ReplyMessage==TEXT("Unknown action."));}
 P.GI.Server.Reply=TEXT("{\"ok\":false,\"error\":\"Stale champion quote.\"}");P.ServerCommand_Implementation(TEXT("championFeed"),Payload);EXPECT(P.GI.Server.Calls==Before+1);EXPECT(!P.ReplyOk);EXPECT(P.ReplyMessage==TEXT("Stale champion quote."));
 std::cout<<Assertions<<" champion RPC dispatch assertions passed\n";return 0;}
'''

def run(cxx):
 paths={Path(__file__).resolve(),Path(admin.__file__),CONTROLLER,HEADER,CAMERA};paths.update(ADAPTERS.rglob('*.h'))
 hashes=lambda:{p.relative_to(ROOT).as_posix():hashlib.sha256(p.read_bytes()).hexdigest() for p in sorted(paths)}
 before=hashes();s=CONTROLLER.read_text();cam=CAMERA.read_text()
 helpers=''.join(member(s,x) for x in ('    TSharedPtr<FJsonObject> ReadJson(', '    FString WriteJson(', '    FString StringField(', '    TSharedPtr<FJsonObject> ObjectField(', '    bool CatapultFlag('))
 methods=''.join(member(s,x) for x in ('bool ABYMPlayerController::SelectChampionForDeployment(', 'bool ABYMPlayerController::IsChampionDeploymentSelected()', 'void ABYMPlayerController::ClearChampionDeploymentSelection()', 'void ABYMPlayerController::ReconcileChampionDeploymentSelection()', 'void ABYMPlayerController::HandleBoardClick('))
 checks={
  'snapshot revokes stale selection':'ReconcileChampionDeploymentSelection();' in member(s,'void ABYMPlayerController::ApplySnapshotObject('),
  'successful deployment clears tool':'if(Operation==TEXT("championDeploy")&&bSuccess)ClearChampionDeploymentSelection();' in member(s,'void ABYMPlayerController::ClientCommandResult_Implementation('),
  'escape clears tool':'ClearChampionDeploymentSelection();' in member(s,'void ABYMPlayerController::CancelPlacement()'),
  'teardown clears tool and name modal':all('ClearChampionDeploymentSelection();' in member(s,x) and 'bChampionNameOpen = false;' in member(s,x) for x in ('void ABYMPlayerController::EndPlay(', 'void ABYMPlayerController::LeaveServer()')),
  'camera uses champion deployment band':'bChampionDeployment?Board->CanDeployPreview(X,Y,1)' in cam and 'PC->PlacementMode==TEXT("deploy")||bChampionDeployment' in cam,
 }
 if not all(checks.values()):raise RuntimeError('Controller integration: '+repr(checks))
 cammethods=''.join(member(cam,x) for x in ('void ABYMCameraPawn::ResetCamera()', 'void ABYMCameraPawn::ZoomIn()', 'void ABYMCameraPawn::ZoomOut()', 'bool ABYMCameraPawn::FocusOnWorker(', 'void ABYMCameraPawn::BeginDrag()', 'void ABYMCameraPawn::EndDrag()', 'void ABYMCameraPawn::CancelTool()', 'bool ABYMCameraPawn::PointerToCell(', 'void ABYMCameraPawn::ClickBoard()', 'void ABYMCameraPawn::Tick('))
 rpcmethod=member(s,'void ABYMPlayerController::ServerCommand_Implementation(')
 camtests=admin.CAMERA_TESTS.replace('bHostAdminOpen','bChampionNameOpen')
 variants=[('rpc-dispatch',admin.COMMON+helpers+RPC_ADAPTER+rpcmethod+RPC_TESTS,False),('controller',admin.COMMON+helpers+ADAPTER+methods+TESTS,False),('rename-modal-camera',admin.COMMON+admin.CAMERA_ADAPTER+cammethods+camtests,False)]
 mutations={
  'active-identity':methods.replace('ChampionId != StringField(Active, TEXT("id")) || ',''),
  'pending-selection':methods.replace('IsCommandPending() || ChampionId.IsEmpty()','ChampionId.IsEmpty()'),
  'deployment-allowed':methods.replace('!CatapultFlag(Action, TEXT("allowed"))','false'),
  'battle-identity':methods.replace('StringField(Battle, TEXT("id")) != SelectedChampionBattle','false'),
  'replacement-identity':methods.replace('StringField(Active, TEXT("id")) != SelectedChampionId','false'),
  'quote-preservation':methods.replace('Request->Values = Quote->Values;','(void)Quote;'),
  'click-revalidation':methods.replace('        ReconcileChampionDeploymentSelection();',''),
  'rename-board-modal':methods.replace(' || bChampionNameOpen',''),
 }
 for name,mut in mutations.items():
  if mut==methods:raise RuntimeError('Mutation missing '+name)
  variants.append((name,admin.COMMON+helpers+ADAPTER+mut+TESTS,True))
 cammut=cammethods.replace('PC->bChampionNameOpen','false');variants.append(('rename-camera-modal',admin.COMMON+admin.CAMERA_ADAPTER+cammut+camtests,True))
 rpcmut=rpcmethod.replace('TEXT("championRaise"),','',1)
 if rpcmut==rpcmethod:raise RuntimeError('Missing champion allowlist negative control')
 variants.append(('rpc-allowlist',admin.COMMON+helpers+RPC_ADAPTER+rpcmut+RPC_TESTS,True))
 counts=[];negative=[]
 with tempfile.TemporaryDirectory(prefix='bym-champion-controller-') as tmp:
  folder=Path(tmp)
  for name,code,bad in variants:
   cpp=folder/(name+'.cpp');exe=folder/name;cpp.write_text(code)
   built=subprocess.run([cxx,'-std=c++17','-O1','-Wall','-Wextra','-Wshadow','-Werror','-Wno-unused-parameter','-Wno-misleading-indentation','-I'+str(ADAPTERS),str(cpp),'-o',str(exe)],capture_output=True,text=True)
   if built.returncode:raise RuntimeError(name+' compile failed:\n'+built.stderr)
   tested=subprocess.run([str(exe)],capture_output=True,text=True)
   if bad:
    if tested.returncode==0:raise RuntimeError('Negative escaped: '+name)
    negative.append(name)
   else:
    if tested.returncode:raise RuntimeError(name+' failed:\n'+tested.stdout+tested.stderr)
    counts.append(int(re.search(r'^(\d+) ',tested.stdout)[1]))
 after=hashes();changed=[p for p,v in before.items() if after.get(p)!=v]
 if changed:raise RuntimeError('Changed during run: '+', '.join(changed))
 return dict(result='PASS',assertions=sum(counts),rpc_dispatch_assertions=counts[0],controller_assertions=counts[1],rename_camera_assertions=counts[2],source_contract_checks=len(checks),required_behavior_negative_controls=len(negative),negative_controls=negative,scope=__doc__.strip(),inputs_changed_during_run=changed,sha256=before)

if __name__=='__main__':
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('--cxx',default='g++');p.add_argument('--record',action='store_true');a=p.parse_args();r=run(a.cxx)
 if a.record:Path(__file__).with_name('champion-controller-results.json').write_text(json.dumps(r,indent=2)+'\n')
 print(json.dumps(r,indent=2))
