#!/usr/bin/env python3
"""Compile actual surface-map bounds, canvas-center and RPC request methods.

Uses explicit Unreal/container and Slate notification substitutes. This is not a
native engine build, Slate paint, cook, socket test or a server-capacity test.
"""
from __future__ import annotations

import argparse
from datetime import datetime, timezone
import hashlib
import json
from pathlib import Path
import subprocess
import tempfile

from check_admin_controller import member

ROOT = Path(__file__).resolve().parents[2]
RUNTIME = ROOT / 'Plugins/BackyardMMO/Source/BackyardMMO'
ADAPTERS = Path(__file__).parent / 'Adapters'
RULES = RUNTIME / 'Private/BYMWorldMapViewRules.h'
DRAW = RUNTIME / 'Private/SBYMWorldMap.cpp'
PC = RUNTIME / 'Private/BYMPlayerController.cpp'
HUD = RUNTIME / 'Private/BYMHUD.cpp'
NATIVE = RUNTIME / 'Private/Tests/BYMWorldMapViewRulesTests.cpp'

ADAPTER = r'''
#include "BYMWorldMapViewRules.h"
#include "Misc/AutomationTest.h"
#define EXPECT(C) do { ++Assertions; if (!(C)) { std::cerr << "Failed line " << __LINE__ << ": " << #C << '\n'; return 1; } } while (false)
namespace EInvalidateWidgetReason { enum Type { Paint }; }
struct FMapAttribute {
 TSharedPtr<FJsonObject> Value;
 TSharedPtr<FJsonObject> Get() const { return Value; }
};
struct FViewNotification {
 int Calls=0,X=-1,Y=-1;float Zoom=0;
 void ExecuteIfBound(int x,int y,float zoom){++Calls;X=x;Y=y;Zoom=zoom;}
};
struct SBYMWorldMap {
 FMapAttribute MapData;FVector2D CenterPixels;FViewNotification OnViewChanged;
 float Zoom=1.f,ZoomTarget=1.f;bool bAnchorZoom=false;int LastRequestedX=-1,LastRequestedY=-1,PaintInvalidations=0;
 int32 GetCenterY() const;int32 GetCenterX() const;
 void ClampCenter();void CenterOn(int32,int32);void NotifyViewChanged();
 void Invalidate(EInvalidateWidgetReason::Type){++PaintInvalidations;}
};
struct ABYMPlayerController {
 bool bAuthenticated=true,Allow=true,bMapRequestQueued=false,bServerMapRequestQueued=false;
 int32 QueuedMapX=-1,QueuedMapY=-1,QueuedMapRadius=0,QueuedOwnedPage=0;
 int32 ServerMapX=-1,ServerMapY=-1,ServerMapRadius=0,ServerOwnedPage=0;
 FString QueuedMapSelected,ServerMapSelected;
 int LocalFlushes=0,ServerFlushes=0,AllowCalls=0;
 bool AllowServerCall(int32,bool){++AllowCalls;return Allow;}
 void FlushPendingMapRequest(){++LocalFlushes;}
 void FlushServerMapRequest(){++ServerFlushes;}
 void RequestWorldMap(int32,int32,int32,const FString&,int32);
 void ServerWorldMap_Implementation(int32,int32,int32,const FString&,int32);
};
'''

TESTS = r'''
int main() {
 FBYMWorldMapViewBoundsTest Native;
 EXPECT(Native.RunTest(TEXT("")));EXPECT(Failures==0);
 for (int Width : {500,1000,1500,50000}) {
  SBYMWorldMap Map;Map.MapData.Value=MakeShared<FJsonObject>();
  Map.MapData.Value->SetNumberField(TEXT("width"),Width);
  Map.MapData.Value->SetNumberField(TEXT("height"),500);
  for (int X : {0,1,499,Width/2,Width-1}) for (int Y : {0,1,248,499}) {
   Map.CenterOn(X,Y);
   EXPECT(Map.GetCenterX()==X);EXPECT(Map.GetCenterY()==Y);
   EXPECT(Map.LastRequestedX==X);EXPECT(Map.LastRequestedY==Y);
   EXPECT(Map.OnViewChanged.X==X);EXPECT(Map.OnViewChanged.Y==Y);
  }
  Map.CenterOn(MAX_int32,MAX_int32);EXPECT(Map.GetCenterX()==Width-1);EXPECT(Map.GetCenterY()==499);
  Map.CenterOn(MIN_int32,MIN_int32);EXPECT(Map.GetCenterX()==0);EXPECT(Map.GetCenterY()==0);
  Map.CenterPixels=FVector2D(1.e9,1.e9);Map.ClampCenter();
  EXPECT(Map.GetCenterX()==Width-1);EXPECT(Map.GetCenterY()==499);
  EXPECT(Map.CenterPixels.X<=(Width-1.)*104.+104.);EXPECT(Map.CenterPixels.Y==499.*50.+34.);
  Map.CenterPixels=FVector2D(-1.e9,-1.e9);Map.ClampCenter();EXPECT(Map.CenterPixels.X==52.);EXPECT(Map.CenterPixels.Y==34.);
  EXPECT(Map.PaintInvalidations>0);EXPECT(Map.OnViewChanged.Calls>0);
 }
 SBYMWorldMap Missing;Missing.CenterOn(700,700);EXPECT(Missing.GetCenterX()==499);EXPECT(Missing.GetCenterY()==499);
 SBYMWorldMap Changing;Changing.MapData.Value=MakeShared<FJsonObject>();Changing.MapData.Value->SetNumberField(TEXT("width"),500);
 Changing.CenterOn(499,100);Changing.MapData.Value->SetNumberField(TEXT("width"),1500);
 Changing.CenterOn(1499,100);EXPECT(Changing.GetCenterX()==1499);
 Changing.MapData.Value->SetNumberField(TEXT("width"),500);Changing.ClampCenter();EXPECT(Changing.GetCenterX()==499);
 for (int X : {-1,0,499,500,999,1499,49999,MAX_int32,MIN_int32}) {
  ABYMPlayerController P;P.RequestWorldMap(X,499,99,TEXT("cell-selected"),999999);
  EXPECT(P.QueuedMapX==FMath::Clamp(X,-1,49999));EXPECT(P.QueuedMapY==499);
  EXPECT(P.QueuedMapRadius==15);EXPECT(P.QueuedOwnedPage==5000);EXPECT(P.bMapRequestQueued);EXPECT(P.LocalFlushes==1);
  P.ServerWorldMap_Implementation(P.QueuedMapX,P.QueuedMapY,P.QueuedMapRadius,P.QueuedMapSelected,P.QueuedOwnedPage);
  EXPECT(P.ServerMapX==P.QueuedMapX);EXPECT(P.ServerMapY==499);EXPECT(P.ServerMapSelected==TEXT("cell-selected"));
  EXPECT(P.bServerMapRequestQueued);EXPECT(P.ServerFlushes==1);
 }
 ABYMPlayerController NoAuth;NoAuth.bAuthenticated=false;NoAuth.RequestWorldMap(700,200,15,TEXT(""),0);EXPECT(NoAuth.LocalFlushes==0);EXPECT(!NoAuth.bMapRequestQueued);
 ABYMPlayerController Long;Long.RequestWorldMap(700,200,15,FString::ChrN(129,TEXT('x')),0);EXPECT(Long.LocalFlushes==0);
 Long.ServerWorldMap_Implementation(700,200,15,FString::ChrN(129,TEXT('x')),0);EXPECT(Long.ServerFlushes==0);
 ABYMPlayerController Denied;Denied.Allow=false;Denied.ServerWorldMap_Implementation(700,200,15,TEXT(""),0);EXPECT(Denied.ServerFlushes==0);EXPECT(!Denied.bServerMapRequestQueued);
 std::cout << Assertions << " surface map bounds assertions passed\n";
 return Failures ? 1 : 0;
}
'''


def run(cxx: str) -> dict:
    d, p, h, r = DRAW.read_text(), PC.read_text(), HUD.read_text(), RULES.read_text()
    inputs = [DRAW, PC, HUD, RULES, NATIVE, RUNTIME/'Public/BYMMapRoomRules.h', Path(__file__)] + list(ADAPTERS.rglob('*.h'))
    before = {str(path.relative_to(ROOT)): hashlib.sha256(path.read_bytes()).hexdigest() for path in inputs}
    constants_start = d.index('    constexpr double HexWidth=')
    drawing_constants = d[constants_start:d.index(';', constants_start)+1]
    drawing = 'namespace BYMMapDrawing {\n' + drawing_constants + '\n' + member(d, '    FVector2D Origin(') + '}\n'
    drawing += ''.join(member(d, sig) for sig in ['int32 SBYMWorldMap::GetCenterY()', 'int32 SBYMWorldMap::GetCenterX()', 'void SBYMWorldMap::ClampCenter()', 'void SBYMWorldMap::NotifyViewChanged()', 'void SBYMWorldMap::CenterOn('])
    controller = ''.join(member(p, sig) for sig in ['void ABYMPlayerController::RequestWorldMap(', 'void ABYMPlayerController::ServerWorldMap_Implementation('])
    native_include = '#include "Tests/BYMWorldMapViewRulesTests.cpp"\n'
    body = ADAPTER + drawing + controller + native_include + TESTS
    panel = member(h, '    TSharedRef<SWidget> MapRoomDialog()')
    wiring = {
        'jump uses host width': 'Dimension(WorldMap,TEXT("width"))' in panel,
        'jump uses host height': 'Dimension(WorldMap,TEXT("height"))' in panel,
        'both jump coordinates use the checked parser': panel.count('BYMWorldMapViewRules::ParseCoordinate(') == 2,
        'trimmed native text preserved': panel.count('.TrimStartAndEnd()') == 2,
        'jump reports advertised bounds': 'Width-1,Height-1' in panel,
        'no fixed three-digit restriction': 'Digits.Len()>3' not in panel,
        'original tile variation remains unchanged': 'Y*500+X' in d,
        'canvas data remains live': '.MapData_Lambda([this](){return WorldMap;})' in panel,
    }
    if not all(wiring.values()):
        raise RuntimeError('Missing map integration: '+str([name for name, ok in wiring.items() if not ok]))
    results = []
    with tempfile.TemporaryDirectory(prefix='bym-world-map-bounds-') as directory:
        directory = Path(directory)
        (directory/'Tests').mkdir()
        (directory/'Tests/BYMWorldMapViewRulesTests.cpp').write_bytes(NATIVE.read_bytes())
        def execute(name: str, rule_text: str, source_text: str, expected: bool):
            (directory/'BYMWorldMapViewRules.h').write_text(rule_text)
            cpp, exe = directory/(name+'.cpp'), directory/name
            cpp.write_text(source_text)
            compiled = subprocess.run([cxx, '-std=c++17', '-O1', '-Wall', '-Wextra', '-Werror', '-Wno-unused-parameter', '-I'+str(directory), '-I'+str(ADAPTERS), '-I'+str(RUNTIME/'Public'), str(cpp), '-o', str(exe)], capture_output=True, text=True)
            if compiled.returncode:
                raise RuntimeError(name+' compile failure:\n'+compiled.stderr[-5000:])
            executed = subprocess.run([str(exe)], capture_output=True, text=True)
            if (executed.returncode == 0) != expected:
                raise RuntimeError(name+' unexpected behavior:\n'+executed.stdout+executed.stderr[-5000:])
            results.append({'case': name, 'result': 'PASS' if expected else 'REJECTED_BY_ASSERTIONS', 'output': executed.stdout.strip() if expected else executed.stderr.splitlines()[-1]})
        execute('actual', r, body, True)
        mutations = [
            ('old_canvas_x_clamp', r, body.replace('0,BYMWorldMapViewRules::Dimension(MapData.Get(),TEXT("width"))-1)', '0,499)')),
            ('old_center_on_clamp', r, body.replace('FMath::Clamp(X,0,BYMWorldMapViewRules::Dimension(Data,TEXT("width"))-1)', 'FMath::Clamp(X,0,499)')),
            ('old_transport_clamp', r.replace('return FMath::Clamp(Value, -1, BYMMapRoomRules::MaximumDimension - 1);', 'return FMath::Clamp(Value, -1, 499);'), body),
            ('remove_home_sentinel', r.replace('return FMath::Clamp(Value, -1, BYMMapRoomRules::MaximumDimension - 1);', 'return FMath::Clamp(Value, 0, BYMMapRoomRules::MaximumDimension - 1);'), body),
            ('accept_out_of_range_jump', r.replace('if (Value >= Size) return false;', 'if (Value > Size) return false;'), body),
            ('truncate_host_dimension', r.replace('return static_cast<double>(Size) == Value ? Size : BYMMapRoomRules::Width;', 'return FMath::Min(Size, BYMMapRoomRules::Width);'), body),
        ]
        for name, rule_text, source_text in mutations:
            if rule_text == r and source_text == body:
                raise RuntimeError(name+' mutation did not change the production source')
            execute(name, rule_text, source_text, False)
    for path in inputs:
        if hashlib.sha256(path.read_bytes()).hexdigest() != before[str(path.relative_to(ROOT))]:
            raise RuntimeError('Source changed during validation: '+str(path))
    return {'result': 'PASS', 'completed_at_utc': datetime.now(timezone.utc).isoformat(), 'cases': results, 'required_negative_controls': len(results)-1, 'integration_checks': wiring, 'inputs': before, 'scope': __doc__.strip()}


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--cxx', default='g++')
    parser.add_argument('--record', action='store_true')
    args = parser.parse_args()
    output = json.dumps(run(args.cxx), indent=2)+'\n'
    if args.record:
        Path(__file__).with_name('world-map-bounds-results.json').write_text(output)
    print(output, end='')
