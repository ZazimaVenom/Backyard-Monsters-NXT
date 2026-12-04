#!/usr/bin/env python3
"""Exercise the actual mission discovery, consent, host claim and transport paths.

Production simulation and codec are compiled intact; controller enrichment and
small HUD selection/action methods are extracted verbatim. Engine APIs and Slate
command/popup sinks are explicit substitutes. This is not a native Unreal run.
"""
from __future__ import annotations
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import tempfile

from run import PRODUCTION
from check_construction_discovery import (
    ROOT, RUNTIME, ADAPTERS, CONTROLLER, HUD, PRELUDE,
    controller_fields, production_parts,
)


def member(source: str, signature: str) -> str:
    start = source.index(signature)
    opening = source.index('{', start)
    depth = 1
    cursor = opening + 1
    # These deliberately small member bodies have no braces inside strings or
    # comments. Reject such a future edit instead of changing the extracted code.
    while depth:
        char = source[cursor]
        if char == '{': depth += 1
        if char == '}': depth -= 1
        cursor += 1
    return source[start:cursor] + '\n'


def hud_methods() -> str:
    source = HUD.read_text()
    signatures = [
        '    TSharedPtr<FJsonObject> Yard()const',
        '    TSharedPtr<FJsonObject> Home()const',
        '    TSharedPtr<FJsonObject> Shop()const',
        '    TSharedPtr<FJsonObject> Battle()const',
        '    bool ViewingHome()const',
        '    TSharedPtr<FJsonObject> Missions()const',
        '    TSharedPtr<FJsonObject> Mission(const FString& Id)const',
        '    TArray<TSharedPtr<FJsonObject>> MissionEntries()const',
        '    FString PriorityMissionId()const',
        '    TArray<TSharedPtr<FJsonObject>> MissionMenuEntries()const',
        '    bool MissionUIVisible()const',
        '    bool MissionClaimQuoteCurrent()const',
        '    void CollectMission()',
        '    void ConfirmMissionClaim()',
        '    TSharedPtr<FJsonObject> Decoration(int32 Type)const',
    ]
    return '\n'.join(member(source, signature) for signature in signatures)


def command_allowlist() -> str:
    declaration = re.search(r'    static const TSet<FString> Allowed\{.*?\};', CONTROLLER.read_text(), re.S)
    if not declaration:
        raise RuntimeError('The actual controller command allowlist declaration changed')
    # The shared portable TSet adapter has no initializer-list constructor.
    # Supply that container operation only inside this extracted snippet;
    # preserve the production declaration and leave frozen shared adapters alone.
    return '''namespace MissionCommandGate {
template<class T> struct TSet : ::TSet<T> {
    TSet(std::initializer_list<T> Values) { for(const T& Value : Values) this->Add(Value); }
};
static bool HostOperationAllowed(const FString& Operation) {
''' + declaration.group(0) + '\nreturn Allowed.Contains(Operation);\n}\n}\nusing MissionCommandGate::HostOperationAllowed;\n'


CLASSES = r'''
class ABYMPlayerController {
__LOCAL_FIELDS__
public:
 FString StatusMessage;
 FString EnrichSnapshotLocally(const FString& Json);
};
struct FClientMenus {
 TSharedPtr<FJsonObject> Snapshot, MissionClaimQuote;
 FString Popup, SelectedMission, ConfirmedMissionToken;
 FString SentOperation, SentPayload;
 int32 BuildGroup=2, BuildPage=0, DecorationCategory=0;
 // Explicit substitutes for Slate navigation and the owned-controller RPC sink.
 void ShowPopup(const FString& Name){Popup=Name;}
 void Command(const FString& Operation,const TSharedPtr<FJsonObject>& Request){
   SentOperation=Operation;SentPayload=WriteJson(Request.ToSharedRef());
 }
 void ClearCommand(){SentOperation.Empty();SentPayload.Empty();}
__HUD_METHODS__
 TArray<int32> ConstructionCards(){using namespace BYMUI;
__CONSTRUCTION__
 }
};
'''


TESTS = r'''
using FObject=TSharedPtr<FJsonObject>;
using FArray=TArray<TSharedPtr<FJsonValue>>;
static int Assertions=0,TransportFrames=0;
#define EXPECT(value) do {++Assertions;if(!(value)){std::cerr<<"Assertion "<<Assertions<<" failed at line "<<__LINE__<<": "<<#value<<'\n';return 1;}}while(false)
static bool Accepted(const FString& Reply){return BYMUI::Bool(ReadJson(Reply),TEXT("ok"));}
static FObject FindMission(const FObject& Snapshot,const FString& Id){
 for(const auto& V:BYMUI::Array(BYMUI::Object(BYMUI::Object(Snapshot,TEXT("home")),TEXT("missions")),TEXT("entries")))
  if(BYMUI::String(V->AsObject(),TEXT("id"))==Id)return V->AsObject();
 return nullptr;
}
static FObject SavedYard(const FObject& Save,const FString& Id){
 for(const auto& V:BYMUI::Array(Save,TEXT("yards")))if(BYMUI::String(V->AsObject(),TEXT("id"))==Id)return V->AsObject();return nullptr;
}
static bool HasMission(const TArray<FObject>& Entries,const FString& Id){
 for(const auto& E:Entries)if(BYMUI::String(E,TEXT("id"))==Id)return true;return false;
}
static FString Request(const FObject& Quote,bool Partial){
 FObject P=MakeShared<FJsonObject>();P->SetStringField(TEXT("id"),BYMUI::String(Quote,TEXT("id")));
 P->SetStringField(TEXT("token"),BYMUI::String(Quote,TEXT("token")));P->SetBoolField(TEXT("acceptPartial"),Partial);return WriteJson(P.ToSharedRef());
}
static double Wallet(const FObject& Snapshot,const TCHAR* Resource){return BYMUI::Number(BYMUI::Object(BYMUI::Object(Snapshot,TEXT("home")),TEXT("resources")),Resource);}
static double Earned(const FObject& Snapshot){return BYMUI::Number(BYMUI::Object(BYMUI::Object(Snapshot,TEXT("home")),TEXT("experience")),TEXT("earned"));}
static void ContentPath(const FString& Path){
#if defined(_WIN32)
 _putenv_s("BYM_OFFLINE_CONTENT",*Path);
#else
 setenv("BYM_OFFLINE_CONTENT",*Path,1);
#endif
}
static FObject RoundTrip(const FString& Raw,FString& Baseline,std::ofstream& Frames){
 BYMNetworkSnapshot::FEncoded Frame;FString Error,Decoded=Baseline;
 if(!BYMNetworkSnapshot::Encode(Raw,Baseline,true,true,Frame,Error))throw std::runtime_error("Actual mission state encode failed");
 if(Frame.bHasUpdate&&!BYMNetworkSnapshot::Decode(Frame,Baseline,Decoded,Error))throw std::runtime_error("Actual mission state decode failed");
 FObject Row=MakeShared<FJsonObject>();Row->SetStringField(TEXT("before"),Raw);Row->SetStringField(TEXT("after"),Decoded);
 Row->SetNumberField(TEXT("encodedBytes"),Frame.Bytes.Num());Frames<<*WriteJson(Row.ToSharedRef())<<'\n';
 Baseline=Raw;++TransportFrames;return ReadJson(Decoded);
}
static void Refresh(FClientMenus& UI,ABYMPlayerController& Controller,const FObject& Raw){UI.Snapshot=ReadJson(Controller.EnrichSnapshotLocally(WriteJson(Raw.ToSharedRef())));}
int main(int argc,char** argv){
 if(argc!=5)return 2;
 using namespace BYMUI;
 std::ofstream Frames(argv[1]);
 const FString OriginalContent=std::getenv("BYM_OFFLINE_CONTENT");
 GetMutableDefault<UBYMSettings>()->RivalBotCount=0;
 FBYMSimulation Sim;FString Error;const FString Owner=TEXT("mission-discovery"),Rival=TEXT("mission-visitor");
 EXPECT(Sim.Initialize(nullptr,Error));EXPECT(Sim.AddPlayer(Owner,TEXT("Mission discovery"),Error));EXPECT(Sim.AddPlayer(Rival,TEXT("Mission visitor"),Error));
 EXPECT(HostOperationAllowed(TEXT("missionClaim")));EXPECT(!HostOperationAllowed(TEXT("missionGrant")));
 FString Baseline;FObject Raw=RoundTrip(Sim.Snapshot(Owner,FString()),Baseline,Frames);
 const FObject Missions=Object(Object(Raw,TEXT("home")),TEXT("missions"));
 EXPECT(Missions.IsValid());EXPECT(Bool(Missions,TEXT("available")));EXPECT(!Object(Raw,TEXT("yard"))->HasField(TEXT("missions")));
 ABYMPlayerController Controller;FClientMenus UI;Refresh(UI,Controller,Raw);
 EXPECT(Controller.StatusMessage.IsEmpty());EXPECT(UI.MissionUIVisible());EXPECT(UI.MissionMenuEntries().Num()>0);
 const TArray<int32> Buildings={5,8,9,10,11,12,13,14,15,16};const auto Cards=UI.ConstructionCards();
 EXPECT(Cards.Num()==Buildings.Num());for(int32 Index=0;Index<Buildings.Num();++Index)EXPECT(Cards[Index]==Buildings[Index]);
 UI.BuildPage=1;const auto PageTwo=UI.ConstructionCards();EXPECT(PageTwo.Num()==5);EXPECT(PageTwo[0]==26);EXPECT(PageTwo[1]==51);EXPECT(PageTwo[2]==116);EXPECT(PageTwo[3]==133);EXPECT(PageTwo[4]==134);UI.BuildPage=0;
 int32 Ready=0,Pending=0;bool SeenPending=false;double LastReady=-1,LastPending=-1;
 for(const auto& Entry:UI.MissionEntries()){
  const FString Id=String(Entry,TEXT("id"));const auto Authority=FindMission(Raw,Id);EXPECT(Authority.IsValid());
  EXPECT(String(Entry,TEXT("token"))==String(Authority,TEXT("token")));
  EXPECT(String(Entry,TEXT("reason"))==String(Authority,TEXT("reason")));
  for(const TCHAR* Key:{TEXT("state"),TEXT("xp"),TEXT("nominalMonsters"),TEXT("acceptedMonsters"),TEXT("lostMonsters"),TEXT("monsterLevel"),TEXT("housingPerMonster")})EXPECT(Number(Entry,Key)==Number(Authority,Key));
  for(const TCHAR* Key:{TEXT("visible"),TEXT("canClaim"),TEXT("requiresPartial")})EXPECT(Bool(Entry,Key)==Bool(Authority,Key));
  EXPECT(!String(Entry,TEXT("name")).IsEmpty());EXPECT(!String(Entry,TEXT("description")).IsEmpty());
  EXPECT(!String(Entry,TEXT("iconTexture")).IsEmpty());EXPECT(!String(Entry,TEXT("imageTexture")).IsEmpty());
  EXPECT(Object(Entry,TEXT("rewards")).IsValid());
  if(Number(Entry,TEXT("state"))==1){EXPECT(!SeenPending);EXPECT(Number(Entry,TEXT("order"))>=LastReady);LastReady=Number(Entry,TEXT("order"));++Ready;}
  else {SeenPending=true;EXPECT(Number(Entry,TEXT("order"))>=LastPending);LastPending=Number(Entry,TEXT("order"));++Pending;}
 }
 EXPECT(Ready==static_cast<int32>(Number(Missions,TEXT("readyCount"))));EXPECT(Ready>0);
 EXPECT(UI.PriorityMissionId().IsEmpty());EXPECT(UI.MissionMenuEntries().Num()==Ready+FMath::Min(10,Pending));
 EXPECT(!HasMission(UI.MissionEntries(),TEXT("CR1"))); // Existing Locker still waits for claimed Town Hall mission.
 EXPECT(!HasMission(UI.MissionEntries(),TEXT("C8"))); // Blocked original Shiny tutorial reward stays unavailable.
 EXPECT(!HasMission(UI.MissionEntries(),TEXT("C15")));
 EXPECT(Object(UI.Missions(),TEXT("ui")).IsValid());EXPECT(Object(UI.Missions(),TEXT("presentation")).IsValid());
 // Full client readiness gate is exercised before attempting real host claims.
 UI.SelectedMission=TEXT("T1");EXPECT(UI.Mission(TEXT("T1")).IsValid());EXPECT(!Bool(UI.Mission(TEXT("T1")),TEXT("canClaim")));
 UI.CollectMission();EXPECT(UI.SentOperation.IsEmpty());
 UI.SelectedMission=TEXT("absent-mission");UI.CollectMission();EXPECT(UI.SentOperation.IsEmpty());
 UI.SelectedMission=TEXT("CR3");const auto HousingReward=UI.Mission(UI.SelectedMission);EXPECT(Bool(HousingReward,TEXT("canClaim")));
 for(const TCHAR* Popup:{TEXT("MapRoom"),TEXT("MapAttack"),TEXT("MapAbandon"),TEXT("MapRelocate")}){UI.Popup=Popup;EXPECT(!UI.MissionUIVisible());UI.CollectMission();EXPECT(UI.SentOperation.IsEmpty());}
 UI.Popup=TEXT("MissionInfo");
 const FString RawBeforeClaim=WriteJson(Raw.ToSharedRef());
 const double BeforeTwigs=Wallet(Raw,TEXT("twigs")),BeforeEarned=Earned(Raw);
 UI.CollectMission();EXPECT(UI.SentOperation==TEXT("missionClaim"));EXPECT(HostOperationAllowed(UI.SentOperation));EXPECT(!Bool(ReadJson(UI.SentPayload),TEXT("acceptPartial")));
 EXPECT(Accepted(Sim.Execute(Owner,UI.SentOperation,UI.SentPayload)));
 const FString ReplayedPayload=UI.SentPayload;
 Raw=RoundTrip(Sim.Snapshot(Owner,FString()),Baseline,Frames);Refresh(UI,Controller,Raw);
 EXPECT(!UI.Mission(TEXT("CR3")).IsValid());EXPECT(!HasMission(UI.MissionMenuEntries(),TEXT("CR3")));
 EXPECT(Wallet(Raw,TEXT("twigs"))==BeforeTwigs+Number(Object(HousingReward,TEXT("rewards")),TEXT("twigs")));
 EXPECT(Earned(Raw)==BeforeEarned+Number(HousingReward,TEXT("xp")));
 // Claim additional real starter completions to cross the real Silo capacity;
 // do not alter initial balances or assume the starter is already full.
 for(const TCHAR* Id:{TEXT("S1"),TEXT("CR2"),TEXT("T2")}){
  UI.SelectedMission=Id;UI.ClearCommand();const auto Reward=UI.Mission(Id);EXPECT(Bool(Reward,TEXT("canClaim")));
  const double PriorTwigs=Wallet(Raw,TEXT("twigs")),NominalTwigs=Number(Object(Reward,TEXT("rewards")),TEXT("twigs"));
  UI.CollectMission();EXPECT(UI.SentOperation==TEXT("missionClaim"));EXPECT(Accepted(Sim.Execute(Owner,UI.SentOperation,UI.SentPayload)));
  Raw=RoundTrip(Sim.Snapshot(Owner,FString()),Baseline,Frames);Refresh(UI,Controller,Raw);
  EXPECT(Wallet(Raw,TEXT("twigs"))==PriorTwigs+NominalTwigs);EXPECT(!UI.Mission(Id).IsValid());
 }
 EXPECT(Wallet(Raw,TEXT("twigs"))>Number(Object(Raw,TEXT("home")),TEXT("storageCapacity")));
 EXPECT(!Accepted(Sim.Execute(Owner,TEXT("missionClaim"),ReplayedPayload)));
 EXPECT(Wallet(ReadJson(Sim.Snapshot(Owner,FString())),TEXT("twigs"))==Wallet(Raw,TEXT("twigs")));
 UI.ClearCommand();UI.SelectedMission=TEXT("CR3");UI.CollectMission();EXPECT(UI.SentOperation.IsEmpty());
 FBYMSimulation Reloaded;EXPECT(Reloaded.Initialize(Sim.Serialize(),Error));
 Raw=RoundTrip(Reloaded.Snapshot(Owner,FString()),Baseline,Frames);Refresh(UI,Controller,Raw);EXPECT(!UI.Mission(TEXT("CR3")).IsValid());
 EXPECT(!Accepted(Reloaded.Execute(Owner,TEXT("missionClaim"),ReplayedPayload)));
 // Only the authenticated owner's home can carry private mission progress.
 const FObject Visiting=ReadJson(Reloaded.Snapshot(Owner,Rival));Refresh(UI,Controller,Visiting);
 EXPECT(!Object(Visiting,TEXT("yard"))->HasField(TEXT("missions")));EXPECT(!UI.MissionUIVisible());
 const FObject ReverseVisit=ReadJson(Reloaded.Snapshot(Rival,Owner));
 EXPECT(!Object(ReverseVisit,TEXT("yard"))->HasField(TEXT("missions")));EXPECT(FindMission(ReverseVisit,TEXT("CR3")).IsValid());
 UI.SelectedMission=TEXT("S1");UI.CollectMission();EXPECT(UI.SentOperation.IsEmpty());
 Refresh(UI,Controller,Raw);UI.Snapshot->SetObjectField(TEXT("battle"),MakeShared<FJsonObject>());
 EXPECT(!UI.MissionUIVisible());UI.CollectMission();EXPECT(UI.SentOperation.IsEmpty());
 // The host independently rejects a ready mission during a real invasion,
 // even if a client reuses the valid peaceful-yard quote and bypasses the UI.
 EXPECT(Accepted(Reloaded.Execute(Owner,TEXT("train"),TEXT("{\"type\":\"C1\",\"count\":1}"))));
 Reloaded.Tick(Number(Raw,TEXT("now"))+60.,0.f);
 const auto PeacefulC18=FindMission(ReadJson(Reloaded.Snapshot(Owner,FString())),TEXT("C18"));EXPECT(Bool(PeacefulC18,TEXT("canClaim")));
 FObject Invasion=MakeShared<FJsonObject>();Invasion->SetStringField(TEXT("target"),Rival);
 EXPECT(Accepted(Reloaded.Execute(Owner,TEXT("invade"),WriteJson(Invasion.ToSharedRef()))));
 const auto Fighting=RoundTrip(Reloaded.Snapshot(Owner,FString()),Baseline,Frames);Refresh(UI,Controller,Fighting);
 EXPECT(!Bool(UI.Missions(),TEXT("available")));EXPECT(!UI.MissionUIVisible());
 EXPECT(String(FindMission(Fighting,TEXT("C18")),TEXT("token"))==String(PeacefulC18,TEXT("token")));
 const double FightingGoo=Wallet(Fighting,TEXT("goo"));
 EXPECT(!Accepted(Reloaded.Execute(Owner,TEXT("missionClaim"),Request(PeacefulC18,false))));
 EXPECT(Wallet(ReadJson(Reloaded.Snapshot(Owner,FString())),TEXT("goo"))==FightingGoo);
 // Test the real file loader, not a manually cleared metadata cache.
 for(int Index=2;Index<=3;++Index){ContentPath(FString(argv[Index]));ABYMPlayerController Missing;FClientMenus MissingUI;
  MissingUI.Snapshot=ReadJson(Missing.EnrichSnapshotLocally(RawBeforeClaim));EXPECT(MissingUI.Snapshot.IsValid());
  EXPECT(!Bool(MissingUI.Missions(),TEXT("available")));EXPECT(!String(MissingUI.Missions(),TEXT("reason")).IsEmpty());
  EXPECT(Missing.StatusMessage==String(MissingUI.Missions(),TEXT("reason")));
  EXPECT(!MissingUI.MissionUIVisible());MissingUI.SelectedMission=TEXT("CR3");MissingUI.CollectMission();EXPECT(MissingUI.SentOperation.IsEmpty());
  Missing.StatusMessage=TEXT("A later command status");Missing.EnrichSnapshotLocally(RawBeforeClaim);EXPECT(Missing.StatusMessage==TEXT("A later command status"));
 }
 ContentPath(OriginalContent);
 const FObject Unknown=ReadJson(RawBeforeClaim);FObject UnknownMission=MakeShared<FJsonObject>();UnknownMission->SetStringField(TEXT("id"),TEXT("not-in-original-catalog"));
 UnknownMission->SetNumberField(TEXT("state"),1);UnknownMission->SetBoolField(TEXT("visible"),true);UnknownMission->SetBoolField(TEXT("canClaim"),true);
 FArray UnknownEntries=Array(Object(Object(Unknown,TEXT("home")),TEXT("missions")),TEXT("entries"));UnknownEntries.Add(MakeShared<FJsonValueObject>(UnknownMission));
 Object(Object(Unknown,TEXT("home")),TEXT("missions"))->SetArrayField(TEXT("entries"),UnknownEntries);
 Refresh(UI,Controller,Unknown);EXPECT(!UI.MissionUIVisible());EXPECT(!Bool(UI.Mission(TEXT("not-in-original-catalog")),TEXT("canClaim")));
 UI.SelectedMission=TEXT("not-in-original-catalog");UI.CollectMission();EXPECT(UI.SentOperation.IsEmpty());
 // Malicious local presentation metadata cannot replace host state or consent.
 ContentPath(FString(argv[4]));ABYMPlayerController Altered;FClientMenus AlteredUI;AlteredUI.Snapshot=ReadJson(Altered.EnrichSnapshotLocally(RawBeforeClaim));
 EXPECT(AlteredUI.MissionUIVisible());const auto AlteredCR3=AlteredUI.Mission(TEXT("CR3"));const auto OriginalCR3=FindMission(ReadJson(RawBeforeClaim),TEXT("CR3"));
 EXPECT(Number(AlteredCR3,TEXT("state"))==Number(OriginalCR3,TEXT("state")));EXPECT(String(AlteredCR3,TEXT("token"))==String(OriginalCR3,TEXT("token")));
 EXPECT(Bool(AlteredCR3,TEXT("canClaim"))==Bool(OriginalCR3,TEXT("canClaim")));EXPECT(Number(AlteredCR3,TEXT("xp"))==Number(OriginalCR3,TEXT("xp")));
 ContentPath(OriginalContent);
 // A real source Town Hall reward opens the irreversible partial-claim flow.
 FBYMSimulation GiftSeed;EXPECT(GiftSeed.Initialize(nullptr,Error));EXPECT(GiftSeed.AddPlayer(TEXT("gift-owner"),TEXT("Gift owner"),Error));
 FObject GiftSave=GiftSeed.Serialize();FObject GiftYard=SavedYard(GiftSave,TEXT("gift-owner"));EXPECT(GiftYard.IsValid());bool FoundTown=false;
 for(const auto& V:Array(GiftYard,TEXT("buildings"))){const auto B=V->AsObject();if(Number(B,TEXT("type"))==14){B->SetNumberField(TEXT("level"),4);B->SetNumberField(TEXT("targetLevel"),4);B->SetNumberField(TEXT("hp"),42000);FoundTown=true;}}
 EXPECT(FoundTown);FBYMSimulation Gifts;EXPECT(Gifts.Initialize(GiftSave,Error));
 ABYMPlayerController GiftController;FClientMenus GiftUI;FString GiftBaseline;FObject GiftRaw;
 for(const TCHAR* Id:{TEXT("C13"),TEXT("C14")}){
  GiftRaw=ReadJson(Gifts.Snapshot(TEXT("gift-owner"),FString()));Refresh(GiftUI,GiftController,GiftRaw);GiftUI.SelectedMission=Id;GiftUI.ClearCommand();
  EXPECT(Bool(GiftUI.Mission(Id),TEXT("canClaim")));GiftUI.CollectMission();EXPECT(GiftUI.SentOperation==TEXT("missionClaim"));EXPECT(Accepted(Gifts.Execute(TEXT("gift-owner"),GiftUI.SentOperation,GiftUI.SentPayload)));
 }
 GiftRaw=RoundTrip(Gifts.Snapshot(TEXT("gift-owner"),FString()),GiftBaseline,Frames);Refresh(GiftUI,GiftController,GiftRaw);
 GiftUI.SelectedMission=TEXT("C15");GiftUI.ClearCommand();const auto OriginalGift=GiftUI.Mission(TEXT("C15"));
 EXPECT(OriginalGift.IsValid());EXPECT(Number(OriginalGift,TEXT("nominalMonsters"))==20);EXPECT(Bool(OriginalGift,TEXT("requiresPartial")));
 EXPECT(Number(OriginalGift,TEXT("acceptedMonsters"))>0);EXPECT(Number(OriginalGift,TEXT("lostMonsters"))>0);
 GiftUI.CollectMission();EXPECT(GiftUI.SentOperation.IsEmpty());EXPECT(GiftUI.Popup==TEXT("MissionClaim"));EXPECT(GiftUI.MissionClaimQuoteCurrent());
 EXPECT(!Accepted(Gifts.Execute(TEXT("gift-owner"),TEXT("missionClaim"),Request(OriginalGift,false))));
 // Two source C1 hatchlings cross the next C9 housing boundary (one fills the
 // spare ten spaces without changing the accepted C9 quantity).
 EXPECT(Accepted(Gifts.Execute(TEXT("gift-owner"),TEXT("train"),TEXT("{\"type\":\"C1\",\"count\":2}"))));
 Gifts.Tick(Number(GiftRaw,TEXT("now"))+60.,0.f);GiftRaw=RoundTrip(Gifts.Snapshot(TEXT("gift-owner"),FString()),GiftBaseline,Frames);Refresh(GiftUI,GiftController,GiftRaw);
 EXPECT(!GiftUI.MissionClaimQuoteCurrent());GiftUI.ConfirmMissionClaim();EXPECT(GiftUI.SentOperation.IsEmpty());
 EXPECT(!Accepted(Gifts.Execute(TEXT("gift-owner"),TEXT("missionClaim"),Request(OriginalGift,true))));
 GiftUI.CollectMission();EXPECT(GiftUI.SentOperation.IsEmpty());EXPECT(GiftUI.MissionClaimQuoteCurrent());
 const auto FinalGift=GiftUI.Mission(TEXT("C15"));const double AcceptedGift=Number(FinalGift,TEXT("acceptedMonsters")),GiftXP=Number(FinalGift,TEXT("xp")),XPBeforeGift=Earned(GiftRaw);
 EXPECT(AcceptedGift<Number(OriginalGift,TEXT("acceptedMonsters")));GiftUI.ConfirmMissionClaim();EXPECT(GiftUI.SentOperation==TEXT("missionClaim"));EXPECT(Bool(ReadJson(GiftUI.SentPayload),TEXT("acceptPartial")));
 EXPECT(Accepted(Gifts.Execute(TEXT("gift-owner"),GiftUI.SentOperation,GiftUI.SentPayload)));
 GiftRaw=RoundTrip(Gifts.Snapshot(TEXT("gift-owner"),FString()),GiftBaseline,Frames);Refresh(GiftUI,GiftController,GiftRaw);EXPECT(!GiftUI.Mission(TEXT("C15")).IsValid());
 EXPECT(Earned(GiftRaw)==XPBeforeGift+GiftXP);EXPECT(Number(Object(Object(GiftRaw,TEXT("home")),TEXT("army")),TEXT("C9"))==AcceptedGift);
 EXPECT(Number(Object(Object(GiftRaw,TEXT("home")),TEXT("monsterLevels")),TEXT("C9"))==0);
 FBYMSimulation GiftReload;EXPECT(GiftReload.Initialize(Gifts.Serialize(),Error));
 EXPECT(!Accepted(GiftReload.Execute(TEXT("gift-owner"),TEXT("missionClaim"),GiftUI.SentPayload)));
 GiftRaw=RoundTrip(GiftReload.Snapshot(TEXT("gift-owner"),FString()),GiftBaseline,Frames);
 EXPECT(Number(Object(Object(GiftRaw,TEXT("home")),TEXT("army")),TEXT("C9"))==AcceptedGift);EXPECT(Earned(GiftRaw)==XPBeforeGift+GiftXP);
 std::cout<<"Current host -> real enrichment -> actual mission menu/claim methods passed.\n";
 std::cout<<"Fresh ready missions: "<<Ready<<", pending: "<<Pending<<"; fifteen general construction cards across two pages, including Chaos Factory and Chaos Lab.\n";
 std::cout<<"Partial C15 reward after real housing change: "<<AcceptedGift<<" accepted; full nominal XP retained; locked stock survives reload.\n";
 std::cout<<"MISSION_DISCOVERY "<<Assertions<<' '<<TransportFrames<<" 0\n";return 0;
}
'''


def input_paths() -> set[Path]:
    paths = {CONTROLLER, HUD, RUNTIME / 'Public/BYMPlayerController.h', RUNTIME / 'Public/BYMSettings.h',
             Path(__file__).resolve(), Path(__file__).with_name('check_construction_discovery.py'),
             Path(__file__).with_name('run.py')}
    paths.update(RUNTIME / 'Private' / name for name in PRODUCTION)
    paths.update((RUNTIME / 'Private').glob('BYMSimulation*.inl'))
    paths.add(RUNTIME / 'Private/BYMExperienceThresholds.inl')
    paths.update(p for p in ADAPTERS.rglob('*') if p.is_file() and '__pycache__' not in p.parts)
    paths.update((ROOT / 'Plugins/BackyardMMO/Content/Data').glob('*.json'))
    pending = list(paths)
    while pending:
        source = pending.pop()
        if source.suffix not in {'.cpp', '.h', '.inl'}: continue
        for include in re.findall(r'^\s*#include\s+"([^"]+)"', source.read_text(), re.M):
            for directory in (source.parent, ADAPTERS, RUNTIME / 'Public', RUNTIME / 'Private'):
                candidate = directory / include
                if candidate.is_file():
                    if candidate not in paths: paths.add(candidate); pending.append(candidate)
                    break
    return paths


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--cxx', default=os.environ.get('CXX', 'g++'))
    parser.add_argument('--record', action='store_true')
    args = parser.parse_args()
    paths = input_paths()
    def hashes(): return {str(p.relative_to(ROOT)): hashlib.sha256(p.read_bytes()).hexdigest() for p in sorted(paths)}
    before = hashes()
    helpers, ui_helpers, enrichment, construction = production_parts()
    classes = CLASSES.replace('__LOCAL_FIELDS__', controller_fields()).replace('__HUD_METHODS__', hud_methods()).replace('__CONSTRUCTION__', construction)
    source = PRELUDE + '#include "BYMNetworkSnapshot.h"\n#include <fstream>\n' + helpers + '\nnamespace BYMUI {\n' + ui_helpers + '}\n' + classes + enrichment + '\n' + command_allowlist() + TESTS
    fields = re.findall(r'^\s*((?:FString|int32|float|bool)\s+\w+\s*=\s*[^;]+;)', (RUNTIME / 'Public/BYMSettings.h').read_text(), re.M)
    with tempfile.TemporaryDirectory(prefix='bym-mission-discovery-') as directory:
        build = Path(directory)
        (build / 'BYMSettings.h').write_text('#pragma once\n#include "CoreMinimal.h"\nstruct UBYMSettings {\n' + '\n'.join(fields) + '\n};\ntemplate<class T>T* GetMutableDefault(){static T Value;return &Value;}\ntemplate<class T>const T* GetDefault(){return GetMutableDefault<T>();}\n')
        (build / 'main.cpp').write_text(source)
        content = ROOT / 'Plugins/BackyardMMO/Content'
        controls = [build / 'missing-rules', build / 'missing-art', build / 'hostile-presentation']
        for control in controls:
            (control / 'Data').mkdir(parents=True)
            shutil.copy2(content / 'Data/catalog.json', control / 'Data/catalog.json')
            for filename in ('planner-rules.json', 'planner-art.json', 'store-rules.json', 'lab-rules.json', 'lab-art.json', 'catapult-rules.json', 'catapult-art.json', 'traps-rules.json', 'traps-art.json', 'railgun-rules.json', 'railgun-art.json', 'champions-rules.json', 'champions-art.json'):
                shutil.copy2(content / 'Data' / filename, control / 'Data' / filename)
        shutil.copy2(content / 'Data/mission-art.json', controls[0] / 'Data/mission-art.json')
        shutil.copy2(content / 'Data/missions-rules.json', controls[1] / 'Data/missions-rules.json')
        shutil.copy2(content / 'Data/mission-art.json', controls[2] / 'Data/mission-art.json')
        altered = json.loads((content / 'Data/missions-rules.json').read_text())
        for mission in altered['missions']:
            mission.update(state=2, token='forged-local-token', canClaim=False, xp=999999999, acceptedMonsters=999999)
        (controls[2] / 'Data/missions-rules.json').write_text(json.dumps(altered))
        compiler = subprocess.run([args.cxx, '--version'], text=True, capture_output=True, check=True).stdout.splitlines()[0]
        command = [args.cxx, '-std=c++17', '-O1', '-Wall', '-Wextra', '-Wshadow', '-Werror', '-Wno-unused-parameter', '-Wno-misleading-indentation']
        if 'clang' not in compiler.lower(): command += ['-Wno-dangling-reference', '-Wno-error=range-loop-construct']
        command += ['-I' + str(build), '-I' + str(ADAPTERS), '-I' + str(RUNTIME / 'Public'), str(build / 'main.cpp')]
        command += [str(RUNTIME / 'Private' / name) for name in PRODUCTION] + ['-lz', '-o', str(build / 'discovery')]
        print('Compiling actual mission simulation, codec, controller enrichment and HUD selection/claim bodies with explicit substitutes...', flush=True)
        compiled = subprocess.run(command)
        if compiled.returncode: return compiled.returncode
        frames = build / 'frames.jsonl'
        env = os.environ.copy(); env['BYM_OFFLINE_CONTENT'] = str(content)
        executed = subprocess.run([str(build / 'discovery'), str(frames), *map(str, controls)], env=env, text=True, capture_output=True)
        print(executed.stdout, end=''); print(executed.stderr, end='')
        result = executed.returncode
        compared = 0
        for line in frames.read_text().splitlines():
            frame = json.loads(line)
            if json.loads(frame['before']) != json.loads(frame['after']):
                raise RuntimeError('Mission state changed through the actual transport codec')
            compared += 1
        summary = re.search(r'MISSION_DISCOVERY (\d+) (\d+) (\d+)', executed.stdout)
        if not summary or int(summary[2]) != compared: result = result or 1
        after = hashes()
        changed = [name for name, digest in before.items() if after.get(name) != digest]
        if changed:
            print('Validation dependencies changed during the run: ' + ', '.join(changed))
            result = result or 3
        report = {
            'result': 'PASS' if result == 0 else 'FAIL', 'compiler': compiler,
            'assertions': int(summary[1]) if summary else 0, 'real_snapshots_independently_compared': compared,
            'scope': 'Actual production simulation/codec, verbatim controller enrichment/command allowlist and HUD mission selection/consent methods with explicit Unreal adapters and command/popup sinks. Includes real missing-file controls. Not Unreal UHT/UBT, Slate rendering or Windows packaging.',
            'output': executed.stdout + executed.stderr, 'inputs_changed_during_run': changed, 'sha256': before,
        }
        if args.record: Path(__file__).with_name('mission-discovery-results.json').write_text(json.dumps(report, indent=2) + '\n')
        print(json.dumps({key: value for key, value in report.items() if key not in {'sha256', 'output'}}, indent=2))
        return result


if __name__ == '__main__': raise SystemExit(main())
