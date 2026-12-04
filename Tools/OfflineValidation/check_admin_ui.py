#!/usr/bin/env python3
"""Compile production admin HUD state/input helpers with explicit Slate/controller substitutes.

Does not execute native Unreal rendering, authentication, sockets, disk persistence or UHT/UBT.
The included editor layout test is the native engine acceptance test.
"""
from __future__ import annotations
import argparse, hashlib, json, re, shutil, subprocess, tempfile
from pathlib import Path

ROOT=Path(__file__).resolve().parents[2]
RUNTIME=ROOT/'Plugins/BackyardMMO/Source/BackyardMMO'
HUD=RUNTIME/'Private/BYMHUD.cpp'
ADAPTERS=Path(__file__).parent/'Adapters'

def member(source,signature):
    start=source.index(signature);opening=source.index('{',start);depth=1;cursor=opening+1
    while depth:
        depth+=(source[cursor]=='{')-(source[cursor]=='}');cursor+=1
    return source[start:cursor]+'\n'

def wiring(s):
    menu=member(s,'    TSharedRef<SWidget> MenuDialog()');dialog=member(s,'    TSharedRef<SWidget> AdminDialog()')
    show=member(s,'    void ShowPopup(');tick=member(s,'    virtual void Tick(')
    checks={
      'host-only menu entry': 'if(AdminAvailable())' in menu and 'TEXT("Server Admin")' in menu,
      'second open guard': 'if(Name==TEXT("ServerAdmin")&&!AdminAvailable())return;' in show,
      'dialog guard': 'if(!AdminAvailable())return SNullWidget::NullWidget;' in dialog,
      'original source-art frame': 'return Frame(Body,900,690);' in dialog and 'DialogBody(TEXT("WORLD SERVER"))' in dialog,
      'live count and cap': 'return AdminCounterText();' in dialog,
      'separate online roster': 'return AdminRosterText();' in dialog,
      'input commit dispatch': 'Commit==ETextCommit::OnEnter)RunAdminCommand(Value.ToString())' in dialog,
      'enter retains typing focus': '.ClearKeyboardFocusOnCommit(false)' in dialog,
      'retention gap is explicit': 'firstSequence' in member(s,'    void RefreshAdminActivity('),
      'input history binding': 'AdminRecallCommand(-1)' in dialog and 'AdminRecallCommand(1)' in dialog,
      'command result bounded scroll': '.HeightOverride(90)[SNew(SScrollBox)' in dialog and '[Result]]' in dialog,
      'stable fixed input/footer': 'Body->AddSlot().AutoHeight()[SNew(SHorizontalBox)' in dialog and 'Body->AddSlot().AutoHeight()[Shortcuts]' in dialog,
      'stable panel through gameplay replies': 'if(Popup==TEXT("ServerAdmin"))' in tick and 'SeenCommand=PC->CommandRevision;SelectedBuilding=PC->SelectedBuilding;' in tick,
      'console owns world input': 'PC->bHostAdminOpen=Popup==TEXT("ServerAdmin")&&AdminAvailable();' in tick,
      'activity polling exists': 'PollAdminSnapshot();' in tick,
      'pause is feed-only': 'PollAdminSnapshot' not in member(s,'    void ToggleAdminFeedPause()'),
      'close clears private view': 'if(Popup==TEXT("ServerAdmin"))ResetAdminView();' in member(s,'    void ClosePopup()'),
      'input typing does not use gameplay RPC': 'SendCommand(' not in member(s,'    void RunAdminCommand('),
      'snapshot updates never rebuild input': 'AdminInput' not in member(s,'    void ReceiveAdminSnapshot(') and 'RefreshPopup' not in member(s,'    void ReceiveAdminSnapshot('),
      'feed bounded to 200 rendered events': 'Rows.Num()-200' in member(s,'    void RefreshAdminActivity('),
    }
    return [k for k,v in checks.items() if not v],len(checks)

PRELUDE=r'''
#include "CoreMinimal.h"
#include "Serialization/JsonSerializer.h"
#include <iostream>
#undef WITH_DEV_AUTOMATION_TESTS
#define WITH_DEV_AUTOMATION_TESTS 0
struct FText{FString Value;static FText FromString(const FString&v){return {v};}static FText GetEmpty(){return{};}static FText AsNumber(int64 v){return{FString::Printf("%lld",static_cast<long long>(v))};}FString ToString()const{return Value;}};
struct FLinearColor{int Value=0;FLinearColor()=default;explicit FLinearColor(int v):Value(v){}};
struct FPlatformTime{static inline double Now=0;static double Seconds(){return Now;}};
namespace EFocusCause{enum Type{SetDirectly};}
struct SEditableTextBox{FText Value;FText GetText()const{return Value;}void SetText(FText v){Value=v;}};
struct SScrollBox{
 TArray<FString> Rows;float Offset=0;int Clears=0,Ends=0;
 struct Slot{SScrollBox*Owner;Slot&Padding(int,int=0){return *this;}void operator[](const FString&s){Owner->Rows.Add(s);}};
 Slot AddSlot(){return{this};}float GetScrollOffset()const{return Offset;}void SetScrollOffset(float v){Offset=v;}
 void ScrollToEnd(){++Ends;Offset=10000;}void ClearChildren(){Rows.Reset();++Clears;}
};
struct FSlateApplication{static inline int Focuses=0;static bool IsInitialized(){return true;}static FSlateApplication&Get(){static FSlateApplication a;return a;}void SetKeyboardFocus(const TSharedPtr<SEditableTextBox>&,EFocusCause::Type){++Focuses;}};
struct ABYMPlayerController{
 bool Eligible=true;int Reads=0,Commands=0;FString Snapshot,Response=TEXT("{\"ok\":true,\"message\":\"done\"}"),LastCommand;
 bool CanUseHostAdmin()const{return Eligible;}FString GetHostAdminSnapshot(){++Reads;return Snapshot;}
 FString ExecuteHostAdminCommand(const FString&s){++Commands;LastCommand=s;return Response;}
};
'''
MEMBERS=r'''
 TSharedPtr<ABYMPlayerController> PC;
 TSharedPtr<FJsonObject> AdminSnapshot;TSharedPtr<SScrollBox> AdminFeed;TSharedPtr<SEditableTextBox> AdminInput;
 FString Popup,AdminError,AdminCommandResult,AdminDraft;TArray<FString> AdminHistory;
 int32 AdminHistoryIndex=0,AdminFilter=0;int64 AdminClearSequence=0,AdminRenderedSequence=-1;double NextAdminPoll=0;
 bool bAdminFeedPaused=false,bAdminAutoScroll=true,bAdminCommandFailed=false;
 FString Text(const FString&s,int,FLinearColor,bool,float){return s;}
 void ClosePopup(){Popup.Empty();ResetAdminView();}
'''
TESTS=r'''
FString Fixture(int Online,int Events){auto s=MakeShared<FJsonObject>();s->SetBoolField("ok",true);s->SetNumberField("online",Online);s->SetNumberField("maxPlayers",100);s->SetNumberField("bots",1000);s->SetNumberField("accounts",333);s->SetNumberField("uptime",3661);s->SetNumberField("nextSaveIn",120);s->SetBoolField("joinsLocked",false);TArray<TSharedPtr<FJsonValue>>p,e;
for(int i=0;i<Online;++i){auto a=MakeShared<FJsonObject>();a->SetStringField("username","Player"+FString::FromInt(i));a->SetNumberField("connectedSeconds",61);p.Add(MakeShared<FJsonValueObject>(a));}
for(int i=1;i<=Events;++i){auto a=MakeShared<FJsonObject>();a->SetNumberField("sequence",i);a->SetNumberField("time",3601+i);a->SetStringField("category",i%3==0?"bot":i%3==1?"player":"save");a->SetStringField("actor","Player");a->SetStringField("message","Activity"+FString::FromInt(i));e.Add(MakeShared<FJsonValueObject>(a));}
s->SetArrayField("players",p);s->SetArrayField("events",e);s->SetNumberField("latestSequence",Events);FString j;FJsonSerializer::Serialize(s,TJsonWriterFactory<>::Create(&j));return j;}
int main(){int assertions=0;
#define CHECK(C) do{++assertions;if(!(C)){std::cerr<<"line "<<__LINE__<<": "<<#C<<'\n';return 1;}}while(false)
FView v;auto p=MakeShared<ABYMPlayerController>();v.PC=p;p->Snapshot=Fixture(2,3);v.AdminFeed=MakeShared<SScrollBox>();v.AdminInput=MakeShared<SEditableTextBox>();
CHECK(v.AdminAvailable());v.PC.Reset();CHECK(!v.AdminAvailable());v.PC=p;
v.PollAdminSnapshot();CHECK(p->Reads==0);v.Popup="ServerAdmin";p->Eligible=false;v.PollAdminSnapshot();CHECK(p->Reads==0);CHECK(v.Popup.IsEmpty());CHECK(!v.AdminSnapshot);
p->Eligible=true;v.Popup="ServerAdmin";v.AdminFeed=MakeShared<SScrollBox>();v.AdminInput=MakeShared<SEditableTextBox>();v.PollAdminSnapshot();CHECK(p->Reads==1);CHECK(v.AdminCounterText().Contains("2 / 100"));CHECK(v.AdminCounterText().Contains("Rival bots: 1000"));CHECK(v.AdminStatusText().Contains("1h 1m"));CHECK(v.AdminRosterText().Contains("Player1"));CHECK(v.AdminFeed->Rows.Num()==3);CHECK(v.AdminFeed->Rows[0].Contains("01:00:02"));
FPlatformTime::Now=.99;v.PollAdminSnapshot();CHECK(p->Reads==1);FPlatformTime::Now=1.;v.PollAdminSnapshot();CHECK(p->Reads==2);CHECK(v.AdminFeed->Clears==1);
auto input=v.AdminInput.Get();v.AdminInput->SetText(FText::FromString("ban unfinished"));v.ToggleAdminFeedPause();p->Snapshot=Fixture(50,9);FPlatformTime::Now=2;v.PollAdminSnapshot();CHECK(p->Reads==3);CHECK(v.AdminCounterText().Contains("50 / 100"));CHECK(v.AdminRosterText().Contains("Player49"));CHECK(v.AdminFeed->Rows.Num()==3);CHECK(v.AdminInput.Get()==input);CHECK(v.AdminInput->GetText().ToString()=="ban unfinished");
v.ToggleAdminFeedPause();CHECK(v.AdminFeed->Rows.Num()==9);v.SetAdminFilter(1);CHECK(v.AdminFeed->Rows.Num()==3);CHECK(v.AdminFeed->Rows[0].Contains("player"));v.SetAdminFilter(3);CHECK(v.AdminFeed->Rows.Num()==3);CHECK(v.AdminFeed->Rows[0].Contains("bot"));v.SetAdminFilter(2);CHECK(v.AdminFeed->Rows.Num()==3);CHECK(v.AdminFeed->Rows[0].Contains("save"));v.SetAdminFilter(500);CHECK(v.AdminFilter==3);v.SetAdminFilter(-1);CHECK(v.AdminFilter==0);
v.bAdminAutoScroll=false;v.AdminFeed->Offset=42;int follows=v.AdminFeed->Ends;v.ReceiveAdminSnapshot(Fixture(3,300));CHECK(v.AdminFeed->Rows.Num()==201);CHECK(v.AdminFeed->Rows[1].Contains("Activity101"));CHECK(v.AdminFeed->Rows.Last().Contains("Activity300"));CHECK(v.AdminFeed->Offset==42);CHECK(v.AdminFeed->Ends==follows);CHECK(v.AdminInput.Get()==input);
v.ClearAdminActivity();CHECK(v.AdminClearSequence==300);CHECK(v.AdminFeed->Rows.Num()==1);CHECK(BYMUI::Array(v.AdminSnapshot,"events").Num()==300);v.ReceiveAdminSnapshot(Fixture(4,301));CHECK(v.AdminFeed->Rows.Num()==1);CHECK(v.AdminFeed->Rows[0].Contains("Activity301"));
v.ToggleAdminFeedPause();v.ClearAdminActivity();CHECK(v.AdminFeed->Rows.IsEmpty());v.ReceiveAdminSnapshot(Fixture(5,302));CHECK(v.AdminCounterText().Contains("5 / 100"));CHECK(v.AdminFeed->Rows.IsEmpty());v.ToggleAdminFeedPause();CHECK(v.AdminFeed->Rows.Num()==1);CHECK(v.AdminFeed->Rows[0].Contains("Activity302"));
v.ReceiveAdminSnapshot("broken");CHECK(v.AdminError.Contains("invalid"));CHECK(v.AdminCounterText().Contains("5 / 100"));v.ReceiveAdminSnapshot("{\"ok\":false,\"error\":\"host denied\"}");CHECK(v.AdminError=="host denied");v.ReceiveAdminSnapshot(Fixture(6,303));CHECK(v.AdminError.IsEmpty());
v.RunAdminCommand("");CHECK(p->Commands==0);v.RunAdminCommand(FString::ChrN(513,'x'));CHECK(p->Commands==0);CHECK(v.bAdminCommandFailed);v.RunAdminCommand("ban Name\nquit");CHECK(p->Commands==0);v.RunAdminCommand("ban Name\twhy");CHECK(p->Commands==0);
p->Eligible=false;v.RunAdminCommand("save");CHECK(p->Commands==0);p->Eligible=true;v.RunAdminCommand("  help  ");CHECK(p->Commands==1);CHECK(p->LastCommand=="help");CHECK(v.AdminCommandResult.Contains("> help\ndone"));CHECK(v.AdminInput->GetText().ToString().IsEmpty());CHECK(v.AdminHistory.Num()==1);CHECK(v.NextAdminPoll==0);CHECK(FSlateApplication::Focuses==1);
v.RunAdminCommand("help");CHECK(v.AdminHistory.Num()==1);p->Response="{\"ok\":false,\"error\":\"not found\"}";v.RunAdminCommand("account Missing");CHECK(v.AdminCommandResult.Contains("not found"));CHECK(v.bAdminCommandFailed);CHECK(v.AdminHistory.Num()==2);
v.AdminInput->SetText(FText::FromString("draft command"));v.AdminRecallCommand(-1);CHECK(v.AdminInput->GetText().ToString()=="account Missing");v.AdminRecallCommand(-1);CHECK(v.AdminInput->GetText().ToString()=="help");v.AdminRecallCommand(-1);CHECK(v.AdminInput->GetText().ToString()=="help");v.AdminRecallCommand(1);v.AdminRecallCommand(1);CHECK(v.AdminInput->GetText().ToString()=="draft command");v.AdminRecallCommand(1);CHECK(v.AdminInput->GetText().ToString()=="draft command");
for(int i=0;i<100;++i)v.RunAdminCommand("account Player"+FString::FromInt(i));CHECK(v.AdminHistory.Num()==64);CHECK(v.AdminHistory[0]=="account Player36");CHECK(v.AdminHistory.Last()=="account Player99");
p->Response="invalid";v.RunAdminCommand("status");CHECK(v.AdminCommandResult.Contains("Invalid host command response"));CHECK(v.bAdminCommandFailed);
auto bounded=BYMUI::Parse(Fixture(1,3));bounded->SetNumberField("firstSequence",50);bounded->SetNumberField("latestSequence",55);v.AdminClearSequence=0;FString boundedJson;FJsonSerializer::Serialize(bounded,TJsonWriterFactory<>::Create(&boundedJson));v.ReceiveAdminSnapshot(boundedJson);CHECK(v.AdminFeed->Rows[0].Contains("Earlier session events"));CHECK(v.AdminFeed->Rows.Num()==4);
v.ResetAdminView();CHECK(!v.AdminSnapshot);CHECK(!v.AdminFeed);CHECK(!v.AdminInput);CHECK(v.AdminHistory.IsEmpty());CHECK(v.AdminCommandResult.IsEmpty());CHECK(v.AdminClearSequence==0);
std::cout<<assertions<<" actual admin HUD helper assertions passed\n";return 0;}
'''

METHODS=['bool AdminAvailable()const','FString AdminCounterText()const','FString AdminStatusText()const','FString AdminRosterText()const','bool AdminEventVisible(','FString AdminEventText(','void RefreshAdminActivity(','void SetAdminFilter(','void ToggleAdminFeedPause()','void ClearAdminActivity()','void ReceiveAdminSnapshot(','void PollAdminSnapshot()','void AdminRecallCommand(','void RunAdminCommand(','void ResetAdminView()']

def run(cxx):
    s=HUD.read_text();failed,count=wiring(s)
    if failed:raise RuntimeError('Admin UI wiring: '+', '.join(failed))
    negatives=[('if(AdminAvailable())\n        {\n            const auto Admin=', 'if(true)\n        {\n            const auto Admin='),('if(Name==TEXT("ServerAdmin")&&!AdminAvailable())return;',''),('Commit==ETextCommit::OnEnter)RunAdminCommand(Value.ToString())','false)RunAdminCommand(Value.ToString())'),('PC->bHostAdminOpen=Popup==TEXT("ServerAdmin")&&AdminAvailable();','PC->bHostAdminOpen=false;')]
    for old,new in negatives:
        if old not in s or not wiring(s.replace(old,new,1))[0]:raise RuntimeError('Required wiring negative control escaped: '+old)
    paths={HUD,Path(__file__).resolve(),RUNTIME/'Public/BYMUILayoutTestFixture.h',RUNTIME.parent/'BackyardMMOEditor/Private/Tests/BYMAdminUILayoutTests.cpp'}|set(ADAPTERS.rglob('*.h'))
    hashes=lambda:{p.relative_to(ROOT).as_posix():hashlib.sha256(p.read_bytes()).hexdigest() for p in sorted(paths)}
    before=hashes()
    utils='namespace BYMUI { const FLinearColor Ink(1),Muted(2),Red(3),Green(4);\n'+''.join(member(s,'    '+x) for x in ['TSharedPtr<FJsonObject> Parse(','FString String(','double Number(','bool Bool(','TArray<TSharedPtr<FJsonValue>> Array(','FString Count(','FString Duration('])+'}\n'
    code=PRELUDE+utils+'struct FView{'+MEMBERS+''.join(member(s,'    '+x) for x in METHODS)+'};\n'+TESTS
    with tempfile.TemporaryDirectory(prefix='bym-admin-ui-') as tmp:
        tmp=Path(tmp);ad=tmp/'Adapters';shutil.copytree(ADAPTERS,ad)
        core=ad/'CoreMinimal.h';text=core.read_text().replace(' bool IsEmpty()const{return empty();}',' FString TrimStartAndEnd()const{size_t a=find_first_not_of(" \\t\\r\\n");if(a==npos)return {};size_t b=find_last_not_of(" \\t\\r\\n");return substr(a,b-a+1);}\n bool IsEmpty()const{return empty();}',1);core.write_text(text)
        def compile_run(source,name):
            cpp=tmp/(name+'.cpp');exe=tmp/name;cpp.write_text(source)
            b=subprocess.run([cxx,'-std=c++17','-O1','-Wall','-Wextra','-Werror','-Wno-misleading-indentation','-I'+str(ad),str(cpp),'-o',str(exe)],text=True,capture_output=True)
            if b.returncode:raise RuntimeError(b.stderr)
            return subprocess.run([str(exe)],text=True,capture_output=True)
        tested=compile_run(code,'admin_ui')
        if tested.returncode:raise RuntimeError(tested.stdout+tested.stderr)
        # A feed-pause bug must be caught by the live-count test, not merely a source-string check.
        mutation=code.replace('        AdminSnapshot=State;AdminError.Empty();RefreshAdminActivity();','        if(bAdminFeedPaused)return;AdminSnapshot=State;AdminError.Empty();RefreshAdminActivity();')
        if mutation==code or compile_run(mutation,'pause_bug').returncode==0:raise RuntimeError('Pause-stales-live-count behavioral negative control escaped')
        mutation=code.replace('        if(!AdminAvailable())return;\n        const FString CommandText=', '        const FString CommandText=')
        if mutation==code or compile_run(mutation,'guard_bug').returncode==0:raise RuntimeError('Remote command guard behavioral negative control escaped')
    assert hashes()==before,'Admin UI inputs changed during validation'
    return {'result':'PASS','assertions':int(re.search(r'(\d+) actual admin HUD',tested.stdout)[1]),'source_wiring_checks':count,'wiring_negative_controls':len(negatives),'behavior_negative_controls':2,'scope':'Production admin HUD availability, polling, counters, player roster, filtering, bounded feed, pause/clear/scroll, command dispatch/results/history and cleanup compiled with explicit Slate/controller/time/JSON substitutes. Native editor geometry/input fixture included but not run; no Unreal render/build/authentication/save/network execution.','output':tested.stdout,'sha256':before}

if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--cxx',default='g++');p.add_argument('--record',action='store_true');args=p.parse_args();result=run(args.cxx);out=json.dumps(result,indent=2)+'\n'
    if args.record:Path(__file__).with_name('admin-ui-results.json').write_text(out)
    print(out)
