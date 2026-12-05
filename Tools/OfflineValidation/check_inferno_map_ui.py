#!/usr/bin/env python3
"""Compile actual Inferno map HUD/controller helpers with explicit service adapters.
No Unreal/Slate runtime, UHT/UBT, rendering or live networking claim.
"""
import argparse,hashlib,json,re,subprocess,tempfile
from pathlib import Path
from check_admin_ui import member
from check_admin_controller import COMMON
from check_chaos_ui import VIEW,PC_ADAPTER
ROOT=Path(__file__).resolve().parents[2]
RUNTIME=ROOT/'Plugins/BackyardMMO/Source/BackyardMMO'
ADAPTERS=Path(__file__).parent/'Adapters'
HUD=RUNTIME/'Private/BYMHUD.cpp';UI=RUNTIME/'Private/BYMHUDInfernoMap.inl';PC=RUNTIME/'Private/BYMPlayerController.cpp';DRAW=RUNTIME/'Private/SBYMInfernoMap.cpp'
TESTS=r'''
using namespace BYMUI;
TSharedPtr<FJsonObject> Fixture(){return Parse(R"({"selfId":"owner","home":{},"inferno":{"unlocked":true},"yard":{"id":"owner"}})");}
TSharedPtr<FJsonObject> Map(){auto M=Parse(R"({"ownYardId":"inferno:owner","entries":[]})");TArray<TSharedPtr<FJsonValue>> A;
 for(int i=0;i<16;++i){auto E=MakeShared<FJsonObject>();E->SetStringField("id","target"+FString::FromInt(i));E->SetStringField("ownerId",i==0?"owner":"rival"+FString::FromInt(i));E->SetStringField("name","Name"+FString::FromInt(i));E->SetStringField("kind",i==0?"home":i<8?"wild":"rival");E->SetNumberField("level",i);E->SetNumberField("templateId",214+i);E->SetNumberField("generation",3);E->SetBoolField("canScout",true);E->SetBoolField("canInvade",i>0);E->SetNumberField("respawnAt",0);A.Add(MakeShared<FJsonValueObject>(E));}M->SetArrayField("entries",A);return M;}
int main(){FView V;V.Snapshot=Fixture();
 for(const char* Popup:{"InfernoMap","InfernoMapAttack","Inferno"}){
  V.Popup=Popup;V.SelectedInfernoTarget="selected";V.ReceiveInfernoCommandResult("infernoMap",true);EXPECT(V.Popup==Popup);EXPECT(V.SelectedInfernoTarget=="selected");
  V.ReceiveInfernoCommandResult("infernoMap",true);EXPECT(V.Popup==Popup);V.ReceiveInfernoCommandResult("infernoMap",false);EXPECT(V.Popup==Popup);
  for(const char* Op:{"infernoEmerge","infernoScout","infernoInvade","infernoEnter","infernoReturn","infernoMapScout","infernoMapInvade"}){
   V.Popup=Popup;V.ReceiveInfernoCommandResult(Op,false);EXPECT(V.Popup==Popup);V.ReceiveInfernoCommandResult(Op,true);EXPECT(V.Popup.IsEmpty());}
 }
 V.Popup="Menu";V.ReceiveInfernoCommandResult("infernoMapScout",true);EXPECT(V.Popup=="Menu");
 EXPECT(V.YardHeaderTitle()=="YOUR YARD");EXPECT(V.DeploymentMonsterVisible("C1"));EXPECT(V.DeploymentMonsterVisible("C12"));V.Snapshot->SetStringField("ownYardId","inferno:owner");V.Snapshot->SetStringField("armyYardId","inferno:owner");Object(V.Snapshot,"inferno")->SetStringField("yardId","inferno:owner");
 auto Y=Object(V.Snapshot,"yard");Y->SetStringField("id","inferno:rival");Y->SetStringField("ownerId","rival");Y->SetBoolField("inferno",true);EXPECT(V.UsingInfernoResources());EXPECT(V.DeploymentMonsterVisible("IC1"));EXPECT(V.DeploymentMonsterVisible("IC8"));EXPECT(!V.DeploymentMonsterVisible("C1"));EXPECT(!V.DeploymentMonsterVisible("C12"));EXPECT(V.YardHeaderTitle()=="SCOUTING");Y->SetStringField("id","inferno:owner");Y->SetStringField("ownerId","owner");EXPECT(V.YardHeaderTitle()=="YOUR INFERNO");V.Snapshot=Fixture();V.InfernoMapData=Map();EXPECT(V.InfernoMapAvailable());EXPECT(!V.InfernoMapEntry("unknown"));EXPECT(V.InfernoMapRows().Num()==15);EXPECT(String(V.InfernoMapRows()[0],"id")=="target15");V.bInfernoMapSortReverse=true;EXPECT(String(V.InfernoMapRows()[0],"id")=="target1");
 for(int Sort=0;Sort<5;++Sort)for(bool Reverse:{false,true}){V.InfernoMapSort=Sort;V.bInfernoMapSortReverse=Reverse;auto Rows=V.InfernoMapRows();EXPECT(Rows.Num()==15);TSet<FString> Ids;for(auto E:Rows){EXPECT(String(E,"kind")!="home");Ids.Add(String(E,"id"));}EXPECT(Ids.Num()==15);}
 EXPECT(!V.InfernoMapActionAvailable("target0",true));EXPECT(V.InfernoMapActionAvailable("target0",false));
 for(const FString& Id:{FString("target1"),FString("target15")}){
  V.Clear();V.Snapshot=Fixture();V.InfernoMapData=Map();V.ScoutInfernoMap(Id);EXPECT(V.SentOperation=="infernoMapScout");EXPECT(String(Parse(V.SentPayload),"target")==Id);EXPECT(!Parse(V.SentPayload)->HasField("yard"));
  V.Clear();V.PrepareInfernoMapAttack(Id);EXPECT(V.Popup=="InfernoMapAttack");EXPECT(V.InfernoMapAttackCurrent());V.ConfirmInfernoMapAttack();EXPECT(V.SentOperation=="infernoMapInvade");EXPECT(String(Parse(V.SentPayload),"target")==Id);EXPECT(Number(Parse(V.SentPayload),"generation")==3);EXPECT(!Parse(V.SentPayload)->HasField("acceptedShieldUntil"));
  for(int M=0;M<8;++M){V.Clear();V.Snapshot=Fixture();V.InfernoMapData=Map();V.PrepareInfernoMapAttack(Id);auto E=V.InfernoMapEntry(Id);if(M==0)E->SetBoolField("canInvade",false);if(M==1)E->SetStringField("ownerId","changed");if(M==2)E->SetNumberField("templateId",999);if(M==3)V.SelectedInfernoTarget="target0";if(M==4)V.Busy=true;if(M==5)Object(V.Snapshot,"inferno")->SetBoolField("unlocked",false);if(M==7)E->SetNumberField("generation",4);if(M==6)V.Snapshot->SetObjectField("battle",MakeShared<FJsonObject>());EXPECT(!V.InfernoMapAttackCurrent());V.ConfirmInfernoMapAttack();EXPECT(V.SentOperation.IsEmpty());}
 }
 V.Clear();V.Snapshot=Fixture();V.InfernoMapData=Map();auto E=V.InfernoMapEntry("target1");E->SetNumberField("respawnAt",1060);EXPECT(V.InfernoMapStatus(E).Contains("1m"));V.Now=1030;EXPECT(V.InfernoMapStatus(E).Contains("30s"));E->SetNumberField("respawnAt",0);E->SetNumberField("shieldUntil",1090);EXPECT(V.InfernoMapStatus(E).Contains("Protected"));
 for(bool Realm:{false,true})for(bool Wild:{false,true})for(bool Won:{false,true})for(bool Contested:{false,true})for(const char* Role:{"attacker","defender"}){
  auto Result=MakeShared<FJsonObject>();Result->SetBoolField("inferno",Realm);Result->SetBoolField("wild",Wild);Result->SetBoolField("won",Won);Result->SetBoolField("contested",Contested);Result->SetStringField("role",Role);V.Snapshot->SetObjectField("lastBattle",Result);
  const char* Surface[]={"Twigs","Pebbles","Putty","Goo"};const char* Deep[]={"Bones","Coal","Sulfur","Magma"};for(int I=0;I<4;++I)EXPECT(V.BattleResultResourceName(I)==FString(Realm?Deep[I]:Surface[I]));EXPECT(V.BattleResultResourceName(-1).IsEmpty());EXPECT(V.BattleResultResourceName(4).IsEmpty());
  EXPECT(V.BattleResultLootCaption()==FString(FString(Role)=="defender"?"Enemy loot":"Resources captured"));const FString Outcome=V.BattleResultOutcome();
  if(Realm&&Wild){EXPECT(Outcome.Contains("No RP"));EXPECT(!Outcome.Contains("protection"));EXPECT(Outcome.Contains(Won?"one hour":"retained"));EXPECT(Outcome.Contains("loot is kept"));}
  else if(!Contested)EXPECT(Outcome=="No combat took place. No RP was awarded.");
  else if(Realm){EXPECT(Outcome.Contains("defending Inferno yard"));EXPECT(Outcome.Contains("main account rankings"));}
 }
 std::cout<<Assertions<<" Inferno map HUD assertions passed\n";
}
'''
PC_TESTS=r'''
int main(){FocusAck("infernoMap",true);EXPECT(FSlateApplication::Focuses==0);FocusAck("infernoMap",false);EXPECT(FSlateApplication::Focuses==0);FocusAck("infernoMapScout",false);EXPECT(FSlateApplication::Focuses==0);FocusAck("infernoMapScout",true);EXPECT(FSlateApplication::Focuses==1);ABYMPlayerController P;P.LastSnapshot=R"({"selfId":"owner","ownYardId":"inferno:owner","armyYardId":"inferno:owner","home":{"shieldUntil":9000},"inferno":{"shieldUntil":1800},"yard":{"id":"inferno:enemy"},"battle":{"id":"fight","attackerYardId":"inferno:owner","attackerOwnerId":"owner","isAttacker":true,"shieldConsentUntil":9000}})";
 EXPECT(P.SendCommand("deploy","{\"type\":\"IC1\",\"count\":1}"));EXPECT(StringField(ReadJson(P.SentPayload),"yard")=="inferno:owner");P.PendingOperation.Empty();P.LastLocalCommandAt=0;EXPECT(P.SendCommand("retreat","{}"));EXPECT(StringField(ReadJson(P.SentPayload),"yard")=="inferno:owner");
 for(int M=0;M<5;++M){ABYMPlayerController Q;auto S=ReadJson(P.LastSnapshot),B=ObjectField(S,"battle");if(M==0)S->SetStringField("armyYardId","inferno:other");if(M==1)B->SetStringField("attackerOwnerId","other");if(M==2)B->SetBoolField("isAttacker",false);if(M==3)B->SetStringField("attackerYardId","owner");if(M==4)S->SetStringField("ownYardId","owner");Q.LastSnapshot=WriteJson(S.ToSharedRef());EXPECT(Q.SendCommand("retreat","{}"));EXPECT(!ReadJson(Q.SentPayload)->HasField("yard"));}
 ABYMPlayerController Entry;Entry.LastSnapshot=R"({"selfId":"owner","home":{"shieldUntil":9000},"inferno":{"shieldUntil":1800},"yard":{"id":"owner"}})";EXPECT(Entry.SendCommand("infernoMapInvade","{\"target\":\"inferno:enemy\"}"));EXPECT(Entry.Sends==0);EXPECT(Entry.PendingProtectionUntil==1800);EXPECT(Entry.ProtectionConfirmationCurrent());EXPECT(Entry.ConfirmProtectionAction());EXPECT(Entry.Sends==1);EXPECT(CatapultNumber(ReadJson(Entry.SentPayload),"acceptedShieldUntil")==1800);EXPECT(!ReadJson(Entry.SentPayload)->HasField("yard"));
 ABYMPlayerController Stale;Stale.LastSnapshot=Entry.LastSnapshot;EXPECT(Stale.SendCommand("infernoMapInvade","{}"));auto S=ReadJson(Stale.LastSnapshot);ObjectField(S,"inferno")->SetNumberField("shieldUntil",2000);Stale.LastSnapshot=WriteJson(S.ToSharedRef());EXPECT(!Stale.ProtectionConfirmationCurrent());EXPECT(!Stale.ConfirmProtectionAction());EXPECT(Stale.Sends==0);
 ABYMPlayerController Surface;Surface.LastSnapshot=Entry.LastSnapshot;EXPECT(Surface.SendCommand("invade","{}"));EXPECT(Surface.PendingProtectionUntil==9000);
 ABYMPlayerController Stream;Stream.LastWorldMap="surface-sentinel";Stream.ApplyWorldMapJson("{\"ok\":true,\"infernoMap\":{\"entries\":[]}}");EXPECT(Stream.LastWorldMap=="surface-sentinel");EXPECT(Stream.WorldMapRevision==0);EXPECT(Stream.InfernoMapRevision==1);EXPECT(!Stream.LastInfernoMap.IsEmpty());Stream.ApplyWorldMapJson("{\"ok\":true,\"map\":{}}");EXPECT(Stream.WorldMapRevision==1);EXPECT(Stream.InfernoMapRevision==1);EXPECT(ObjectField(Stream.WorldMapResponse,"map").IsValid());
 ABYMPlayerController ResultReturn;ResultReturn.LastSnapshot=R"({"lastBattle":{"inferno":true}})";EXPECT(ResultReturn.ReturnHomeFromBattleResult());EXPECT(ResultReturn.SentOperation=="infernoEnter");EXPECT(ResultReturn.SentPayload=="{}");EXPECT(ResultReturn.HomeReturns==0);
 ABYMPlayerController SurfaceReturn;SurfaceReturn.LastSnapshot=R"({"lastBattle":{"inferno":false}})";EXPECT(SurfaceReturn.ReturnHomeFromBattleResult());EXPECT(SurfaceReturn.HomeReturns==1);EXPECT(SurfaceReturn.Sends==0);
 ABYMPlayerController BusyReturn;BusyReturn.LastSnapshot=ResultReturn.LastSnapshot;BusyReturn.PendingOperation="deploy";EXPECT(!BusyReturn.ReturnHomeFromBattleResult());EXPECT(BusyReturn.Sends==0);EXPECT(BusyReturn.HomeReturns==0);
 std::cout<<Assertions<<" Inferno map controller assertions passed\n";
}
'''
def run(cxx):
 h,s,p,d=HUD.read_text(),UI.read_text(),PC.read_text(),DRAW.read_text()
 paths=[HUD,UI,PC,DRAW,RUNTIME/'Private/SBYMInfernoMap.h',RUNTIME/'Public/BYMPlayerController.h',Path(__file__)]+list(ADAPTERS.rglob('*.h'))
 before={str(x.relative_to(ROOT)):hashlib.sha256(x.read_bytes()).hexdigest() for x in paths}
 utilities='namespace BYMUI{'+''.join(member(h,'    '+x) for x in ['TSharedPtr<FJsonObject> Parse(','TSharedPtr<FJsonObject> Object(','FString String(','double Number(','bool Bool(','TArray<TSharedPtr<FJsonValue>> Array(','FString Json(','FString Count(','FString Duration('])+'}\n'
 base=''.join(member(h,'    '+x) for x in ['TSharedPtr<FJsonObject> Home()const','TSharedPtr<FJsonObject> Yard()const','TSharedPtr<FJsonObject> Battle()const','TSharedPtr<FJsonObject> ViewedMapCell()const','bool ViewingOwnedMapSite()const','bool ViewingHome()const','bool IsAttacking()const','bool UsingInfernoResources()const','FString YardHeaderTitle()const','bool DeploymentMonsterVisible(','FString BattleResultResourceName(','FString BattleResultLootCaption()const','FString BattleResultOutcome()const'])
 methods=''.join(member(s,x) for x in ['void ReceiveInfernoCommandResult(','TSharedPtr<FJsonObject> InfernoMapEntry(','bool InfernoMapAvailable()const','FString InfernoMapStatus(','TArray<TSharedPtr<FJsonObject>> InfernoMapRows()const','bool InfernoMapActionAvailable(','void ScoutInfernoMap(','void PrepareInfernoMapAttack(','bool InfernoMapAttackCurrent()const','void ConfirmInfernoMapAttack()'])
 members='''TSharedPtr<FJsonObject>Snapshot,InfernoMapData;bool Busy=false,bInfernoMapSortReverse=false;int32 InfernoMapSort=0,InfernoConfirmedTemplate=0,InfernoConfirmedGeneration=0;double Now=1000;FString SelectedInfernoTarget,InfernoConfirmedTarget,InfernoConfirmedOwner,Popup,SentOperation,SentPayload;bool Idle()const{return !Busy;}double ServerNow()const{return Now;}TSharedPtr<FJsonObject>Inferno()const{return BYMUI::Object(Snapshot,TEXT("inferno"));}void ShowPopup(const FString&Name){Popup=Name;}void ClosePopup(){Popup.Empty();}void Command(const FString&Op,const TSharedRef<FJsonObject>&R){SentOperation=Op;SentPayload=BYMUI::Json(R);Busy=true;}void Clear(){Busy=false;SentOperation.Empty();SentPayload.Empty();}'''
 inference=member((RUNTIME/'Private/BYMHUDInferno.inl').read_text(),'bool ViewingOwnInferno()const')
 ui=COMMON+VIEW+utilities+'struct FView{'+members+base+inference+methods+'};'+TESTS
 helpers=''.join(member(p,'    '+x) for x in ['TSharedPtr<FJsonObject> ReadJson(','FString WriteJson(','FString StringField(','TSharedPtr<FJsonObject> ObjectField(','double CatapultNumber(','bool CatapultFlag('])
 adapter=PC_ADAPTER.replace(' bool bAuthenticated=', ' TSharedPtr<FJsonObject> WorldMapResponse;FString LastWorldMap,LastInfernoMap,LastTribeTargetMap;int32 InfernoMapRevision=0,WorldMapRevision=0,TribeTargetRevision=0;void ApplyWorldMapJson(const FString&);bool ReturnHomeFromBattleResult();int HomeReturns=0;void ReturnHome(){++HomeReturns;}\n bool bAuthenticated=')
 methods=''.join(member(p,x) for x in ['bool ABYMPlayerController::SendCommand(','bool ABYMPlayerController::ProtectionConfirmationCurrent()','void ABYMPlayerController::CancelProtectionAction()','bool ABYMPlayerController::ConfirmProtectionAction()','void ABYMPlayerController::ApplyWorldMapJson(','bool ABYMPlayerController::ReturnHomeFromBattleResult()'])
 # Unused selection hooks stay declarations; the actual command method is compiled.
 focus=member(member(p,'void ABYMPlayerController::ClientCommandResult_Implementation('),'    if (bSuccess && Operation != TEXT("infernoMap") && FSlateApplication::IsInitialized())')
 focus_adapter='struct FSlateApplication{static inline int Focuses=0;static bool IsInitialized(){return true;}static FSlateApplication&Get(){static FSlateApplication A;return A;}void SetAllUserFocusToGameViewport(){++Focuses;}};void FocusAck(const FString& Operation,bool bSuccess){(void)Operation;'+focus+'}\n'
 controller=COMMON+helpers+adapter+methods+focus_adapter+PC_TESTS
 helper=member(d,'FVector2D Clamp(')
 geometry=COMMON+'namespace Drawing{constexpr double Width=1600.,Height=1200.,ViewWidth=700.,ViewHeight=385.;'+helper+'}\nint main(){for(double X:{-1.e9,0.,350.,740.,1250.,1600.,1.e9})for(double Y:{-1.e9,0.,192.5,200.,1007.5,1200.,1.e9}){const auto C=Drawing::Clamp({X,Y});EXPECT(C.X>=350&&C.X<=1250);EXPECT(C.Y>=192.5&&C.Y<=1007.5);EXPECT(C.X-350>=0&&C.X+350<=1600);EXPECT(C.Y-192.5>=0&&C.Y+192.5<=1200);}std::cout<<Assertions<<" Inferno map bounds assertions passed\\n";}'
 wiring={
  'actual ack handler bound in Tick': 'ReceiveInfernoCommandResult(PC->LastCommandOperation,PC->bLastCommandSucceeded)' in member(h,'    virtual void Tick('),
  'status notifications preserved': 'if (!Message.IsEmpty()) { StatusMessage = Message.Left(500); }' in member(p,'void ABYMPlayerController::ClientCommandResult_Implementation('),
  'native map and list route': 'Content=InfernoMapDialog()' in h and 'Content=InfernoMapAttackDialog()' in h,
  'original viewport': 'WidthOverride(700).HeightOverride(385)' in s,
  'seven row pages': 'InfernoMapPage*7+7' in s and '(Rows.Num()+6)/7' in s,
  'map refresh only while visible': '(Popup==TEXT("InfernoMap")||Popup==TEXT("InfernoMapAttack"))&&Idle()&&FPlatformTime::Seconds()>=NextInfernoMapRefresh' in h,
  'compressed existing channel': 'Operation==TEXT("infernoMap")' in member(p,'void ABYMPlayerController::ServerCommand_Implementation(') and 'QueueNetworkPayload(1,Result,true)' in p,
  'realm deployment tray': 'if(!DeploymentMonsterVisible(Id))continue;' in member(h,'    void RefreshDeployment()') and 'if(!UsingInfernoResources())' in member(h,'    void RefreshDeployment()'),
  'realm battle result bindings': all(x in member(h,'    TSharedRef<SWidget> BattleResultDialog()') for x in ['BattleResultResourceName(I)','BattleResultLootCaption()','BattleResultOutcome()','PC->ReturnHomeFromBattleResult()']),
  'source map texture': 'ui/inferno_maproom1.jpg' in d,
  'typed brush pointer resolver': '->const FSlateBrush*{return ImageBrush(Path);}' in s,
  'bounded original map': 'Width=1600.,Height=1200.,ViewWidth=700.,ViewHeight=385.' in d,
 }
 if not all(wiring.values()):raise RuntimeError('Missing source integration: '+str([k for k,v in wiring.items() if not v]))
 output=[]
 with tempfile.TemporaryDirectory(prefix='bym-inferno-map-ui-') as temp:
  temp=Path(temp)
  def execute(source,name):
   cpp=temp/(name+'.cpp');exe=temp/name;cpp.write_text(source)
   b=subprocess.run([cxx,'-std=c++17','-O1','-Wall','-Wextra','-Werror','-Wno-misleading-indentation','-I'+str(ADAPTERS),str(cpp),'-o',str(exe)],capture_output=True,text=True)
   if b.returncode:raise RuntimeError(b.stderr)
   return subprocess.run([str(exe)],capture_output=True,text=True)
  for name,source in [('hud',ui),('controller',controller),('geometry',geometry)]:
   r=execute(source,name)
   if r.returncode:raise RuntimeError(r.stdout+r.stderr)
   output.append(r.stdout)
  mutations=[('inferno-result-labels',ui,'?InfernoNames[Index]:Surface[Index]','?Surface[Index]:InfernoNames[Index]'),('inferno-result-return',controller,'return SendCommand(TEXT("infernoEnter"),TEXT("{}"));','ReturnHome();return true;'),('read-only-map-dismissal',ui,'const bool Transition=','const bool Transition=Operation==TEXT("infernoMap")||'),('enemy-title',ui,'ViewingOwnInferno()?TEXT("YOUR INFERNO")','UsingInfernoResources()?TEXT("YOUR INFERNO")'),('read-only-focus',controller,'bSuccess && Operation != TEXT("infernoMap") && FSlateApplication::IsInitialized()','bSuccess && FSlateApplication::IsInitialized()'),('template-race',ui,'BYMUI::Number(E,TEXT("templateId"))==InfernoConfirmedTemplate','true'),('realm-shield',controller,'Op==TEXT("infernoMapInvade")?TEXT("inferno"):TEXT("home")','TEXT("home")'),('owner-route',controller,'StringField(Battle,TEXT("attackerOwnerId"))==StringField(Current,TEXT("selfId"))','true'),('stream-isolation',controller,'{LastInfernoMap=Json;++InfernoMapRevision;return;}','{LastInfernoMap=Json;++InfernoMapRevision;}')]
  for name,source,old,new in mutations:
   changed=source.replace(old,new)
   if changed==source or execute(changed,name).returncode==0:raise RuntimeError('Negative control escaped '+name)
 changed=[str(x.relative_to(ROOT)) for x in paths if hashlib.sha256(x.read_bytes()).hexdigest()!=before[str(x.relative_to(ROOT))]]
 return {'result':'PASS' if not changed else 'INPUTS_CHANGED','assertions':sum(int(re.match(r'(\d+)',x)[1]) for x in output),'behavior_negative_controls':len(mutations),'source_bindings':len(wiring),'scope':'Actual HUD target identity, list sorting, native scout/invade payloads, controller realm routing/protection and isolated compressed map stream receiver, original bounded viewport math. Explicit Slate/transport/clock adapters; no Unreal build or rendered-layout claim.','output':''.join(output),'sha256':before,'changed_inputs':changed}
if __name__=='__main__':
 parser=argparse.ArgumentParser(description=__doc__);parser.add_argument('--cxx',default='g++');parser.add_argument('--record',action='store_true');args=parser.parse_args();r=run(args.cxx)
 if args.record:Path(__file__).with_name('inferno-map-ui-results.json').write_text(json.dumps(r,indent=2)+'\n')
 print(json.dumps(r,indent=2));raise SystemExit(0 if r['result']=='PASS' else 3)
