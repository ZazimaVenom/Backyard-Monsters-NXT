#!/usr/bin/env python3
"""Execute production Chaos-quest reward/navigation/claim helpers, with explicit
Slate navigation, command sink and number formatting adapters. No engine paint.
"""
import argparse, hashlib, json, re, subprocess, tempfile
from pathlib import Path
from check_admin_ui import member
from check_admin_controller import COMMON
from check_chaos_ui import VIEW

ROOT=Path(__file__).resolve().parents[2]
RUNTIME=ROOT/'Plugins/BackyardMMO/Source/BackyardMMO'
HUD=RUNTIME/'Private/BYMHUD.cpp'
MISSIONS=RUNTIME/'Private/BYMHUDChaosMissions.inl'
CHAOS=RUNTIME/'Private/BYMHUDChaos.inl'
ADAPTERS=Path(__file__).parent/'Adapters'

TESTS=r'''
using namespace BYMUI;
TSharedPtr<FJsonObject> Fixture(const FString& Type="decoy"){
 auto S=Parse(R"({"selfId":"owner","ownYardId":"owner","yard":{"id":"owner"},"home":{"chaos":{"definitions":{"decoy":{"name":"Marilyn Monstroe"},"jars":{"name":"Candy Jars"},"vacuum":{"name":"Loot-O-Tron 5000"}}},"missions":{"available":true,"yardId":"owner","resourceDomain":"surface","entries":[{"id":"SW4","yardId":"owner","resourceDomain":"surface","visible":true,"state":1,"canClaim":true,"requiresPartial":false,"token":"host-quote","weaponType":"decoy","weaponLevel":5,"nominalWeapons":1,"acceptedWeapons":1,"weaponReason":"","rules":{"siege_decoy_level":1,"siege_vacuum_level":5,"siege_jars_level":10}}]}}})");
 Array(Object(Object(S,"home"),"missions"),"entries")[0]->AsObject()->SetStringField("weaponType",Type);return S;
}
int main(){FView V;
 const char* Names[]={"Marilyn Monstroe","Loot-O-Tron 5000","Candy Jars"};int N=0;
 for(const TCHAR* Type:{"decoy","vacuum","jars"}){
  V.Reset();V.Snapshot=Fixture(Type);EXPECT(V.MissionWeaponType("SW4")==FString(Type));EXPECT(V.MissionWeaponNavigationAvailable("SW4"));
  const auto E=V.Mission("SW4");const FString Rule=FString("siege_")+Type+"_level";
  EXPECT(V.MissionWeaponProgressText("SW4").Contains(Names[N++]));EXPECT(V.MissionWeaponProgressText("SW4").Contains(FString("to Level ")+Count(Number(Object(E,"rules"),*Rule))+". Current level: 5."));
  for(int Level:{0,1,5,10}){E->SetNumberField("weaponLevel",Level);auto Reward=V.MissionWeaponRewardText("SW4");EXPECT(Reward.Contains("1 × "));EXPECT(Reward.Contains(V.ChaosName(Type)));
   EXPECT(Level>0?Reward.Contains(FString("Level ")+Count(Level)+" · ready to deploy"):Reward.Contains("Uses your researched level"));
   EXPECT(V.MissionWeaponProgressText("SW4").Contains(FString("Current level: ")+Count(Level)+"."));}
  for(bool Research:{true,false}){V.Popup="MissionInfo";V.SelectedChaosWeapon="different";V.OpenMissionWeaponBuilding("SW4",Research);EXPECT(V.Popup=="Chaos");EXPECT(V.SelectedChaosWeapon==FString(Type));EXPECT(V.ChaosResearchTab==Research);EXPECT(V.SentOperation.IsEmpty());}
  V.Popup="MissionInfo";V.CollectMission();EXPECT(V.SentOperation=="missionClaim");auto R=Parse(V.SentPayload);EXPECT(String(R,"id")=="SW4");EXPECT(String(R,"yard")=="owner");EXPECT(String(R,"token")=="host-quote");EXPECT(!Bool(R,"acceptPartial"));EXPECT(!R->HasField("weaponType")&&!R->HasField("weaponLevel")&&!R->HasField("reward"));
  V.Reset();V.Snapshot=Fixture(Type);E->SetBoolField("canClaim",false); // Use a new snapshot below: old record cannot alter it.
  auto Blocked=V.Mission("SW4");Blocked->SetBoolField("canClaim",false);Blocked->SetStringField("weaponReason","Deploy your stocked weapon first.");V.CollectMission();EXPECT(V.SentOperation.IsEmpty());EXPECT(V.MissionWeaponRewardText("SW4").Contains("1 × "));
  for(int Change=0;Change<8;++Change){V.Reset();V.Snapshot=Fixture(Type);
   if(Change==0)V.Busy=true;if(Change==1)Object(V.Snapshot,"yard")->SetStringField("id","rival");
   if(Change==2)V.Snapshot->SetObjectField("battle",MakeShared<FJsonObject>());if(Change==3)V.Mission("SW4")->SetStringField("resourceDomain","inferno");
   if(Change==4)Object(Object(V.Snapshot,"home"),"missions")->SetBoolField("available",false);if(Change==5)V.Popup="InfernoMap";
   if(Change==6)V.Mission("SW4")->SetStringField("weaponType","forged");if(Change==7)Object(Object(V.Snapshot,"home"),"missions")->SetArrayField("entries",{});
   const auto Before=V.Popup;EXPECT(!V.MissionWeaponNavigationAvailable("SW4"));V.OpenMissionWeaponBuilding("SW4",true);EXPECT(V.Popup==Before);EXPECT(V.SelectedChaosWeapon.IsEmpty());EXPECT(V.SentOperation.IsEmpty());
  }
 }
 V.Reset();V.Snapshot=Fixture();V.Mission("SW4")->Values.Remove("rules");EXPECT(V.MissionWeaponProgressText("SW4")=="Current research level: 5.");
 V.Reset();V.Snapshot=Fixture();V.Mission("SW4")->Values.Remove("weaponType");EXPECT(V.MissionWeaponType("SW4").IsEmpty());EXPECT(V.MissionWeaponRewardText("SW4").IsEmpty());EXPECT(V.MissionWeaponProgressText("SW4").IsEmpty());
 std::cout<<Assertions<<" Chaos mission HUD assertions passed\n";
}
'''

def run(cxx):
 h=HUD.read_text();m=MISSIONS.read_text();c=CHAOS.read_text()
 paths=[HUD,MISSIONS,CHAOS,Path(__file__)]+list(ADAPTERS.rglob('*.h'))
 before={str(p.relative_to(ROOT)):hashlib.sha256(p.read_bytes()).hexdigest() for p in paths}
 utils='namespace BYMUI{'+''.join(member(h,'    '+x) for x in ['TSharedPtr<FJsonObject> Parse(','TSharedPtr<FJsonObject> Object(','FString String(','double Number(','bool Bool(','TArray<TSharedPtr<FJsonValue>> Array(','FString Json(','FString Count(','FString PlainText('])+'}\n'
 methods=''.join(member(h,'    '+x) for x in ['TSharedPtr<FJsonObject> Home()const','TSharedPtr<FJsonObject> Yard()const','TSharedPtr<FJsonObject> Battle()const','bool ViewingHome()const','TSharedPtr<FJsonObject> Missions()const','TSharedPtr<FJsonObject> Mission(','bool MissionUIVisible()const','bool InfernoMission(','void CollectMission()'])
 methods+=''.join(member(c,x) for x in ['TSharedPtr<FJsonObject> Chaos()const','TSharedPtr<FJsonObject> ChaosDefinition(','FString ChaosName('])
 methods+=''.join(member(m,x) for x in ['FString MissionWeaponType(','FString MissionWeaponRewardText(','FString MissionWeaponProgressText(','bool MissionWeaponNavigationAvailable(','void OpenMissionWeaponBuilding('])
 members=r'''TSharedPtr<FJsonObject> Snapshot,MissionClaimQuote;FString Popup,SelectedMission="SW4",ConfirmedMissionToken,SelectedChaosWeapon,SentOperation,SentPayload;bool Busy=false,ChaosResearchTab=false;
 bool Idle()const{return !Busy;}void ShowPopup(const FString& Name){Popup=Name;}void Command(const FString& Op,const TSharedRef<FJsonObject>& P){SentOperation=Op;SentPayload=BYMUI::Json(P);Busy=true;}
 void Reset(){Popup="MissionInfo";SelectedChaosWeapon.Empty();SentOperation.Empty();SentPayload.Empty();Busy=false;}
 '''
 source=COMMON+VIEW+utils+'struct FView{'+members+methods+'};'+TESTS
 bindings={
  'weapon reward precedes generic resource strip':'if(!MissionWeaponType(Id).IsEmpty())return MissionWeaponRewards(Id);' in member(h,'    TSharedRef<SWidget> MissionRewards('),
  'weapon details integrated':'AddMissionWeaponDetails(Id,Details);' in member(h,'    TSharedRef<SWidget> MissionInfoDialog()'),
  'live researched level':'return MissionWeaponRewardText(Id);' in m,
  'host blocked reason':'return String(Mission(Id),TEXT("weaponReason"));' in m,
  'original weapon portrait':'ChaosPortrait(Type)' in m and 'String(Entry,TEXT("imageTexture"))' in m,
  'no production/stock mutation':'Command(' not in member(m,'void OpenMissionWeaponBuilding('),
  'separate lab factory navigation':'OpenMissionWeaponBuilding(Id,true)' in m and 'OpenMissionWeaponBuilding(Id,false)' in m,
  'pinned collect footer':'Body->AddSlot().FillHeight(1)[Scroll]' in member(h,'    TSharedRef<SWidget> MissionInfoDialog()') and 'Body->AddSlot().AutoHeight().Padding(0,6,0,0)[Actions]' in member(h,'    TSharedRef<SWidget> MissionInfoDialog()'),
 }
 if not all(bindings.values()):raise RuntimeError(str([k for k,v in bindings.items() if not v]))
 output=[]
 with tempfile.TemporaryDirectory(prefix='bym-chaos-mission-ui-') as temp:
  temp=Path(temp)
  def execute(code,name):
   cpp=temp/(name+'.cpp');exe=temp/name;cpp.write_text(code)
   build=subprocess.run([cxx,'-std=c++17','-O1','-Wall','-Wextra','-Werror','-Wno-misleading-indentation','-I'+str(ADAPTERS),str(cpp),'-o',str(exe)],capture_output=True,text=True)
   if build.returncode:raise RuntimeError(build.stderr)
   return subprocess.run([str(exe)],capture_output=True,text=True)
  result=execute(source,'helpers')
  if result.returncode:raise RuntimeError(result.stdout+result.stderr)
  output.append(result.stdout)
  mutations=[
   ('current-research','Number(Entry,TEXT("weaponLevel"))','1.'),
   ('pending-command','return Idle()&&MissionUIVisible()','return MissionUIVisible()'),
   ('realm-guard','&&!InfernoMission(Id)',''),
   ('selected-weapon','SelectedChaosWeapon=MissionWeaponType(Id);','SelectedChaosWeapon=TEXT("decoy");'),
   ('selected-building','ChaosResearchTab=Research;','ChaosResearchTab=!Research;'),
   ('claim-availability','!Bool(Entry,TEXT("canClaim"))','false'),
   ('claim-realm','Request->SetStringField(TEXT("yard"),String(Entry,TEXT("yardId")))','Request->SetStringField(TEXT("yard"),TEXT("rival"))'),
  ]
  for name,old,new in mutations:
   changed=source.replace(old,new)
   if changed==source or execute(changed,name).returncode==0:raise RuntimeError('Negative control escaped '+name)
 changed=[str(p.relative_to(ROOT)) for p in paths if hashlib.sha256(p.read_bytes()).hexdigest()!=before[str(p.relative_to(ROOT))]]
 return {'result':'PASS' if not changed else 'INPUTS_CHANGED','assertions':sum(int(re.match(r'(\d+)',x)[1]) for x in output),'behavior_negative_controls':len(mutations),'source_bindings':len(bindings),'scope':'Actual Chaos quest reward/progress/navigation and mission claim helpers; explicit Slate/command adapters, no engine rendering/build.','sha256':before,'inputs_changed':changed,'outputs':output}

if __name__=='__main__':
 p=argparse.ArgumentParser();p.add_argument('--cxx',default='g++');p.add_argument('--record',action='store_true');a=p.parse_args();result=run(a.cxx)
 if a.record:(Path(__file__).parent/'chaos-mission-ui-results.json').write_text(json.dumps(result,indent=2)+'\n')
 print(json.dumps(result,indent=2))
