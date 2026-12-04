#!/usr/bin/env python3
"""Compile actual completed-recycle and Inferno mission HUD helpers.

Only Slate navigation/command sink, locale and monster-name lookup are adapters.
No Slate paint, engine build, sockets or rendering are claimed.
"""
import argparse,hashlib,json,re,subprocess,tempfile
from pathlib import Path
from check_admin_ui import member
from check_admin_controller import COMMON
from check_chaos_ui import VIEW
ROOT=Path(__file__).resolve().parents[2]
RUNTIME=ROOT/'Plugins/BackyardMMO/Source/BackyardMMO'
HUD=RUNTIME/'Private/BYMHUD.cpp';RECYCLE=RUNTIME/'Private/BYMHUDBuildingRecycle.inl';INFERNO=RUNTIME/'Private/BYMHUDInferno.inl'
ADAPTERS=Path(__file__).parent/'Adapters'
TESTS=r'''
using namespace BYMUI;
TSharedPtr<FJsonObject> Fixture(){return Parse(R"({"selfId":"owner","ownYardId":"owner","yard":{"id":"owner","buildings":[{"id":"building-1","name":"Hatchery","recycle":{"canRecycle":true,"reason":"","quote":{"building":"building-1","type":13,"level":2,"resourceDomain":"overworld","refund":{"twigs":20,"pebbles":30,"putty":40,"goo":50},"nominalRefund":{"twigs":20,"pebbles":30,"putty":40,"goo":50},"unlockRefund":{"twigs":0,"pebbles":0,"putty":0,"goo":0},"unlockNominalRefund":{"twigs":0,"pebbles":0,"putty":0,"goo":0},"unlockType":"","unlockJob":"","queueLost":[{"id":"queue-1","type":"C1","count":2}],"garrisonLost":{},"storedLossLimit":1000,"housingAfter":1000,"storageAfter":2000}}}]},"home":{"missions":{"available":true,"yardId":"owner","resourceDomain":"overworld","entries":[{"id":"surface-1","yardId":"owner","resourceDomain":"overworld","visible":true,"state":1,"canClaim":true,"requiresPartial":false,"token":"quote-1"}]}}})");}
TSharedPtr<FJsonObject> InfernoFixture(){auto S=Fixture();S->SetStringField("ownYardId","inferno:owner");auto Y=Object(S,"yard");Y->SetStringField("id","inferno:owner");Y->SetStringField("ownerId","owner");Y->SetBoolField("inferno",true);auto M=Object(Object(S,"home"),"missions");M->SetStringField("yardId","inferno:owner");M->SetStringField("resourceDomain","inferno");auto E=Array(M,"entries")[0]->AsObject();E->SetStringField("id","inferno-1");E->SetStringField("yardId","inferno:owner");E->SetStringField("resourceDomain","inferno");return S;}
int main(){
 FView V;V.Snapshot=Fixture();V.BeginBuildingRecycling("building-1");EXPECT(V.Popup=="RecycleBuilding");EXPECT(V.BuildingRecycleQuoteCurrent());EXPECT(V.BuildingRecycleRefundText().Contains("50%"));EXPECT(V.BuildingRecycleLossText().Contains("2 × C1"));EXPECT(V.BuildingRecycleLossText().Contains("not refunded"));EXPECT(V.BuildingRecycleLossText().Contains("1000"));
 const auto OriginalQuote=V.RecycleBuildingQuote;const auto B=V.Building("building-1");auto Current=Object(Object(B,"recycle"),"quote");EXPECT(Current.Get()!=OriginalQuote.Get());
 auto Reordered=MakeShared<FJsonObject>();TArray<FString> Keys;for(const auto& Pair:Current->Values)Keys.Add(FString(*Pair.Key));for(int I=Keys.Num()-1;I>=0;--I)Reordered->SetField(Keys[I],*Current->Values.Find(Keys[I]));Object(B,"recycle")->SetObjectField("quote",Reordered);EXPECT(V.BuildingRecycleQuoteCurrent());
 V.ConfirmBuildingRecycling();EXPECT(V.SentOperation=="recycleBuilding");auto R=Parse(V.SentPayload);EXPECT(String(R,"building")=="building-1");EXPECT(EqualQuoteObjects(Object(R,"expectedQuote"),OriginalQuote));EXPECT(!V.BuildingRecycleQuoteCurrent());EXPECT(!R->HasField("refund"));
 for(int M=0;M<25;++M){V.Reset();V.Snapshot=Fixture();V.BeginBuildingRecycling("building-1");auto B=V.Building("building-1"),S=Object(B,"recycle"),Q=Object(S,"quote");
  if(M==0)Q->SetStringField("building","replacement");if(M==1)Q->SetNumberField("level",3);if(M==2)Q->SetNumberField("type",16);
  if(M==3)Q->SetStringField("resourceDomain","inferno");if(M==4)Object(Q,"refund")->SetNumberField("twigs",0);if(M==5)Object(Q,"nominalRefund")->SetNumberField("putty",99);
  if(M==6)Object(Q,"unlockRefund")->SetNumberField("putty",1);if(M==7)Object(Q,"unlockNominalRefund")->SetNumberField("putty",1);if(M==8)Q->SetStringField("unlockType","C2");if(M==9)Q->SetStringField("unlockJob","new-job");
  if(M==10)Array(Q,"queueLost")[0]->AsObject()->SetStringField("id","replacement-queue");if(M==11)Array(Q,"queueLost")[0]->AsObject()->SetStringField("type","C2");if(M==12)Array(Q,"queueLost")[0]->AsObject()->SetNumberField("count",3);
  if(M==13)Object(Q,"garrisonLost")->SetNumberField("C1",1);if(M==14)Q->SetNumberField("storedLossLimit",1);if(M==15)Q->SetNumberField("housingAfter",2);if(M==16)Q->SetNumberField("storageAfter",2);
  if(M==17)S->SetBoolField("canRecycle",false);if(M==18)V.Snapshot->SetObjectField("battle",MakeShared<FJsonObject>());if(M==19)Object(V.Snapshot,"yard")->SetStringField("id","visitor-yard");if(M==20)V.Popup="Building";if(M==21)V.Busy=true;
  if(M==22)Q->SetStringField("new-quoted-effect","extra");if(M==23)Q->Values.Remove("unlockType");if(M==24)Q->SetStringField("level","2");
  if(M!=21)EXPECT(!V.BuildingRecycleQuoteCurrent());V.ConfirmBuildingRecycling();EXPECT(V.SentOperation.IsEmpty());
 }
 V.Reset();V.Snapshot=Fixture();V.BeginBuildingRecycling("missing");EXPECT(V.Popup.IsEmpty());
 V.Reset();V.Snapshot=Fixture();Object(V.Building("building-1"),"recycle")->SetBoolField("canRecycle",false);V.BeginBuildingRecycling("building-1");EXPECT(V.Popup.IsEmpty());
 for(bool Inferno:{false,true}){V.Reset();V.Snapshot=Inferno?InfernoFixture():Fixture();auto Q=Object(Object(V.Building("building-1"),"recycle"),"quote");Q->SetStringField("resourceDomain",Inferno?"inferno":"overworld");Q->SetStringField("unlockType","C4");Q->SetStringField("unlockJob","job-1");Object(Q,"unlockRefund")->SetNumberField("putty",11);Object(Q,"unlockNominalRefund")->SetNumberField("putty",20);Object(Q,"garrisonLost")->SetNumberField("C1",3);Object(V.Building("building-1"),"recycle")->SetNumberField("storedLost",123);V.BeginBuildingRecycling("building-1");EXPECT(V.BuildingRecycleQuoteCurrent());const auto Text=V.BuildingRecycleRefundText();EXPECT(Text.Contains(Inferno?"Bones":"Twigs"));EXPECT(Text.Contains(Inferno?"Sulfur":"Putty"));EXPECT(Text.Contains("excess will be lost"));EXPECT(Text.Contains("C4 is cancelled"));const auto Lost=V.BuildingRecycleLossText();EXPECT(Lost.Contains("3 × C1"));EXPECT(Lost.Contains("123"));EXPECT(Lost.Contains(Inferno?"Inferno Compound":"Housing"));}
 V.Reset();V.Snapshot=Fixture();V.BeginBuildingRecycling("building-1");auto Storage=Object(V.Building("building-1"),"recycle");Storage->SetNumberField("storedLost",123);EXPECT(V.BuildingRecycleQuoteCurrent());EXPECT(V.BuildingRecycleLossText().Contains("Currently stored: 123"));EXPECT(V.BuildingRecycleLossText().Contains("Maximum loss: 1000"));Storage->SetNumberField("storedLost",999);EXPECT(V.BuildingRecycleQuoteCurrent());Storage->SetNumberField("storedLost",1001);EXPECT(!V.BuildingRecycleQuoteCurrent());V.ConfirmBuildingRecycling();EXPECT(V.SentOperation.IsEmpty());Storage->SetNumberField("storedLost",-1);EXPECT(!V.BuildingRecycleQuoteCurrent());
 // JSON quote comparison is structural and type-sensitive at every depth.
 EXPECT(EqualQuoteObjects(Parse("{\"a\":[1,true,null,{\"b\":\"x\"}]}"),Parse("{\"a\":[1,true,null,{\"b\":\"x\"}]}")));
 EXPECT(!EqualQuoteObjects(Parse("{\"a\":[1,true]}"),Parse("{\"a\":[true,1]}")));EXPECT(!EqualQuoteObjects(Parse("{\"a\":[1]}"),Parse("{\"a\":[1,2]}")));
 for(bool Inferno:{false,true}){V.Reset();V.Snapshot=Inferno?InfernoFixture():Fixture();V.SelectedMission=Inferno?"inferno-1":"surface-1";EXPECT(V.MissionUIVisible());
  EXPECT(V.MissionSkinTexture(1919,1921)==FString(Inferno?"source_client/shapes/1921.png":"source_client/shapes/1919.png"));
  const char* Surface[]={"Twigs","Pebbles","Putty","Goo","Shiny"};const char* Deep[]={"Bones","Coal","Sulfur","Magma","Shiny"};const int Shapes[]={2035,2036,2037,2038,2032};
  for(int I=0;I<5;++I){EXPECT(V.MissionResourceName(V.SelectedMission,I)==FString(Inferno?Deep[I]:Surface[I]));if(Inferno)EXPECT(V.MissionRewardTexture(V.SelectedMission,I)==FString("source_client/shapes/")+FString::FromInt(Shapes[I])+".png");}EXPECT(V.MissionResourceName(V.SelectedMission,-1).IsEmpty());EXPECT(V.MissionRewardTexture(V.SelectedMission,5).IsEmpty());
  V.CollectMission();EXPECT(V.SentOperation=="missionClaim");auto R=Parse(V.SentPayload);EXPECT(String(R,"yard")==FString(Inferno?"inferno:owner":"owner"));EXPECT(!Bool(R,"acceptPartial"));
  for(const char* P:{"MapRoom","MapAttack","MapAbandon","MapRelocate","InfernoMap","InfernoMapAttack"}){V.Popup=P;EXPECT(!V.MissionUIVisible());}V.Popup="";
  auto E=V.Mission(V.SelectedMission);E->SetBoolField("requiresPartial",true);V.ClearCommand();V.CollectMission();EXPECT(V.Popup=="MissionClaim");EXPECT(V.SentOperation.IsEmpty());EXPECT(V.MissionClaimQuoteCurrent());
  V.ConfirmMissionClaim();EXPECT(V.SentOperation=="missionClaim");R=Parse(V.SentPayload);EXPECT(String(R,"yard")==FString(Inferno?"inferno:owner":"owner"));EXPECT(Bool(R,"acceptPartial"));
  V.ClearCommand();V.ConfirmedMissionToken="stale";EXPECT(!V.MissionClaimQuoteCurrent());V.ConfirmMissionClaim();EXPECT(V.SentOperation.IsEmpty());
  V.ConfirmedMissionToken=String(E,"token");auto Captured=Parse(Json(E.ToSharedRef()));V.MissionClaimQuote=Captured;E->SetStringField("yardId","other");EXPECT(!V.MissionClaimQuoteCurrent());V.ConfirmMissionClaim();EXPECT(V.SentOperation.IsEmpty());
  E->SetStringField("yardId",String(Captured,"yardId"));V.Snapshot->SetObjectField("battle",MakeShared<FJsonObject>());EXPECT(!V.MissionUIVisible());
 }
 V.Reset();V.Snapshot=InfernoFixture();Object(V.Snapshot,"yard")->SetStringField("ownerId","rival");EXPECT(!V.MissionUIVisible());Object(V.Snapshot,"yard")->SetStringField("ownerId","owner");Object(V.Snapshot,"yard")->SetStringField("id","inferno:rival");EXPECT(!V.MissionUIVisible());
 V.Reset();V.Snapshot=InfernoFixture();V.Mission("inferno-1")->SetStringField("id","IUC5");EXPECT(V.MissionObjectiveClarification("IUC5")=="Requirement: unlock Balthazar. Reward: 2 Valgos.");EXPECT(V.MissionObjectiveClarification("IUC4").IsEmpty());Object(Object(V.Snapshot,"home"),"missions")->SetStringField("resourceDomain","overworld");V.Mission("IUC5")->SetStringField("resourceDomain","overworld");EXPECT(V.MissionObjectiveClarification("IUC5").IsEmpty());
 std::cout<<Assertions<<" v038 native HUD assertions passed\n";
}
'''
def run(cxx):
 h=HUD.read_text();r=RECYCLE.read_text();i=INFERNO.read_text()
 paths=[HUD,RECYCLE,INFERNO,Path(__file__),ROOT/'Plugins/BackyardMMO/Content/Data/mission-art.json']+list(ADAPTERS.rglob('*.h'))
 before={str(p.relative_to(ROOT)):hashlib.sha256(p.read_bytes()).hexdigest() for p in paths}
 util=['TSharedPtr<FJsonObject> Parse(','TSharedPtr<FJsonObject> Object(','FString String(','double Number(','bool Bool(','TArray<TSharedPtr<FJsonValue>> Array(','FString Json(','FString Count(']
 utilities='namespace BYMUI{'+''.join(member(h,'    '+x) for x in util)
 utilities+='bool EqualQuoteValues(const TSharedPtr<FJsonValue>& A,const TSharedPtr<FJsonValue>& B);\n'+member(h,'    bool EqualQuoteObjects(')+member(h,'    bool EqualQuoteValues(const TSharedPtr<FJsonValue>& A,const TSharedPtr<FJsonValue>& B)\n')+'}\n'
 base=['TSharedPtr<FJsonObject> Home()const','TSharedPtr<FJsonObject> Yard()const','TSharedPtr<FJsonObject> Battle()const','bool ViewingHome()const','TSharedPtr<FJsonObject> Missions()const','TSharedPtr<FJsonObject> Mission(','bool MissionUIVisible()const','bool MissionClaimQuoteCurrent()const','void CollectMission()','void ConfirmMissionClaim()','bool InfernoMission(','FString MissionResourceName(','FString MissionRewardTexture(','FString MissionSkinTexture(','FString MissionObjectiveClarification(']
 methods=''.join(member(h,'    '+x) for x in base)+member(i,'bool ViewingOwnInferno()const')+member(i,'bool ViewingOwnYard()const')
 methods+=''.join(member(r,x) for x in ['TSharedPtr<FJsonObject> BuildingRecycleState(','void BeginBuildingRecycling(','bool BuildingRecycleQuoteCurrent()const','FString RecycleResourceText(','FString BuildingRecycleRefundText()const','FString BuildingRecycleLossText()const','void ConfirmBuildingRecycling()'])
 members=r'''TSharedPtr<FJsonObject> Snapshot,RecycleBuildingQuote,MissionClaimQuote;FString RecycleBuildingId,Popup,SentOperation,SentPayload,SelectedMission,ConfirmedMissionToken;bool Busy=false;
 bool Idle()const{return !Busy;}void ShowPopup(const FString& Name){Popup=Name;}FString MonsterName(const FString& Type)const{return Type;}
 TSharedPtr<FJsonObject> Building(const FString& Id)const{for(auto V:BYMUI::Array(Yard(),"buildings"))if(BYMUI::String(V->AsObject(),"id")==Id)return V->AsObject();return nullptr;}
 void Command(const FString& Op,const TSharedRef<FJsonObject>& R){SentOperation=Op;SentPayload=BYMUI::Json(R);Busy=true;}
 void ClearCommand(){Busy=false;SentOperation.Empty();SentPayload.Empty();}void Reset(){ClearCommand();Popup.Empty();RecycleBuildingId.Empty();RecycleBuildingQuote.Reset();MissionClaimQuote.Reset();}
 '''
 source=COMMON+VIEW+utilities+'struct FView{'+members+methods+'};'+TESTS
 bindings={
  'completed recycling dialog reachable':'else if(Popup==TEXT("RecycleBuilding"))Content=RecycleBuildingDialog();' in h,
  'existing trap dedicated flow preserved':'if(PC->SendCommand(TEXT("recycleTrap"),BYMUI::Json(Request)))' in h,
  'new native action':'BeginBuildingRecycling(Id)' in member(h,'    TSharedRef<SWidget> BuildingDialog()'),
  'live production display beneath bounded consent':'const auto Loss=LiveText([this](){return BuildingRecycleLossText();}' in r,
  'pinned footer below scroll':'Body->AddSlot().FillHeight(1)[Scroll]' in r and 'Body->AddSlot().AutoHeight().Padding(0,8)[Actions]' in r,
  'unavailable reason visible':'RecordLayoutProbe(TEXT("BuildingRecycleReason"),Reason)' in h,
  'Inferno reward helper bound':'Image(MissionRewardTexture(Id,Index),59,45)' in h and 'Name=MissionResourceName(Id,Index)' in h,
  'Inferno XP labeled':'InfernoMission(Id)?TEXT(" Inferno XP")' in h,
  'mission realm refresh key':'FString Key=BYMUI::String(Missions(),TEXT("yardId"))' in h,
  'IUC5 original mismatch explained':'RecordLayoutProbe(TEXT("MissionObjectiveClarification"),Clarification)' in h,
  'original source dock frame2':all(x in h for x in ['MissionSkinTexture(1919,1921)','MissionSkinTexture(1926,1928)','MissionSkinTexture(1945,1946)','MissionSkinTexture(1930,1932)','MissionSkinTexture(1936,1940)','MissionSkinTexture(1935,1939)','MissionSkinTexture(1911,97)','MissionSkinTexture(2567,2570)','MissionSkinTexture(1911,1912)']),
 }
 if not all(bindings.values()):raise RuntimeError(str([k for k,v in bindings.items() if not v]))
 trace=json.loads((ROOT/'Plugins/BackyardMMO/Content/Data/mission-art.json').read_text())['sourceTrace']['sprites']
 shapes={'canvas':(1913,2,1912),'border':(1922,2,1921),'header':(1929,2,1928),'arrow':(1934,3,1932),'toggle':(1941,5,1939),'closed':(1941,6,1940),'footer':(1947,2,1946),'rowOn':(2571,5,97),'rowOff':(2571,6,2570)}
 shapes.update({f'reward{n}':(2039,7+n,2035+n) for n in range(4)})
 for name,(sprite,frame,shape) in shapes.items():
  actual=list(trace[str(sprite)]['frames'][frame-1].values())[0]['id']
  if actual!=shape:raise RuntimeError(f'Original frame mismatch {name}')
  asset=ROOT/f'Plugins/BackyardMMO/SourceAssets/source_client/shapes/{shape}.png'
  if not asset.is_file():raise RuntimeError(f'Missing exact original asset {asset}')
  before[str(asset.relative_to(ROOT))]=hashlib.sha256(asset.read_bytes()).hexdigest();paths.append(asset)
 output=[]
 with tempfile.TemporaryDirectory(prefix='bym-v038-ui-') as temp:
  temp=Path(temp)
  def execute(code,name):
   cpp=temp/(name+'.cpp');exe=temp/name;cpp.write_text(code)
   b=subprocess.run([cxx,'-std=c++17','-O1','-Wall','-Wextra','-Werror','-Wno-misleading-indentation','-I'+str(ADAPTERS),str(cpp),'-o',str(exe)],capture_output=True,text=True)
   if b.returncode:raise RuntimeError(b.stderr)
   return subprocess.run([str(exe)],capture_output=True,text=True)
  result=execute(source,'hud')
  if result.returncode:raise RuntimeError(result.stdout+result.stderr)
  output.append(result.stdout)
  mutations=[('production-loss-ceiling','&&Number(State,TEXT("storedLost"))<=Number(Quote,TEXT("storedLossLimit"))','&&true'),('quote-integrity','&&EqualQuoteObjects(Quote,RecycleBuildingQuote)','&&true'),('recycle-battle','ViewingOwnYard()&&!Battle()&&RecycleBuildingQuote','ViewingOwnYard()&&RecycleBuildingQuote'),('recycle-owner','return ViewingHome()||ViewingOwnInferno();','return true;'),('realm-claim','Request->SetStringField(TEXT("yard"),String(Entry,TEXT("yardId")))','Request->SetStringField(TEXT("yard"),TEXT("owner"))'),('partial-realm','&&BYMUI::String(Current,TEXT("yardId"))==BYMUI::String(MissionClaimQuote,TEXT("yardId"))','&&true'),('inferno-reward-name','InfernoMission(Id)?InfernoNames[Index]:Surface[Index]','InfernoMission(Id)?Surface[Index]:InfernoNames[Index]'),('map-hides-quests','&&Popup!=TEXT("InfernoMap")&&Popup!=TEXT("InfernoMapAttack")','')]
  for name,old,new in mutations:
   changed=source.replace(old,new)
   if changed==source or execute(changed,name).returncode==0:raise RuntimeError('Negative control escaped '+name)
 changed=[str(p.relative_to(ROOT)) for p in paths if hashlib.sha256(p.read_bytes()).hexdigest()!=before[str(p.relative_to(ROOT))]]
 return {'result':'PASS' if not changed else 'INPUTS_CHANGED','assertions':sum(int(re.match(r'(\d+)',x)[1]) for x in output),'behavior_negative_controls':len(mutations),'source_bindings':len(bindings),'exact_original_shape_bindings':len(shapes),'scope':'Actual completed-building quote/consent/text/command helpers and realm-specific mission visibility/claim/partial-consent/resource names/source skin. Slate/transport adapters; no Unreal paint/build.','sha256':before,'inputs_changed':changed,'outputs':output}
if __name__=='__main__':
 p=argparse.ArgumentParser();p.add_argument('--cxx',default='g++');p.add_argument('--record',action='store_true');a=p.parse_args();result=run(a.cxx)
 if a.record:(Path(__file__).parent/'v038-native-ui-results.json').write_text(json.dumps(result,indent=2)+'\n')
 print(json.dumps(result,indent=2))
