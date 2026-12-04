#!/usr/bin/env python3
"""Exercise real host beginner ladder -> codec -> actual HUD/controller Scout.

Production simulation and codec compile intact. Small real controller and HUD
member bodies compile verbatim with explicit RPC, popup and cancellation sinks.
This does not compile Unreal/Slate or claim native Windows/socket execution.
"""
from __future__ import annotations
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import subprocess
import tempfile

from run import PRODUCTION
from check_construction_discovery import ROOT, RUNTIME, ADAPTERS, CONTROLLER, HUD, PRELUDE, production_parts
from check_mission_discovery import member, input_paths as common_input_paths
from check_lab_discovery import TEXT_ADAPTER

HUD_METHODS = (
    '    bool RivalPageMatches()const',
    '    void ReceiveRivalsPage(const FString& Json)',
    '    void RequestRivalsPage(int32 Page)',
    '    void SelectRivalsFilter(bool bBeginnerOnly)',
    '    FString RivalKindLabel(const TSharedPtr<FJsonObject>& Entry)const',
    '    FString RivalsEmptyText()const',
    '    void ScoutRankedYard(const FString& Id)',
)
CONTROLLER_METHODS = (
    'void ABYMPlayerController::RequestLadder(int32 Page, bool bBeginnerOnly)',
    'void ABYMPlayerController::ApplyLadderJson(const FString& Json)',
    'void ABYMPlayerController::ViewYard(const FString& Id)',
)


def binding_contract(source: str) -> dict[str, bool]:
    dialog = member(source, '    TSharedRef<SWidget> RivalsDialog()')
    popup = member(source, '    void ShowPopup(const FString& Name)')
    tick = member(source, '    virtual void Tick(const FGeometry& Geometry,double Time,float Delta) override')
    return {
        'Rankings entry requests the selected filter': 'RequestRivalsPage(LadderPage)' in popup,
        'All tab calls actual filter helper': '[this](){SelectRivalsFilter(false);}' in dialog,
        'Beginner tab calls actual filter helper': '[this](){SelectRivalsFilter(true);}' in dialog,
        'Scout calls actual guarded helper': '[this,Id](){ScoutRankedYard(Id);}' in dialog,
        'Previous retains current filter': 'RequestRivalsPage(LadderPage-1);' in dialog,
        'Next retains current filter': 'RequestRivalsPage(LadderPage+1);' in dialog,
        'Refresh retains current filter': 'RequestRivalsPage(LadderPage);' in dialog,
        'Previous bounds use real current page': 'return RivalPageMatches()&&LadderPage>0;' in dialog,
        'Next bounds use actual host page count': 'return RivalPageMatches()&&LadderPage+1<Number(Ladder,TEXT("totalPages"),1);' in dialog,
        'List hides a mismatched filter': 'if(Current)for(const auto& V:Array(Ladder,TEXT("entries")))' in dialog,
        'Labels use authoritative rookie and level fields': 'RivalKindLabel(E)' in dialog,
        'Existing source styled Button helper retained': 'const auto Beginners=Button(' in dialog,
        'Pager stays outside scrolling rows': 'Body->AddSlot().AutoHeight().Padding(0,10,0,0)[Pager]' in dialog,
        'Network completion uses late-filter guard': 'ReceiveRivalsPage(PC->LastLadder)' in tick,
        'Tick never polls a ladder': 'RequestLadder(' not in tick and 'RequestRivalsPage(' not in tick,
    }


def check_bindings() -> int:
    source = HUD.read_text()
    checks = binding_contract(source)
    failed = [key for key, passed in checks.items() if not passed]
    if failed: raise RuntimeError('; '.join(failed))
    count = len(checks)
    for fragment in ('SelectRivalsFilter(true);', 'ScoutRankedYard(Id);', 'RequestRivalsPage(LadderPage+1);',
                     'if(Current)for(const auto& V:Array(Ladder,TEXT("entries")))', 'ReceiveRivalsPage(PC->LastLadder)'):
        if all(binding_contract(source.replace(fragment, 'removed_binding')).values()):
            raise RuntimeError('Binding negative control failed: ' + fragment)
        count += 1
    controller = CONTROLLER.read_text()
    server = (RUNTIME / 'Private/BYMServerSubsystem.cpp').read_text()
    rpc = member(controller, 'void ABYMPlayerController::ServerLadder_Implementation(int32 Page, bool bBeginnerOnly)')
    forward = member(server, 'FString UBYMServerSubsystem::GetLadder(const FString& AccountId, int32 Page, bool bBeginnerOnly)')
    checks = {
        'ladder remains compressed stream two': 'QueueNetworkPayload(2,' in rpc and 'bBeginnerOnly), false)' in rpc,
        'existing authenticated server call gate retained': 'AllowServerCall(0, true)' in rpc,
        'server validates account': 'if (!IsAccountOnline(AccountId))' in forward,
        'server forwards real filter before host pagination': 'Simulation->Ladder(FMath::Clamp(Page, 0, 100000), bBeginnerOnly)' in forward,
    }
    failed = [key for key, passed in checks.items() if not passed]
    if failed: raise RuntimeError('; '.join(failed))
    return count + len(checks)


CLASSES = r'''
class ABYMPlayerController {
public:
 bool bAuthenticated=false;
 FString LastLadder,SelectedBuilding;
 int32 LadderRevision=0,Cancellations=0,LadderCalls=0,ViewCalls=0,RequestedPage=-1;
 bool RequestedFilter=false;
 std::function<void(int32,bool)> LadderDispatchForAutomation;
 std::function<void(const FString&)> ViewYardDispatchForAutomation;
 std::function<void(int32,bool)> DeliverRequest;
 std::function<void(const FString&)> DeliverView;
 void CancelPlacement(){++Cancellations;}
 void ServerLadder(int32 Page,bool Filter){++LadderCalls;RequestedPage=Page;RequestedFilter=Filter;if(DeliverRequest)DeliverRequest(Page,Filter);}
 void ServerViewYard(const FString& Id){++ViewCalls;if(DeliverView)DeliverView(Id);}
__CONTROLLER_DECLARATIONS__
};
struct FRivalsMenus {
 TSharedPtr<FJsonObject> Snapshot,Ladder;
 TSharedPtr<ABYMPlayerController> PC=MakeShared<ABYMPlayerController>();
 bool bBeginnerRivals=false,bRefreshPopup=false;
 int32 LadderPage=0,Closed=0;
 FString RivalsError,Popup=TEXT("Rivals");
 void ClosePopup(){++Closed;Popup.Empty();}
__HUD_METHODS__
};
'''

TESTS = r'''
using FObject=TSharedPtr<FJsonObject>;
static int Checks=0,FramesCompared=0;
#define EXPECT(value) do {++Checks;if(!(value)){std::cerr<<"Assertion "<<Checks<<" failed at line "<<__LINE__<<": "<<#value<<'\n';return 1;}}while(false)
static FString RoundTrip(const FString& Raw,FString& Baseline,std::ofstream& Frames){
 BYMNetworkSnapshot::FEncoded Frame;FString Error,Decoded=Baseline;
 if(!BYMNetworkSnapshot::Encode(Raw,Baseline,true,true,Frame,Error))throw std::runtime_error("Real ladder encode failed");
 if(Frame.bHasUpdate&&!BYMNetworkSnapshot::Decode(Frame,Baseline,Decoded,Error))throw std::runtime_error("Real ladder decode failed");
 auto Row=MakeShared<FJsonObject>();Row->SetStringField(TEXT("before"),Raw);Row->SetStringField(TEXT("after"),Decoded);
 Row->SetNumberField(TEXT("encodedBytes"),Frame.Bytes.Num());Frames<<*BYMUI::Json(Row)<<'\n';
 Baseline=Raw;++FramesCompared;return Decoded;
}
int main(int argc,char** argv){
 if(argc!=2)return 2;using namespace BYMUI;std::ofstream Frames(argv[1]);FString Error,Baseline;
 GetMutableDefault<UBYMSettings>()->RivalBotCount=400;
 FBYMSimulation Seed;const FString Owner=TEXT("beginner-discovery-player");
 EXPECT(Seed.Initialize(nullptr,Error));EXPECT(Seed.AddPlayer(Owner,TEXT("New player"),Error));
 TSet<FString> Beginners;for(int32 Page=0;Page<2;++Page)for(const auto& Value:Array(Parse(Seed.Ladder(Page,true)),TEXT("entries")))Beginners.Add(String(Value->AsObject(),TEXT("id")));
 EXPECT(Beginners.Num()==60);
 const auto Save=Seed.Serialize();
 for(const auto& Value:Array(Save,TEXT("yards"))){const auto Yard=Value->AsObject();Yard->SetNumberField(TEXT("rp"),Beginners.Contains(String(Yard,TEXT("id")))?0:100000);
  if(String(Yard,TEXT("id"))==Owner)Object(Yard,TEXT("army"))->SetNumberField(TEXT("C1"),1); // Fixture: player has trained one ordinary Pokey.
 }
 FBYMSimulation Sim;EXPECT(Sim.Initialize(Save,Error));
 const FString All=Sim.Ladder(0,false),Beginner=Sim.Ladder(0,true);
 EXPECT(Number(Parse(All),TEXT("total"))==401);EXPECT(!Bool(Parse(All),TEXT("beginnerOnly")));
 EXPECT(Number(Parse(Beginner),TEXT("total"))==60);EXPECT(Number(Parse(Beginner),TEXT("totalPages"))==2);EXPECT(Array(Parse(Beginner),TEXT("entries")).Num()==50);
 for(const auto& Value:Array(Parse(All),TEXT("entries")))EXPECT(!Bool(Value->AsObject(),TEXT("beginnerRival")));
 TSet<FString> Found;TMap<FString,int32> GlobalRanks;
 for(int32 Page=0;Page<9;++Page){const auto PageData=Parse(Sim.Ladder(Page,false));EXPECT(Array(PageData,TEXT("entries")).Num()<=50);
  for(const auto& Value:Array(PageData,TEXT("entries"))){const auto E=Value->AsObject();GlobalRanks.Add(String(E,TEXT("id")),static_cast<int32>(Number(E,TEXT("rank"))));}}
 for(int32 Page=0;Page<2;++Page){const auto P=Parse(RoundTrip(Sim.Ladder(Page,true),Baseline,Frames));
  EXPECT(Bool(P,TEXT("beginnerOnly")));EXPECT(Number(P,TEXT("page"))==Page);EXPECT(Array(P,TEXT("entries")).Num()==(Page?10:50));
  for(const auto& Value:Array(P,TEXT("entries"))){const auto E=Value->AsObject();const FString Id=String(E,TEXT("id"));
   EXPECT(Bool(E,TEXT("bot")));EXPECT(Bool(E,TEXT("activeBot")));EXPECT(Bool(E,TEXT("beginnerRival")));EXPECT(Id!=Owner);EXPECT(!Found.Contains(Id));Found.Add(Id);
   EXPECT(Number(E,TEXT("rank"))==GlobalRanks.FindRef(Id));EXPECT(Number(E,TEXT("rank"))>341);EXPECT(Number(E,TEXT("townHall"))==1);EXPECT(Number(E,TEXT("level"))<=3);}}
 EXPECT(Found.Num()==60);
 FRivalsMenus UI;auto& C=*UI.PC;C.bAuthenticated=true;UI.Snapshot=Parse(Sim.Snapshot(Owner,Owner));
 auto Receive=[&](const FString& Raw){C.ApplyLadderJson(RoundTrip(Raw,Baseline,Frames));UI.ReceiveRivalsPage(C.LastLadder);};
 Receive(All);EXPECT(UI.RivalPageMatches());EXPECT(UI.LadderPage==0);FString Pending;
 C.DeliverRequest=[&](int32 Page,bool Filter){Pending=Sim.Ladder(Page,Filter);};
 UI.SelectRivalsFilter(true);EXPECT(C.LadderCalls==1);EXPECT(C.RequestedFilter);EXPECT(C.RequestedPage==0);EXPECT(!UI.RivalPageMatches());EXPECT(UI.RivalsEmptyText()==TEXT("Loading rivals..."));
 Receive(All);EXPECT(!UI.RivalPageMatches());EXPECT(UI.bBeginnerRivals);UI.ScoutRankedYard(Owner);EXPECT(C.ViewCalls==0);
 Receive(Pending);EXPECT(UI.RivalPageMatches());EXPECT(Array(UI.Ladder,TEXT("entries")).Num()==50);
 const auto First=Array(UI.Ladder,TEXT("entries"))[0]->AsObject();EXPECT(UI.RivalKindLabel(First).Contains(TEXT("Pokeys only")));EXPECT(UI.RivalKindLabel(First).Contains(TEXT("Town Hall 1")));
 UI.RequestRivalsPage(1);EXPECT(C.LadderCalls==2);EXPECT(C.RequestedFilter);Receive(Pending);EXPECT(UI.LadderPage==1);EXPECT(Array(UI.Ladder,TEXT("entries")).Num()==10);
 UI.RequestRivalsPage(999999);EXPECT(C.RequestedPage==100000);Receive(Pending);EXPECT(UI.LadderPage==1);
 UI.RequestRivalsPage(-999);EXPECT(C.RequestedPage==0);Receive(Pending);EXPECT(UI.LadderPage==0);
 const FString Target=String(Array(UI.Ladder,TEXT("entries"))[0]->AsObject(),TEXT("id"));FString Viewed;bool Inspected=false;
 C.DeliverView=[&](const FString& Id){auto Request=MakeShared<FJsonObject>();Request->SetStringField(TEXT("target"),Id);Inspected=Bool(Parse(Sim.Execute(Owner,TEXT("inspect"),Json(Request))),TEXT("ok"));if(Inspected)Viewed=Id;};
 UI.ScoutRankedYard(TEXT("not-on-current-page"));EXPECT(C.ViewCalls==0);EXPECT(UI.Closed==0);
 C.SelectedBuilding=TEXT("previous-building");UI.ScoutRankedYard(Target);EXPECT(C.ViewCalls==1);EXPECT(Inspected);EXPECT(Viewed==Target);EXPECT(C.Cancellations==1);EXPECT(C.SelectedBuilding.IsEmpty());EXPECT(UI.Closed==1);
 const auto Visited=Parse(RoundTrip(Sim.Snapshot(Owner,Viewed),Baseline,Frames));EXPECT(String(Object(Visited,TEXT("yard")),TEXT("id"))==Target);EXPECT(String(Visited,TEXT("selfId"))==Owner);
 // Viewing does not grant resources or waive invasion checks. A real starter
 // army (one pre-trained Pokey in this fixture) follows inspect -> invade -> retreat.
 auto Attack=MakeShared<FJsonObject>();Attack->SetStringField(TEXT("target"),Target);
 EXPECT(Bool(Parse(Sim.Execute(Owner,TEXT("invade"),Json(Attack))),TEXT("ok")));
 EXPECT(String(Object(Parse(Sim.Snapshot(Owner,Target)),TEXT("battle")),TEXT("defender"))==Target);
 EXPECT(Bool(Parse(Sim.Execute(Owner,TEXT("retreat"),TEXT("{}"))),TEXT("ok")));
 UI.SelectRivalsFilter(false);EXPECT(!C.RequestedFilter);EXPECT(C.RequestedPage==0);Receive(Beginner);EXPECT(!UI.RivalPageMatches());Receive(Pending);EXPECT(UI.RivalPageMatches());
 const int BeforeRequests=C.LadderCalls;C.bAuthenticated=false;UI.RequestRivalsPage(0);EXPECT(C.LadderCalls==BeforeRequests);C.ViewYard(Target);EXPECT(C.ViewCalls==1);C.bAuthenticated=true;C.ViewYard(FString::ChrN(129,TEXT('x')));EXPECT(C.ViewCalls==1);
 const int BeforeRevision=C.LadderRevision;C.ApplyLadderJson(FString::ChrN(100001,TEXT('x')));EXPECT(C.LadderRevision==BeforeRevision);
 // Reducing configured population leaves archived yards in All but never
 // leaks them into the active beginner filter.
 GetMutableDefault<UBYMSettings>()->RivalBotCount=0;FBYMSimulation Dormant;EXPECT(Dormant.Initialize(Sim.Serialize(),Error));
 UI.SelectRivalsFilter(true);Receive(Dormant.Ladder(99,true));EXPECT(UI.RivalPageMatches());EXPECT(UI.LadderPage==0);EXPECT(Array(UI.Ladder,TEXT("entries")).IsEmpty());EXPECT(Number(UI.Ladder,TEXT("totalPages"))==1);EXPECT(UI.RivalsEmptyText().Contains(TEXT("No beginner rivals")));
 const int BeforeViews=C.ViewCalls;UI.ScoutRankedYard(Target);EXPECT(C.ViewCalls==BeforeViews);
 Receive(TEXT("{\"ok\":false,\"error\":\"Log in before viewing the ladder.\"}"));EXPECT(UI.RivalsEmptyText().Contains(TEXT("Log in")));
 GetMutableDefault<UBYMSettings>()->RivalBotCount=0;FBYMSimulation Empty;EXPECT(Empty.Initialize(nullptr,Error));Receive(Empty.Ladder(0,true));EXPECT(Number(UI.Ladder,TEXT("total"))==0);EXPECT(Number(UI.Ladder,TEXT("totalPages"))==1);
 std::cout<<"BEGINNER_DISCOVERY "<<Checks<<" "<<FramesCompared<<'\n';return 0;
}
'''


def extract_source() -> str:
    controller, hud = CONTROLLER.read_text(), HUD.read_text()
    methods = '\n'.join(member(controller, signature) for signature in CONTROLLER_METHODS)
    declarations = '\n'.join(signature.replace('ABYMPlayerController::', '') + ';' for signature in CONTROLLER_METHODS)
    classes = CLASSES.replace('__CONTROLLER_DECLARATIONS__', declarations)
    classes = classes.replace('__HUD_METHODS__', '\n'.join(member(hud, signature) for signature in HUD_METHODS))
    _, ui_helpers, _, _ = production_parts()
    return (PRELUDE + '#include "BYMNetworkSnapshot.h"\n#include <fstream>\n#include <functional>\n'
            + TEXT_ADAPTER + '\nnamespace BYMUI {\n' + ui_helpers + member(hud, '    FString Count(double Value)') + '}\n'
            + classes + methods + TESTS)


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--cxx', default=os.environ.get('CXX', 'g++'))
    parser.add_argument('--record', action='store_true')
    args = parser.parse_args()
    paths = common_input_paths() | {Path(__file__).resolve(), Path(__file__).with_name('check_lab_discovery.py'),
                                  RUNTIME / 'Public/BYMSimulation.h', RUNTIME / 'Public/BYMServerSubsystem.h',
                                  RUNTIME / 'Private/BYMServerSubsystem.cpp', RUNTIME / 'Public/BYMUILayoutTestFixture.h',
                                  RUNTIME.parent / 'BackyardMMOEditor/Private/Tests/BYMBeginnerRivalsUILayoutTests.cpp'}
    def hashes(): return {str(p.relative_to(ROOT)): hashlib.sha256(p.read_bytes()).hexdigest() for p in sorted(paths)}
    before = hashes(); bindings = check_bindings(); source = extract_source()
    fields = re.findall(r'^\s*((?:FString|int32|float|bool)\s+\w+\s*=\s*[^;]+;)', (RUNTIME / 'Public/BYMSettings.h').read_text(), re.M)
    with tempfile.TemporaryDirectory(prefix='bym-beginner-discovery-') as directory:
        build = Path(directory)
        (build / 'BYMSettings.h').write_text('#pragma once\n#include "CoreMinimal.h"\nstruct UBYMSettings {\n' + '\n'.join(fields) + '\n};\ntemplate<class T>T* GetMutableDefault(){static T Value;return &Value;}\ntemplate<class T>const T* GetDefault(){return GetMutableDefault<T>();}\n')
        (build / 'main.cpp').write_text(source)
        compiler = subprocess.run([args.cxx, '--version'], text=True, capture_output=True, check=True).stdout.splitlines()[0]
        command = [args.cxx, '-std=c++17', '-O1', '-Wall', '-Wextra', '-Wshadow', '-Werror', '-Wno-unused-parameter', '-Wno-misleading-indentation']
        if 'clang' not in compiler.lower(): command += ['-Wno-dangling-reference', '-Wno-error=range-loop-construct']
        command += ['-I' + str(build), '-I' + str(ADAPTERS), '-I' + str(RUNTIME / 'Public'), str(build / 'main.cpp')]
        command += [str(RUNTIME / 'Private' / name) for name in PRODUCTION] + ['-lz', '-o', str(build / 'discovery')]
        print('Compiling actual beginner ladder, codec, controller and HUD helpers with explicit service substitutes...', flush=True)
        compiled = subprocess.run(command)
        if compiled.returncode: return compiled.returncode
        frames = build / 'frames.jsonl'; env = os.environ.copy(); env['BYM_OFFLINE_CONTENT'] = str(ROOT / 'Plugins/BackyardMMO/Content')
        executed = subprocess.run([str(build / 'discovery'), str(frames)], env=env, text=True, capture_output=True)
        print(executed.stdout, end=''); print(executed.stderr, end=''); result = executed.returncode
        compared = 0; peak = 0
        if frames.exists():
            for line in frames.read_text().splitlines():
                frame = json.loads(line)
                if json.loads(frame['before']) != json.loads(frame['after']): raise RuntimeError('Real ladder/visited yard changed through transport codec')
                compared += 1; peak = max(peak, frame['encodedBytes'])
        summary = re.search(r'BEGINNER_DISCOVERY (\d+) (\d+)', executed.stdout)
        if not summary or int(summary[2]) != compared: result = result or 1
        after = hashes(); changed = [name for name, digest in before.items() if after.get(name) != digest]
        if changed: print('Validation inputs changed during run: ' + ', '.join(changed)); result = result or 3
        report = {'result': 'PASS' if result == 0 else 'FAIL', 'compiler': compiler,
                  'assertions': int(summary[1]) if summary else 0, 'wiring_source_assertions': bindings,
                  'real_payloads_independently_compared': compared, 'peak_encoded_payload_bytes': peak,
                  'scope': 'Intact production simulation and codec; verbatim controller RequestLadder/ApplyLadderJson/ViewYard and HUD filter/page/receive/Scout/label methods. Explicit RPC, cancellation and popup sinks. Progressed RP ordering, active beginner server filtering before pagination, preserved global ranks, two-page 50-row bound, late filter replies, clamps, actual inspect/invade/retreat, empty/dormant cases and authentication/size limits. Native Slate geometry test added but not executed; no UHT/UBT/socket/Windows build claim.',
                  'output': executed.stdout + executed.stderr, 'inputs_changed_during_run': changed, 'sha256': before}
        if args.record: Path(__file__).with_name('beginner-discovery-results.json').write_text(json.dumps(report, indent=2) + '\n')
        return result


if __name__ == '__main__': raise SystemExit(main())
