#!/usr/bin/env python3
"""Exercise extracted Catapult Board methods with explicit engine substitutes.

Compiles production launch reconciliation, sampling, cleanup, viewport-height and
target-ring methods unchanged. Mesh/material/camera APIs are substitutes; this
does not compile Unreal, create UObjects, render textures, or run native audio.
"""
from __future__ import annotations
import argparse
import hashlib
import json
import re
import subprocess
import tempfile
from pathlib import Path
from check_lab_presentation import member

ROOT = Path(__file__).resolve().parents[2]
RUNTIME = ROOT / 'Plugins/BackyardMMO/Source/BackyardMMO'
ADAPTERS = Path(__file__).resolve().parent / 'Adapters'
BOARD = RUNTIME / 'Private/BYMBoard.cpp'
HEADER = RUNTIME / 'Public/BYMBoard.h'
ATLAS = RUNTIME / 'Private/BYMSpriteAtlas.cpp'


def wiring(source: str) -> list[str]:
    snapshot = member(source, 'void ABYMBoard::ApplySnapshot(')
    tick = member(source, 'void ABYMBoard::Tick(')
    frame = member(source, 'void ABYMBoard::UpdateSpriteFrame(')
    cleanup = member(source, 'void ABYMBoard::ClearCombatEffects(')
    grid_hover = member(source, 'void ABYMBoard::SetHoveredCell(')
    checks = {
        'authoritative launches enter the actual snapshot path': 'ApplyCatapultBombardments(Battle);' in snapshot,
        'falling particles advance in the actual local tick': 'PresentCatapultBombardments();' in tick,
        'generic animation cannot overwrite explicit Catapult crops': 'Visual.bCatapultFrame||Visual.bExplicitFrame)return;' in frame,
        'battle cleanup releases Catapult state': 'ClearCatapultBombardments();' in cleanup,
        'switching to the grid tool removes the old Catapult ring': 'if(bCatapultPreview)ClearHover();' in grid_hover,
        'original sound names are already present in source assets': all((ROOT / 'Plugins/BackyardMMO/SourceAssets/sounds/attacksounds' / ('sound_'+name+'.mp3')).is_file() for name in ['twigbomb','pebblebomb','puttybomb']),
    }
    return [name for name, passed in checks.items() if not passed]


PRELUDE = r'''
#include "CoreMinimal.h"
#include "Dom/JsonObject.h"
#include "BYMCatapultRules.h"
#include "BYMCatapultPresentation.h"
#include "BYMSpriteAtlas.h"
struct FBoardMath: FMath {static double Atan2(double y,double x){return std::atan2(y,x);}static double RadiansToDegrees(double v){return v*180./PI;}};
#define FMath FBoardMath
struct FVector {double X=0,Y=0,Z=0;FVector()=default;FVector(double x,double y,double z):X(x),Y(y),Z(z){}FVector operator+(const FVector&r)const{return {X+r.X,Y+r.Y,Z+r.Z};}FVector operator-(const FVector&r)const{return {X-r.X,Y-r.Y,Z-r.Z};}FVector operator*(double s)const{return {X*s,Y*s,Z*s};}double Size2D()const{return std::sqrt(X*X+Y*Y);}};
struct FRotator {double Pitch=0,Yaw=0,Roll=0;FRotator(double p,double y,double r):Pitch(p),Yaw(y),Roll(r){}};
struct FLinearColor {float R=1,G=1,B=1,A=1;FLinearColor()=default;FLinearColor(float r,float g,float b,float a):R(r),G(g),B(b),A(a){}static const FLinearColor White;};
const FLinearColor FLinearColor::White={1,1,1,1};
struct UStaticMeshComponent {FVector Position;FRotator Rotation={0,0,0};void SetRelativeRotation(const FRotator& r){Rotation=r;}};
struct UMaterialInstanceDynamic {FLinearColor Offset,Tint;int UVWrites=0;void SetVectorParameterValue(const TCHAR*name,const FLinearColor&v){if(FString(name)==TEXT("UVOffset")){Offset=v;++UVWrites;}}};
struct UCameraComponent {float OrthoWidth=12800,AspectRatio=16.f/9.f;};
struct APawn {UCameraComponent* Camera=nullptr;template<class T>T*FindComponentByClass()const{return Camera;}};
struct APlayerController {APawn* Pawn=nullptr;int32 Width=1920,Height=1080;APawn*GetPawn()const{return Pawn;}void GetViewportSize(int32&w,int32&h)const{w=Width;h=Height;}};
struct UGameplayStatics {static APlayerController* Controller;static APlayerController*GetPlayerController(const void*,int32){return Controller;}};
APlayerController* UGameplayStatics::Controller=nullptr;
using FObject=TSharedPtr<FJsonObject>;
struct FBYMSpriteVisual {TSharedPtr<UStaticMeshComponent> Mesh;TSharedPtr<UMaterialInstanceDynamic> Material;FString TexturePath;FVector2D Size;BYMSpriteAtlas::FLayout AtlasLayout;bool bAtlasReady=false,bCatapultFrame=false,bMoving=false,bMonster=false,bAmbient=false;};
// This inherited name caught the previous real MSVC C4458 failure. The actual
// production methods below compile with -Wshadow -Werror, not suppressed warnings.
struct AActor {TArray<FString> Layers;};
'''

BOARD_STUB = r'''
struct ABYMBoard: AActor {
 float CellUnits=100,SnapshotInterval=.2f,AnimationClock=0,SoundWindowStartedAt=0;int32 ProjectionBaseCells=40,CombatSoundsInWindow=0;double BunkerClock=0;
 struct FBounds {FIntPoint Min={0,0},Max={50,50};} YardBounds;
 TArray<FBYMCatapultBatchVisual> CatapultBatches;TSet<FString> CatapultSpriteKeys;
 TMap<int32,FObject> CatapultAtlases;double CatapultServerTime=0,CatapultReceivedAt=0;bool bCatapultPreview=false;
 TMap<FString,FBYMSpriteVisual> Sprites;TArray<FString> PlayedSounds;int MeshCreations=0,Releases=0;bool Ready=true;
 void PutSprite(const FString&key,const FString&texture,const FVector&position,const FVector2D&size,const FLinearColor&tint){
   auto&v=Sprites.FindOrAdd(key);if(!v.Mesh){v.Mesh=MakeShared<UStaticMeshComponent>();v.Material=MakeShared<UMaterialInstanceDynamic>();++MeshCreations;}
   v.Mesh->Position=position;v.Size=size;v.TexturePath=texture;v.Material->Tint=tint;}
 void SetAtlas(const FString&key,const FObject&atlas){const auto n=[&atlas](const TCHAR*k){double result=0;atlas->TryGetNumberField(k,result);return result;};auto&v=Sprites.FindChecked(key);v.bAtlasReady=Ready&&BYMSpriteAtlas::MakeLayout(n(TEXT("frameWidth")),n(TEXT("frameHeight")),n(TEXT("textureWidth")),n(TEXT("textureHeight")),n(TEXT("columns")),n(TEXT("rows")),n(TEXT("frames")),v.AtlasLayout);}
 void ReleaseSprite(const FString&key){Releases+=Sprites.Remove(key);}
 void PlayCombatSound(const FString&name,const FObject&,float age,int32&batch){if(age<=SnapshotInterval+.15f&&batch<2&&CombatSoundsInWindow<12){PlayedSounds.Add(name);++batch;++CombatSoundsInWindow;}}
 FVector GridToLocal(const FVector2D&,float)const;double CatapultStageHeight()const;
 void ApplyCatapultBombardments(const FObject&);void PresentCatapultBombardments();void ClearCatapultBombardments();
 void SetCatapultTargetPreview(const FVector2D&,float,bool);void ClearHover();
};
'''

TESTS = r'''
FObject Launch(const FString&id,const FString&item,double seed=123,double time=100){auto r=MakeShared<FJsonObject>();r->SetStringField(TEXT("id"),id);r->SetStringField(TEXT("item"),item);r->SetNumberField(TEXT("seed"),seed);r->SetNumberField(TEXT("launchedAt"),time);r->SetNumberField(TEXT("x"),12.25);r->SetNumberField(TEXT("y"),18.75);return r;}
FObject Battle(double time,const TArray<FObject>&records){auto b=MakeShared<FJsonObject>();b->SetNumberField(TEXT("serverTime"),time);TArray<TSharedPtr<FJsonValue>>rows;for(const auto&r:records)rows.Add(MakeShared<FJsonValueObject>(r));b->SetArrayField(TEXT("bombardments"),rows);return b;}
int main(){int assertions=0;
#define CHECK(c) do{++assertions;if(!(c)){std::cerr<<"line "<<__LINE__<<": "<<#c<<'\n';return 1;}}while(false)
 ABYMBoard b;CHECK(b.CatapultStageHeight()==720.);UCameraComponent camera;APawn pawn;pawn.Camera=&camera;APlayerController pc;pc.Pawn=&pawn;UGameplayStatics::Controller=&pc;
 CHECK(std::abs(b.CatapultStageHeight()-1440.)<.000001);pc.Width=0;CHECK(std::abs(b.CatapultStageHeight()-1440.)<.001);camera.OrthoWidth=-1;CHECK(b.CatapultStageHeight()==720.);camera.OrthoWidth=12800;pc.Width=1920;
 const auto tw=Launch(TEXT("one"),TEXT("tw2")),pb=Launch(TEXT("two"),TEXT("pb3")),pu=Launch(TEXT("three"),TEXT("pu3"));
 b.AnimationClock=2;b.CombatSoundsInWindow=12;b.ApplyCatapultBombardments(Battle(100,{tw,pb,pu}));CHECK(b.SoundWindowStartedAt==2);CHECK(b.CombatSoundsInWindow==2);CHECK(b.CatapultBatches.Num()==3);CHECK(b.CatapultBatches[0].Particles.Num()==200);CHECK(b.CatapultBatches[1].Particles.Num()==200);CHECK(b.CatapultBatches[2].Particles.Num()==50);CHECK(b.Sprites.IsEmpty());CHECK(b.PlayedSounds.Num()==2);
 b.ApplyCatapultBombardments(Battle(100,{tw,pb,pu,Launch(TEXT("four"),TEXT("tw1"))}));CHECK(b.CatapultBatches.Num()==3);CHECK(b.PlayedSounds.Num()==2);
 b.BunkerClock=1.15;b.PresentCatapultBombardments();CHECK(b.Sprites.Num()>=50);CHECK(b.Sprites.Num()<=450);
 for(const auto&pair:b.Sprites){const auto&v=pair.Value;CHECK(v.bCatapultFrame);CHECK(v.Material->Offset.R>=0&&v.Material->Offset.G>=0);CHECK(v.Material->Offset.R+v.AtlasLayout.Scale.X<1.000001);CHECK(v.Material->Offset.G+v.AtlasLayout.Scale.Y<1.000001);}
 for(double time=1.2;time<6.5;time+=.05){b.BunkerClock=time;b.PresentCatapultBombardments();CHECK(b.Sprites.Num()<=450);}b.BunkerClock=6.5;b.PresentCatapultBombardments();CHECK(b.Sprites.Num()==250);CHECK(b.CatapultSpriteKeys.Num()==250);CHECK(b.Releases==200);CHECK(b.CatapultAtlases.Num()==4);CHECK(b.MeshCreations==450);
 for(const auto&batch:b.CatapultBatches)for(const auto&p:batch.Particles){CHECK(p.bSettled);const auto*v=b.Sprites.Find(p.Key);if(batch.Resource==1){CHECK(!v);continue;}CHECK(v);const auto sample=BYMCatapultPresentation::Sample(batch.Resource,p.Particle.Variant,p.Particle.ImpactVariant,6.5,p.Particle.Delay,p.Particle.Duration,batch.StageHeight);const auto&sheet=BYMCatapultPresentation::Sheet(sample.SheetIndex);CHECK(v->TexturePath==sheet.Texture);CHECK(v->Material->Offset.R+v->AtlasLayout.Scale.X<1.000001);CHECK(v->Material->Offset.G+v->AtlasLayout.Scale.Y<1.000001);CHECK(std::abs(v->Mesh->Position.Z-.06)<.000001);}
 int writes=0;for(const auto&pair:b.Sprites)writes+=pair.Value.Material->UVWrites;b.BunkerClock=100;b.PresentCatapultBombardments();int laterWrites=0;for(const auto&pair:b.Sprites)laterWrites+=pair.Value.Material->UVWrites;CHECK(writes==laterWrites);
 b.ApplyCatapultBombardments(Battle(101,{tw,pb,pu}));CHECK(b.CatapultBatches[0].PresentedAge>=100.);CHECK(b.PlayedSounds.Num()==2);CHECK(b.MeshCreations==450);
 b.PutSprite(TEXT("unrelated"),TEXT("base"),FVector(0,0,0),FVector2D(1,1),FLinearColor::White);b.ClearCatapultBombardments();CHECK(b.Sprites.Num()==1);CHECK(b.Sprites.Contains(TEXT("unrelated")));CHECK(b.CatapultBatches.IsEmpty());CHECK(b.CatapultSpriteKeys.IsEmpty());CHECK(b.Releases==450);
 // Invalid identities, future/expired launch records, nonintegral/out-of-range
 // seeds and target bounds never allocate meshes or replay audio.
 ABYMBoard malformed;TArray<FObject>invalid={Launch(TEXT(""),TEXT("tw0")),Launch(TEXT("x"),TEXT("bad")),Launch(TEXT("a"),TEXT("tw0"),0),Launch(TEXT("b"),TEXT("tw0"),1.5),Launch(TEXT("c"),TEXT("tw0"),4294967296.),Launch(TEXT("d"),TEXT("tw0"),1,101),Launch(TEXT("e"),TEXT("tw0"),1,92)};
 auto outside=Launch(TEXT("outside"),TEXT("tw0"));outside->SetNumberField(TEXT("x"),50);invalid.Add(outside);auto nan=Launch(TEXT("nan"),TEXT("tw0"));nan->SetNumberField(TEXT("y"),std::numeric_limits<double>::quiet_NaN());invalid.Add(nan);malformed.ApplyCatapultBombardments(Battle(100,invalid));CHECK(malformed.CatapultBatches.IsEmpty());CHECK(malformed.Sprites.IsEmpty());CHECK(malformed.PlayedSounds.IsEmpty());
 ABYMBoard caught;caught.ApplyCatapultBombardments(Battle(106,{pu}));CHECK(caught.Sprites.Num()==50);CHECK(caught.PlayedSounds.IsEmpty());for(const auto&p:caught.CatapultBatches[0].Particles)CHECK(p.bSettled);caught.ApplyCatapultBombardments(nullptr);CHECK(caught.Sprites.IsEmpty());
 // Completed battle reports repeat a frozen final server timestamp. Their
 // arrival must not reset the local continuation clock and freeze final bursts.
 ABYMBoard terminal;const auto finished=Battle(101.5,{tw,pb,pu});finished->SetStringField(TEXT("phase"),TEXT("completed"));
 terminal.ApplyCatapultBombardments(finished);
 for(int step=1;step<=64;++step){terminal.BunkerClock=step*.1;terminal.ApplyCatapultBombardments(finished);}
 CHECK(terminal.CatapultBatches.Num()==3);CHECK(terminal.Sprites.Num()==250);CHECK(terminal.CatapultSpriteKeys.Num()==250);
 CHECK(terminal.PlayedSounds.IsEmpty());CHECK(terminal.CatapultReceivedAt==0.);
 for(const auto&batch:terminal.CatapultBatches)for(const auto&p:batch.Particles)CHECK(p.bSettled);
 terminal.ClearCatapultBombardments();CHECK(terminal.Sprites.IsEmpty());
 // Pending texture/material readiness cannot permanently consume a particle.
 ABYMBoard retry;retry.Ready=false;retry.ApplyCatapultBombardments(Battle(106,{pu}));for(const auto&p:retry.CatapultBatches[0].Particles)CHECK(!p.bSettled);retry.Ready=true;retry.PresentCatapultBombardments();for(const auto&p:retry.CatapultBatches[0].Particles)CHECK(p.bSettled);
 ABYMBoard ring;ring.PutSprite(TEXT("hover"),TEXT("old"),FVector(0,0,0),FVector2D(1,1),FLinearColor::White);ring.PutSprite(TEXT("placement_preview"),TEXT("old"),FVector(0,0,0),FVector2D(1,1),FLinearColor::White);
 ring.SetCatapultTargetPreview(FVector2D(12.25,18.75),200,true);CHECK(ring.bCatapultPreview);CHECK(ring.Sprites.Num()==144);CHECK(!ring.Sprites.Contains(TEXT("hover")));CHECK(!ring.Sprites.Contains(TEXT("placement_preview")));
 const auto center=ring.GridToLocal(FVector2D(12.25,18.75),31);FVector average(0,0,0);for(int i=0;i<48;++i){const auto&v=ring.Sprites.FindChecked(FString::Printf(TEXT("hover_catapult_0_%d"),i));average=average+v.Mesh->Position;CHECK(v.TexturePath==TEXT("derived/effects/source_line.png"));CHECK(v.Material->Tint.R==0&&v.Material->Tint.A==1);}average=average*(1./48.);CHECK(std::abs(average.X-center.X)<.000001);CHECK(std::abs(average.Y-center.Y)<.000001);
 const int meshes=ring.MeshCreations;ring.SetCatapultTargetPreview(FVector2D(12.75,19.25),300,false);CHECK(ring.MeshCreations==meshes);CHECK(ring.Sprites.FindChecked(TEXT("hover_catapult_2_0")).Material->Tint.R==1.f);CHECK(std::abs(ring.Sprites.FindChecked(TEXT("hover_catapult_1_0")).Material->Tint.R-1.f)<.000001);
 ring.SetCatapultTargetPreview(FVector2D(12.25,18.75),std::numeric_limits<float>::quiet_NaN(),true);CHECK(ring.Sprites.IsEmpty());CHECK(!ring.bCatapultPreview);ring.SetCatapultTargetPreview(FVector2D(12.25,18.75),200,true);ring.ClearHover();CHECK(ring.Sprites.IsEmpty());
 std::cout<<assertions<<" actual Catapult Board assertions passed\n";return 0;
}
'''


def run(cxx: str) -> dict:
    paths = {Path(__file__).resolve(), Path(__file__).with_name('check_lab_presentation.py'), BOARD, HEADER, ATLAS}
    paths.update(RUNTIME/'Public'/name for name in ['BYMCatapultRules.h','BYMCatapultPresentation.h','BYMSpriteAtlas.h'])
    paths.update(ROOT/'Plugins/BackyardMMO/SourceAssets/sounds/attacksounds'/('sound_'+name+'.mp3') for name in ['twigbomb','pebblebomb','puttybomb'])
    paths.update(ADAPTERS.rglob('*.h'))
    def hashes():
        return {p.relative_to(ROOT).as_posix(): hashlib.sha256(p.read_bytes()).hexdigest() for p in sorted(paths)}
    before = hashes()
    source = BOARD.read_text()
    errors = wiring(source)
    if errors: raise RuntimeError('Catapult wiring: '+', '.join(errors))
    for removed in ['ApplyCatapultBombardments(Battle);','PresentCatapultBombardments();','ClearCatapultBombardments();']:
        if not wiring(source.replace(removed,'')): raise RuntimeError('Removed wiring negative control escaped: '+removed)
    declarations = '\n'.join(member(HEADER.read_text(), 'struct '+name) + ';' for name in ['FBYMCatapultParticleVisual','FBYMCatapultBatchVisual'])
    helpers = '\n'.join(member(source, signature) for signature in [
        '    double Number(', '    FString String(', 'FVector ABYMBoard::GridToLocal(',
        'double ABYMBoard::CatapultStageHeight(', 'void ABYMBoard::ApplyCatapultBombardments(',
        'void ABYMBoard::PresentCatapultBombardments(', 'void ABYMBoard::ClearCatapultBombardments(',
        'void ABYMBoard::SetCatapultTargetPreview(', 'void ABYMBoard::ClearHover('])
    with tempfile.TemporaryDirectory(prefix='bym-catapult-board-') as temporary:
        build = Path(temporary)
        (build/'main.cpp').write_text(PRELUDE+declarations+BOARD_STUB+helpers+TESTS)
        flags = ['-std=c++17','-O1','-Wall','-Wextra','-Wshadow','-Werror','-Wno-unused-parameter','-Wno-misleading-indentation']
        result = subprocess.run([cxx,*flags,'-I'+str(ADAPTERS),'-I'+str(RUNTIME/'Public'),str(build/'main.cpp'),str(ATLAS),'-o',str(build/'validation')],capture_output=True,text=True)
        if result.returncode: raise RuntimeError(result.stdout+result.stderr)
        result = subprocess.run([str(build/'validation')],capture_output=True,text=True)
        if result.returncode: raise RuntimeError(result.stdout+result.stderr)
    after = hashes()
    changed = [path for path, digest in before.items() if after.get(path)!=digest]
    if changed: raise RuntimeError('Inputs changed during validation: '+', '.join(changed))
    match = re.search(r'(\d+) actual Catapult Board assertions passed',result.stdout)
    if not match: raise RuntimeError('No completed assertion count')
    return {'result':'PASS','assertions':int(match[1]),'source_wiring_checks':6,'required_wiring_negative_controls':3,
        'scope':'Actual Board Catapult launch/presentation/cleanup/targeting and viewport-height methods, actual atlas geometry, with explicit mesh/material/audio/camera and actor substitutes. Not Unreal/UBT/UHT, rendering, real sound or networking.',
        'output':result.stdout,'inputs_changed_during_run':changed,'sha256':before}


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--cxx',default='g++')
    parser.add_argument('--record',action='store_true')
    args = parser.parse_args()
    report = run(args.cxx)
    if args.record: Path(__file__).with_name('catapult-presentation-results.json').write_text(json.dumps(report,indent=2)+'\n')
    print(report['output'],end='')
    print('Six source wiring checks and three required negative controls passed. Not an Unreal engine run.')
