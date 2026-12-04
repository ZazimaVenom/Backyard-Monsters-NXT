#!/usr/bin/env python3
"""Run actual Lab host state, controller metadata, HUD consent and codec paths.

Production simulation/codec compile intact. Controller enrichment, RPC allowlist
and HUD action bodies are extracted verbatim. Unreal API services and Slate/RPC
sinks are explicit substitutes. This does not execute native Unreal widgets.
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
from check_construction_discovery import ROOT, RUNTIME, ADAPTERS, HUD, PRELUDE, controller_fields, production_parts
from check_mission_discovery import member, command_allowlist, input_paths as common_input_paths


def hud_methods() -> str:
    source = HUD.read_text()
    return '\n'.join(member(source, signature) for signature in [
        '    TSharedPtr<FJsonObject> Yard()const',
        '    TSharedPtr<FJsonObject> Home()const',
        '    TSharedPtr<FJsonObject> Battle()const',
        '    bool ViewingHome()const',
        '    TSharedPtr<FJsonObject> Lab()const',
        '    TSharedPtr<FJsonObject> LabJob()const',
        '    TSharedPtr<FJsonObject> LabPower(const FString& Type)const',
        '    bool LabActionAvailable(const FString& Operation)const',
        '    void ShowLab()',
        '    void SelectLabPower(const FString& Type)',
        '    void PrepareLabAction(const FString& Operation)',
        '    bool LabQuoteCurrent()const',
        '    void ConfirmLabAction()',
    ])


def confirmation_terms() -> str:
    """Execute the exact text expression passed to the actual TermsText widget."""
    dialog = member(HUD.read_text(), '    TSharedRef<SWidget> LabConfirmationDialog()')
    declarations = dialog[dialog.index('        using namespace BYMUI;'):dialog.index('        const auto Body=')]
    terms = dialog[dialog.index('        FString Terms;'):dialog.index('        const TSharedRef<SWidget> TermsText=')]
    return ' FString ActualConfirmationTerms()const {\n' + declarations + terms + '\nreturn Terms;\n}\n'


def binding_contract(source: str) -> list[str]:
    dialog = member(source, '    TSharedRef<SWidget> MonsterLabDialog()')
    confirm = member(source, '    TSharedRef<SWidget> LabConfirmationDialog()')
    checks = {
        'power rows use actual selection': 'SelectLabPower(Type);' in dialog,
        'primary action uses consent helper': '[this,Primary](){PrepareLabAction(Primary);}' in dialog,
        'secondary action uses consent helper': '[this,Secondary](){PrepareLabAction(Secondary);}' in dialog,
        'primary action uses host availability': '[this,Primary](){return LabActionAvailable(Primary);}' in dialog,
        'secondary action uses host availability': '[this,Secondary](){return LabActionAvailable(Secondary);}' in dialog,
        'confirmation uses actual command helper': '[this](){ConfirmLabAction();}' in confirm,
        'confirmation checks live consent': '[this](){return LabQuoteCurrent();}' in confirm,
        'back action returns to actual Lab helper': '[this](){ShowLab();}' in confirm,
        'confirmation renders the executed terms expression': 'TermsText=Text(Terms,12,Ink,false,540)' in confirm,
    }
    return [label for label, passed in checks.items() if not passed]


def check_bindings() -> int:
    source = HUD.read_text()
    failures = binding_contract(source)
    if failures: raise RuntimeError('Lab source wiring failed: ' + '; '.join(failures))
    for old in ('[this,Primary](){PrepareLabAction(Primary);}', '[this](){ConfirmLabAction();}', '[this](){return LabQuoteCurrent();}', 'TermsText=Text(Terms,12,Ink,false,540)'):
        if not binding_contract(source.replace(old, 'removed_binding')):
            raise RuntimeError('Lab wiring negative control failed: ' + old)
    return 13


CLASSES = r'''
class ABYMPlayerController {
__LOCAL_FIELDS__
public:
 FString StatusMessage;
 FString EnrichSnapshotLocally(const FString& Json);
};
struct FLabMenus {
 TSharedPtr<FJsonObject> Snapshot,LabQuote;
 FString SelectedLabPower=TEXT("C3"),Popup,SentOperation,SentPayload;
 bool bIdle=true,bRefreshPopup=false;
 bool Idle()const{return bIdle;}
 // Explicit substitutes: no Slate tree, process, sockets or engine RPC runs.
 void ShowPopup(const FString& Name){Popup=Name;}
 void Command(const FString& Op,const TSharedPtr<FJsonObject>& P){SentOperation=Op;SentPayload=WriteJson(P.ToSharedRef());}
 void ClearCommand(){SentOperation.Empty();SentPayload.Empty();}
__HUD_METHODS__
__CONFIRMATION_TERMS__
};
'''

TEXT_ADAPTER = r'''
// Locale punctuation is an explicit substitute; production Count/Duration and
// the exact TermsText expression are otherwise compiled unchanged.
class FText {
 FString Text;
public:
 static FText AsNumber(int64 Value){FText Result;Result.Text=std::to_string(Value);return Result;}
 FString ToString()const{return Text;}
};
namespace BYMUI {struct FDurationMath : ::FMath {static int64 CeilToInt64(double V){return static_cast<int64>(std::ceil(V));}};}
'''

TESTS = r'''
using FObject=TSharedPtr<FJsonObject>;
static int Assertions=0,TransportFrames=0;
#define EXPECT(value) do {++Assertions;if(!(value)){std::cerr<<"Assertion "<<Assertions<<" failed at line "<<__LINE__<<": "<<#value<<'\n';return 1;}}while(false)
static bool Accepted(const FString& Reply){return BYMUI::Bool(ReadJson(Reply),TEXT("ok"));}
static FObject Clone(const FObject& V){return ReadJson(WriteJson(V.ToSharedRef()));}
static FObject SavedYard(const FObject& Save,const FString& Id){for(const auto& V:BYMUI::Array(Save,TEXT("yards")))if(BYMUI::String(V->AsObject(),TEXT("id"))==Id)return V->AsObject();return nullptr;}
static FObject Building(const FObject& Yard,int32 Type){for(const auto& V:BYMUI::Array(Yard,TEXT("buildings")))if(BYMUI::Number(V->AsObject(),TEXT("type"))==Type)return V->AsObject();return nullptr;}
static FObject Lab(const FObject& Snapshot){return BYMUI::Object(BYMUI::Object(Snapshot,TEXT("home")),TEXT("lab"));}
static FObject Power(const FObject& Snapshot,const FString& Type){const auto State=Lab(Snapshot);for(const auto& V:BYMUI::Array(State,TEXT("powers")))if(BYMUI::String(V->AsObject(),TEXT("type"))==Type)return V->AsObject();return nullptr;}
static double Wallet(const FObject& S,const TCHAR* Key){return BYMUI::Number(BYMUI::Object(BYMUI::Object(S,TEXT("home")),TEXT("resources")),Key);}
static double Shiny(const FObject& S){return BYMUI::Number(BYMUI::Object(BYMUI::Object(S,TEXT("home")),TEXT("shop")),TEXT("shiny"));}
static double XP(const FObject& S){return BYMUI::Number(BYMUI::Object(BYMUI::Object(S,TEXT("home")),TEXT("experience")),TEXT("earned"));}
static void ContentPath(const FString& Path){
#if defined(_WIN32)
 _putenv_s("BYM_OFFLINE_CONTENT",*Path);
#else
 setenv("BYM_OFFLINE_CONTENT",*Path,1);
#endif
}
static FObject RoundTrip(const FString& Raw,FString& Baseline,std::ofstream& Frames){
 BYMNetworkSnapshot::FEncoded Frame;FString Error,Decoded=Baseline;
 if(!BYMNetworkSnapshot::Encode(Raw,Baseline,true,true,Frame,Error))throw std::runtime_error("Actual Lab snapshot encode failed");
 if(Frame.bHasUpdate&&!BYMNetworkSnapshot::Decode(Frame,Baseline,Decoded,Error))throw std::runtime_error("Actual Lab snapshot decode failed");
 auto Row=MakeShared<FJsonObject>();Row->SetStringField(TEXT("before"),Raw);Row->SetStringField(TEXT("after"),Decoded);
 Row->SetNumberField(TEXT("encodedBytes"),Frame.Bytes.Num());Frames<<*WriteJson(Row.ToSharedRef())<<'\n';Baseline=Raw;++TransportFrames;return ReadJson(Decoded);
}
static void Refresh(FLabMenus& UI,ABYMPlayerController& C,const FObject& Raw){UI.Snapshot=ReadJson(C.EnrichSnapshotLocally(WriteJson(Raw.ToSharedRef())));}
static bool Load(FBYMSimulation& Sim,const FObject& Save){FString Error;const bool Ok=Sim.Initialize(Save,Error);if(!Ok)std::cerr<<"Fixture load failed: "<<*Error<<'\n';return Ok;}
static const TCHAR* Types[]={TEXT("C3"),TEXT("C4"),TEXT("C7"),TEXT("C8"),TEXT("C5"),TEXT("C9"),TEXT("C11"),TEXT("C13"),TEXT("C14"),TEXT("C12")};
static const int32 Putty[10][3]={{48000,72000,108000},{96000,128000,144000},{1000000,1500000,2000000},{2000000,3000000,4500000},{3560000,4120000,5120000},{3000000,4500000,6000000},{8000000,12000000,18000000},{10000000,15000000,22500000},{12000000,18000000,27000000},{15000000,22500000,33750000}};
static const int32 Hours[10][3]={{24,24,24},{30,30,30},{32,32,32},{36,36,36},{48,54,60},{48,48,48},{72,72,72},{96,96,96},{120,120,120},{144,144,144}};
int main(int argc,char** argv){
 if(argc!=5)return 2;using namespace BYMUI;std::ofstream Frames(argv[1]);const FString Content=std::getenv("BYM_OFFLINE_CONTENT");
 GetMutableDefault<UBYMSettings>()->RivalBotCount=0;GetMutableDefault<UBYMSettings>()->YardCells=100;
 GetMutableDefault<UBYMSettings>()->ResourceStorageFloor=1000000000;GetMutableDefault<UBYMSettings>()->StartingResources=1000000000;
 GetMutableDefault<UBYMSettings>()->StartingShiny=100000000;GetMutableDefault<UBYMSettings>()->ResourceProductionMultiplier=0;
 GetMutableDefault<UBYMSettings>()->MonsterProgressionTimeMultiplier=1;
 FBYMSimulation Fresh;FString Error,Baseline;const FString Owner=TEXT("lab-discovery"),Rival=TEXT("lab-rival");
 EXPECT(Fresh.Initialize(nullptr,Error));EXPECT(Fresh.AddPlayer(Owner,TEXT("Lab Discovery"),Error));EXPECT(Fresh.AddPlayer(Rival,TEXT("Rival"),Error));
 ABYMPlayerController Controller;FLabMenus UI;
 const auto Locked=RoundTrip(Fresh.Snapshot(Owner,FString()),Baseline,Frames);Refresh(UI,Controller,Locked);
 EXPECT(Array(UI.Lab(),TEXT("powers")).Num()==10);EXPECT(!Bool(UI.Lab(),TEXT("present")));EXPECT(!Bool(UI.Lab(),TEXT("canOpen")));
 UI.PrepareLabAction(TEXT("labStart"));EXPECT(!UI.LabQuote);EXPECT(UI.SentOperation.IsEmpty());
 for(const TCHAR* Op:{TEXT("labStart"),TEXT("labCancel"),TEXT("labInstant"),TEXT("labFinish")})EXPECT(HostOperationAllowed(Op));
 EXPECT(!HostOperationAllowed(TEXT("labGrant")));EXPECT(!HostOperationAllowed(TEXT("labSetLevel")));
 // A legal completed Lab is fixture setup; real placement/prerequisites are
 // tested by native construction tests and the separate discovery check.
 auto Seed=Fresh.Serialize(),Y=SavedYard(Seed,Owner);auto B=Clone(Building(Y,13));
 B->SetStringField(TEXT("id"),TEXT("lab-fixture"));B->SetNumberField(TEXT("type"),116);B->SetNumberField(TEXT("level"),3);
 B->SetNumberField(TEXT("targetLevel"),3);B->SetNumberField(TEXT("hp"),24000);B->SetNumberField(TEXT("x"),80);B->SetNumberField(TEXT("y"),80);
 auto Buildings=Array(Y,TEXT("buildings"));Buildings.Add(MakeShared<FJsonValueObject>(B));Y->SetArrayField(TEXT("buildings"),Buildings);
 Object(Y,TEXT("economy"))->SetArrayField(TEXT("mushrooms"),{});
 for(const TCHAR* Type:Types)Object(Y,TEXT("monsterLevels"))->SetNumberField(Type,4);
 FBYMSimulation Sim;EXPECT(Load(Sim,Seed));auto Raw=RoundTrip(Sim.Snapshot(Owner,FString()),Baseline,Frames);Refresh(UI,Controller,Raw);
 EXPECT(Controller.StatusMessage.IsEmpty());EXPECT(Bool(UI.Lab(),TEXT("canOpen")));EXPECT(Number(UI.Lab(),TEXT("level"))==3);
 const FString ReadyRaw=WriteJson(Raw.ToSharedRef());
 const auto Entries=Array(UI.Lab(),TEXT("powers"));
 for(int32 I=0;I<10;++I){const auto P=Entries[I]->AsObject(),H=Power(Raw,Types[I]);
  EXPECT(String(P,TEXT("type"))==Types[I]);EXPECT(Number(P,TEXT("order"))==I+1);
  EXPECT(!String(P,TEXT("name")).IsEmpty());EXPECT(!String(P,TEXT("description")).IsEmpty());
  EXPECT(String(P,TEXT("portrait"))==TEXT("popups/")+FString(Types[I])+TEXT("-LAB-150.png"));
  EXPECT(String(P,TEXT("icon"))==TEXT("popups/")+FString(Types[I])+TEXT("-LAB-50.jpg"));
  EXPECT(String(P,TEXT("status"))==TEXT("popups/")+FString(Types[I])+TEXT("-LAB-75.jpg"));
  EXPECT(!H->HasField(TEXT("name")));EXPECT(!H->HasField(TEXT("portrait")));EXPECT(Bool(P,TEXT("canStart"))==Bool(H,TEXT("canStart")));
 }
 EXPECT(!Object(Raw,TEXT("yard"))->HasField(TEXT("lab")));
 UI.SelectLabPower(TEXT("C4"));EXPECT(UI.SelectedLabPower==TEXT("C4"));UI.SelectLabPower(TEXT("C1"));EXPECT(UI.SelectedLabPower==TEXT("C4"));
 UI.SelectedLabPower=TEXT("C3");UI.PrepareLabAction(TEXT("labStart"));EXPECT(UI.Popup==TEXT("LabConfirm"));EXPECT(UI.LabQuoteCurrent());EXPECT(UI.SentOperation.IsEmpty());
 UI.SelectedLabPower=TEXT("C4");UI.bIdle=false;UI.ConfirmLabAction();EXPECT(UI.SentOperation.IsEmpty());UI.bIdle=true;
 UI.ConfirmLabAction();EXPECT(UI.SentOperation==TEXT("labStart"));auto Request=ReadJson(UI.SentPayload);const FString StartPayload=UI.SentPayload;
 EXPECT(String(Request,TEXT("type"))==TEXT("C3"));EXPECT(Number(Request,TEXT("targetLevel"))==1);EXPECT(Number(Request,TEXT("maxPutty"))==48000);
 EXPECT(String(Request,TEXT("building"))==TEXT("lab-fixture"));EXPECT(Number(Request,TEXT("revision"))==0);
 const double BeforePutty=Wallet(Raw,TEXT("putty")),BeforeShiny=Shiny(Raw),BeforeXP=XP(Raw);
 auto Forged=Clone(Request);Forged->SetNumberField(TEXT("maxPutty"),0);EXPECT(!Accepted(Sim.Execute(Owner,TEXT("labStart"),WriteJson(Forged.ToSharedRef()))));
 EXPECT(!Accepted(Sim.Execute(Rival,TEXT("labStart"),StartPayload)));EXPECT(Accepted(Sim.Execute(Owner,TEXT("labStart"),StartPayload)));
 EXPECT(!Accepted(Sim.Execute(Owner,TEXT("labStart"),StartPayload)));
 Raw=RoundTrip(Sim.Snapshot(Owner,FString()),Baseline,Frames);Refresh(UI,Controller,Raw);UI.ClearCommand();
 EXPECT(Wallet(Raw,TEXT("putty"))==BeforePutty-48000);EXPECT(Shiny(Raw)==BeforeShiny);EXPECT(XP(Raw)==BeforeXP);
 EXPECT(!UI.LabQuoteCurrent());UI.ConfirmLabAction();EXPECT(UI.SentOperation.IsEmpty());UI.ShowLab();EXPECT(UI.SelectedLabPower==TEXT("C3"));
 UI.SelectLabPower(TEXT("C4"));EXPECT(UI.SelectedLabPower==TEXT("C3"));EXPECT(!UI.LabActionAvailable(TEXT("labInstant")));
 const FString JobId=String(UI.LabJob(),TEXT("id"));EXPECT(!JobId.IsEmpty());
 FBYMSimulation RunningReload;EXPECT(Load(RunningReload,Sim.Serialize()));const auto RunningState=RoundTrip(RunningReload.Snapshot(Owner,FString()),Baseline,Frames);
 EXPECT(String(Object(Lab(RunningState),TEXT("job")),TEXT("id"))==JobId);
 UI.PrepareLabAction(TEXT("labCancel"));EXPECT(UI.LabQuoteCurrent());EXPECT(Number(UI.LabQuote,TEXT("minRefund"))==48000);
 EXPECT(Number(UI.LabQuote,TEXT("puttyPaid"))==48000);EXPECT(Number(UI.LabQuote,TEXT("lostPutty"))==0);
 EXPECT(UI.ActualConfirmationTerms().Contains(TEXT("48000 of the 48000 Putty paid")));
 EXPECT(!UI.ActualConfirmationTerms().Contains(TEXT("cannot fit in storage")));
 UI.LabJob()->SetNumberField(TEXT("refundPutty"),47999);EXPECT(!UI.LabQuoteCurrent());Refresh(UI,Controller,Raw);EXPECT(UI.LabQuoteCurrent());
 UI.LabJob()->SetNumberField(TEXT("puttyPaid"),50000);EXPECT(!UI.LabQuoteCurrent());Refresh(UI,Controller,Raw);EXPECT(UI.LabQuoteCurrent());
 UI.ConfirmLabAction();const FString CancelPayload=UI.SentPayload;EXPECT(UI.SentOperation==TEXT("labCancel"));EXPECT(Accepted(Sim.Execute(Owner,UI.SentOperation,CancelPayload)));
 EXPECT(!Accepted(Sim.Execute(Owner,TEXT("labCancel"),CancelPayload)));Raw=RoundTrip(Sim.Snapshot(Owner,FString()),Baseline,Frames);Refresh(UI,Controller,Raw);
 EXPECT(Wallet(Raw,TEXT("putty"))==BeforePutty);EXPECT(String(UI.LabJob(),TEXT("id")).IsEmpty());EXPECT(Number(UI.LabPower(TEXT("C3")),TEXT("level"))==0);
 // A real saved running job with a nearly full wallet must disclose lost
 // Putty before the actual cancellation payload can authorize the refund.
 auto LimitedSave=RunningReload.Serialize();Object(SavedYard(LimitedSave,Owner),TEXT("resources"))->SetNumberField(TEXT("putty"),BeforePutty-100);
 FBYMSimulation Limited;EXPECT(Load(Limited,LimitedSave));auto LimitedRaw=RoundTrip(Limited.Snapshot(Owner,FString()),Baseline,Frames);
 FLabMenus LimitedUI;Refresh(LimitedUI,Controller,LimitedRaw);LimitedUI.PrepareLabAction(TEXT("labCancel"));EXPECT(LimitedUI.LabQuoteCurrent());
 EXPECT(Number(LimitedUI.LabQuote,TEXT("minRefund"))==100);EXPECT(Number(LimitedUI.LabQuote,TEXT("puttyPaid"))==48000);
 EXPECT(Number(LimitedUI.LabQuote,TEXT("lostPutty"))==47900);
 EXPECT(LimitedUI.ActualConfirmationTerms().Contains(TEXT("100 of the 48000 Putty paid")));
 EXPECT(LimitedUI.ActualConfirmationTerms().Contains(TEXT("47900 Putty cannot fit in storage and will be lost")));
 LimitedUI.ConfirmLabAction();EXPECT(LimitedUI.SentOperation==TEXT("labCancel"));EXPECT(Accepted(Limited.Execute(Owner,LimitedUI.SentOperation,LimitedUI.SentPayload)));
 EXPECT(Wallet(ReadJson(Limited.Snapshot(Owner,FString())),TEXT("putty"))==BeforePutty);
 UI.PrepareLabAction(TEXT("labStart"));UI.ConfirmLabAction();EXPECT(Accepted(Sim.Execute(Owner,UI.SentOperation,UI.SentPayload)));
 Raw=RoundTrip(Sim.Snapshot(Owner,FString()),Baseline,Frames);Refresh(UI,Controller,Raw);UI.PrepareLabAction(TEXT("labFinish"));EXPECT(UI.LabQuoteCurrent());
 const double OldPrice=Number(UI.LabQuote,TEXT("maxPrice"));EXPECT(OldPrice>0);
 Sim.Tick(Number(Raw,TEXT("now"))+3600,0.f);Raw=RoundTrip(Sim.Snapshot(Owner,FString()),Baseline,Frames);Refresh(UI,Controller,Raw);
 const double PaidPrice=Number(UI.LabJob(),TEXT("finishPrice"));EXPECT(PaidPrice<OldPrice);EXPECT(UI.LabQuoteCurrent());UI.ConfirmLabAction();
 const FString FinishPayload=UI.SentPayload;EXPECT(Accepted(Sim.Execute(Owner,TEXT("labFinish"),FinishPayload)));EXPECT(!Accepted(Sim.Execute(Owner,TEXT("labFinish"),FinishPayload)));
 Raw=RoundTrip(Sim.Snapshot(Owner,FString()),Baseline,Frames);Refresh(UI,Controller,Raw);EXPECT(Shiny(Raw)==BeforeShiny-PaidPrice);EXPECT(XP(Raw)==BeforeXP);EXPECT(Number(UI.LabPower(TEXT("C3")),TEXT("level"))==1);
 // Use the existing administrative duration setting for this timer-boundary
 // case so its subsequent save remains within the real clock's future bound.
 GetMutableDefault<UBYMSettings>()->MonsterProgressionTimeMultiplier=.01f;
 Raw=RoundTrip(Sim.Snapshot(Owner,FString()),Baseline,Frames);Refresh(UI,Controller,Raw);
 UI.SelectedLabPower=TEXT("C4");UI.PrepareLabAction(TEXT("labStart"));UI.ConfirmLabAction();EXPECT(Accepted(Sim.Execute(Owner,UI.SentOperation,UI.SentPayload)));
 Raw=RoundTrip(Sim.Snapshot(Owner,FString()),Baseline,Frames);Sim.Tick(Number(Object(Lab(Raw),TEXT("job")),TEXT("readyAt"))-299,0.f);
 Raw=RoundTrip(Sim.Snapshot(Owner,FString()),Baseline,Frames);Refresh(UI,Controller,Raw);UI.PrepareLabAction(TEXT("labFinish"));EXPECT(Number(UI.LabQuote,TEXT("maxPrice"))==0);EXPECT(UI.LabQuoteCurrent());
 UI.ConfirmLabAction();EXPECT(Accepted(Sim.Execute(Owner,TEXT("labFinish"),UI.SentPayload)));Raw=RoundTrip(Sim.Snapshot(Owner,FString()),Baseline,Frames);
 EXPECT(Shiny(Raw)==BeforeShiny-PaidPrice);EXPECT(Number(Power(Raw,TEXT("C4")),TEXT("level"))==1);
 GetMutableDefault<UBYMSettings>()->MonsterProgressionTimeMultiplier=1;
 // Missing Putty blocks ordinary start, but the original all-in Shiny route
 // remains available and must neither charge Putty nor grant construction XP.
 auto PoorSave=Sim.Serialize();Object(SavedYard(PoorSave,Owner),TEXT("resources"))->SetNumberField(TEXT("putty"),0);
 FBYMSimulation Poor;EXPECT(Load(Poor,PoorSave));Raw=RoundTrip(Poor.Snapshot(Owner,FString()),Baseline,Frames);Refresh(UI,Controller,Raw);UI.SelectedLabPower=TEXT("C3");
 EXPECT(!UI.LabActionAvailable(TEXT("labStart")));EXPECT(UI.LabActionAvailable(TEXT("labInstant")));UI.PrepareLabAction(TEXT("labInstant"));EXPECT(UI.LabQuoteCurrent());
 const double InstantPrice=Number(UI.LabQuote,TEXT("maxPrice")),InstantWallet=Shiny(Raw);UI.ConfirmLabAction();const FString InstantPayload=UI.SentPayload;
 Request=ReadJson(InstantPayload);Forged=Clone(Request);Forged->SetNumberField(TEXT("maxPrice"),0);EXPECT(!Accepted(Poor.Execute(Owner,TEXT("labInstant"),WriteJson(Forged.ToSharedRef()))));
 EXPECT(Accepted(Poor.Execute(Owner,TEXT("labInstant"),InstantPayload)));EXPECT(!Accepted(Poor.Execute(Owner,TEXT("labInstant"),InstantPayload)));
 Raw=RoundTrip(Poor.Snapshot(Owner,FString()),Baseline,Frames);EXPECT(Wallet(Raw,TEXT("putty"))==0);EXPECT(Shiny(Raw)==InstantWallet-InstantPrice);EXPECT(XP(Raw)==BeforeXP);EXPECT(Number(Power(Raw,TEXT("C3")),TEXT("level"))==2);
 // Execute all thirty original research levels through the actual UI instant
 // route; independent source-table constants validate host costs and duration.
 FBYMSimulation All;EXPECT(Load(All,Seed));Raw=RoundTrip(All.Snapshot(Owner,FString()),Baseline,Frames);double TotalPrice=0;
 for(int32 Rank=0;Rank<3;++Rank)for(int32 I=0;I<10;++I){
  Refresh(UI,Controller,Raw);UI.SelectedLabPower=Types[I];const auto P=UI.LabPower(Types[I]);
  const double Seconds=Hours[I][Rank]*3600.;const double ExpectedPrice=FMath::Min(std::ceil(Seconds/180.),std::floor(std::sqrt(Seconds*.8)))+std::ceil(std::pow(Putty[I][Rank]/2.,.375));
  EXPECT(Number(P,TEXT("level"))==Rank);EXPECT(Number(P,TEXT("targetLevel"))==Rank+1);EXPECT(Number(P,TEXT("putty"))==Putty[I][Rank]);
  EXPECT(Number(P,TEXT("sourceSeconds"))==Seconds);EXPECT(Number(P,TEXT("seconds"))==Seconds);EXPECT(Number(P,TEXT("instantPrice"))==ExpectedPrice);
  EXPECT(Number(P,TEXT("requiredLabLevel"))==Rank+1);EXPECT(Number(P,TEXT("requiredMonsterLevel"))==Rank+2);
  UI.ClearCommand();UI.PrepareLabAction(TEXT("labInstant"));EXPECT(UI.LabQuoteCurrent());UI.ConfirmLabAction();EXPECT(UI.SentOperation==TEXT("labInstant"));
  const FString Payload=UI.SentPayload;EXPECT(Accepted(All.Execute(Owner,UI.SentOperation,Payload)));EXPECT(!Accepted(All.Execute(Owner,UI.SentOperation,Payload)));
  TotalPrice+=ExpectedPrice;Raw=RoundTrip(All.Snapshot(Owner,FString()),Baseline,Frames);
  EXPECT(Number(Power(Raw,Types[I]),TEXT("level"))==Rank+1);EXPECT(Shiny(Raw)==BeforeShiny-TotalPrice);EXPECT(Wallet(Raw,TEXT("putty"))==BeforePutty);
 }
 FBYMSimulation Reload;EXPECT(Load(Reload,All.Serialize()));Raw=RoundTrip(Reload.Snapshot(Owner,FString()),Baseline,Frames);Refresh(UI,Controller,Raw);
 for(const TCHAR* Type:Types){EXPECT(Number(UI.LabPower(Type),TEXT("level"))==3);EXPECT(!Bool(UI.LabPower(Type),TEXT("canStart")));EXPECT(!Bool(UI.LabPower(Type),TEXT("canInstant")));}
 const auto RivalView=RoundTrip(Reload.Snapshot(Rival,Owner),Baseline,Frames);EXPECT(!Object(RivalView,TEXT("yard"))->HasField(TEXT("lab")));
 EXPECT(!Bool(Lab(RivalView),TEXT("present")));for(const TCHAR* Type:Types)EXPECT(Number(Power(RivalView,Type),TEXT("level"))==0);
 Refresh(UI,Controller,RivalView);UI.SelectedLabPower=TEXT("C3");UI.ClearCommand();UI.PrepareLabAction(TEXT("labInstant"));UI.ConfirmLabAction();EXPECT(UI.SentOperation.IsEmpty());
 // Actual missing metadata prevents UI actions while leaving raw host rules
 // unchanged. Separate controls cover text and artwork, plus one-shot warning.
 for(int32 Index=2;Index<=3;++Index){ContentPath(Content);FBYMSimulation IndependentHost;EXPECT(Load(IndependentHost,Seed));
  ContentPath(FString(argv[Index]));ABYMPlayerController Missing;FLabMenus M;Refresh(M,Missing,ReadJson(ReadyRaw));
  EXPECT(!Missing.StatusMessage.IsEmpty());EXPECT(!Bool(M.Lab(),TEXT("canOpen")));M.PrepareLabAction(TEXT("labStart"));M.ConfirmLabAction();EXPECT(M.SentOperation.IsEmpty());
  EXPECT(Number(M.LabPower(TEXT("C3")),TEXT("putty"))==48000);Missing.StatusMessage=TEXT("Later status");Missing.EnrichSnapshotLocally(ReadyRaw);EXPECT(Missing.StatusMessage==TEXT("Later status"));
  // The connected host has its own loaded rules. Losing client presentation
  // metadata cannot change an already consented request or its host debit.
  EXPECT(Accepted(IndependentHost.Execute(Owner,TEXT("labStart"),StartPayload)));
  EXPECT(!Accepted(IndependentHost.Execute(Owner,TEXT("labStart"),StartPayload)));
  const auto HostAfter=ReadJson(IndependentHost.Snapshot(Owner,FString()));
  EXPECT(Wallet(HostAfter,TEXT("putty"))==BeforePutty-48000);EXPECT(Shiny(HostAfter)==BeforeShiny);
 }
 // A hostile local presentation file cannot grant access, change levels,
 // ordering, source prices, prerequisites, revisions or job identity.
 ContentPath(FString(argv[4]));ABYMPlayerController Hostile;FLabMenus H;
 for(const FObject& Original:{ReadJson(ReadyRaw),Locked,RunningState}){
  Refresh(H,Hostile,Original);const auto Host=Lab(Original);
  for(const TCHAR* Key:{TEXT("level"),TEXT("revision")})EXPECT(Number(H.Lab(),Key)==Number(Host,Key));
  EXPECT(Bool(H.Lab(),TEXT("canOpen"))==Bool(Host,TEXT("canOpen")));EXPECT(String(H.Lab(),TEXT("building"))==String(Host,TEXT("building")));
  EXPECT(String(H.LabJob(),TEXT("id"))==String(Object(Host,TEXT("job")),TEXT("id")));
  for(const TCHAR* Type:Types){const auto HP=Power(Original,Type),LP=H.LabPower(Type);
   for(const TCHAR* Key:{TEXT("level"),TEXT("order"),TEXT("targetLevel"),TEXT("maxLevel"),TEXT("putty"),TEXT("seconds"),TEXT("sourceSeconds"),TEXT("instantPrice"),TEXT("requiredLabLevel"),TEXT("requiredMonsterLevel")})EXPECT(Number(LP,Key)==Number(HP,Key));
   EXPECT(Bool(LP,TEXT("canStart"))==Bool(HP,TEXT("canStart")));EXPECT(Bool(LP,TEXT("canInstant"))==Bool(HP,TEXT("canInstant")));
   EXPECT(String(LP,TEXT("startReason"))==String(HP,TEXT("startReason")));EXPECT(String(LP,TEXT("instantReason"))==String(HP,TEXT("instantReason")));
  }
 }
 ContentPath(Content);FBYMSimulation HostileHost;EXPECT(Load(HostileHost,Seed));
 ContentPath(FString(argv[4]));Refresh(H,Hostile,ReadJson(ReadyRaw));H.SelectedLabPower=TEXT("C3");
 H.PrepareLabAction(TEXT("labStart"));EXPECT(H.LabQuoteCurrent());H.ConfirmLabAction();EXPECT(H.SentOperation==TEXT("labStart"));
 const auto HostileRequest=ReadJson(H.SentPayload);EXPECT(Number(HostileRequest,TEXT("maxPutty"))==48000);
 EXPECT(Number(HostileRequest,TEXT("targetLevel"))==1);EXPECT(Number(HostileRequest,TEXT("revision"))==0);
 EXPECT(String(HostileRequest,TEXT("building"))==TEXT("lab-fixture"));
 EXPECT(Accepted(HostileHost.Execute(Owner,H.SentOperation,H.SentPayload)));
 EXPECT(!Accepted(HostileHost.Execute(Owner,H.SentOperation,H.SentPayload)));
 const auto HostileAfter=ReadJson(HostileHost.Snapshot(Owner,FString()));
 EXPECT(Wallet(HostileAfter,TEXT("putty"))==BeforePutty-48000);EXPECT(Shiny(HostileAfter)==BeforeShiny);
 ContentPath(Content);
 std::cout<<"Actual Lab snapshots -> codec -> controller text/art -> HUD consent/payload -> host start/cancel/instant/Finish Now -> save/reload passed.\n";
 std::cout<<"Ten powers/thirty ranks, original prices, exact refund/overflow consent text, lower-price finish, free finish, Putty bypass, replay, rival privacy and missing/hostile metadata covered.\n";
 std::cout<<"LAB_DISCOVERY "<<Assertions<<' '<<TransportFrames<<" 0\n";return 0;
}
'''


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--cxx', default=os.environ.get('CXX', 'g++'))
    parser.add_argument('--record', action='store_true')
    args = parser.parse_args()
    paths = common_input_paths() | {Path(__file__).resolve()}
    def hashes(): return {str(p.relative_to(ROOT)): hashlib.sha256(p.read_bytes()).hexdigest() for p in sorted(paths)}
    before = hashes()
    bindings = check_bindings()
    helpers, ui_helpers, enrichment, _ = production_parts()
    classes = CLASSES.replace('__LOCAL_FIELDS__', controller_fields()).replace('__HUD_METHODS__', hud_methods()).replace('__CONFIRMATION_TERMS__', confirmation_terms())
    text_helpers = member(HUD.read_text(), '    FString Count(double Value)') + '\n#define FMath FDurationMath\n' + member(HUD.read_text(), '    FString Duration(double Seconds)') + '\n#undef FMath\n'
    source = PRELUDE + '#include "BYMNetworkSnapshot.h"\n#include <fstream>\n' + TEXT_ADAPTER + helpers + '\nnamespace BYMUI {\n' + ui_helpers + text_helpers + '}\n' + classes + enrichment + '\n' + command_allowlist() + TESTS
    fields = re.findall(r'^\s*((?:FString|int32|float|bool)\s+\w+\s*=\s*[^;]+;)', (RUNTIME / 'Public/BYMSettings.h').read_text(), re.M)
    with tempfile.TemporaryDirectory(prefix='bym-lab-discovery-') as directory:
        build = Path(directory)
        (build / 'BYMSettings.h').write_text('#pragma once\n#include "CoreMinimal.h"\nstruct UBYMSettings {\n' + '\n'.join(fields) + '\n};\ntemplate<class T>T* GetMutableDefault(){static T Value;return &Value;}\ntemplate<class T>const T* GetDefault(){return GetMutableDefault<T>();}\n')
        (build / 'main.cpp').write_text(source)
        content = ROOT / 'Plugins/BackyardMMO/Content'
        controls = [build / 'missing-lab-rules', build / 'missing-lab-art', build / 'hostile-lab']
        for index, control in enumerate(controls):
            (control / 'Data').mkdir(parents=True)
            for path in (content / 'Data').glob('*.json'):
                if (index == 0 and path.name == 'lab-rules.json') or (index == 1 and path.name == 'lab-art.json'): continue
                shutil.copy2(path, control / 'Data' / path.name)
        for name in ('lab-rules.json', 'lab-art.json'):
            altered = json.loads((controls[2] / 'Data' / name).read_text())
            altered.update(canOpen=True, building='hostile-building', revision=999, job={'id': 'forged'})
            for power in altered['powers']:
                power.update(level=99, targetLevel=99, maxLevel=99, order=-1, putty=0, seconds=0, sourceSeconds=0,
                             instantPrice=0, requiredLabLevel=0, requiredMonsterLevel=0, canStart=True, canInstant=True,
                             startReason='Forged local gate', instantReason='Forged local gate')
            (controls[2] / 'Data' / name).write_text(json.dumps(altered))
        compiler = subprocess.run([args.cxx, '--version'], text=True, capture_output=True, check=True).stdout.splitlines()[0]
        command = [args.cxx, '-std=c++17', '-O1', '-Wall', '-Wextra', '-Wshadow', '-Werror', '-Wno-unused-parameter', '-Wno-misleading-indentation']
        if 'clang' not in compiler.lower(): command += ['-Wno-dangling-reference', '-Wno-error=range-loop-construct']
        command += ['-I' + str(build), '-I' + str(ADAPTERS), '-I' + str(RUNTIME / 'Public'), str(build / 'main.cpp')]
        command += [str(RUNTIME / 'Private' / name) for name in PRODUCTION] + ['-lz', '-o', str(build / 'discovery')]
        print('Compiling actual Lab simulation/codec, controller enrichment and HUD consent/action methods with explicit substitutes...', flush=True)
        compiled = subprocess.run(command)
        if compiled.returncode: return compiled.returncode
        frames = build / 'frames.jsonl'
        env = os.environ.copy(); env['BYM_OFFLINE_CONTENT'] = str(content)
        executed = subprocess.run([str(build / 'discovery'), str(frames), *map(str, controls)], env=env, text=True, capture_output=True)
        print(executed.stdout, end=''); print(executed.stderr, end='')
        result = executed.returncode
        compared = 0
        if frames.exists():
            for line in frames.read_text().splitlines():
                frame = json.loads(line)
                if json.loads(frame['before']) != json.loads(frame['after']): raise RuntimeError('Lab state changed through the actual transport codec')
                compared += 1
        summary = re.search(r'LAB_DISCOVERY (\d+) (\d+) (\d+)', executed.stdout)
        if not summary or int(summary[2]) != compared: result = result or 1
        after = hashes()
        changed = [name for name, digest in before.items() if after.get(name) != digest]
        if changed:
            print('Validation inputs changed during run: ' + ', '.join(changed)); result = result or 3
        report = {
            'result': 'PASS' if result == 0 else 'FAIL', 'compiler': compiler,
            'assertions': int(summary[1]) if summary else 0, 'lab_wiring_source_assertions': bindings,
            'real_snapshots_independently_compared': compared,
            'scope': 'Actual production simulation/codec, verbatim controller enrichment/RPC allowlist and HUD Lab selection/consent/action methods plus exact confirmation TermsText expression with explicit engine/locale/math adapters and popup/command sinks. Ten powers and thirty source ranks, paid start/cancel/full and limited refunds with explicit overflow-loss consent, instant Putty bypass, paid/lower-price/free finish, quote replay, rival privacy, save/reload and missing/hostile local metadata including host decisions under changed client content. Completed Lab fixture, not construction rendering. No Unreal UHT/UBT, native Slate geometry, sockets or Windows packaging execution.',
            'output': executed.stdout + executed.stderr, 'inputs_changed_during_run': changed, 'sha256': before,
        }
        if args.record: Path(__file__).with_name('lab-discovery-results.json').write_text(json.dumps(report, indent=2) + '\n')
        return result


if __name__ == '__main__': raise SystemExit(main())
