#!/usr/bin/env python3
"""Execute the real Creature Carnage HUD time/quote/command and monster-picker
helpers. Clock advance is explicit monotonic elapsed time; no client wall clock.
Slate paint/navigation and the command sink are adapters, not engine execution.
"""
import argparse, hashlib, json, re, subprocess, tempfile
from pathlib import Path
from check_admin_ui import member
from check_admin_controller import COMMON
from check_chaos_ui import VIEW

ROOT=Path(__file__).resolve().parents[2]
RUNTIME=ROOT/'Plugins/BackyardMMO/Source/BackyardMMO'
HUD=RUNTIME/'Private/BYMHUD.cpp';EVENTS=RUNTIME/'Private/BYMHUDCreatureCarnage.inl'
ADAPTERS=Path(__file__).parent/'Adapters'

TESTS=r'''
using namespace BYMUI;
TSharedPtr<FJsonObject> Fixture(){auto S=Parse(R"({"selfId":"owner","ownYardId":"owner","yard":{"id":"owner"},"home":{},"events":{"code":"creatureCarnage","now":1000,"start":900,"end":2000,"nextStart":3000,"startLabel":"HOST START","endLabel":"HOST END","nextStartLabel":"HOST NEXT","calendarEnabled":true,"active":true,"completedStages":0,"enrolled":true,"canParticipate":true,"vorgAvailable":false,"vorgUnlocked":false,"entries":[]},"catalog":{"monsters":[{"id":"C1","sourcePage":1,"sourceOrder":1},{"id":"C16","sourcePage":2,"sourceOrder":16,"sourceBlocked":true},{"id":"C17","sourceBlocked":true},{"id":"C18","sourceFake":true}]},"monsterOptions":{"C1":{"sourceBlocked":false,"unlocked":true},"C16":{"sourceBlocked":false,"unlocked":false},"C17":{"sourceBlocked":true},"C18":{"sourceBlocked":false}}})");
 TArray<TSharedPtr<FJsonValue>> Entries;for(int I=1;I<=10;++I){auto E=Parse(R"({"stage":1,"level":10,"target":"","runStart":900,"generation":1,"attackerShieldUntil":1500,"current":true,"canScout":true,"canInvade":true})");E->SetNumberField("stage",I);E->SetStringField("target",FString("carnage:owner:900:")+FString::FromInt(I));Entries.Add(MakeShared<FJsonValueObject>(E));}Object(S,"events")->SetArrayField("entries",Entries);return S;}
int main(){FView V;V.Reset();V.Snapshot=Fixture();EXPECT(V.CarnageWindowActive());EXPECT(V.CarnageNow()==1000);EXPECT(V.CarnageCalendarText().Contains("16m 40s"));EXPECT(V.CarnageScheduleText()=="Host time: HOST START to HOST END");
 FPlatformTime::Now=130;EXPECT(V.CarnageNow()==1030);EXPECT(V.CarnageCalendarText().Contains("16m 10s"));
 // Replacing the host snapshot resets its sampled epoch, independent of elapsed client uptime.
 V.SampleClock=FPlatformTime::Now;Object(V.Snapshot,"events")->SetNumberField("now",1100);EXPECT(V.CarnageNow()==1100);
 Object(V.Snapshot,"events")->SetNumberField("now",899);EXPECT(!V.CarnageWindowActive());Object(V.Snapshot,"events")->SetNumberField("now",900);EXPECT(V.CarnageWindowActive());Object(V.Snapshot,"events")->SetNumberField("now",2000);EXPECT(!V.CarnageWindowActive());EXPECT(V.CarnageScheduleText()=="Next start, host time: HOST NEXT");
 for(int Stage=1;Stage<=10;++Stage){V.Reset();V.Snapshot=Fixture();V.SelectedCarnageStage=Stage;Object(V.Snapshot,"yard")->SetStringField("id",String(V.CarnageStage(Stage),"target"));EXPECT(V.ViewedCarnageStage()==Stage);EXPECT(V.CarnageStageText(Stage).Contains("next battle"));
  V.ScoutCarnage(Stage);EXPECT(V.SentOperation=="eventScout");auto R=Parse(V.SentPayload);EXPECT(String(R,"event")=="creatureCarnage");EXPECT(Number(R,"stage")==Stage);EXPECT(Number(R,"runStart")==900);EXPECT(Number(R,"generation")==1);EXPECT(String(R,"target")==String(V.CarnageStage(Stage),"target"));EXPECT(!R->HasField("acceptedShieldUntil"));
  V.Busy=false;V.SentOperation.Empty();V.PrepareCarnageAttack(Stage);EXPECT(V.Popup=="EventsAttack");EXPECT(V.CarnageAttackCurrent());V.ConfirmCarnageAttack();EXPECT(V.SentOperation=="eventInvade");R=Parse(V.SentPayload);EXPECT(Number(R,"stage")==Stage);EXPECT(Number(R,"acceptedShieldUntil")==1500);EXPECT(Number(R,"generation")==1);EXPECT(Number(R,"runStart")==900);EXPECT(!R->HasField("reward")&&!R->HasField("now"));
  const auto Sent=V.SentPayload;V.ConfirmCarnageAttack();EXPECT(V.SentPayload==Sent);EXPECT(!V.CarnageAttackCurrent());
 }
 for(int Change=0;Change<15;++Change){V.Reset();V.Snapshot=Fixture();V.PrepareCarnageAttack(1);auto E=V.CarnageStage(1),Event=V.CarnageEvent();
  if(Change==0)E->SetNumberField("generation",2);if(Change==1)E->SetNumberField("runStart",3000);if(Change==2)E->SetStringField("target","carnage:rival:900:1");
  if(Change==3)E->SetNumberField("attackerShieldUntil",1700);if(Change==4)E->SetBoolField("canInvade",false);if(Change==5)Event->SetBoolField("active",false);if(Change==6)Event->SetBoolField("calendarEnabled",false);
  if(Change==7)V.Snapshot->SetObjectField("battle",MakeShared<FJsonObject>());if(Change==8)V.Busy=true;if(Change==9)V.Popup="Events";if(Change==10)V.SelectedCarnageStage=2;
  if(Change==11)FPlatformTime::Now=1100;if(Change==12)Event->SetNumberField("start",1001);if(Change==13)Event->SetArrayField("entries",{});if(Change==14)V.CarnageAttackQuote.Reset();
  EXPECT(!V.CarnageAttackCurrent());V.ConfirmCarnageAttack();EXPECT(V.SentOperation.IsEmpty());
 }
 V.Reset();V.Snapshot=Fixture();V.PrepareCarnageAttack(1);EXPECT(!V.CarnageShieldWarning().IsEmpty());V.SimulationNow=1600;EXPECT(V.CarnageShieldWarning().IsEmpty());V.CarnageEvent()->SetNumberField("now",900);EXPECT(V.CarnageShieldWarning().IsEmpty());
 V.Reset();V.Snapshot=Fixture();EXPECT(!V.CarnageActionAvailable(0,true));EXPECT(!V.CarnageActionAvailable(11,false));V.ScoutCarnage(0);V.PrepareCarnageAttack(11);EXPECT(V.SentOperation.IsEmpty());
 V.Reset();V.Snapshot=Fixture();V.CarnageEvent()->SetBoolField("calendarEnabled",false);EXPECT(V.CarnageCalendarText().Contains("disabled"));V.CarnageEvent()->SetBoolField("calendarEnabled",true);V.CarnageEvent()->SetBoolField("active",false);V.CarnageEvent()->SetNumberField("nextStart",0);EXPECT(V.CarnageCalendarText().Contains("closed"));
 V.Reset();V.Snapshot=Fixture();EXPECT(V.CarnageProgressText().Contains("Defeat all ten"));V.CarnageEvent()->SetBoolField("vorgUnlocked",true);EXPECT(V.CarnageProgressText().Contains("Vorg unlocked"));V.CarnageEvent()->SetBoolField("vorgUnlocked",false);V.CarnageEvent()->SetBoolField("vorgAvailable",true);V.CarnageEvent()->SetBoolField("enrolled",false);EXPECT(V.CarnageProgressText().Contains("available to unlock"));
 V.CarnageEvent()->SetNumberField("completedStages",4);V.OpenCarnage();EXPECT(V.SelectedCarnageStage==5);EXPECT(V.Popup=="Events");V.CarnageEvent()->SetNumberField("completedStages",10);V.OpenCarnage();EXPECT(V.SelectedCarnageStage==10);
 for(const TCHAR* Op:{"eventInfo","eventScout","eventInvade"})for(bool Success:{false,true}){V.Popup="EventsAttack";V.ReceiveCarnageCommandResult(Op,Success);EXPECT(V.Popup.IsEmpty()==(Success&&FString(Op)!="eventInfo"));}V.Popup="Menu";V.ReceiveCarnageCommandResult("eventScout",true);EXPECT(V.Popup=="Menu");
 // Event entitlement changes only host-authorized pickers, never static source catalog bytes.
 for(int Tab:{0,1,2}){V.Reset();V.Snapshot=Fixture();V.ArmyTab=Tab;auto Entries=V.MonsterEntries();EXPECT(Entries.Num()==2);EXPECT(String(Entries[1],"id")=="C16");
  Object(Object(V.Snapshot,"monsterOptions"),"C16")->SetBoolField("sourceBlocked",true);EXPECT(V.MonsterEntries().Num()==1);
  Object(Object(V.Snapshot,"monsterOptions"),"C16")->Values.Remove("sourceBlocked");EXPECT(V.MonsterEntries().Num()==1);
  Object(Object(V.Snapshot,"monsterOptions"),"C16")->SetBoolField("unlocked",true);EXPECT(V.MonsterEntries().Num()==(Tab==0?2:1));
 }
 std::cout<<Assertions<<" Creature Carnage HUD assertions passed\n";
}
'''

def run(cxx):
 h=HUD.read_text();e=EVENTS.read_text()
 paths=[HUD,EVENTS,Path(__file__)]+list(ADAPTERS.rglob('*.h'))
 before={str(p.relative_to(ROOT)):hashlib.sha256(p.read_bytes()).hexdigest() for p in paths}
 funcs=['TSharedPtr<FJsonObject> Parse(','TSharedPtr<FJsonObject> Object(','FString String(','double Number(','bool Bool(','TArray<TSharedPtr<FJsonValue>> Array(','FString Json(','FString Count(','FString Duration(']
 utils='namespace BYMUI{'+''.join(member(h,'    '+x) for x in funcs)
 utils+='bool EqualQuoteValues(const TSharedPtr<FJsonValue>& A,const TSharedPtr<FJsonValue>& B);\n'+member(h,'    bool EqualQuoteObjects(')+member(h,'    bool EqualQuoteValues(const TSharedPtr<FJsonValue>& A,const TSharedPtr<FJsonValue>& B)\n')+'}\n'
 methods=''.join(member(h,'    '+x) for x in ['TSharedPtr<FJsonObject> Yard()const','TSharedPtr<FJsonObject> Battle()const','TSharedPtr<FJsonObject> MonsterOption(','TArray<TSharedPtr<FJsonObject>> MonsterEntries()const'])
 methods+=''.join(member(e,x) for x in ['TSharedPtr<FJsonObject> CarnageEvent()const','TSharedPtr<FJsonObject> CarnageStage(','int32 ViewedCarnageStage()const','double CarnageNow()const','bool CarnageWindowActive()const','FString CarnageCalendarText()const','FString CarnageScheduleText()const','FString CarnageProgressText()const','FString CarnageStageText(','bool CarnageActionAvailable(','TSharedRef<FJsonObject> CarnageStageRequest(','void OpenCarnage()','void ScoutCarnage(','void PrepareCarnageAttack(','bool CarnageAttackCurrent()const','FString CarnageShieldWarning()const','void ConfirmCarnageAttack()','void ReceiveCarnageCommandResult('])
 members=r'''TSharedPtr<FJsonObject> Snapshot,CarnageAttackQuote;FString Popup="Events",SentOperation,SentPayload;int32 SelectedCarnageStage=1,ArmyTab=0;double SampleClock=100,SimulationNow=1000;bool Busy=false,bRefreshPopup=false;
 double ServerNow()const{return SimulationNow;}bool Idle()const{return !Busy;}void ShowPopup(const FString& Name){Popup=Name;}void ClosePopup(){Popup.Empty();}void Command(const FString& Op,const TSharedRef<FJsonObject>& P){SentOperation=Op;SentPayload=BYMUI::Json(P);Busy=true;}
 void Reset(){SampleClock=100;SimulationNow=1000;FPlatformTime::Now=100;Popup="Events";SentOperation.Empty();SentPayload.Empty();Busy=false;CarnageAttackQuote.Reset();}
 '''
 clock='struct FPlatformTime{static inline double Now=100;static double Seconds(){return Now;}};\n'
 source=COMMON+VIEW+clock+utils+'struct FView{'+members+methods+'};'+TESTS
 bindings={
  'native menu entry':'RecordLayoutProbe(TEXT("MenuEvents"),Events)' in member(h,'    TSharedRef<SWidget> MenuDialog()'),
  'exit game preserved':'MenuSessionButton(TEXT("Exit Game"),true)' in member(h,'    TSharedRef<SWidget> MenuDialog()'),
  'scouted yard uses event route':'if(String(Yard(),TEXT("id")).StartsWith(TEXT("carnage:")))' in member(h,'    TSharedRef<SWidget> BattleHeader()') and 'PrepareCarnageAttack(Stage)' in member(h,'    TSharedRef<SWidget> BattleHeader()'),
  'event windows wired':'Content=CarnageDialog();' in h and 'Content=CarnageAttackDialog();' in h,
  'successful real travel closes popup':'ReceiveCarnageCommandResult(PC->LastCommandOperation,PC->bLastCommandSucceeded)' in h,
  'original frame and buttons':'return Frame(Body,780,680)' in e and 'return Frame(Body,570,430)' in e and '.ButtonStyle(&CardStyle)' in e,
  'original event and reward art':'CarnageArtwork(TEXT("start"))' in e and 'CarnageArtwork(TEXT("rewardPortrait"))' in e,
  'pinned actions and scroll':'Body->AddSlot().FillHeight(1)[Content]' in e and 'Body->AddSlot().AutoHeight()[Actions]' in e,
  'explicit shield loss consent':'Attacking removes your remaining backyard damage protection' in e,
  'host calendar display':'return CarnageScheduleText();' in e and 'host server\'s date and time' in e,
  'no client wall clock':'UtcNow' not in e and 'FDateTime' not in e and 'localtime' not in e,
  'earned reward discovery':'ShowArmy(1,TEXT("C16"))' in e,
 }
 if not all(bindings.values()):raise RuntimeError(str([k for k,v in bindings.items() if not v]))
 output=[]
 with tempfile.TemporaryDirectory(prefix='bym-carnage-ui-') as temp:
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
   ('host-epoch','BYMUI::Number(CarnageEvent(),TEXT("now"))','0.'),
   ('closed-window','At<Number(Event,TEXT("end"))','At<=Number(Event,TEXT("end"))'),
   ('quote-integrity','EqualQuoteObjects(Current,CarnageAttackQuote)','true'),
   ('pending-command','return Idle()&&!Battle()&&CarnageWindowActive()','return !Battle()&&CarnageWindowActive()'),
   ('new-event','Request->SetNumberField(TEXT("runStart"),Number(Entry,TEXT("runStart")))','Request->SetNumberField(TEXT("runStart"),900)'),
   ('shield-consent','Current->SetNumberField(TEXT("acceptedShieldUntil"),Number(CarnageStage(SelectedCarnageStage),TEXT("attackerShieldUntil")))','Current->SetNumberField(TEXT("acceptedShieldUntil"),1500)'),
   ('scout-no-claim','Command(TEXT("eventScout"),CarnageStageRequest(Stage))','Command(TEXT("eventInvade"),CarnageStageRequest(Stage))'),
   ('earned-vorg-picker','BYMUI::Bool(Option,TEXT("sourceBlocked"),BYMUI::Bool(M,TEXT("sourceBlocked")))','BYMUI::Bool(M,TEXT("sourceBlocked"))'),
   ('shield-clock','Number(CarnageAttackQuote,TEXT("acceptedShieldUntil"))>ServerNow()','Number(CarnageAttackQuote,TEXT("acceptedShieldUntil"))>CarnageNow()'),
  ]
  for name,old,new in mutations:
   changed=source.replace(old,new)
   if changed==source or execute(changed,name).returncode==0:raise RuntimeError('Negative control escaped '+name)
 changed=[str(p.relative_to(ROOT)) for p in paths if hashlib.sha256(p.read_bytes()).hexdigest()!=before[str(p.relative_to(ROOT))]]
 return {'result':'PASS' if not changed else 'INPUTS_CHANGED','assertions':sum(int(re.match(r'(\d+)',x)[1]) for x in output),'behavior_negative_controls':len(mutations),'source_bindings':len(bindings),'scope':'Actual event host-clock display, current run/target/generation/shield consent, scout/invade dispatch, transition cleanup and earned C16 native picker helpers. Explicit Slate/transport/monotonic-clock adapters; no Unreal rendering/build.','sha256':before,'inputs_changed':changed,'outputs':output}

if __name__=='__main__':
 p=argparse.ArgumentParser();p.add_argument('--cxx',default='g++');p.add_argument('--record',action='store_true');a=p.parse_args();result=run(a.cxx)
 if a.record:(Path(__file__).parent/'carnage-ui-results.json').write_text(json.dumps(result,indent=2)+'\n')
 print(json.dumps(result,indent=2))
