#!/usr/bin/env python3
"""Compile actual Chaos native HUD consent and controller targeting helpers.

Only Slate navigation, clock/locale and command transport are substituted.
This does not execute Slate geometry, UHT/UBT, rendering, sockets or packaging.
"""
import argparse, hashlib, json, re, subprocess, tempfile
from pathlib import Path
from check_admin_ui import member
from check_admin_controller import COMMON

ROOT=Path(__file__).resolve().parents[2]
RUNTIME=ROOT/'Plugins/BackyardMMO/Source/BackyardMMO'
ADAPTERS=Path(__file__).parent/'Adapters'
HUD=RUNTIME/'Private/BYMHUD.cpp'
CHAOS=RUNTIME/'Private/BYMHUDChaos.inl'
INFERNO=RUNTIME/'Private/BYMHUDInferno.inl'
PC=RUNTIME/'Private/BYMPlayerController.cpp'
PC_CHAOS=RUNTIME/'Private/BYMPlayerControllerChaos.inl'

VIEW=r'''
struct FText{FString Value;static FText AsNumber(int64 N){return{std::to_string(N)};}FString ToString()const{return Value;}};
'''
VIEW_MEMBERS=r'''
TSharedPtr<FJsonObject> Snapshot,ChaosQuote;bool Busy=false,ChaosResearchTab=true;double SampleTime=1000,Now=1000;
FString SelectedChaosWeapon="decoy",Popup,SentOperation,SentPayload;
bool Idle()const{return !Busy;}double ServerNow()const{return Now;}
void ShowPopup(const FString& Name){Popup=Name;if(Name!="ChaosConfirm")ChaosQuote.Reset();}
void Command(const FString& Operation,const TSharedRef<FJsonObject>& Request){SentOperation=Operation;SentPayload=BYMUI::Json(Request);Busy=true;}
void Clear(){Busy=false;SentOperation.Empty();SentPayload.Empty();}
'''
VIEW_TESTS=r'''
using namespace BYMUI;
TSharedPtr<FJsonObject> Fixture(){auto S=Parse(R"({"selfId":"owner","ownYardId":"owner","yard":{"id":"owner"},"home":{"chaos":{"revision":7,"factory":{"building":"factory","canOpen":true},"lab":{"building":"lab","canOpen":true},"weapons":[],"definitions":{"decoy":{"name":"Marilyn Monstroe"},"jars":{"name":"Candy Jars"},"vacuum":{"name":"Loot-O-Tron 5000"}}}}})");
 auto C=Object(Object(S,"home"),"chaos");TArray<TSharedPtr<FJsonValue>> Weapons;
 for(const TCHAR* Type:{"decoy","jars","vacuum"}){auto W=Parse(R"({"level":1,"type":"","research":{"targetLevel":2,"seconds":14400,"cost":{"bones":40,"coal":50,"sulfur":60,"magma":0},"instantPrice":80,"missingPrice":20,"canStart":true,"canInstant":true,"canBuyMissing":true},"production":{"targetLevel":1,"seconds":3600,"cost":{"bones":4,"coal":5,"sulfur":6,"magma":0},"instantPrice":8,"missingPrice":2,"canStart":true,"canInstant":true,"canBuyMissing":true}})");W->SetStringField("type",Type);Weapons.Add(MakeShared<FJsonValueObject>(W));}C->SetArrayField("weapons",Weapons);return S;}
TSharedPtr<FJsonObject> Clone(const TSharedPtr<FJsonObject>& O){return Parse(Json(O.ToSharedRef()));}
int main(){FView V;V.Snapshot=Fixture();EXPECT(V.ChaosName("decoy")=="Marilyn Monstroe");EXPECT(V.ChaosAtOwnYard());
 for(bool Research:{true,false})for(const TCHAR* Type:{"decoy","jars","vacuum"})for(const TCHAR* Suffix:{"","Instant","Missing"}){
  V.Clear();V.Snapshot=Fixture();V.ChaosResearchTab=Research;V.SelectedChaosWeapon=Type;const FString Op=FString(Research?"chaosResearch":"chaosProduce")+Suffix;
  EXPECT(V.ChaosActionAvailable(Op));V.PrepareChaosAction(Op);EXPECT(V.Popup=="ChaosConfirm"&&V.ChaosQuoteCurrent());
  const auto Frozen=Clone(V.ChaosQuote);V.ConfirmChaosAction();EXPECT(V.SentOperation==Op);const auto R=Parse(V.SentPayload);
  EXPECT(String(R,"building")==FString(Research?"lab":"factory"));EXPECT(String(R,"type")==Type);EXPECT(Number(R,"revision")==7);EXPECT(Number(R,"targetLevel")==double(Research?2:1));
  EXPECT(R->HasField("maxCost")==(FString(Suffix)!="Instant"));EXPECT(R->HasField("maxPrice")==!FString(Suffix).IsEmpty());
  EXPECT(!R->HasField("lost")&&!R->HasField("seconds")&&!R->HasField("operation"));EXPECT(!V.ChaosQuoteCurrent());V.ConfirmChaosAction();EXPECT(V.SentPayload==Json(R.ToSharedRef()));
  for(int Mutation=0;Mutation<9;++Mutation){V.Clear();V.Snapshot=Fixture();V.PrepareChaosAction(Op);auto Changed=Clone(V.Snapshot);auto C=Object(Object(Changed,"home"),"chaos");
   if(Mutation==0)C->SetNumberField("revision",8);if(Mutation==1)Object(C,Research?"lab":"factory")->SetStringField("building","replacement");
   if(Mutation==2)Object(C,Research?"lab":"factory")->SetBoolField("canOpen",false);if(Mutation==3)Object(Changed,"yard")->SetStringField("id","rival");
   if(Mutation==4)Changed->SetObjectField("battle",MakeShared<FJsonObject>());if(Mutation==5)V.Busy=true;
   if(Mutation>=6){for(auto E:Array(C,"weapons")){auto W=E->AsObject();if(String(W,"type")!=Type)continue;auto Q=Object(W,Research?"research":"production");if(Mutation==6)Q->SetNumberField("targetLevel",9);if(Mutation==7)Q->SetBoolField(FString(Suffix).IsEmpty()?"canStart":FString(Suffix)=="Instant"?"canInstant":"canBuyMissing",false);if(Mutation==8){Q->SetNumberField("instantPrice",10000);Q->SetNumberField("missingPrice",10000);Object(Q,"cost")->SetNumberField("bones",10000);}}}
   V.Snapshot=Changed;EXPECT(!V.ChaosQuoteCurrent());V.ConfirmChaosAction();EXPECT(V.SentOperation.IsEmpty());
  }
 }
 for(bool Research:{true,false})for(bool Cancel:{true,false}){
  V.Clear();V.Snapshot=Fixture();V.ChaosResearchTab=Research;auto J=Parse(R"({"id":"job1","type":"jars","targetLevel":2,"remaining":120,"paused":false,"canCancel":true,"canFinish":true,"finishPrice":20,"refund":{"bones":11,"coal":22,"sulfur":33,"magma":0},"lost":{"bones":9,"coal":0,"sulfur":0,"magma":0}})");V.ChaosBuilding()->SetObjectField("job",J);
  const FString Op=Cancel?"chaosCancel":"chaosFinish";V.PrepareChaosAction(Op);EXPECT(V.ChaosQuoteCurrent());EXPECT(V.ChaosClock().Contains("2m"));
  V.Now=1030;EXPECT(V.ChaosClock().Contains("1m 30s"));J->SetBoolField("paused",true);EXPECT(V.ChaosClock().Contains("2m"));EXPECT(V.ChaosClock().Contains("paused"));V.Now=1000;
  auto Changed=Clone(V.Snapshot);auto NewJob=Object(Object(Object(Object(Changed,"home"),"chaos"),Research?"lab":"factory"),"job");
  if(Cancel)Object(NewJob,"refund")->SetNumberField("bones",10);else NewJob->SetNumberField("finishPrice",21);
  auto Original=V.Snapshot;V.Snapshot=Changed;EXPECT(!V.ChaosQuoteCurrent());V.ConfirmChaosAction();EXPECT(V.SentOperation.IsEmpty());V.Snapshot=Original;
  V.ConfirmChaosAction();EXPECT(V.SentOperation==Op);const auto R=Parse(V.SentPayload);EXPECT(String(R,"kind")==FString(Research?"research":"production"));EXPECT(String(R,"job")=="job1");EXPECT(Cancel?Number(Object(R,"minRefund"),"bones")==11:Number(R,"maxPrice")==20);
 }
 V.Clear();V.Snapshot=Fixture();Object(V.Snapshot,"yard")->SetBoolField("inferno",true);Object(V.Snapshot,"yard")->SetStringField("id","inferno:owner");Object(V.Snapshot,"yard")->SetStringField("ownerId","owner");V.Snapshot->SetStringField("ownYardId","inferno:owner");EXPECT(V.ViewingOwnInferno());EXPECT(V.ViewingOwnYard());EXPECT(!V.ChaosAtOwnYard());
 EXPECT(V.YardCost(Parse("{\"twigs\":10,\"goo\":4}"))=="10 Bones / 4 Magma");Object(V.Snapshot,"yard")->SetStringField("ownerId","rival");EXPECT(!V.ViewingOwnYard());
 // Surface-store Inferno bundles must describe the separate Inferno wallet,
 // including strict no-room labels; entering Inferno changes the owned wallet.
 for(int Resource=0;Resource<4;++Resource){
  V.Clear();V.Snapshot=Fixture();auto H=Object(V.Snapshot,"home"),I=MakeShared<FJsonObject>();auto HW=MakeShared<FJsonObject>(),IW=MakeShared<FJsonObject>();
  const TCHAR* Keys[]={"twigs","pebbles","putty","goo"};const TCHAR* Names[]={"Bones","Coal","Sulfur","Magma"};
  HW->SetNumberField(Keys[Resource],90);IW->SetNumberField(Keys[Resource],20);H->SetObjectField("resources",HW);I->SetObjectField("resources",IW);V.Snapshot->SetObjectField("inferno",I);
  auto Shop=MakeShared<FJsonObject>(),Product=Parse(R"({"code":"BR11I","kind":"resource","resourceDomain":"inferno","nameTemplate":"{quantity} {resource}","descriptionTemplate":"Total {total} {resource}","noRoomDescription":"Storage full","quantity":10,"capacity":100})");Product->SetNumberField("resource",Resource);Shop->SetArrayField("products",{MakeShared<FJsonValueObject>(Product)});H->SetObjectField("shop",Shop);
  EXPECT(V.StoreProductText("BR11I")==FString("10 ")+Names[Resource]);EXPECT(V.StoreProductText("BR11I",true)==FString("Total 30 ")+Names[Resource]);
  IW->SetNumberField(Keys[Resource],90);EXPECT(V.StoreProductText("BR11I",true)=="Storage full");
  HW->SetNumberField(Keys[Resource],20);auto Y=Object(V.Snapshot,"yard");Y->SetBoolField("inferno",true);Y->SetStringField("id","inferno:owner");Y->SetStringField("ownerId","owner");V.Snapshot->SetStringField("ownYardId","inferno:owner");
  EXPECT(V.StoreProductText("BR11I",true)==FString("Total 30 ")+Names[Resource]);
 }
 std::cout<<Assertions<<" Chaos HUD consent assertions passed\n";
}
'''
PC_ADAPTER=r'''
struct FPlatformTime{static double Seconds(){return 1000.;}};
struct ABYMBoard{int Clears=0;void ClearHover(){++Clears;}};
struct ABYMPlayerController{
 bool bAuthenticated=true,bHostAdminOpen=false,bChampionNameOpen=false,Catapult=false;
 FString LastSnapshot,PendingOperation,PendingProtectionOperation,PendingProtectionPayload,PendingProtectionSelf,PendingProtectionYard,PendingProtectionBattle;
 FString PlacementMode,SelectedBuilding,StatusMessage,SentOperation,SentPayload;
 double PendingProtectionUntil=0,CatapultSnapshotTime=1000,CatapultSnapshotClock=1000,LastLocalCommandAt=0;
 std::function<void(const FString&,const FString&)> CommandDispatchForAutomation;
 int Sends=0;TSharedPtr<FJsonObject>SelectedChaosQuote,CatapultSnapshotCache;TSharedPtr<ABYMBoard>Board=MakeShared<ABYMBoard>();
 // Inferno fixtures provide raw strings, Chaos fixtures publish decoded objects.
 TSharedPtr<FJsonObject> GetSnapshotObject()const{return CatapultSnapshotCache?CatapultSnapshotCache:ReadJson(LastSnapshot);}
 bool IsCommandPending()const{return !PendingOperation.IsEmpty();}bool HasCatapultSelection()const{return Catapult;}
 void CancelPlacement(){ClearChaosSelection();PlacementMode.Empty();}
 void ServerCommand(const FString& Op,const FString& P){++Sends;SentOperation=Op;SentPayload=P;}
 bool SendCommand(const FString&,const FString&);bool ProtectionConfirmationCurrent()const;void CancelProtectionAction();bool ConfirmProtectionAction();
 bool ChaosSelectionCurrent()const;bool SelectChaosWeapon(const FString&);bool IsChaosDeploymentSelected()const;void ClearChaosSelection();void ReconcileChaosSelection();
 double ChaosTargetRadius()const;FString ChaosTargetStatus()const;bool CanTargetChaos(const FVector2D&)const;void HandleChaosTargetClick(const FVector2D&);
};
'''
PC_TESTS=r'''
TSharedPtr<FJsonObject> State(const FString& Type="jars"){auto S=ReadJson(R"({"selfId":"owner","home":{"shieldUntil":0},"yard":{"id":"rival","minX":0,"minY":0,"width":100,"height":100,"buildings":[{"type":20,"hp":100,"x":40,"y":40,"catapultOffsetX":0,"catapultOffsetY":0,"catapultSize":100}]},"battle":{"id":"fight","attacker":"owner","defender":"rival","chaosLaunch":{"battle":"fight","stockId":"stock-1","type":"jars","level":3,"revision":7,"rangePixels":100,"available":true}}})");ObjectField(ObjectField(S,"battle"),"chaosLaunch")->SetStringField("type",Type);return S;}
void Snapshot(ABYMPlayerController& P,const TSharedPtr<FJsonObject>& S){P.LastSnapshot=WriteJson(S.ToSharedRef());P.CatapultSnapshotCache=ReadJson(P.LastSnapshot);}
int main(){
 ABYMPlayerController P;Snapshot(P,State());EXPECT(P.SelectChaosWeapon("jars"));EXPECT(P.IsChaosDeploymentSelected());EXPECT(P.ChaosTargetRadius()==5);EXPECT(P.CanTargetChaos({40.125,40.375}));EXPECT(!P.CanTargetChaos({5,5}));EXPECT(!P.CanTargetChaos({-1,40}));EXPECT(!P.CanTargetChaos({NAN,40}));
 P.HandleChaosTargetClick({40.125,40.375});EXPECT(P.Sends==1&&P.SentOperation=="chaosDeploy");auto R=ReadJson(P.SentPayload);EXPECT(CatapultNumber(R,"x")==40.125&&CatapultNumber(R,"y")==40.375);EXPECT(StringField(R,"stockId")=="stock-1");EXPECT(CatapultNumber(R,"revision")==7&&CatapultNumber(R,"level")==3);P.HandleChaosTargetClick({40,40});EXPECT(P.Sends==1);
 for(int V=0;V<9;++V){ABYMPlayerController Q;auto S=State();Snapshot(Q,S);EXPECT(Q.SelectChaosWeapon("jars"));auto C=ObjectField(ObjectField(S,"battle"),"chaosLaunch");if(V==0)C->SetStringField("stockId","replacement");if(V==1)C->SetNumberField("revision",8);if(V==2)C->SetNumberField("level",4);if(V==3)C->SetBoolField("available",false);if(V==4)ObjectField(S,"yard")->SetStringField("id","other");if(V==5)ObjectField(S,"battle")->SetStringField("attacker","other");if(V==6)Q.bAuthenticated=false;if(V==7)S->RemoveField("battle");if(V==8)ObjectField(S,"battle")->SetStringField("id","replaced-fight");Snapshot(Q,S);Q.ReconcileChaosSelection();EXPECT(!Q.IsChaosDeploymentSelected());Q.HandleChaosTargetClick({40,40});EXPECT(Q.Sends==0);}
 for(int Type:{20,21,23,25,115,118,129,130,132,136,138,22,24}){ABYMPlayerController Q;auto S=State();const TArray<TSharedPtr<FJsonValue>>* Rows=nullptr;ObjectField(S,"yard")->TryGetArrayField("buildings",Rows);(*Rows)[0]->AsObject()->SetNumberField("type",Type);Snapshot(Q,S);EXPECT(Q.SelectChaosWeapon("jars"));EXPECT(Q.CanTargetChaos({40,40})==BYMChaosCombatRules::Jarable(Type));}
 ABYMPlayerController Decoy;Snapshot(Decoy,State("decoy"));EXPECT(Decoy.SelectChaosWeapon("decoy"));EXPECT(Decoy.CanTargetChaos({10,10}));EXPECT(!Decoy.CanTargetChaos({40,40}));
 ABYMPlayerController Vacuum;Snapshot(Vacuum,State("vacuum"));EXPECT(Vacuum.SelectChaosWeapon("vacuum"));EXPECT(Vacuum.Sends==1&&!Vacuum.IsChaosDeploymentSelected());R=ReadJson(Vacuum.SentPayload);EXPECT(!R->HasField("x")&&!R->HasField("y"));
 ABYMPlayerController Protected;auto S=State();ObjectField(S,"home")->SetNumberField("shieldUntil",5000);Snapshot(Protected,S);EXPECT(Protected.SelectChaosWeapon("jars"));Protected.HandleChaosTargetClick({40,40});EXPECT(Protected.Sends==0);EXPECT(Protected.PendingProtectionOperation=="chaosDeploy");EXPECT(Protected.ConfirmProtectionAction());EXPECT(Protected.Sends==1);EXPECT(CatapultNumber(ReadJson(Protected.SentPayload),"acceptedShieldUntil")==5000);
 for(const TCHAR* Op:{"build","upgrade","move","collect","repair","repairAll","train","unlock","research","cancelTraining","shopBuy","shopSpeedup"}){ABYMPlayerController Q;auto Own=State();Own->RemoveField("battle");Own->SetStringField("ownYardId","inferno:owner");auto Y=ObjectField(Own,"yard");Y->SetStringField("id","inferno:owner");Y->SetStringField("ownerId","owner");Y->SetBoolField("inferno",true);Snapshot(Q,Own);EXPECT(Q.SendCommand(Op,"{}"));EXPECT(StringField(ReadJson(Q.SentPayload),"yard")=="inferno:owner");}
 std::cout<<Assertions<<" Chaos controller/Inferno routing assertions passed\n";
}
'''

def run(cxx):
    h,c,i,p,pc=HUD.read_text(),CHAOS.read_text(),INFERNO.read_text(),PC.read_text(),PC_CHAOS.read_text()
    paths=[HUD,CHAOS,INFERNO,PC,PC_CHAOS,Path(__file__),RUNTIME/'Public/BYMPlayerController.h',RUNTIME/'Public/BYMCatapultRules.h',RUNTIME/'Public/BYMChaosCombatRules.h']+list(ADAPTERS.rglob('*.h'))
    before={str(x.relative_to(ROOT)):hashlib.sha256(x.read_bytes()).hexdigest() for x in paths}
    utils='namespace BYMUI{'+''.join(member(h,'    '+x) for x in ['TSharedPtr<FJsonObject> Parse(','TSharedPtr<FJsonObject> Object(','FString String(','double Number(','bool Bool(','TArray<TSharedPtr<FJsonValue>> Array(','FString Json(','FString Count(','FString PlainText(','FString Duration(','FString Cost('])+'}\n'
    base=''.join(member(h,'    '+x) for x in ['TSharedPtr<FJsonObject> Yard()const','TSharedPtr<FJsonObject> Home()const','TSharedPtr<FJsonObject> Battle()const','bool ViewingHome()const','TSharedPtr<FJsonObject> Shop()const','TSharedPtr<FJsonObject> Product(','FString StoreResourceName(','FString StoreProductText('])
    inference=''.join(member(i,x) for x in ['TSharedPtr<FJsonObject> Inferno()const','bool ViewingOwnInferno()const','bool ViewingOwnYard()const','FString YardCost('])
    methods=''.join(member(c,x) for x in ['TSharedPtr<FJsonObject> Chaos()const','TSharedPtr<FJsonObject> ChaosBuilding()const','TSharedPtr<FJsonObject> ChaosJob()const','TSharedPtr<FJsonObject> ChaosWeapon(','TSharedPtr<FJsonObject> ChaosDefinition(','TSharedPtr<FJsonObject> ChaosOffer(','FString ChaosName(','FString InfernoCost(','bool ChaosAtOwnYard()const','void ShowChaos(','bool ChaosActionAvailable(','void PrepareChaosAction(','bool ChaosQuoteCurrent()const','void ConfirmChaosAction()','FString ChaosClock()const'])
    ui=COMMON+VIEW+utils+'struct FView{'+VIEW_MEMBERS+base+inference+methods+'};'+VIEW_TESTS
    helpers=''.join(member(p,'    '+x) for x in ['TSharedPtr<FJsonObject> ReadJson(','FString WriteJson(','FString StringField(','TSharedPtr<FJsonObject> ObjectField(','double CatapultNumber(','bool CatapultFlag('])
    transport=''.join(member(p,x) for x in ['bool ABYMPlayerController::SendCommand(','bool ABYMPlayerController::ProtectionConfirmationCurrent()','void ABYMPlayerController::CancelProtectionAction()','bool ABYMPlayerController::ConfirmProtectionAction()'])
    controller=COMMON+'\n#include "BYMCatapultRules.h"\n#include "BYMChaosCombatRules.h"\n'+helpers+PC_ADAPTER+transport+pc+PC_TESTS
    output=[]
    with tempfile.TemporaryDirectory(prefix='bym-chaos-ui-') as tmp:
        tmp=Path(tmp)
        def compile_run(source,name):
            cpp=tmp/(name+'.cpp');exe=tmp/name;cpp.write_text(source)
            build=subprocess.run([cxx,'-std=c++17','-O1','-Wall','-Wextra','-Werror','-Wno-misleading-indentation','-I'+str(ADAPTERS),'-I'+str(RUNTIME/'Public'),str(cpp),'-o',str(exe)],capture_output=True,text=True)
            if build.returncode:raise RuntimeError(build.stderr)
            return subprocess.run([str(exe)],capture_output=True,text=True)
        for name,source in [('ui',ui),('controller',controller)]:
            r=compile_run(source,name)
            if r.returncode:raise RuntimeError(r.stdout+r.stderr)
            output.append(r.stdout)
        mutations=[('stale-revision',ui,'Number(ChaosQuote,TEXT("revision"))!=Number(Chaos(),TEXT("revision"))','false'),('wrong-stock',controller,'StringField(Current,Key)!=StringField(SelectedChaosQuote,Key)','false'),('missing-shield-consent',controller,'||Op==TEXT("chaosDeploy")','||false'),('wrong-inferno-wallet',ui,'Object(Inferno(),TEXT("resources"))','Object(Inferno(),TEXT("resource"))')]
        for name,source,old,new in mutations:
            changed=source.replace(old,new)
            if changed==source or compile_run(changed,name).returncode==0:raise RuntimeError('Behavioral negative control escaped: '+name)
    assert all(hashlib.sha256(x.read_bytes()).hexdigest()==before[str(x.relative_to(ROOT))] for x in paths),'UI inputs changed while validating'
    return {'result':'PASS','assertions':sum(int(re.match(r'(\d+)',v)[1]) for v in output),'behavior_negative_controls':len(mutations),'scope':'Actual native HUD quote and command helpers, controller stock/battle identity, fractional source target admission, Vacuum auto-target, damage-protection consent, owned Inferno command context and separate-wallet Store descriptions. Explicit navigation/network/clock substitutes. Native editor geometry fixture supplied but not executed; no UHT/UBT, rendering, network or Windows packaging claim.','output':''.join(output),'sha256':before}

if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__);parser.add_argument('--cxx',default='g++');parser.add_argument('--record',action='store_true');args=parser.parse_args();result=run(args.cxx)
    if args.record:Path(__file__).with_name('chaos-ui-results.json').write_text(json.dumps(result,indent=2)+'\n')
    print(json.dumps(result,indent=2))
