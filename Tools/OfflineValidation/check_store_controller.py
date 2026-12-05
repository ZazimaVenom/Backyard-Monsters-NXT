#!/usr/bin/env python3
"""Execute production protection-consent queue, confirmation and host RPC dispatch.

Controller methods are extracted verbatim. Clock, RPC, authenticated session and
engine lifecycle are explicit adapters. Not Unreal networking, Slate or UHT/UBT.
"""
from __future__ import annotations
import argparse, hashlib, json, re, subprocess, tempfile
from pathlib import Path
import check_admin_controller as admin
from check_champion_controller import RPC_ADAPTER
ROOT,RUNTIME,ADAPTERS=admin.ROOT,admin.RUNTIME,admin.ADAPTERS
CONTROLLER,HEADER=admin.CONTROLLER,admin.HEADER
HUD=RUNTIME/'Private/BYMHUD.cpp'
member=admin.member

ADAPTER=r'''
struct FPlatformTime {inline static double Now=1000.;static double Seconds(){return Now;}};
struct ABYMPlayerController {
 bool bAuthenticated=true,InlineReply=false;
 FString PendingOperation,StatusMessage,PendingProtectionOperation,PendingProtectionPayload,PendingProtectionSelf,PendingProtectionYard,PendingProtectionBattle;
 double PendingProtectionUntil=0,CatapultSnapshotTime=1000,CatapultSnapshotClock=1000,LastLocalCommandAt=0;
 std::function<void(const FString&,const FString&)> CommandDispatchForAutomation;
 int Sends=0;FString SentOperation,SentPayload;bool PendingAtDispatch=false,ConsentClearedAtDispatch=false;
 bool IsCommandPending()const{return !PendingOperation.IsEmpty();}
 void ServerCommand(const FString& Op,const FString& Payload){++Sends;SentOperation=Op;SentPayload=Payload;PendingAtDispatch=PendingOperation==Op;ConsentClearedAtDispatch=PendingProtectionOperation.IsEmpty();if(InlineReply)PendingOperation.Empty();}
 // Explicit unrelated rendering/selection service substitutes for the actual
 // snapshot-application prefix. No Board actor or Unreal widget is constructed.
 FString PlacementMode,SelectedBuilding,CatapultArmHistoryBattle;TSet<FString> RetiredCatapultArms;
 TSharedPtr<FJsonObject> CatapultSnapshotCache;int32 SnapshotRevision=0;int SelectionClears=0;
 TSharedPtr<FJsonObject> GetSnapshotObject()const{return CatapultSnapshotCache;}
 void EnrichSnapshotObject(const TSharedPtr<FJsonObject>&){}
 void ApplySnapshotObject(const TSharedPtr<FJsonObject>&);
 void ClearChampionDeploymentSelection(){++SelectionClears;}
 void ReconcileChampionDeploymentSelection(){}void ReconcileCatapultSelection(){}void ReconcileChaosSelection(){}void RefreshTrapPlacement(){}
 void ApplySnapshotPrefix(const FString&);
 bool ProtectionConfirmationCurrent()const;void CancelProtectionAction();bool ConfirmProtectionAction();bool SendCommand(const FString&,const FString&);
};
'''
TESTS=r'''
static TSharedPtr<FJsonObject> Base(){return ReadJson(TEXT(R"({"now":1000,"selfId":"self","home":{"id":"self","shieldUntil":5000},"yard":{"id":"rival"},"battle":{"id":"battle-1","attacker":"self","defender":"rival","shieldConsentUntil":0}})"));}
static void Snapshot(ABYMPlayerController& P,const TSharedPtr<FJsonObject>& S){P.CatapultSnapshotCache=ReadJson(WriteJson(S.ToSharedRef()));}
int main(){
 const FString Payload=TEXT("{\"target\":\"rival\",\"x\":3,\"y\":7,\"revision\":9,\"opaque\":\"preserved\"}");
 for(const TCHAR* Op:{TEXT("invade"),TEXT("mapInvade"),TEXT("deploy"),TEXT("championDeploy"),TEXT("catapultFire")}){
  ABYMPlayerController P;Snapshot(P,Base());EXPECT(P.SendCommand(Op,Payload));EXPECT(P.Sends==0);EXPECT(P.PendingOperation.IsEmpty());EXPECT(P.PendingProtectionOperation==Op);EXPECT(P.PendingProtectionUntil==5000);EXPECT(P.ProtectionConfirmationCurrent());
  EXPECT(P.PendingProtectionPayload==Payload);EXPECT(P.PendingProtectionSelf==TEXT("self"));EXPECT(P.PendingProtectionYard==TEXT("rival"));EXPECT(P.PendingProtectionBattle==TEXT("battle-1"));
  EXPECT(!P.SendCommand(TEXT("collect"),TEXT("{}")));EXPECT(P.Sends==0);EXPECT(P.PendingProtectionOperation==Op);
  EXPECT(P.ConfirmProtectionAction());EXPECT(P.Sends==1);EXPECT(P.SentOperation==Op);EXPECT(P.PendingAtDispatch&&P.ConsentClearedAtDispatch);EXPECT(P.PendingProtectionOperation.IsEmpty());EXPECT(P.PendingProtectionPayload.IsEmpty());EXPECT(P.PendingProtectionSelf.IsEmpty()&&P.PendingProtectionYard.IsEmpty()&&P.PendingProtectionBattle.IsEmpty());EXPECT(P.PendingProtectionUntil==0);
  const auto Request=ReadJson(P.SentPayload);EXPECT(CatapultNumber(Request,TEXT("acceptedShieldUntil"))==5000);EXPECT(CatapultNumber(Request,TEXT("x"))==3);EXPECT(CatapultNumber(Request,TEXT("y"))==7);EXPECT(CatapultNumber(Request,TEXT("revision"))==9);EXPECT(StringField(Request,TEXT("opaque"))==TEXT("preserved"));EXPECT(StringField(Request,TEXT("target"))==TEXT("rival"));
  EXPECT(!P.ConfirmProtectionAction());EXPECT(P.Sends==1);EXPECT(!P.SendCommand(Op,Payload));EXPECT(P.Sends==1);
  // Cancelling is silent and erases all queued values. A later action needs
  // fresh consent instead of inheriting the cancelled request's approval.
  ABYMPlayerController Cancel;Snapshot(Cancel,Base());EXPECT(Cancel.SendCommand(Op,Payload));Cancel.CancelProtectionAction();EXPECT(!Cancel.ProtectionConfirmationCurrent());EXPECT(!Cancel.ConfirmProtectionAction());EXPECT(Cancel.Sends==0);EXPECT(Cancel.PendingProtectionOperation.IsEmpty()&&Cancel.PendingProtectionPayload.IsEmpty());EXPECT(Cancel.PendingProtectionUntil==0);
  EXPECT(Cancel.SendCommand(Op,Payload));EXPECT(Cancel.Sends==0&&Cancel.ProtectionConfirmationCurrent());
  // Current client snapshot revokes a modal on expiry extension/reduction,
  // account, yard, battle changes, pending RPC or lost authentication.
  for(int V=0;V<9;++V){ABYMPlayerController Stale;auto S=Base();Snapshot(Stale,S);EXPECT(Stale.SendCommand(Op,Payload));
   if(V==0)ObjectField(S,TEXT("home"))->SetNumberField(TEXT("shieldUntil"),6000);if(V==1)ObjectField(S,TEXT("home"))->SetNumberField(TEXT("shieldUntil"),4000);
   if(V==2)S->SetStringField(TEXT("selfId"),TEXT("other"));if(V==3)ObjectField(S,TEXT("yard"))->SetStringField(TEXT("id"),TEXT("other-yard"));if(V==4)ObjectField(S,TEXT("battle"))->SetStringField(TEXT("id"),TEXT("battle-2"));
   if(V==5)Stale.bAuthenticated=false;if(V==6)Stale.PendingOperation=TEXT("unrelated");if(V==7)S->RemoveField(TEXT("battle"));
   Snapshot(Stale,S);if(V==8)Stale.CatapultSnapshotCache=ReadJson(TEXT("invalid"));EXPECT(!Stale.ProtectionConfirmationCurrent());EXPECT(!Stale.ConfirmProtectionAction());EXPECT(Stale.Sends==0);EXPECT(!Stale.PendingProtectionOperation.IsEmpty());
  }
  // Losing/expiring the shield while reviewing cannot discard anything new.
  for(double Until:{0.,999.,1000.}){ABYMPlayerController Expired;auto S=Base();Snapshot(Expired,S);EXPECT(Expired.SendCommand(Op,Payload));ObjectField(S,TEXT("home"))->SetNumberField(TEXT("shieldUntil"),Until);Snapshot(Expired,S);EXPECT(Expired.ProtectionConfirmationCurrent());EXPECT(Expired.ConfirmProtectionAction());EXPECT(Expired.Sends==1);}
  // No active shield, or an exact consent receipt, must not create a modal.
  for(int V=0;V<4;++V){ABYMPlayerController Direct;auto S=Base();FString RequestText=Payload;
   if(V==0)ObjectField(S,TEXT("home"))->SetNumberField(TEXT("shieldUntil"),0);if(V==1)ObjectField(S,TEXT("home"))->SetNumberField(TEXT("shieldUntil"),1000);
   if(V==2){auto R=ReadJson(Payload);R->SetNumberField(TEXT("acceptedShieldUntil"),5000);RequestText=WriteJson(R.ToSharedRef());}if(V==3){Direct.CatapultSnapshotTime=5000;}
   Snapshot(Direct,S);EXPECT(Direct.SendCommand(Op,RequestText));EXPECT(Direct.Sends==1);EXPECT(Direct.PendingProtectionOperation.IsEmpty());
  }
  // Wrong consent is never silently promoted to the newest shield value.
  for(double Accepted:{0.,4999.,5001.}){ABYMPlayerController Wrong;auto S=Base();Snapshot(Wrong,S);auto R=ReadJson(Payload);R->SetNumberField(TEXT("acceptedShieldUntil"),Accepted);EXPECT(Wrong.SendCommand(Op,WriteJson(R.ToSharedRef())));EXPECT(Wrong.Sends==0);EXPECT(Wrong.ProtectionConfirmationCurrent());}
  ABYMPlayerController Inline;Inline.InlineReply=true;Snapshot(Inline,Base());EXPECT(Inline.SendCommand(Op,Payload));EXPECT(Inline.ConfirmProtectionAction());EXPECT(Inline.Sends==1&&Inline.PendingAtDispatch&&Inline.ConsentClearedAtDispatch);EXPECT(Inline.PendingOperation.IsEmpty());
 }
 // Apply the authoritative snapshot through the actual production prefix.
 // Identity transitions must retire the pending warning before HUD Tick can
 // reopen it over a completed battle result. Shield-only changes keep review.
 for(const TCHAR* Op:{TEXT("invade"),TEXT("mapInvade"),TEXT("deploy"),TEXT("championDeploy"),TEXT("catapultFire")}){
  for(int V=0;V<7;++V){ABYMPlayerController P;auto S=Base();Snapshot(P,S);EXPECT(P.SendCommand(Op,Payload));EXPECT(P.ProtectionConfirmationCurrent());
   P.PlacementMode=TEXT("deploy");P.SelectedBuilding=TEXT("selected");
   if(V==0)S->SetStringField(TEXT("selfId"),TEXT("other"));
   if(V==1)ObjectField(S,TEXT("yard"))->SetStringField(TEXT("id"),TEXT("home"));
   if(V==2)ObjectField(S,TEXT("battle"))->SetStringField(TEXT("id"),TEXT("battle-2"));
   if(V==3){S->RemoveField(TEXT("battle"));S->SetObjectField(TEXT("completedBattle"),ReadJson(TEXT("{\"id\":\"battle-1\",\"won\":true}")));}
   if(V==4)ObjectField(S,TEXT("home"))->SetNumberField(TEXT("shieldUntil"),6000);
   if(V==5)ObjectField(S,TEXT("home"))->SetNumberField(TEXT("shieldUntil"),0);
   if(V==6)S->SetNumberField(TEXT("now"),1100);
   const FString Incoming=WriteJson(S.ToSharedRef());P.ApplySnapshotPrefix(Incoming);
   EXPECT(P.GetSnapshotObject()&&WriteJson(P.GetSnapshotObject().ToSharedRef())==Incoming);EXPECT(P.SnapshotRevision==1);EXPECT(P.Sends==0);
   if(V<4){EXPECT(P.PendingProtectionOperation.IsEmpty());EXPECT(P.PendingProtectionPayload.IsEmpty());EXPECT(P.PendingProtectionSelf.IsEmpty()&&P.PendingProtectionYard.IsEmpty()&&P.PendingProtectionBattle.IsEmpty());EXPECT(P.PendingProtectionUntil==0);EXPECT(!P.ProtectionConfirmationCurrent());EXPECT(!P.ConfirmProtectionAction());EXPECT(P.Sends==0);}
   else{EXPECT(P.PendingProtectionOperation==Op);EXPECT(P.PendingProtectionPayload==Payload);EXPECT(P.PendingProtectionUntil==5000);EXPECT(P.ProtectionConfirmationCurrent()==(V!=4));}
   if(V==1){EXPECT(P.PlacementMode.IsEmpty());EXPECT(P.SelectedBuilding.IsEmpty());EXPECT(P.SelectionClears==1);}
   if(V==3){EXPECT(P.PlacementMode.IsEmpty());EXPECT(StringField(ObjectField(P.GetSnapshotObject(),TEXT("completedBattle")),TEXT("id"))==TEXT("battle-1"));}
  }
 }
 // Consent held by this battle applies to deployments, never to new entry.
 for(const TCHAR* Op:{TEXT("deploy"),TEXT("championDeploy"),TEXT("catapultFire"),TEXT("invade"),TEXT("mapInvade")}){ABYMPlayerController P;auto S=Base();ObjectField(S,TEXT("battle"))->SetNumberField(TEXT("shieldConsentUntil"),5000);Snapshot(P,S);EXPECT(P.SendCommand(Op,Payload));const bool Entry=FString(Op)==TEXT("invade")||FString(Op)==TEXT("mapInvade");EXPECT(P.Sends==(Entry?0:1));EXPECT(P.PendingProtectionOperation.IsEmpty()!=Entry);}
 for(const TCHAR* Op:{TEXT("inspect"),TEXT("mapInspect"),TEXT("collect"),TEXT("repairAll"),TEXT("shopBuy"),TEXT("shopSpeedup"),TEXT("retreat"),TEXT("championRetreat")}){ABYMPlayerController P;Snapshot(P,Base());EXPECT(P.SendCommand(Op,Payload));EXPECT(P.Sends==1);EXPECT(P.PendingProtectionOperation.IsEmpty());}
 for(int V=0;V<4;++V){ABYMPlayerController P;Snapshot(P,Base());FString Op=TEXT("deploy"),R=Payload;if(V==0)P.bAuthenticated=false;if(V==1)P.PendingOperation=TEXT("collect");if(V==2)Op=FString(std::string(33,'x'));if(V==3)R=FString(std::string(16385,'x'));EXPECT(!P.SendCommand(Op,R));EXPECT(P.Sends==0);EXPECT(P.PendingProtectionOperation.IsEmpty());}
 ABYMPlayerController Rate;auto NoShield=Base();ObjectField(NoShield,TEXT("home"))->SetNumberField(TEXT("shieldUntil"),0);Snapshot(Rate,NoShield);Rate.LastLocalCommandAt=FPlatformTime::Seconds();EXPECT(!Rate.SendCommand(TEXT("deploy"),Payload));EXPECT(Rate.Sends==0);FPlatformTime::Now+=.11;EXPECT(Rate.SendCommand(TEXT("deploy"),Payload));EXPECT(Rate.Sends==1);
 std::cout<<Assertions<<" protection controller assertions passed\n";return 0;
}
'''
RPC_TESTS=r'''
int main(){ABYMPlayerController P;const FString Payload=TEXT("{\"player\":\"forged-owner\",\"target\":\"requested-yard\",\"acceptedShieldUntil\":5000,\"kind\":\"research\"}");
 for(const TCHAR* Op:{TEXT("invade"),TEXT("mapInvade"),TEXT("deploy"),TEXT("championDeploy"),TEXT("catapultFire"),TEXT("shopBuy"),TEXT("shopSpeedup")}){const int Before=P.GI.Server.Calls;P.ViewedYardId=TEXT("before");P.GI.Server.Reply=TEXT("{\"ok\":true,\"viewYardId\":\"host-resolved-yard\"}");P.ServerCommand_Implementation(Op,Payload);EXPECT(P.GI.Server.Calls==Before+1);EXPECT(P.GI.Server.Owner==TEXT("authenticated-owner"));EXPECT(P.GI.Server.Operation==Op&&P.GI.Server.Payload==Payload);EXPECT(P.RequiresAuth&&P.GateBytes==FString(Op).Len()+Payload.Len());EXPECT(P.ReplyOk&&P.ReplyOperation==Op);if(FString(Op)==TEXT("mapInvade"))EXPECT(P.ViewedYardId==TEXT("host-resolved-yard"));else if(FString(Op)==TEXT("invade"))EXPECT(P.ViewedYardId==TEXT("requested-yard"));else EXPECT(P.ViewedYardId==TEXT("before"));}
 const int Calls=P.GI.Server.Calls;P.Gate=false;P.ServerCommand_Implementation(TEXT("shopBuy"),Payload);EXPECT(P.GI.Server.Calls==Calls);EXPECT(!P.ReplyOk);P.Gate=true;
 for(const TCHAR* Op:{TEXT("giveshiny"),TEXT("admin"),TEXT("shopGrant"),TEXT("setShield"),TEXT("ShopBuy")}){P.ServerCommand_Implementation(Op,Payload);EXPECT(P.GI.Server.Calls==Calls);EXPECT(!P.ReplyOk);}
 P.GI.Server.Reply=TEXT("{\"ok\":false,\"error\":\"Protection changed.\"}");P.ServerCommand_Implementation(TEXT("mapInvade"),Payload);EXPECT(!P.ReplyOk);EXPECT(P.ReplyMessage==TEXT("Protection changed."));EXPECT(P.ViewedYardId==TEXT("before"));
 std::cout<<Assertions<<" store/protection RPC assertions passed\n";return 0;}
'''

def run(cxx):
 paths={Path(__file__).resolve(),Path(admin.__file__),Path(__file__).with_name('check_champion_controller.py'),CONTROLLER,HEADER,HUD};paths.update(ADAPTERS.rglob('*.h'))
 hashes=lambda:{p.relative_to(ROOT).as_posix():hashlib.sha256(p.read_bytes()).hexdigest() for p in sorted(paths)}
 before=hashes();s=CONTROLLER.read_text();hud=HUD.read_text()
 helpers=''.join(member(s,x) for x in ('    TSharedPtr<FJsonObject> ReadJson(', '    FString WriteJson(', '    FString StringField(', '    TSharedPtr<FJsonObject> ObjectField(', '    double CatapultNumber(', '    bool CatapultFlag('))
 methods=''.join(member(s,x) for x in ('bool ABYMPlayerController::ProtectionConfirmationCurrent()', 'void ABYMPlayerController::CancelProtectionAction()', 'bool ABYMPlayerController::ConfirmProtectionAction()', 'bool ABYMPlayerController::SendCommand('))
 decode=member(s,'void ABYMPlayerController::ApplySnapshotJson(')
 apply=member(s,'void ABYMPlayerController::ApplySnapshotObject(')
 # Preserve all production statements before native Board actor setup. Only
 # the adapter method name differs; parsing/identity/clock control flow is real.
 prefix=apply[:apply.index('#if WITH_DEV_AUTOMATION_TESTS')]+'}\n'
 methods+=prefix+decode.replace('ABYMPlayerController::ApplySnapshotJson','ABYMPlayerController::ApplySnapshotPrefix')
 rpc=member(s,'void ABYMPlayerController::ServerCommand_Implementation(')
 checks={
  'modal opens when queue starts':'if(!PC->PendingProtectionOperation.IsEmpty()&&Popup!=TEXT("ProtectionConfirm"))ShowPopup(TEXT("ProtectionConfirm"));' in hud,
  'modal confirmation calls real helper':'PC->ConfirmProtectionAction()' in member(hud,'    TSharedRef<SWidget> ProtectionConfirmationDialog()'),
  'modal confirmation checks freshness':'PC->ProtectionConfirmationCurrent()' in member(hud,'    TSharedRef<SWidget> ProtectionConfirmationDialog()'),
  'closing modal cancels pending consent':'PC->CancelProtectionAction();' in member(hud,'    void ClosePopup()'),
  'opening modal preserves selected deployment':'if(Name!=TEXT("ProtectionConfirm"))PC->CancelPlacement();' in member(hud,'    void ShowPopup('),
  'Catapult clicks cannot replace a pending modal':'!PendingProtectionOperation.IsEmpty()' in member(s,'void ABYMPlayerController::HandleCatapultTargetClick('),
  'teardown cancels pending consent':all('CancelProtectionAction();' in member(s,x) for x in ('void ABYMPlayerController::EndPlay(', 'void ABYMPlayerController::LeaveServer()')),
 }
 if not all(checks.values()):raise RuntimeError('Protection integration contracts: '+repr(checks))
 variants=[('controller',admin.COMMON+helpers+ADAPTER+methods+TESTS,False),('rpc',admin.COMMON+helpers+RPC_ADAPTER+rpc+RPC_TESTS,False)]
 mutations={
  'ordinary-deploy-consent':methods.replace('||Op==TEXT("deploy")','||false',1),
  'champion-consent':methods.replace('||Op==TEXT("championDeploy")','||false',1),
  'catapult-consent':methods.replace('||Op==TEXT("catapultFire")','||false',1),
  'map-invasion-consent':methods.replace('||Op==TEXT("mapInvade")','||false',1),
  'stale-shield':methods.replace('Until==PendingProtectionUntil||Until<=Now','Until>0||Until<=Now'),
  'account-identity':methods.replace('StringField(Snapshot,TEXT("selfId"))==PendingProtectionSelf','true'),
  'yard-identity':methods.replace('StringField(ObjectField(Snapshot,TEXT("yard")),TEXT("id"))==PendingProtectionYard','true'),
  'battle-identity':methods.replace('StringField(ObjectField(Snapshot,TEXT("battle")),TEXT("id"))==PendingProtectionBattle','true'),
  'receipt-serialization':methods.replace('Request->SetNumberField(TEXT("acceptedShieldUntil"),PendingProtectionUntil);','Request->SetNumberField(TEXT("acceptedShieldUntil"),1);'),
  'battle-reuse':methods.replace('(Entry||CatapultNumber(Battle,TEXT("shieldConsentUntil"))!=Until)','(Entry||true||CatapultNumber(Battle,TEXT("shieldConsentUntil"))!=Until)'),
  'snapshot-transition-retirement':methods.replace('||CurrentYard!=PendingProtectionYard||StringField(Battle,TEXT("id"))!=PendingProtectionBattle))CancelProtectionAction();', '||CurrentYard!=PendingProtectionYard||StringField(Battle,TEXT("id"))!=PendingProtectionBattle)){}'),
  'authentication':methods.replace('if (!bAuthenticated || Op.Len() > 32','if (Op.Len() > 32'),
 }
 for name,mut in mutations.items():
  if mut==methods:raise RuntimeError('Mutation missing '+name)
  variants.append((name,admin.COMMON+helpers+ADAPTER+mut+TESTS,True))
 rpcmut=rpc.replace('TEXT("shopBuy"),','',1)
 if rpcmut==rpc:raise RuntimeError('Store allowlist mutation missing')
 variants.append(('store-rpc-allowlist',admin.COMMON+helpers+RPC_ADAPTER+rpcmut+RPC_TESTS,True))
 counts=[];negative=[]
 with tempfile.TemporaryDirectory(prefix='bym-store-controller-') as tmp:
  folder=Path(tmp)
  for name,code,bad in variants:
   cpp=folder/(name+'.cpp');exe=folder/name;cpp.write_text(code)
   compiled=subprocess.run([cxx,'-std=c++17','-O1','-Wall','-Wextra','-Wshadow','-Werror','-Wno-unused-parameter','-Wno-misleading-indentation','-I'+str(ADAPTERS),str(cpp),'-o',str(exe)],capture_output=True,text=True)
   if compiled.returncode:raise RuntimeError(name+' compile failed:\n'+compiled.stderr)
   tested=subprocess.run([str(exe)],capture_output=True,text=True)
   if bad:
    if tested.returncode==0:raise RuntimeError('Required behavior negative escaped: '+name)
    negative.append(name)
   else:
    if tested.returncode:raise RuntimeError(name+' failed:\n'+tested.stdout+tested.stderr)
    counts.append(int(re.search(r'^(\d+) ',tested.stdout)[1]))
 after=hashes();changed=[p for p,v in before.items() if after.get(p)!=v]
 if changed:raise RuntimeError('Changed during validation: '+', '.join(changed))
 return dict(result='PASS',assertions=sum(counts),controller_assertions=counts[0],rpc_dispatch_assertions=counts[1],required_behavior_negative_controls=len(negative),negative_controls=negative,source_contract_checks=len(checks),scope=__doc__.strip(),inputs_changed_during_run=changed,sha256=before)

if __name__=='__main__':
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('--cxx',default='g++');p.add_argument('--record',action='store_true');a=p.parse_args();r=run(a.cxx)
 if a.record:Path(__file__).with_name('store-controller-results.json').write_text(json.dumps(r,indent=2)+'\n')
 print(json.dumps(r,indent=2))
