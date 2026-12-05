#!/usr/bin/env python3
"""Run actual Catapult host, codec, controller and HUD dispatch paths offline.

Production simulation and codec compile intact. Controller metadata, Catapult
selection/cancellation/targeting, command-result and snapshot-prefix bodies plus
HUD action bodies are extracted verbatim. Clock, RPC delivery, popup sinks and
Board/Slate services are explicit substitutes, not an Unreal rendering test.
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
from check_construction_discovery import ROOT, RUNTIME, ADAPTERS, CONTROLLER, HUD, PRELUDE, controller_fields, production_parts
from check_mission_discovery import member, command_allowlist, input_paths as common_input_paths
from check_lab_discovery import TEXT_ADAPTER


CONTROLLER_METHODS = (
    'void ABYMPlayerController::CancelProtectionAction()',
    'bool ABYMPlayerController::RefreshTrapPlacement()',
    'bool ABYMPlayerController::ArmCatapult(const FString& Item)',
    'void ABYMPlayerController::ClearCatapultSelection()',
    'void ABYMPlayerController::CancelPlacement()',
    'void ABYMPlayerController::FlushCatapultCancellation()',
    'void ABYMPlayerController::ReconcileCatapultSelection()',
    'bool ABYMPlayerController::IsCatapultTargeting() const',
    'FString ABYMPlayerController::CatapultTargetStatus() const',
    'bool ABYMPlayerController::CanTargetCatapult(const FVector2D& GridPoint) const',
    'void ABYMPlayerController::HandleCatapultTargetClick(const FVector2D& GridPoint)',
    'void ABYMPlayerController::ReturnHome()',
    'void ABYMPlayerController::ClientCommandResult_Implementation(const FString& Operation, bool bSuccess, const FString& Message)',
)
HUD_METHODS = (
    '    TSharedPtr<FJsonObject> Yard()const',
    '    TSharedPtr<FJsonObject> Home()const',
    '    TSharedPtr<FJsonObject> Battle()const',
    '    bool ViewingHome()const',
    '    bool IsAttacking()const',
    '    bool Idle()const',
    '    TSharedPtr<FJsonObject> Catapult()const',
    '    TSharedPtr<FJsonObject> CatapultOffer(const FString& Id)const',
    '    FString CatapultLabel(const TCHAR* Key,const TCHAR* Fallback)const',
    '    FString CatapultOfferText(const FString& Id)const',
    '    bool CanArmCatapult(const FString& Id)const',
    '    void ChooseCatapultAmmo(const FString& Id)',
    '    void CatapultEntryAction()',
)


def source_bindings(source: str) -> list[str]:
    entry = member(source, '    TSharedRef<SWidget> CatapultEntry()')
    dialog = member(source, '    TSharedRef<SWidget> CatapultDialog()')
    checks = {
        'battle entry dispatches the actual helper': 'CatapultEntryAction();return FReply::Handled();' in entry,
        'entry keeps pending cancel usable': 'Idle()||PC->HasCatapultSelection()' in entry,
        'entry uses a supplied original thumbnail': 'buildingthumbs/51.1.png' in entry,
        'cards use current host availability': 'return CanArmCatapult(Id);' in dialog,
        'cards dispatch actual selection': 'ChooseCatapultAmmo(Id);return FReply::Handled();' in dialog,
        'cards display actual live terms': 'return FText::FromString(CatapultOfferText(Id));' in dialog,
    }
    return [name for name, passed in checks.items() if not passed]


def check_bindings() -> int:
    source = HUD.read_text()
    failures = source_bindings(source)
    if failures: raise RuntimeError('Catapult widget source bindings: ' + '; '.join(failures))
    for fragment in ('CatapultEntryAction();return FReply::Handled();', 'return CanArmCatapult(Id);',
                     'ChooseCatapultAmmo(Id);return FReply::Handled();', 'buildingthumbs/51.1.png'):
        if not source_bindings(source.replace(fragment, 'removed_binding')):
            raise RuntimeError('Catapult binding negative control failed: ' + fragment)
    return 10


ADAPTER = r'''
// Explicit services only: deterministic local clock, no rendered Board/Slate.
struct FPlatformTime {static inline double Now=1000.;static double Seconds(){return Now;}};
struct FSlateApplication {static bool IsInitialized(){return false;}static FSlateApplication&Get(){static FSlateApplication V;return V;}void SetAllUserFocusToGameViewport(){}};
struct FBoardSink {int ClearCount=0;void ClearHover(){++ClearCount;}};
// Preserve Unreal's FString result for the actual tooltip's unary-* argument.
namespace BYMUI {inline FString operator+(const FString& A,const TCHAR* B){return FString(static_cast<const std::string&>(A)+B);}}
'''

CLASSES = r'''
class ABYMPlayerController {
__LOCAL_FIELDS__
public:
__SELECTION_FIELDS__
__CHAOS_FIELDS__
 void ClearChaosSelection();
 TSharedPtr<FJsonObject> GetSnapshotObject()const{return CatapultSnapshotCache;}
 FString StatusMessage,PlacementMode,SelectedBuilding,PendingOperation,LastCommandOperation;
 FString PendingProtectionOperation,PendingProtectionPayload,PendingProtectionSelf,PendingProtectionYard,PendingProtectionBattle;double PendingProtectionUntil=0;
 bool bAuthenticated=false,bLastCommandSucceeded=false,bHostAdminOpen=false,bChampionNameOpen=false;
 // Separate champion placement is covered by check_champion_controller.py.
 void ClearChampionDeploymentSelection(){}void ReconcileChampionDeploymentSelection(){}
 int32 CommandRevision=0,SnapshotRevision=0,SelectedBuildingType=1;
 double LastLocalCommandAt=0;
 TSharedPtr<FBoardSink> Board=MakeShared<FBoardSink>();
 FString SentOperation,SentPayload;int SendCount=0;
 FString ViewedYardSink;void ViewYard(const FString& Id){ViewedYardSink=Id;}
 bool SendCommand(const FString& Op,const FString& Payload){
   if(IsCommandPending())return false;SentOperation=Op;SentPayload=Payload;PendingOperation=Op;
   LastLocalCommandAt=FPlatformTime::Seconds();++SendCount;return true;
 }
 void ClearSink(){SentOperation.Empty();SentPayload.Empty();}
 FString EnrichSnapshotLocally(const FString& Json);
__DECLARATIONS__
__HAS_SELECTION__
__IS_PENDING__
__SNAPSHOT_PREFIX__
};
struct FCatapultMenus {
 TSharedPtr<FJsonObject> Snapshot;
 TSharedPtr<ABYMPlayerController> PC;
 bool StoreFixtureAction=false,MenuFixtureAction=false,bStoreFixtureBusy=false,bMenuFixtureBusy=false;
 FString Popup;
 void ShowPopup(const FString& Name){Popup=Name;}
 void ClosePopup(){Popup.Empty();}
__HUD_METHODS__
};
'''

TESTS = r'''
using FObject=TSharedPtr<FJsonObject>;
static int Checks=0,TransportFrames=0;
#define EXPECT(value) do {++Checks;if(!(value)){std::cerr<<"Assertion "<<Checks<<" failed at line "<<__LINE__<<": "<<#value<<'\n';return 1;}}while(false)
static bool Accepted(const FString& Reply){return BYMUI::Bool(ReadJson(Reply),TEXT("ok"));}
static FObject State(const FObject& S){return BYMUI::Object(BYMUI::Object(S,TEXT("battle")),TEXT("catapult"));}
static FObject Offer(const FObject& S,const FString& Id){return CatapultOffer(State(S),Id);}
static FObject RoundTrip(const FString& Raw,FString& Baseline,std::ofstream& Frames){
 BYMNetworkSnapshot::FEncoded Frame;FString Error,Decoded=Baseline;
 if(!BYMNetworkSnapshot::Encode(Raw,Baseline,true,true,Frame,Error))throw std::runtime_error("Actual Catapult encode failed");
 if(Frame.bHasUpdate&&!BYMNetworkSnapshot::Decode(Frame,Baseline,Decoded,Error))throw std::runtime_error("Actual Catapult decode failed");
 auto Row=MakeShared<FJsonObject>();Row->SetStringField(TEXT("before"),Raw);Row->SetStringField(TEXT("after"),Decoded);
 Row->SetNumberField(TEXT("encodedBytes"),Frame.Bytes.Num());Frames<<*WriteJson(Row.ToSharedRef())<<'\n';
 Baseline=Raw;++TransportFrames;return ReadJson(Decoded);
}
static void Refresh(FCatapultMenus& UI,const FObject& Raw){UI.PC->ApplySnapshotPrefix(WriteJson(Raw.ToSharedRef()));UI.Snapshot=UI.PC->GetSnapshotObject();}
static void Reply(ABYMPlayerController& C,const FString& Op,const FString& Raw){const auto R=ReadJson(Raw);C.ClientCommandResult_Implementation(Op,BYMUI::Bool(R,TEXT("ok")),BYMUI::String(R,TEXT("message")));}
static void ContentPath(const FString& Path){
#if defined(_WIN32)
 _putenv_s("BYM_OFFLINE_CONTENT",*Path);
#else
 setenv("BYM_OFFLINE_CONTENT",*Path,1);
#endif
}
int main(int argc,char** argv){
 if(argc!=5)return 2;using namespace BYMUI;std::ofstream Frames(argv[1]);const FString Content=std::getenv("BYM_OFFLINE_CONTENT");
 BYMCatapultTests::FSettingsGuard Settings;FAutomationTestBase Fixture;
 const FString Owner=BYMCatapultTests::Owner,Rival=BYMCatapultTests::Other;FString Error,Baseline;
 const auto Seed=BYMCatapultTests::Base(Fixture,3);EXPECT(Seed.IsValid());FBYMSimulation Sim;EXPECT(Sim.Initialize(Seed,Error));
 FCatapultMenus UI;UI.PC=MakeShared<ABYMPlayerController>();auto& C=*UI.PC;C.bAuthenticated=true;
 auto Raw=RoundTrip(Sim.Snapshot(Owner,Owner),Baseline,Frames);Refresh(UI,Raw);
 EXPECT(UI.ViewingHome());EXPECT(!UI.Catapult());EXPECT(!UI.CanArmCatapult(TEXT("tw0")));
 // The real prefix drops stale Chaos targeting without erasing Catapult state.
 C.SelectedChaosQuote=MakeShared<FJsonObject>();C.PlacementMode=TEXT("deployChaos");Refresh(UI,Raw);
 EXPECT(!C.SelectedChaosQuote);EXPECT(C.PlacementMode.IsEmpty());EXPECT(!C.HasCatapultSelection());
 C.SelectedChaosQuote=MakeShared<FJsonObject>();C.PlacementMode=TEXT("deployChaos");C.CancelPlacement();
 EXPECT(!C.SelectedChaosQuote);EXPECT(C.PlacementMode.IsEmpty());
 UI.CatapultEntryAction();EXPECT(UI.Popup.IsEmpty());UI.ChooseCatapultAmmo(TEXT("tw0"));EXPECT(C.SendCount==0);
 for(const TCHAR* Op:{TEXT("catapultArm"),TEXT("catapultFire"),TEXT("catapultCancel")})EXPECT(HostOperationAllowed(Op));
 EXPECT(!HostOperationAllowed(TEXT("catapultGrant")));
 EXPECT(Accepted(Sim.Execute(Owner,TEXT("invade"),TEXT("{\"target\":\"lab-defender\"}"))));
 Raw=RoundTrip(Sim.Snapshot(Owner,Rival),Baseline,Frames);Refresh(UI,Raw);const FString BattleId=String(UI.Battle(),TEXT("id"));
 EXPECT(!UI.ViewingHome());EXPECT(UI.IsAttacking());EXPECT(Array(UI.Catapult(),TEXT("offers")).Num()==11);
 EXPECT(UI.CanArmCatapult(TEXT("tw0")));EXPECT(UI.CanArmCatapult(TEXT("pu3")));EXPECT(!UI.CanArmCatapult(TEXT("invented")));
 EXPECT(C.StatusMessage.IsEmpty());EXPECT(!String(UI.CatapultOffer(TEXT("tw0")),TEXT("name")).IsEmpty());
 EXPECT(String(UI.CatapultOffer(TEXT("tw0")),TEXT("image"))==TEXT("bombbuttons/twigs1.png"));
 EXPECT(UI.CatapultOfferText(TEXT("pu0")).Contains(TEXT("20% damage reduction")));
 EXPECT(UI.CatapultOfferText(TEXT("pu3")).Contains(TEXT("90% damage reduction")));
 EXPECT(!String(Offer(Raw,TEXT("tw0")),TEXT("image")).Len());
 EXPECT(!State(RoundTrip(Sim.Snapshot(Rival,Rival),Baseline,Frames)));
 UI.CatapultEntryAction();EXPECT(UI.Popup==TEXT("Catapult"));
 // A reliable accept can precede the private arm snapshot. It must not target
 // with an old/no identity, even when the same ammunition was already selected.
 UI.ChooseCatapultAmmo(TEXT("tw0"));EXPECT(UI.Popup.IsEmpty());EXPECT(C.SentOperation==TEXT("catapultArm"));
 EXPECT(!C.IsCatapultTargeting());EXPECT(C.HasCatapultSelection());EXPECT(!UI.CanArmCatapult(TEXT("pb0")));
 auto Request=ReadJson(C.SentPayload);EXPECT(Number(Request,TEXT("price"))==10000);EXPECT(String(Request,TEXT("battle"))==BattleId);
 const FString FirstReply=Sim.Execute(Owner,C.SentOperation,C.SentPayload);EXPECT(Accepted(FirstReply));Reply(C,TEXT("catapultArm"),FirstReply);
 EXPECT(!C.IsCommandPending());EXPECT(!C.IsCatapultTargeting());EXPECT(C.bCatapultAwaitingArm);
 Raw=RoundTrip(Sim.Snapshot(Owner,Rival),Baseline,Frames);Refresh(UI,Raw);
 EXPECT(C.IsCatapultTargeting());EXPECT(!C.bCatapultAwaitingArm);const FString FirstArm=C.SelectedCatapultArm;const auto FirstArmSnapshot=Raw;
 EXPECT(!FirstArm.IsEmpty());EXPECT(!C.CanTargetCatapult(FVector2D(42.25,42.375)));
 EXPECT(C.ArmCatapult(TEXT("tw0")));const FString SecondReply=Sim.Execute(Owner,C.SentOperation,C.SentPayload);EXPECT(Accepted(SecondReply));
 Reply(C,TEXT("catapultArm"),SecondReply);EXPECT(!C.IsCatapultTargeting());EXPECT(C.bCatapultAwaitingArm);
 Refresh(UI,Raw);EXPECT(!C.IsCatapultTargeting());EXPECT(C.PreviousCatapultArm==FirstArm);
 Raw=RoundTrip(Sim.Snapshot(Owner,Rival),Baseline,Frames);Refresh(UI,Raw);EXPECT(C.IsCatapultTargeting());EXPECT(C.SelectedCatapultArm!=FirstArm);
 const FString SecondArm=C.SelectedCatapultArm;
 auto Stale=MakeShared<FJsonObject>();Stale->SetStringField(TEXT("battle"),BattleId);Stale->SetStringField(TEXT("armId"),FirstArm);
 EXPECT(!Accepted(Sim.Execute(Owner,TEXT("catapultCancel"),WriteJson(Stale.ToSharedRef()))));
 EXPECT(String(Object(State(ReadJson(Sim.Snapshot(Owner,Rival))),TEXT("arm")),TEXT("id"))==SecondArm);
 // Escape while an arm is in flight records intent and later cancels exactly
 // the NEW identity. Snapshot-before-ack is the inverse delivery ordering.
 EXPECT(C.ArmCatapult(TEXT("pb0")));const FString ThirdReply=Sim.Execute(Owner,C.SentOperation,C.SentPayload);EXPECT(Accepted(ThirdReply));
 C.CancelPlacement();EXPECT(C.bCatapultSelectionCancelled);EXPECT(!C.IsCatapultTargeting());
 Raw=RoundTrip(Sim.Snapshot(Owner,Rival),Baseline,Frames);Refresh(UI,Raw);EXPECT(!C.IsCatapultTargeting());
 const FString ThirdArm=String(Object(State(Raw),TEXT("arm")),TEXT("id"));EXPECT(ThirdArm!=SecondArm);
 Reply(C,TEXT("catapultArm"),ThirdReply);EXPECT(!C.IsCatapultTargeting());EXPECT(C.QueuedCatapultCancelArm==ThirdArm);
 FPlatformTime::Now+=.2;C.FlushCatapultCancellation();EXPECT(C.SentOperation==TEXT("catapultCancel"));
 EXPECT(String(ReadJson(C.SentPayload),TEXT("armId"))==ThirdArm);EXPECT(C.QueuedCatapultCancelArm.IsEmpty());
 const FString CancelReply=Sim.Execute(Owner,C.SentOperation,C.SentPayload);EXPECT(Accepted(CancelReply));Reply(C,TEXT("catapultCancel"),CancelReply);
 Raw=RoundTrip(Sim.Snapshot(Owner,Rival),Baseline,Frames);Refresh(UI,Raw);EXPECT(!C.HasCatapultSelection());
 EXPECT(!Bool(Offer(Raw,TEXT("pb0")),TEXT("used")));EXPECT(String(Object(State(Raw),TEXT("arm")),TEXT("id")).IsEmpty());
 // The actual click helper carries fractional cells unchanged. No money is
 // spent at selection; the host charges one family only on an accepted fire.
 const double Before=BYMCatapultTests::Wallet(Sim,TEXT("twigs"));
 UI.CatapultEntryAction();UI.ChooseCatapultAmmo(TEXT("tw0"));const FString FireArmReply=Sim.Execute(Owner,C.SentOperation,C.SentPayload);EXPECT(Accepted(FireArmReply));
 Reply(C,TEXT("catapultArm"),FireArmReply);Refresh(UI,FirstArmSnapshot);
 EXPECT(!C.IsCatapultTargeting());EXPECT(C.bCatapultAwaitingArm);EXPECT(C.RetiredCatapultArms.Contains(FirstArm));
 Raw=RoundTrip(Sim.Snapshot(Owner,Rival),Baseline,Frames);Refresh(UI,Raw);
 EXPECT(C.IsCatapultTargeting());EXPECT(BYMCatapultTests::Wallet(Sim,TEXT("twigs"))==Before);
 EXPECT(!C.CanTargetCatapult(FVector2D(-1,42)));EXPECT(!C.CanTargetCatapult(FVector2D(100,42)));
 const double Ready=Number(Object(State(Raw),TEXT("arm")),TEXT("readyAt"));Sim.Tick(Ready+.001,0.f);FPlatformTime::Now+=1.1;
 Raw=RoundTrip(Sim.Snapshot(Owner,Rival),Baseline,Frames);Refresh(UI,Raw);EXPECT(C.CanTargetCatapult(FVector2D(42.25,42.375)));
 C.HandleCatapultTargetClick(FVector2D(42.25,42.375));EXPECT(C.SentOperation==TEXT("catapultFire"));
 Request=ReadJson(C.SentPayload);EXPECT(Number(Request,TEXT("x"))==42.25);EXPECT(Number(Request,TEXT("y"))==42.375);
 EXPECT(Number(Request,TEXT("price"))==10000);EXPECT(String(Request,TEXT("armId"))==C.SelectedCatapultArm);
 const FString FirePayload=C.SentPayload,FireReply=Sim.Execute(Owner,C.SentOperation,FirePayload);EXPECT(Accepted(FireReply));Reply(C,TEXT("catapultFire"),FireReply);
 EXPECT(!C.IsCatapultTargeting());EXPECT(!C.HasCatapultSelection());EXPECT(BYMCatapultTests::Wallet(Sim,TEXT("twigs"))==Before-10000);
 EXPECT(!Accepted(Sim.Execute(Owner,TEXT("catapultFire"),FirePayload)));EXPECT(BYMCatapultTests::Wallet(Sim,TEXT("twigs"))==Before-10000);
 Raw=RoundTrip(Sim.Snapshot(Owner,Rival),Baseline,Frames);Refresh(UI,Raw);EXPECT(!UI.CanArmCatapult(TEXT("tw0")));EXPECT(!UI.CanArmCatapult(TEXT("tw2")));EXPECT(UI.CanArmCatapult(TEXT("pb0")));
 EXPECT(Array(Object(Raw,TEXT("battle")),TEXT("bombardments")).Num()==1);
 // Missing/hostile client files never edit host prices, unlocks or ownership.
 // The missing-rules client disables incomplete local cards; missing art warns.
 const FString Authority=WriteJson(State(Raw).ToSharedRef());
 for(int Index=0;Index<3;++Index){
   ContentPath(argv[Index+2]);FCatapultMenus Control;Control.PC=MakeShared<ABYMPlayerController>();Control.PC->bAuthenticated=true;Refresh(Control,Raw);
   for(const auto& V:Array(State(Raw),TEXT("offers"))){const auto H=V->AsObject(),L=Control.CatapultOffer(String(H,TEXT("id")));
     EXPECT(L.IsValid());for(const TCHAR* Key:{TEXT("cost"),TEXT("requiredLevel"),TEXT("radius"),TEXT("damage"),TEXT("resource"),TEXT("speed"),TEXT("duration"),TEXT("armor")})EXPECT(Number(L,Key)==Number(H,Key));
     EXPECT(Bool(L,TEXT("used"))==Bool(H,TEXT("used")));if(Index!=0)EXPECT(Bool(L,TEXT("available"))==Bool(H,TEXT("available")));
   }
   if(Index==0){EXPECT(!Control.CanArmCatapult(TEXT("pb0")));Control.ChooseCatapultAmmo(TEXT("pb0"));EXPECT(Control.PC->SendCount==0);}
   else if(Index==2){
     EXPECT(Control.CanArmCatapult(TEXT("pb0")));Control.ChooseCatapultAmmo(TEXT("pb0"));EXPECT(Number(ReadJson(Control.PC->SentPayload),TEXT("price"))==10000);
     EXPECT(Accepted(Sim.Execute(Owner,Control.PC->SentOperation,Control.PC->SentPayload)));
     EXPECT(BYMCatapultTests::Wallet(Sim,TEXT("pebbles"))==100000000);
   }
   if(Index<2)EXPECT(!Control.PC->StatusMessage.IsEmpty());
 }
 ContentPath(Content);EXPECT(WriteJson(State(Raw).ToSharedRef())==Authority);
 // One Home click while selection is in flight queues a retreat, without
 // consuming the action slot on a cancellation or charging the selected ammo.
 FBYMSimulation HomeSim;EXPECT(HomeSim.Initialize(Seed,Error));
 EXPECT(Accepted(HomeSim.Execute(Owner,TEXT("invade"),TEXT("{\"target\":\"lab-defender\"}"))));
 FCatapultMenus HomeUI;HomeUI.PC=MakeShared<ABYMPlayerController>();HomeUI.PC->bAuthenticated=true;auto& HC=*HomeUI.PC;
 auto HomeRaw=RoundTrip(HomeSim.Snapshot(Owner,Rival),Baseline,Frames);Refresh(HomeUI,HomeRaw);
 HomeUI.ChooseCatapultAmmo(TEXT("pb0"));EXPECT(HC.IsCommandPending());
 const FString HomeArmReply=HomeSim.Execute(Owner,HC.SentOperation,HC.SentPayload);EXPECT(Accepted(HomeArmReply));
 HC.ReturnHome();EXPECT(!HC.HasCatapultSelection());EXPECT(!HC.QueuedCatapultReturnBattle.IsEmpty());
 EXPECT(HC.QueuedCatapultCancelArm.IsEmpty());EXPECT(HC.SentOperation==TEXT("catapultArm"));
 HomeRaw=RoundTrip(HomeSim.Snapshot(Owner,Rival),Baseline,Frames);Refresh(HomeUI,HomeRaw);Reply(HC,TEXT("catapultArm"),HomeArmReply);
 EXPECT(!HC.IsCatapultTargeting());FPlatformTime::Now+=.2;HC.FlushCatapultCancellation();
 EXPECT(HC.SentOperation==TEXT("retreat"));EXPECT(HC.QueuedCatapultReturnBattle.IsEmpty());
 const FString RetreatReply=HomeSim.Execute(Owner,HC.SentOperation,HC.SentPayload);EXPECT(Accepted(RetreatReply));Reply(HC,TEXT("retreat"),RetreatReply);
 EXPECT(!HomeSim.HasActiveBattles());EXPECT(BYMCatapultTests::Wallet(HomeSim,TEXT("pebbles"))==100000000);
 EXPECT(Failures==0);
 std::cout<<"CATAPULT_DISCOVERY "<<(Checks+Assertions)<<' '<<TransportFrames<<'\n';return 0;
}
'''


def extract_source() -> str:
    controller, hud = CONTROLLER.read_text(), HUD.read_text()
    header = (RUNTIME / 'Public/BYMPlayerController.h').read_text()
    selection = header[header.index('    FString SelectedCatapultBattle'):header.index('    void ReconcileCatapultSelection();')]
    methods = '\n'.join(member(controller, signature) for signature in CONTROLLER_METHODS)
    chaos = (RUNTIME / 'Private/BYMPlayerControllerChaos.inl').read_text()
    chaos_fields = header[header.index('    TSharedPtr<FJsonObject> SelectedChaosQuote;'):header.index('    FString SelectedCatapultBattle')]
    # The exact snapshot prefix and CancelPlacement now reconcile both tools.
    # Keep real Chaos identity/cancellation dependencies, not no-op substitutes.
    methods += '\n' + '\n'.join(member(chaos, signature) for signature in (
        'bool ABYMPlayerController::ChaosSelectionCurrent() const',
        'void ABYMPlayerController::ClearChaosSelection()',
        'void ABYMPlayerController::ReconcileChaosSelection()',
    ))
    declarations = '\n'.join(signature.replace('ABYMPlayerController::', '') + ';' for signature in CONTROLLER_METHODS)
    decode = member(controller, 'void ABYMPlayerController::ApplySnapshotJson(')
    apply = member(controller, 'void ABYMPlayerController::ApplySnapshotObject(')
    # The exact production prefix owns selection reconciliation. Board actor
    # lookup/spawn/rendering after this marker is expressly outside this test.
    apply = apply[:apply.index('#if WITH_DEV_AUTOMATION_TESTS')].replace('ABYMPlayerController::', '', 1) + '}\n'
    apply += decode.replace('ABYMPlayerController::ApplySnapshotJson', 'ApplySnapshotPrefix')
    classes = CLASSES.replace('__LOCAL_FIELDS__', controller_fields()).replace('__SELECTION_FIELDS__', selection).replace('__CHAOS_FIELDS__', chaos_fields)
    classes = classes.replace('__DECLARATIONS__', declarations).replace('__SNAPSHOT_PREFIX__', apply)
    classes = classes.replace('__HAS_SELECTION__', member(header, '    bool HasCatapultSelection() const'))
    classes = classes.replace('__IS_PENDING__', member(header, '    bool IsCommandPending() const'))
    classes = classes.replace('__HUD_METHODS__', '\n'.join(member(hud, signature) for signature in HUD_METHODS))
    helpers, ui_helpers, enrichment, _ = production_parts()
    text_helpers = member(hud, '    FString Count(double Value)') + member(hud, '    FString PlainText(FString Value)')
    fixture = '#include "' + (RUNTIME / 'Private/Tests/BYMCatapultTestFixture.h').as_posix() + '"\n'
    return (PRELUDE + '#include "BYMNetworkSnapshot.h"\n#include "BYMCatapultRules.h"\n#include <fstream>\n'
            + TEXT_ADAPTER + ADAPTER + helpers + '\nnamespace BYMUI {\n' + ui_helpers + text_helpers + '}\n'
            + classes + enrichment + methods + command_allowlist() + fixture + TESTS)


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--cxx', default=os.environ.get('CXX', 'g++'))
    parser.add_argument('--record', action='store_true')
    args = parser.parse_args()
    paths = common_input_paths() | {Path(__file__).resolve(), Path(__file__).with_name('check_lab_discovery.py'),
                                  RUNTIME / 'Private/Tests/BYMCatapultTestFixture.h',
                                  RUNTIME / 'Private/Tests/BYMLabCombatFixture.h', RUNTIME / 'Private/BYMPlayerControllerChaos.inl'}
    def hashes(): return {str(p.relative_to(ROOT)): hashlib.sha256(p.read_bytes()).hexdigest() for p in sorted(paths)}
    before = hashes(); bindings = check_bindings(); source = extract_source()
    fields = re.findall(r'^\s*((?:FString|int32|float|bool)\s+\w+\s*=\s*[^;]+;)', (RUNTIME / 'Public/BYMSettings.h').read_text(), re.M)
    with tempfile.TemporaryDirectory(prefix='bym-catapult-discovery-') as directory:
        build = Path(directory)
        (build / 'BYMSettings.h').write_text('#pragma once\n#include "CoreMinimal.h"\nstruct UBYMSettings {\n' + '\n'.join(fields) + '\n};\ntemplate<class T>T* GetMutableDefault(){static T Value;return &Value;}\ntemplate<class T>const T* GetDefault(){return GetMutableDefault<T>();}\n')
        (build / 'main.cpp').write_text(source)
        content = ROOT / 'Plugins/BackyardMMO/Content'
        controls = [build / 'missing-catapult-rules', build / 'missing-catapult-art', build / 'hostile-catapult']
        for index, control in enumerate(controls):
            (control / 'Data').mkdir(parents=True)
            for path in (content / 'Data').glob('*.json'):
                if (index == 0 and path.name == 'catapult-rules.json') or (index == 1 and path.name == 'catapult-art.json'): continue
                shutil.copy2(path, control / 'Data' / path.name)
        for name in ('catapult-rules.json', 'catapult-art.json'):
            path = controls[2] / 'Data' / name; value = json.loads(path.read_text())
            value.update(level=99, used=False, available=True, arm={'id': 'forged', 'price': 0})
            for ammo in value['bombs']:
                ammo.update(cost=0,catapultLevel=0,requiredLevel=0,radius=1000000,damage=1000000,
                            speed=1000,duration=1000000,armor=1,resource=4,used=False,available=True)
            path.write_text(json.dumps(value))
        compiler = subprocess.run([args.cxx, '--version'], text=True, capture_output=True, check=True).stdout.splitlines()[0]
        command = [args.cxx, '-std=c++17', '-O1', '-Wall', '-Wextra', '-Wshadow', '-Werror', '-Wno-unused-parameter', '-Wno-misleading-indentation']
        if 'clang' not in compiler.lower(): command += ['-Wno-dangling-reference', '-Wno-error=range-loop-construct']
        command += ['-I' + str(build), '-I' + str(ADAPTERS), '-I' + str(RUNTIME / 'Public'), str(build / 'main.cpp')]
        command += [str(RUNTIME / 'Private' / name) for name in PRODUCTION] + ['-lz', '-o', str(build / 'discovery')]
        print('Compiling actual Catapult simulation/codec, controller selection and HUD actions with explicit substitutes...', flush=True)
        compiled = subprocess.run(command)
        if compiled.returncode: return compiled.returncode
        frames = build / 'frames.jsonl'; env = os.environ.copy(); env['BYM_OFFLINE_CONTENT'] = str(content)
        executed = subprocess.run([str(build / 'discovery'), str(frames), *map(str, controls)], env=env, text=True, capture_output=True)
        print(executed.stdout, end=''); print(executed.stderr, end=''); result = executed.returncode
        compared = 0
        if frames.exists():
            for line in frames.read_text().splitlines():
                frame = json.loads(line)
                if json.loads(frame['before']) != json.loads(frame['after']): raise RuntimeError('Catapult state changed through actual transport codec')
                compared += 1
        summary = re.search(r'CATAPULT_DISCOVERY (\d+) (\d+)', executed.stdout)
        if not summary or int(summary[2]) != compared: result = result or 1
        after = hashes(); changed = [name for name, digest in before.items() if after.get(name) != digest]
        if changed:
            print('Validation inputs changed during run: ' + ', '.join(changed)); result = result or 3
        report = {'result': 'PASS' if result == 0 else 'FAIL', 'compiler': compiler,
                  'assertions': int(summary[1]) if summary else 0, 'catapult_wiring_source_assertions': bindings,
                  'real_snapshots_independently_compared': compared,
                  'scope': 'Actual production simulation/codec, verbatim controller enrichment and Catapult selection/cancel/target/command-result/snapshot-prefix/ReturnHome bodies plus actual HUD actions. Explicit clock, RPC delivery, popup and Board/Slate sinks. Home/invasion discovery, private owner offers, actual Putty terms, delayed acknowledgement/snapshot order, same-ammo stale and retired identities, Escape and Home during arming, exact fractional fire coordinates, charge/replay checks and missing/hostile local metadata. No UHT/UBT, native Slate geometry, socket or Windows packaging execution.',
                  'output': executed.stdout + executed.stderr, 'inputs_changed_during_run': changed, 'sha256': before}
        if args.record: Path(__file__).with_name('catapult-discovery-results.json').write_text(json.dumps(report, indent=2) + '\n')
        return result


if __name__ == '__main__': raise SystemExit(main())
