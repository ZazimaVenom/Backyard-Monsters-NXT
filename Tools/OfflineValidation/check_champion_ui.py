#!/usr/bin/env python3
"""Compile actual champion HUD quote, action, consent and rename helpers.

JSON/time/locale, Slate navigation and command transport are explicit substitutes.
Native widget geometry is covered by the included editor test, not this runner.
"""
from __future__ import annotations
import argparse, hashlib, json, os, re, shutil, subprocess, tempfile
from run import PRODUCTION
from pathlib import Path
from check_admin_ui import member
from check_mission_discovery import command_allowlist

ROOT=Path(__file__).resolve().parents[2]
RUNTIME=ROOT/'Plugins/BackyardMMO/Source/BackyardMMO'
HUD=RUNTIME/'Private/BYMHUD.cpp'
ADAPTERS=Path(__file__).parent/'Adapters'

METHODS=['TSharedPtr<FJsonObject> Yard()const','TSharedPtr<FJsonObject> Home()const','TSharedPtr<FJsonObject> Battle()const','bool ViewingHome()const','bool IsAttacking()const',
 'FString MonsterName(','TSharedPtr<FJsonObject> Champions()const','TSharedPtr<FJsonObject> Champion(',
 'TSharedPtr<FJsonObject> ChampionChoice(','TSharedPtr<FJsonObject> ChampionAction(', 'bool ChampionActionAvailable(',
 'FString ChampionPortrait(','FString ChampionName(','FString ChampionActionLabel(','FString ChampionFoodText(',
 'FString ChampionClock(','void ShowChampions(','void PrepareChampionAction(','bool ChampionQuoteCurrent()const',
 'bool ChampionRenameValid()const','void ConfirmChampionAction()','FString ChampionTerms()const','bool ChampionRetreatAvailable(','void RetreatChampion(']

def wiring(s):
    dialog=member(s,'    TSharedRef<SWidget> ChampionDialog()');confirm=member(s,'    TSharedRef<SWidget> ChampionConfirmationDialog()')
    controls=member(s,'    TSharedRef<SWidget> ChampionActionButton(');deploy=member(s,'    TSharedRef<SWidget> ChampionDeploymentEntry()')
    tick=member(s,'    virtual void Tick(');show=member(s,'    void ShowPopup(');close=member(s,'    void ClosePopup()')
    checks={
      'original native frame and button styles': 'return Frame(Body,760,650);' in dialog and 'Button(ChampionActionLabel(Key)' in controls,
      'source artwork aspect helper for stats': 'Portrait=Image(ChampionPortrait(Type,Level),250,250)' in dialog,
      'full body scroll with fixed action footer': 'Body->AddSlot().FillHeight(1)[Scroll]' in dialog and 'Body->AddSlot().AutoHeight()[Footer]' in dialog,
      'all four native page bindings': 'for(int32 Page=0;Page<4;++Page)' in dialog and '[this,Page](){ShowChampions(Page);}' in dialog,
      'five host choice rows remain discoverable': 'Array(Champions(),TEXT("choices"))' in dialog and 'ChampionActionButton(TEXT("raise"),Type)' in dialog,
      'frozen roster uses stable host identity': 'TEXT("ChampionRoster_")+Id' in dialog and 'SelectedChampion=Id;ShowChampions(0)' in dialog,
      'native action captures quote': '[this,Key,Id](){PrepareChampionAction(Key,Id);}' in controls,
      'native action follows host eligibility': '[this,Key,Id](){return ChampionActionAvailable(Key,Id);}' in controls,
      'confirmation invokes actual helper': '[this](){ConfirmChampionAction();}' in confirm,
      'confirmation follows live frozen quote': 'return ChampionQuoteCurrent()&&(!Rename||ChampionRenameValid());' in confirm,
      'release and price terms actually displayed': 'Text(ChampionTerms(),13,Ink,false,540)' in confirm,
      'rename draft stored during typing': 'ChampionRenameDraft=Value.ToString();' in confirm,
      'rename snapshot refresh preserves editor': 'Popup!=TEXT("ChampionConfirm")&&Popup!=TEXT("ChampionRename")' in tick,
      'rename owns world input': 'PC->bChampionNameOpen=Popup==TEXT("ChampionRename");' in tick and 'PC->bChampionNameOpen=Name==TEXT("ChampionRename");' in show and 'bChampionNameOpen=false' in close,
      'deployed champion uses controller selection bridge': 'PC->SelectChampionForDeployment(Id)' in deploy,
      'deploy button uses live host permission and active attack': 'Idle()&&IsAttacking()&&BYMUI::Bool(ChampionAction(TEXT("deploy"),Id),TEXT("allowed"))' in deploy,
      'individual retreat binds actual host quote helper': 'if(ChampionRetreatAvailable(Id))RetreatChampion(Id);' in deploy,
      'raise waits for authoritative individual before naming': 'bNameNewChampionWhenReady&&Popup==TEXT("Champions")' in tick and 'PrepareChampionAction(TEXT("rename"),NewId);' in tick,
      'deployment panel inserts champion controls': '[ChampionDeploymentEntry()]' in member(s,'    void RefreshDeployment()'),
      'completed cage and chamber both open native UI': '==114||BYMUI::Number(Building(SelectedBuilding),TEXT("type"))==119' in tick,
    }
    return [k for k,v in checks.items() if not v],len(checks)

PRELUDE=r'''
#include "CoreMinimal.h"
#include "Serialization/JsonSerializer.h"
#include <iostream>
struct FText{FString Value;static FText AsNumber(int64 v){return {std::to_string(v)};}FString ToString()const{return Value;}};
'''
MEMBERS=r'''
 TSharedPtr<FJsonObject> Snapshot,ChampionQuote;
 FString SelectedChampion,ChampionQuoteKey,ChampionQuoteTarget,ChampionRenameDraft,Popup,SentOperation,SentPayload;
 int32 ChampionPage=0,ChampionReturnPage=0;bool bIdle=true;double Now=1000;
 bool Idle()const{return bIdle;}double ServerNow()const{return Now;}
 // Explicit substitutes for Slate page changes and the owned-controller command sink.
 void ShowPopup(const FString& Name){Popup=Name;if(Name!="ChampionConfirm"&&Name!="ChampionRename")ChampionQuote.Reset();}
 void Command(const FString& Op,const TSharedRef<FJsonObject>& Payload){SentOperation=Op;SentPayload=BYMUI::Json(Payload);bIdle=false;}
 void ClearCommand(){SentOperation.Empty();SentPayload.Empty();bIdle=true;}
'''
TESTS=r'''
using namespace BYMUI;
using FObject=TSharedPtr<FJsonObject>;
FObject Clone(const FObject& O){return Parse(Json(O.ToSharedRef()));}
FObject Action(const FString& Operation,const FString& Id,int Revision,int Price=0){auto a=MakeShared<FJsonObject>(),p=MakeShared<FJsonObject>();a->SetBoolField("allowed",true);a->SetStringField("operation",Operation);a->SetNumberField("shiny",Price);p->SetNumberField("revision",Revision);p->SetNumberField("quoteShiny",Price);p->SetNumberField("feedReadyAt",900);p->SetStringField("id",Id);a->SetObjectField("payload",p);return a;}
FObject Fixture(){auto s=Parse(TEXT(R"({"selfId":"owner","yard":{"id":"owner"},"champions":{"revision":7,"enabled":true,"choices":[],"frozen":[]},"catalog":{"monsters":[{"id":"C1","name":"Pokey"},{"id":"C2","name":"Octo"}]}})"));auto c=Object(s,"champions"),active=MakeShared<FJsonObject>(),actions=MakeShared<FJsonObject>();
 active->SetStringField("id","champ-1");active->SetStringField("type","G1");active->SetStringField("name","Gorgo");active->SetNumberField("level",1);active->SetNumberField("feedReadyAt",900);active->SetNumberField("hp",40000);active->SetNumberField("maxHp",40000);active->SetObjectField("actions",actions);c->SetObjectField("active",active);
 for(const auto& p:std::vector<std::pair<FString,FString>>{{"feed","championFeed"},{"feedShiny","championFeed"},{"evolve","championEvolve"},{"heal","championHeal"},{"rename","championRename"},{"freeze","championFreeze"},{"thaw","championThaw"},{"release","championRelease"},{"deploy","championDeploy"}}){auto a=Action(p.second,"champ-1",7,p.first=="feedShiny"?26:p.first=="evolve"?156:p.first=="heal"?12:0);if(p.first=="feed"||p.first=="feedShiny"){auto food=MakeShared<FJsonObject>();food->SetNumberField("C2",8);a->SetObjectField("feeds",food);Object(a,"payload")->SetBoolField("paid",p.first=="feedShiny");}actions->SetObjectField(p.first,a);}
 TArray<TSharedPtr<FJsonValue>> choices;for(int i=1;i<=5;++i){auto choice=MakeShared<FJsonObject>(),a=Action("championRaise","",7);auto payload=Object(a,"payload");payload->Values.Remove("id");payload->Values.Remove("quoteShiny");payload->Values.Remove("feedReadyAt");FString type="G"+FString::FromInt(i);payload->SetStringField("type",type);choice->SetStringField("type",type);choice->SetStringField("name",i==1?"Gorgo":i==2?"Drull":i==3?"Fomor":i==4?"Korath":"Krallen");a->SetBoolField("allowed",i<=3);if(i>3)a->SetStringField("reason","Original event acquisition is not available here.");choice->SetObjectField("raise",a);choices.Add(MakeShared<FJsonValueObject>(choice));}c->SetArrayField("choices",choices);return s;}
int main(){int assertions=0;
#define CHECK(C) do{++assertions;if(!(C)){std::cerr<<"line "<<__LINE__<<": "<<#C<<'\n';return 1;}}while(false)
FView v;v.Snapshot=Fixture();v.SelectedChampion="champ-1";
CHECK(v.Champion("champ-1"));CHECK(!v.Champion("missing"));CHECK(v.ChampionName("champ-1")=="Gorgo");CHECK(v.ChampionName("G2")=="Drull");
CHECK(v.ChampionPortrait("G1",1)=="monsters/G1_L1-250.png");CHECK(v.ChampionPortrait("G3",6,true)=="monsters/G3_L6-150.png");CHECK(v.ChampionPortrait("G5",6)=="monsters/G5_L6-150.png");
CHECK(v.ChampionFoodText(v.ChampionAction("feed","champ-1"))=="8 Octo");CHECK(v.ChampionClock("champ-1")=="Ready to feed");v.Now=800;CHECK(v.ChampionClock("champ-1").Contains("1m 40s"));v.Now=1000;
for(const FString key:{"feed","feedShiny","evolve","heal","rename","freeze","thaw","release"}){
 v.ClearCommand();v.PrepareChampionAction(key,"champ-1");CHECK(v.ChampionQuoteCurrent());CHECK(v.Popup==(key=="rename"?"ChampionRename":"ChampionConfirm"));
 if(key=="release"){CHECK(v.ChampionTerms().Contains("cannot be undone"));CHECK(v.ChampionTerms().Contains("evolution progress will be lost"));}
 if(key=="feed"){CHECK(v.ChampionTerms().Contains("8 Octo"));CHECK(v.ChampionTerms().Contains("consumed"));}
 if(key=="evolve")CHECK(v.ChampionTerms().Contains("156 Shiny"));
 const auto quote=Clone(Object(v.ChampionQuote,"payload"));if(key=="rename")v.ChampionRenameDraft="  My champion ";
 v.ConfirmChampionAction();CHECK(!v.SentOperation.IsEmpty());auto sent=Parse(v.SentPayload);CHECK(Number(sent,"revision")==7);CHECK(String(sent,"id")=="champ-1");CHECK(Number(sent,"quoteShiny")==Number(quote,"quoteShiny"));CHECK(Number(sent,"feedReadyAt")==900);
 if(key=="rename")CHECK(String(sent,"name")=="My champion");if(key=="feed"||key=="feedShiny")CHECK(Bool(sent,"paid")==(key=="feedShiny"));
 CHECK(!v.ChampionQuoteCurrent());auto first=v.SentPayload;v.ConfirmChampionAction();CHECK(v.SentPayload==first);
}
v.ClearCommand();v.PrepareChampionAction("feedShiny","champ-1");auto original=Clone(v.Snapshot);Object(v.Snapshot,"champions")->SetNumberField("revision",8);CHECK(!v.ChampionQuoteCurrent());v.ConfirmChampionAction();CHECK(v.SentPayload.IsEmpty());v.Snapshot=Clone(original);CHECK(v.ChampionQuoteCurrent());
auto current=v.ChampionAction("feedShiny","champ-1");Object(current,"payload")->SetNumberField("quoteShiny",99);current->SetNumberField("shiny",99);CHECK(Number(v.ChampionQuote,"shiny")==26);CHECK(!v.ChampionQuoteCurrent());v.ConfirmChampionAction();CHECK(v.SentPayload.IsEmpty());v.Snapshot=Clone(original);
Object(v.ChampionAction("feedShiny","champ-1"),"payload")->SetNumberField("feedReadyAt",999);CHECK(!v.ChampionQuoteCurrent());v.Snapshot=Clone(original);Object(v.ChampionAction("feedShiny","champ-1"),"feeds")->SetNumberField("C2",9);CHECK(!v.ChampionQuoteCurrent());v.Snapshot=Clone(original);
v.ChampionAction("feedShiny","champ-1")->SetBoolField("allowed",false);CHECK(!v.ChampionQuoteCurrent());v.Snapshot=Clone(original);Object(v.Snapshot,"yard")->SetStringField("id","rival");CHECK(!v.ChampionQuoteCurrent());v.Snapshot=Clone(original);v.Snapshot->SetObjectField("battle",MakeShared<FJsonObject>());CHECK(!v.ChampionQuoteCurrent());v.Snapshot=Clone(original);
v.Snapshot->Values.Remove("champions");CHECK(!v.ChampionQuoteCurrent());v.Snapshot=Clone(original);
v.PrepareChampionAction("rename","champ-1");for(const FString invalid:{"1234567890123","abcdefghijklmnop"}){v.ChampionRenameDraft=invalid;CHECK(!v.ChampionRenameValid());v.ConfirmChampionAction();CHECK(v.SentPayload.IsEmpty());}
v.ChampionRenameDraft=" ";CHECK(v.ChampionRenameValid());v.ChampionRenameDraft="123456789012";CHECK(v.ChampionRenameValid());v.Snapshot=Clone(original);CHECK(v.ChampionRenameDraft=="123456789012");v.ConfirmChampionAction();CHECK(String(Parse(v.SentPayload),"name")=="123456789012");
v.ClearCommand();v.PrepareChampionAction("release","champ-1");v.ShowChampions(2);CHECK(!v.ChampionQuoteCurrent());CHECK(v.Popup=="Champions");CHECK(v.ChampionPage==2);CHECK(v.SentPayload.IsEmpty());
for(const FString type:{"G1","G2","G3"}){v.ClearCommand();v.PrepareChampionAction("raise",type);CHECK(v.ChampionQuoteCurrent());v.ConfirmChampionAction();CHECK(v.SentOperation=="championRaise");CHECK(String(Parse(v.SentPayload),"type")==type);}
for(const FString type:{"G4","G5"}){v.ClearCommand();v.ShowChampions(3);CHECK(!v.ChampionActionAvailable("raise",type));v.PrepareChampionAction("raise",type);CHECK(!v.ChampionQuote);CHECK(v.Popup=="Champions");v.ConfirmChampionAction();CHECK(v.SentPayload.IsEmpty());}
auto frozen=Clone(v.Champion("champ-1"));frozen->SetStringField("id","frozen-2");frozen->SetStringField("type","G2");frozen->SetStringField("name","Drull");frozen->SetBoolField("frozen",true);Object(frozen,"actions")->SetObjectField("thaw",Action("championThaw","frozen-2",7));TArray<TSharedPtr<FJsonValue>>roster;roster.Add(MakeShared<FJsonValueObject>(frozen));Object(v.Snapshot,"champions")->SetArrayField("frozen",roster);
CHECK(v.Champion("frozen-2"));CHECK(v.ChampionClock("frozen-2").Contains("Frozen"));v.PrepareChampionAction("thaw","frozen-2");CHECK(v.ChampionQuoteCurrent());v.ConfirmChampionAction();CHECK(String(Parse(v.SentPayload),"id")=="frozen-2");
v.ClearCommand();v.Snapshot=Fixture();auto battle=MakeShared<FJsonObject>();battle->SetStringField("attacker","owner");v.Snapshot->SetObjectField("battle",battle);Object(v.Snapshot,"yard")->SetStringField("id","rival");auto retreat=Action("championRetreat","champ-1",7);Object(retreat,"payload")->SetStringField("battle","invasion-1");Object(v.Champion("champ-1"),"actions")->SetObjectField("retreat",retreat);
CHECK(!v.ViewingHome());CHECK(v.ChampionRetreatAvailable("champ-1"));v.RetreatChampion("champ-1");CHECK(v.SentOperation=="championRetreat");CHECK(String(Parse(v.SentPayload),"battle")=="invasion-1");CHECK(!v.ChampionRetreatAvailable("champ-1"));
v.ClearCommand();retreat->SetBoolField("allowed",false);v.RetreatChampion("champ-1");CHECK(v.SentPayload.IsEmpty());retreat->SetBoolField("allowed",true);v.Snapshot->Values.Remove("battle");CHECK(!v.ChampionRetreatAvailable("champ-1"));v.RetreatChampion("champ-1");CHECK(v.SentPayload.IsEmpty());
std::cout<<assertions<<" actual champion HUD helper assertions passed\n";return 0;}
'''

HOST_TESTS=r'''
#include "Tests/BYMChampionTestFixture.h"
int main(){
 int assertions=0;
#define HCHECK(C) do{++assertions;if(!(C)){std::cerr<<"host line "<<__LINE__<<": "<<#C<<'\n';return 1;}}while(false)
 FAutomationTestBase test;BYMChampionTests::FSettingsGuard guard;
 auto execute=[](FBYMSimulation& server,const FString& op,const FString& payload){if(!HostOperationAllowed(op))return FString(TEXT("{\"ok\":false,\"error\":\"Actual controller allowlist rejected operation\"}"));return server.Execute(BYMLabCombatTests::Owner,op,payload);};
 auto save=BYMChampionTests::Homes(test);HCHECK(save);
 FBYMSimulation host;HCHECK(BYMChampionTests::Load(test,host,save));FView view;
 auto refresh=[&](){view.ClearCommand();view.Snapshot=Parse(host.Snapshot(BYMLabCombatTests::Owner,BYMLabCombatTests::Owner));view.Now=Number(view.Snapshot,"now");view.SelectedChampion=String(Object(view.Champions(),"active"),"id");};
 auto submit=[&](const FString& key,const FString& id){view.PrepareChampionAction(key,id);if(!view.ChampionQuoteCurrent()){std::cerr<<"host quote unavailable "<<key<<' '<<Json(view.Champions().ToSharedRef())<<'\n';return false;}view.ConfirmChampionAction();if(view.SentOperation.IsEmpty())return false;const FString reply=execute(host,view.SentOperation,view.SentPayload);if(!Bool(Parse(reply),"ok"))std::cerr<<"host reply "<<reply<<'\n';return Bool(Parse(reply),"ok");};
 refresh();HCHECK(Array(view.Champions(),"choices").Num()==5);
 HCHECK(!view.ChampionActionAvailable("raise","G4"));HCHECK(!view.ChampionActionAvailable("raise","G5"));
 HCHECK(submit("raise","G1"));const FString firstPayload=view.SentPayload;HCHECK(!Bool(Parse(execute(host,"championRaise",firstPayload)),"ok"));
 refresh();const FString id=view.SelectedChampion;HCHECK(!id.IsEmpty());HCHECK(Number(view.Champion(id),"level")==1);
 view.PrepareChampionAction("evolve",id);HCHECK(view.ChampionQuoteCurrent());auto original=Clone(view.Snapshot);
 Object(view.Snapshot,"champions")->SetNumberField("revision",Number(view.Champions(),"revision")+1);HCHECK(!view.ChampionQuoteCurrent());view.ConfirmChampionAction();HCHECK(view.SentPayload.IsEmpty());view.Snapshot=original;
 view.ConfirmChampionAction();HCHECK(Bool(Parse(execute(host,view.SentOperation,view.SentPayload)),"ok"));refresh();HCHECK(Number(view.Champion(id),"level")==2);
 auto persisted=host.Serialize();FBYMSimulation restored;HCHECK(BYMChampionTests::Load(test,restored,persisted));auto reloaded=Parse(restored.Snapshot(BYMLabCombatTests::Owner,BYMLabCombatTests::Owner));HCHECK(String(Object(Object(reloaded,"champions"),"active"),"id")==id);

 BYMChampionTests::Until(host,Number(view.Champion(id),"feedReadyAt")+1);refresh();HCHECK(submit("feed",id));refresh();HCHECK(Number(view.Champion(id),"feeds")==1);
 BYMChampionTests::Until(host,Number(view.Champion(id),"feedReadyAt")+1);refresh();HCHECK(submit("feedShiny",id));refresh();HCHECK(Number(view.Champion(id),"feeds")==2);
 view.PrepareChampionAction("rename",id);view.ChampionRenameDraft="My champion";view.ConfirmChampionAction();HCHECK(Bool(Parse(execute(host,view.SentOperation,view.SentPayload)),"ok"));refresh();HCHECK(view.ChampionName(id)=="My champion");
 view.PrepareChampionAction("rename",id);view.ChampionRenameDraft="  ";view.ConfirmChampionAction();HCHECK(Bool(Parse(execute(host,view.SentOperation,view.SentPayload)),"ok"));refresh();HCHECK(view.ChampionName(id)=="Gorgo");
 HCHECK(submit("freeze",id));refresh();HCHECK(!Object(view.Champions(),"active"));HCHECK(Array(view.Champions(),"frozen").Num()==1);HCHECK(view.Champion(id));
 HCHECK(!view.ChampionActionAvailable("release",id));HCHECK(submit("thaw",id));refresh();HCHECK(view.SelectedChampion==id);
 HCHECK(submit("release",id));refresh();HCHECK(!view.Champion(id));HCHECK(Array(view.Champions(),"frozen").IsEmpty());
 auto deniedSave=BYMChampionTests::Homes(test,false,false,1);FBYMSimulation denied;HCHECK(BYMChampionTests::Load(test,denied,deniedSave));view.Snapshot=Parse(denied.Snapshot(BYMLabCombatTests::Owner,BYMLabCombatTests::Owner));view.ClearCommand();HCHECK(!view.ChampionActionAvailable("raise","G1"));view.PrepareChampionAction("raise","G1");view.ConfirmChampionAction();HCHECK(view.SentPayload.IsEmpty());
 FBYMSimulation combat;HCHECK(BYMChampionTests::Load(test,combat,persisted));HCHECK(Bool(Parse(execute(combat,"invade",TEXT("{\"target\":\"lab-defender\"}"))),"ok"));
 view.ClearCommand();view.Snapshot=Parse(combat.Snapshot(BYMLabCombatTests::Owner,BYMLabCombatTests::Other));view.Now=Number(view.Snapshot,"now");auto deployment=Clone(Object(view.ChampionAction("deploy",id),"payload"));HCHECK(deployment);deployment->SetNumberField("x",124);deployment->SetNumberField("y",23);HCHECK(Bool(Parse(execute(combat,"championDeploy",Json(deployment.ToSharedRef()))),"ok"));
 HCHECK(Bool(Parse(execute(combat,"deploy",TEXT("{\"type\":\"C1\",\"count\":1,\"x\":124,\"y\":23}"))),"ok"));
 view.Snapshot=Parse(combat.Snapshot(BYMLabCombatTests::Owner,BYMLabCombatTests::Other));HCHECK(view.IsAttacking());HCHECK(!view.ViewingHome());HCHECK(view.ChampionRetreatAvailable(id));view.RetreatChampion(id);HCHECK(view.SentOperation=="championRetreat");HCHECK(Bool(Parse(execute(combat,view.SentOperation,view.SentPayload)),"ok"));
 view.ClearCommand();view.Snapshot=Parse(combat.Snapshot(BYMLabCombatTests::Owner,BYMLabCombatTests::Other));HCHECK(view.IsAttacking());HCHECK(!view.ChampionRetreatAvailable(id));HCHECK(!Bool(view.ChampionAction("deploy",id),"allowed"));HCHECK(Array(view.Battle(),"troops").Num()==2);view.RetreatChampion(id);HCHECK(view.SentPayload.IsEmpty());
 HCHECK(Failures==0);std::cout<<assertions<<" actual champion host -> HUD consent -> mutation -> save/reload assertions passed\n";return 0;
}
'''

def run(cxx):
    s=HUD.read_text();failed,count=wiring(s)
    if failed:raise RuntimeError('Champion UI wiring: '+', '.join(failed))
    negatives=['[this,Key,Id](){PrepareChampionAction(Key,Id);}','[this](){ConfirmChampionAction();}','PC->SelectChampionForDeployment(Id)','ChampionRenameDraft=Value.ToString();']
    for old in negatives:
        if not wiring(s.replace(old,'removed_binding'))[0]:raise RuntimeError('Wiring negative control escaped: '+old)
    paths={HUD,Path(__file__).resolve(),RUNTIME/'Public/BYMUILayoutTestFixture.h',RUNTIME.parent/'BackyardMMOEditor/Private/Tests/BYMChampionUILayoutTests.cpp'}|set(ADAPTERS.rglob('*.h'))
    paths.update(RUNTIME/'Private'/name for name in PRODUCTION)
    paths.update((RUNTIME/'Private').glob('BYMSimulation*.inl'));paths.update((RUNTIME/'Private/Tests').glob('*Champion*.h'))
    paths.update({RUNTIME/'Private/Tests/BYMLabCombatFixture.h',RUNTIME/'Private/BYMChampionRules.h',RUNTIME/'Public/BYMSettings.h',RUNTIME/'Private/BYMPlayerController.cpp'})
    paths.update((ROOT/'Plugins/BackyardMMO/Content/Data').glob('*.json'))
    paths={p for p in paths if p.exists()};hashes=lambda:{p.relative_to(ROOT).as_posix():hashlib.sha256(p.read_bytes()).hexdigest() for p in sorted(paths)};before=hashes()
    utils='namespace BYMUI {\n'+''.join(member(s,'    '+x) for x in ['TSharedPtr<FJsonObject> Parse(','TSharedPtr<FJsonObject> Object(','FString String(','double Number(','bool Bool(','TArray<TSharedPtr<FJsonValue>> Array(','FString Json(','FString Count(','FString Duration('])+'}\n'
    code=PRELUDE+utils+'struct FView{'+MEMBERS+''.join(member(s,'    '+x) for x in METHODS)+'};\n'+TESTS
    with tempfile.TemporaryDirectory(prefix='bym-champion-ui-') as tmp:
        tmp=Path(tmp);ad=tmp/'Adapters';shutil.copytree(ADAPTERS,ad);core=ad/'CoreMinimal.h'
        text=core.read_text().replace(' bool IsEmpty()const{return empty();}',' FString TrimStartAndEnd()const{size_t a=find_first_not_of(" \\t\\r\\n");if(a==npos)return {};size_t b=find_last_not_of(" \\t\\r\\n");return substr(a,b-a+1);}\n bool IsEmpty()const{return empty();}',1);core.write_text(text)
        def compile_run(source,name):
            cpp=tmp/(name+'.cpp');exe=tmp/name;cpp.write_text(source)
            b=subprocess.run([cxx,'-std=c++17','-O1','-Wall','-Wextra','-Werror','-Wno-misleading-indentation','-I'+str(ad),str(cpp),'-o',str(exe)],text=True,capture_output=True)
            if b.returncode:raise RuntimeError(b.stderr)
            return subprocess.run([str(exe)],text=True,capture_output=True)
        tested=compile_run(code,'champion_ui')
        if tested.returncode:raise RuntimeError(tested.stdout+tested.stderr)
        old='        if(Number(Captured,TEXT("revision"),-1)!=Number(Champions(),TEXT("revision"),-2))return false;'
        mutation=code.replace(old,'')
        if mutation==code or compile_run(mutation,'stale_revision_bug').returncode==0:raise RuntimeError('Stale champion revision behavioral negative control escaped')
        old='return Idle()&&ViewingHome()&&!Battle()&&BYMUI::Bool(ChampionAction(Key,Id),TEXT("allowed"));'
        mutation=code.replace(old,'return ViewingHome()&&!Battle()&&BYMUI::Bool(ChampionAction(Key,Id),TEXT("allowed"));')
        if mutation==code or compile_run(mutation,'duplicate_bug').returncode==0:raise RuntimeError('Duplicate champion mutation behavioral negative control escaped')
        fields=re.findall(r'^\s*((?:FString|int32|float|bool)\s+\w+\s*=\s*[^;]+;)',(RUNTIME/'Public/BYMSettings.h').read_text(),re.M)
        (tmp/'BYMSettings.h').write_text('#pragma once\n#include "CoreMinimal.h"\nstruct UBYMSettings{\n'+'\n'.join(fields)+'\n};\ntemplate<class T>T* GetMutableDefault(){static T Value;return &Value;}\ntemplate<class T>const T* GetDefault(){return GetMutableDefault<T>();}\n')
        hostcode=PRELUDE+'#include "Tests/BYMChampionTestFixture.h"\n'+utils+'struct FView{'+MEMBERS+''.join(member(s,'    '+x) for x in METHODS)+'};\nFObject_PLACEHOLDER'+HOST_TESTS
        hostcode=hostcode.replace('FObject_PLACEHOLDER','using namespace BYMUI;\nTSharedPtr<FJsonObject> Clone(const TSharedPtr<FJsonObject>& O){return Parse(Json(O.ToSharedRef()));}\n')
        cpp=tmp/'host.cpp';exe=tmp/'host';hostcode=hostcode.replace(HOST_TESTS,command_allowlist()+HOST_TESTS);cpp.write_text(hostcode)
        command=[cxx,'-std=c++17','-O1','-Wall','-Wextra','-Werror','-Wno-misleading-indentation','-Wno-unused-parameter','-I'+str(tmp),'-I'+str(ad),'-I'+str(RUNTIME/'Public'),'-I'+str(RUNTIME/'Private'),str(cpp)]
        compiler=subprocess.run([cxx,'--version'],text=True,capture_output=True,check=True).stdout
        if 'clang' not in compiler.lower():command += ['-Wno-dangling-reference','-Wno-error=range-loop-construct']
        command += [str(RUNTIME/'Private'/name) for name in PRODUCTION]+['-lz','-o',str(exe)]
        print('Compiling real champion simulation plus actual HUD consent and payload helpers...',flush=True)
        compiled=subprocess.run(command,text=True,capture_output=True)
        if compiled.returncode:raise RuntimeError(compiled.stderr)
        env=os.environ.copy();env['BYM_OFFLINE_CONTENT']=str(ROOT/'Plugins/BackyardMMO/Content')
        hosttested=subprocess.run([str(exe)],env=env,text=True,capture_output=True)
        if hosttested.returncode:raise RuntimeError(hosttested.stdout+hosttested.stderr)

    assert hashes()==before,'Champion UI inputs changed during validation'
    return {'result':'PASS','assertions':int(re.search(r'(\d+) actual champion HUD',tested.stdout)[1]),'host_roundtrip_assertions':int(re.search(r'(\d+) actual champion host',hosttested.stdout)[1]),'source_wiring_checks':count,'wiring_negative_controls':len(negatives),'behavior_negative_controls':2,'scope':'Actual production champion HUD identity lookup, copied quote consent/currentness, command payload, explicit irreversible release terms, food/Shiny terms, rename limits/draft, frozen roster and source portrait paths compiled with explicit JSON/time/locale and Slate navigation/command sinks. Synthetic adversarial quote fixtures plus real production host -> HUD -> authoritative raise/feed/paid feed/evolve/rename/freeze/thaw/juice and independent champion retreat through the actual controller RPC allowlist -> save/reload, source event and TH4/Cage gates. Native editor geometry/input fixture included but not run. No Unreal UHT/UBT, renderer, authentication, sockets or Windows packaging execution.','output':tested.stdout+hosttested.stdout,'sha256':before}

if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--cxx',default='g++');p.add_argument('--record',action='store_true');args=p.parse_args();result=run(args.cxx);out=json.dumps(result,indent=2)+'\n'
    if args.record:Path(__file__).with_name('champion-ui-results.json').write_text(out)
    print(out)
