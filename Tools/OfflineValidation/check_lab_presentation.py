#!/usr/bin/env python3
"""Compile actual Lab Board reconciliation with explicit mesh/material substitutes.

No Unreal object creation, material rendering, engine build or native networking
is executed. The production Board method bodies below are extracted unchanged.
"""
from __future__ import annotations
import argparse
import hashlib
import json
import re
import subprocess
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
RUNTIME = ROOT / 'Plugins/BackyardMMO/Source/BackyardMMO'
ADAPTERS = Path(__file__).resolve().parent / 'Adapters'
BOARD = RUNTIME / 'Private/BYMBoard.cpp'
CATALOG = ROOT / 'Plugins/BackyardMMO/Content/Data/catalog.json'


def member(source: str, signature: str) -> str:
    start = source.index(signature)
    opening = source.index('{', start)
    depth, cursor = 1, opening + 1
    while depth:
        if source[cursor] == '{': depth += 1
        if source[cursor] == '}': depth -= 1
        cursor += 1
    return source[start:cursor] + '\n'


def wiring(source: str) -> list[str]:
    snapshot = member(source, 'void ABYMBoard::ApplySnapshot(')
    sprite = member(source, 'void ABYMBoard::UpdateSpriteFrame(')
    building = member(source, 'void ABYMBoard::PutBuildingSprite(')
    events = member(source, 'void ABYMBoard::ApplyCombatEvents(')
    tick = member(source, 'void ABYMBoard::Tick(')
    atlas = member(source, 'void ABYMBoard::SetAtlas(')
    checks = {
        'live projectile reconciliation precedes launch fallback': 'ApplyLabProjectiles(Battle);' in snapshot and snapshot.index('ApplyLabProjectiles(Battle);') < snapshot.index('ApplyCombatEvents(Battle,ServerTime);'),
        'source building layers use intact-only artwork': 'bLayeredBuilding=Type==116' in building and 'bLayeredBuilding&&HP>=MaxHP*.5&&HP>0&&!bPreview' in building and 'Object(LevelDefinition,TEXT("layeredAnimation"))' in building and 'PutLabBuildingLayers(Key,Layered,Anchor,Boolean(Building,TEXT("working")),Tint)' in building,
        'cloaked moving pose uses actual selector': 'BYMLabPresentation::MonsterPose(State,Visual.bLabCloaked,bTravelling)' in sprite,
        'unchanged atlas retains source clocks': 'Visual->bAtlasReady&&Visual->Atlas==Data&&Visual->AtlasTexturePath==Visual->TexturePath)return' in atlas,
        'source airburst helper drives actual displayed height': 'BYMLabPresentation::AirburstHeight(' in tick and 'V.LabJumpHeightPixels)*PixelUnits' in tick,
        'transient launch fallback carries authoritative identity': 'SeenLabProjectiles.Contains(ProjectileId)' in events and 'FString(),ProjectileId)' in events,
        'powered defender airburst can suppress original ground scorch': 'Boolean(Event,TEXT("scorch"),true)' in events,
        'status overlays follow real parent after motion': 'Parent->Mesh->GetRelativeLocation()+Status.StatusOffset' in tick and 'Parent->DeathStartedAt<0' in tick,
    }
    return [name for name, ok in checks.items() if not ok]


PRELUDE = r'''
#include "CoreMinimal.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonReader.h"
#include "BYMLabPresentation.h"
#include "BYMBuildingAnimation.h"
#include <fstream>
struct FBoardMath: FMath {template<class T,class A>static T Lerp(const T&A0,const T&B0,A Alpha){return A0+(B0-A0)*Alpha;}};
#define FMath FBoardMath
struct FVector {double X=0,Y=0,Z=0;FVector()=default;FVector(double x,double y,double z):X(x),Y(y),Z(z){}FVector operator+(const FVector&r)const{return {X+r.X,Y+r.Y,Z+r.Z};}};
struct FLinearColor {float R=1,G=1,B=1,A=1;FLinearColor()=default;FLinearColor(float r,float g,float b,float a):R(r),G(g),B(b),A(a){}static const FLinearColor White;};
const FLinearColor FLinearColor::White={1,1,1,1};
struct UStaticMeshComponent {FVector Position;int Destroyed=0;void DestroyComponent(){++Destroyed;} };
struct UMaterialInstanceDynamic {FLinearColor Tint;void SetVectorParameterValue(const TCHAR*,const FLinearColor&V){Tint=V;}};
using FObject=TSharedPtr<FJsonObject>;
struct FBYMSpriteVisual {
 TSharedPtr<UStaticMeshComponent> Mesh;TSharedPtr<UMaterialInstanceDynamic> Material;FObject Atlas;
 FVector BasePosition,Target,InterpolationStart,StatusOffset;FString StatusParent,RequestedState;
 uint32 ActivitySeed=0;int32 ActivityFrameStep=1,LabLevel=0,Facing=0;
 bool bActivityWorking=false,bMonster=false,bAmbient=false,bMoving=false,bLabCloaked=false,bLabSpinning=false;
 float LabOpacity=1,LabJumpHeightPixels=0,LabJumpDuration=.4,InterpolationElapsed=0,InterpolationDuration=.2;
 double LabSpinStartDegrees=0,LabSpinDegrees=0,LabJumpStartedAt=0,LabServerTime=0,LabReceivedAt=0;
 int FrameCalls=0;BYMBuildingAnimation::FClock ActivityClock;
};
struct FBYMCombatEffect {FString Key,ProjectileIdentity;bool bActive=false;};
// Model the inherited member reported by UE 5.8.4/MSVC C4458. Names are
// represented by FString here; this is still an explicit actor substitute.
struct AActor {TArray<FString> Layers;};
struct ABYMBoard : AActor {
 float CellUnits=100,SnapshotInterval=.2;int32 ProjectionBaseCells=40;double BunkerClock=0;
 FObject CombatEffects;TMap<FString,FBYMSpriteVisual> Sprites;TArray<UStaticMeshComponent*> VisualComponents;
 TArray<TSharedPtr<UStaticMeshComponent>> AllMeshes;TArray<FBYMCombatEffect> EffectPool;
 TSet<FString> LabProjectileKeys,SeenLabProjectiles,SeenBattleEvents;TArray<FString> LabProjectileOrder,BattleEventOrder;
 void PutSprite(const FString&Key,const FString&,const FVector&Position,const FVector2D&,const FLinearColor&Tint,bool Smooth=false){
  auto&V=Sprites.FindOrAdd(Key);if(!V.Mesh.IsValid()){V.Mesh=MakeShared<UStaticMeshComponent>();V.Material=MakeShared<UMaterialInstanceDynamic>();VisualComponents.Add(V.Mesh.Get());AllMeshes.Add(V.Mesh);}
  V.BasePosition=Position;V.Target=Position;V.bMoving=Smooth;V.Mesh->Position=Position;V.Material->Tint=Tint;}
 void SetAtlas(const FString&Key,const FObject&D){Sprites.FindChecked(Key).Atlas=D;}
 void UpdateSpriteFrame(FBYMSpriteVisual&V,bool){++V.FrameCalls;}
 FVector GridToLocal(const FVector2D&,float)const;
 void PutLabBuildingLayers(const FString&,const FObject&,const FVector&,bool,const FLinearColor&);
 void ApplyLabMonsterPresentation(const FString&,const FObject&,double);
 void ApplyLabProjectiles(const FObject&);
 void ClearChaosPresentation(){} void ClearInfernoTowerPresentation(){}
 void ClearCatapultBombardments(){} // Catapult has its own actual-method checker.
 void ClearTrapBlasts(){} // Trap history has its own actual-method checker.
 void ClearRailgunBeams(){} // Railgun has its own actual-method checker.
 void ClearChampionProjectiles(){} // Champion reconciliation has its own actual-method checker.
 void ClearCombatEffects();void ReleaseSprite(const FString&);
};
'''

TESTS = r'''
int main(int argc,char**argv){
 int Assertions=0;
 #define CHECK(C) do{++Assertions;if(!(C)){std::cerr<<"line "<<__LINE__<<": "<<#C<<'\n';return 1;}}while(false)
 CHECK(argc==2);std::ifstream input(argv[1]);std::stringstream bytes;bytes<<input.rdbuf();FObject Catalog;
 CHECK(FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(FString(bytes.str())),Catalog));
 FObject Layered;const TArray<TSharedPtr<FJsonValue>>* Buildings=nullptr;CHECK(Catalog->TryGetArrayField(TEXT("buildings"),Buildings));
 for(const auto&Value:*Buildings){const auto B=Value->AsObject();if(Number(B,TEXT("id"))==116){const TArray<TSharedPtr<FJsonValue>>* Levels=nullptr;CHECK(B->TryGetArrayField(TEXT("levels"),Levels));Layered=Object((*Levels)[0]->AsObject(),TEXT("layeredAnimation"));}}
 CHECK(Layered.IsValid());ABYMBoard B;B.CombatEffects=Object(Catalog,TEXT("effects"));
 B.PutSprite(TEXT("b_lab"),TEXT("base"),FVector(100,200,10),FVector2D(1,1),FLinearColor::White);
 B.PutLabBuildingLayers(TEXT("b_lab"),Layered,FVector(100,200,10),true,FLinearColor::White);
 CHECK(B.Sprites.Num()==4);const auto* Main=B.Sprites.Find(TEXT("lab_layer_0_b_lab"));CHECK(Main&&Main->bActivityWorking);
 CHECK(Main->BasePosition.X==95.&&Main->BasePosition.Y==170.);CHECK(Number(Main->Atlas,TEXT("frames"))==32.);
 const auto* Left=B.Sprites.Find(TEXT("lab_layer_1_b_lab"));CHECK(Left&&Left->BasePosition.X==-147.5&&Left->BasePosition.Y==407.5);
 CHECK(Number(Left->Atlas,TEXT("frames"))==5.);const uint32 Seed=Main->ActivitySeed;
 B.PutLabBuildingLayers(TEXT("b_lab"),Layered,FVector(400,500,10),false,FLinearColor::White);
 Main=B.Sprites.Find(TEXT("lab_layer_0_b_lab"));CHECK(Main->ActivitySeed==Seed);CHECK(!Main->bActivityWorking);CHECK(Main->BasePosition.X==395.);CHECK(Main->FrameCalls==2);
 B.PutLabBuildingLayers(TEXT("b_lab"),nullptr,FVector(0,0,0),false,FLinearColor::White);CHECK(B.Sprites.Num()==1);
 B.PutLabBuildingLayers(TEXT("b_lab"),Layered,FVector(0,0,10),true,FLinearColor::White);B.ReleaseSprite(TEXT("b_lab"));CHECK(B.Sprites.IsEmpty());CHECK(B.VisualComponents.IsEmpty());
 B.PutSprite(TEXT("m_brain"),TEXT("brain"),FVector(10,20,10),FVector2D(1,1),FLinearColor::White);
 auto Atlas=MakeShared<FJsonObject>();Atlas->SetNumberField(TEXT("frameHeight"),24);B.SetAtlas(TEXT("m_brain"),Atlas);
 auto Monster=MakeShared<FJsonObject>(),Lab=MakeShared<FJsonObject>();Monster->SetObjectField(TEXT("lab"),Lab);
 Lab->SetNumberField(TEXT("level"),3);Lab->SetBoolField(TEXT("cloaked"),true);Lab->SetBoolField(TEXT("blinking"),true);Lab->SetNumberField(TEXT("poisonStacks"),2);
 Lab->SetBoolField(TEXT("spinning"),true);Lab->SetNumberField(TEXT("spinDegrees"),720);Lab->SetNumberField(TEXT("jumpStartedAt"),100);Lab->SetNumberField(TEXT("jumpHeightPixels"),80);
 B.BunkerClock=5;B.ApplyLabMonsterPresentation(TEXT("m_brain"),Monster,100.1);
 Main=B.Sprites.Find(TEXT("m_brain"));CHECK(Main->bLabCloaked&&Main->LabLevel==3);CHECK(std::abs(Main->Material->Tint.A-.3f)<.000001);
 CHECK(Main->bLabSpinning&&Main->LabSpinDegrees==720.);CHECK(Main->LabServerTime==100.1&&Main->LabReceivedAt==5.);
 const auto* Status=B.Sprites.Find(TEXT("lab_status_m_brain"));CHECK(Status&&Status->StatusParent==TEXT("m_brain"));CHECK(Number(Status->Atlas,TEXT("frameWidth"))==16.);CHECK(std::abs(Status->BasePosition.Z-20.02)<.00001);
 Monster->RemoveField(TEXT("lab"));B.ApplyLabMonsterPresentation(TEXT("m_brain"),Monster,100.2);Main=B.Sprites.Find(TEXT("m_brain"));
 CHECK(!Main->bLabCloaked&&!Main->bLabSpinning&&Main->LabOpacity==1.f);CHECK(Main->LabJumpHeightPixels==0.f);CHECK(!B.Sprites.Contains(TEXT("lab_status_m_brain")));
 Monster->SetObjectField(TEXT("lab"),Lab);B.ApplyLabMonsterPresentation(TEXT("m_brain"),Monster,100.3);B.ReleaseSprite(TEXT("m_brain"));CHECK(B.Sprites.IsEmpty());CHECK(B.VisualComponents.IsEmpty());
 auto Battle=MakeShared<FJsonObject>();TArray<TSharedPtr<FJsonValue>> Shots;
 for(int32 I=0;I<1000;++I){auto P=MakeShared<FJsonObject>();P->SetStringField(TEXT("id"),FString::Printf(TEXT("shot_%d"),I));P->SetStringField(TEXT("projectile"),I%2?TEXT("magma"):TEXT("rocket"));P->SetNumberField(TEXT("x"),2);P->SetNumberField(TEXT("y"),3);P->SetNumberField(TEXT("targetX"),10);P->SetNumberField(TEXT("targetY"),7);P->SetNumberField(TEXT("velocityX"),4);P->SetNumberField(TEXT("velocityY"),2);Shots.Add(MakeShared<FJsonValueObject>(P));}
 Battle->SetArrayField(TEXT("labProjectiles"),Shots);B.ApplyLabProjectiles(Battle);CHECK(B.LabProjectileKeys.Num()==128);CHECK(B.Sprites.Num()==128);CHECK(B.SeenLabProjectiles.Num()==128);
 Main=B.Sprites.Find(TEXT("lab_projectile_shot_0"));CHECK(Main&&Main->bMoving);CHECK(Main->Target.X!=Main->BasePosition.X);CHECK(Main->Facing==5);CHECK(String(Main->Atlas,TEXT("texture"))==TEXT("monsters/daverocket.png"));
 B.ApplyLabProjectiles(Battle);CHECK(B.Sprites.Num()==128);CHECK(B.SeenLabProjectiles.Num()==128);CHECK(B.LabProjectileOrder.Num()==128);
 // Recovered live records must remain visible even when their ID was already
 // observed in an event. Replace the one transient fallback with the live pose.
 B.PutSprite(TEXT("fx_recovery"),TEXT("rocket"),FVector(0,0,20),FVector2D(1,1),FLinearColor::White);
 FBYMCombatEffect Fallback;Fallback.Key=TEXT("fx_recovery");Fallback.ProjectileIdentity=TEXT("shot_500");Fallback.bActive=true;B.EffectPool.Add(Fallback);B.SeenLabProjectiles.Add(TEXT("shot_500"));B.LabProjectileOrder.Add(TEXT("shot_500"));
 for(int32 Batch=1;Batch<=7;++Batch){TArray<TSharedPtr<FJsonValue>> Page;for(int32 I=Batch*128;I<FMath::Min(1000,(Batch+1)*128);++I)Page.Add(Shots[I]);Battle->SetArrayField(TEXT("labProjectiles"),Page);B.ApplyLabProjectiles(Battle);CHECK(B.Sprites.Num()==Page.Num()+(Batch<3?1:0));CHECK(B.LabProjectileKeys.Num()==Page.Num());CHECK(B.LabProjectileOrder.Num()<=512);}
 CHECK(!B.EffectPool[0].bActive);CHECK(!B.Sprites.Contains(TEXT("fx_recovery")));CHECK(!B.Sprites.Contains(TEXT("lab_projectile_shot_0")));
 auto Wrong=MakeShared<FJsonObject>();Wrong->SetStringField(TEXT("id"),TEXT("wrong"));Wrong->SetStringField(TEXT("projectile"),TEXT("unknown"));TArray<TSharedPtr<FJsonValue>> Invalid;Invalid.Add(MakeShared<FJsonValueObject>(Wrong));Battle->SetArrayField(TEXT("labProjectiles"),Invalid);B.ApplyLabProjectiles(Battle);CHECK(B.Sprites.IsEmpty());CHECK(B.LabProjectileKeys.IsEmpty());
 B.ClearCombatEffects();CHECK(B.SeenLabProjectiles.IsEmpty());CHECK(B.LabProjectileOrder.IsEmpty());CHECK(B.EffectPool.IsEmpty());CHECK(B.VisualComponents.IsEmpty());
 for(const auto&Mesh:B.AllMeshes)CHECK(Mesh->Destroyed==1);
 std::cout<<Assertions<<" actual Board reconciliation assertions passed\n";return 0;
}
'''


def run(cxx: str) -> dict:
    paths = {Path(__file__).resolve(), BOARD, RUNTIME / 'Public/BYMBoard.h', RUNTIME / 'Public/BYMLabPresentation.h', CATALOG}
    paths.update(p for p in ADAPTERS.rglob('*.h'))
    def hashes():
        return {p.relative_to(ROOT).as_posix(): hashlib.sha256(p.read_bytes()).hexdigest() for p in sorted(paths)}
    before = hashes()
    source = BOARD.read_text()
    errors = wiring(source)
    if errors: raise RuntimeError('Board wiring: ' + ', '.join(errors))
    negative = source.replace('ApplyLabProjectiles(Battle);', '')
    if not wiring(negative): raise RuntimeError('Removed live projectile reconciliation negative control escaped')
    helpers = '\n'.join(member(source, signature) for signature in [
        '    double Number(', '    FString String(', '    TSharedPtr<FJsonObject> Object(', '    bool Boolean(',
        'FVector ABYMBoard::GridToLocal(', 'void ABYMBoard::PutLabBuildingLayers(',
        'void ABYMBoard::ApplyLabMonsterPresentation(', 'void ABYMBoard::ApplyLabProjectiles(',
        'void ABYMBoard::ClearCombatEffects()', 'void ABYMBoard::ReleaseSprite('])
    with tempfile.TemporaryDirectory(prefix='bym-lab-board-') as temporary:
        build = Path(temporary)
        (build / 'main.cpp').write_text(PRELUDE + helpers + TESTS)
        executable = build / 'validation'
        flags = ['-std=c++17', '-O1', '-Wall', '-Wextra', '-Wshadow', '-Werror', '-Wno-unused-parameter', '-Wno-misleading-indentation']
        compilation = subprocess.run([cxx, *flags, '-I'+str(ADAPTERS), '-I'+str(RUNTIME/'Public'), str(build/'main.cpp'), '-o', str(executable)], capture_output=True, text=True)
        if compilation.returncode: raise RuntimeError(compilation.stdout + compilation.stderr)
        # Compile the actual method with its former local name restored. The
        # inherited actor member must make this historical version fail under
        # the same shadow warnings used for the corrected implementation.
        layer_method = member(source, 'void ABYMBoard::PutLabBuildingLayers(')
        if not re.search(r'\bLabAnimationLayers\b', layer_method):
            raise RuntimeError('Expected the corrected Lab animation layer identifier')
        old_layer_method = re.sub(r'\bLabAnimationLayers\b', 'Layers', layer_method)
        old_helpers = helpers.replace(layer_method, old_layer_method)
        if old_helpers == helpers:
            raise RuntimeError('Inherited member shadow negative control did not change the actual method')
        shadow_source = build / 'historical_shadow.cpp'
        shadow_source.write_text(PRELUDE + old_helpers + TESTS)
        rejected = subprocess.run([cxx, *flags, '-I'+str(ADAPTERS), '-I'+str(RUNTIME/'Public'),
                                   '-fsyntax-only', str(shadow_source)], capture_output=True, text=True)
        if not rejected.returncode or not re.search(r'Layers[^\n]*shadow', rejected.stderr):
            raise RuntimeError('Historical Layers declaration was not rejected for member shadowing: '
                               + rejected.stdout + rejected.stderr)
        # Establish why the former adapter missed C4458: the same old method
        # compiles if the inherited member is absent. No production code or
        # compiler warning is disabled for either meaningful build check.
        blind_prelude = PRELUDE.replace('struct AActor {TArray<FString> Layers;};', 'struct AActor {};')
        if blind_prelude == PRELUDE:
            raise RuntimeError('Inherited member omission control did not change the adapter')
        blind_source = build / 'historical_adapter.cpp'
        blind_source.write_text(blind_prelude + old_helpers + TESTS)
        blind = subprocess.run([cxx, *flags, '-I'+str(ADAPTERS), '-I'+str(RUNTIME/'Public'),
                                '-fsyntax-only', str(blind_source)], capture_output=True, text=True)
        if blind.returncode:
            raise RuntimeError('Historical adapter control failed for an unrelated reason: '
                               + blind.stdout + blind.stderr)
        result = subprocess.run([str(executable), str(CATALOG)], capture_output=True, text=True)
        if result.returncode: raise RuntimeError(result.stdout + result.stderr)
    changed = [p for p, h in before.items() if hashes().get(p) != h]
    if changed: raise RuntimeError('Inputs changed: ' + ', '.join(changed))
    count = re.search(r'(\d+) actual Board reconciliation assertions passed', result.stdout)
    if not count: raise RuntimeError('No completed assertion result')
    return {'result': 'PASS', 'assertions': int(count[1]), 'source_contract_checks': 9,
        'inherited_member_shadow_checks': {
            'corrected_actual_method_with_inherited_layers_compiles': True,
            'historical_actual_method_with_inherited_layers_rejected': True,
            'historical_method_without_inherited_layers_compiles': True,
        },
        'scope': 'Actual Board Lab layer, monster-state, projectile reconciliation and cleanup methods with explicitly substituted mesh/material operations; no Unreal compilation/rendering or native networking.',
        'output': result.stdout, 'inputs_changed_during_run': changed, 'sha256': before}


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--cxx', default='g++')
    parser.add_argument('--record', action='store_true')
    args = parser.parse_args()
    report = run(args.cxx)
    if args.record:
        Path(__file__).with_name('lab-presentation-results.json').write_text(json.dumps(report, indent=2)+'\n')
    print(report['output'], end='')
    print('Eight source wiring checks plus required negative control passed. Not an Unreal engine run.')
    print('Inherited AActor::Layers: corrected method compiles; historical name is rejected; omitted-member control compiles.')
