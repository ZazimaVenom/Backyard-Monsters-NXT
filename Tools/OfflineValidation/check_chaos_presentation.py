#!/usr/bin/env python3
"""Compile unchanged Chaos and Inferno Board presentation methods with explicit engine substitutes.

Exercises actual snapshot reconciliation, atlas UV selection, audio routing and
cleanup. No UObjects, Slate, render-thread texture upload, native audio, UHT/UBT
or Windows build is performed by these portable substitutes.
"""
from __future__ import annotations
import argparse, hashlib, json, re, subprocess, tempfile
from pathlib import Path
import check_railgun_presentation as rail
from check_lab_presentation import member
ROOT=rail.ROOT;RUNTIME=rail.RUNTIME;ADAPTERS=rail.ADAPTERS;BOARD=rail.BOARD;HEADER=rail.HEADER
CHAOS=RUNTIME/'Private/BYMBoardChaosPresentation.inl'
INFERNO=RUNTIME/'Private/BYMBoardInfernoPresentation.inl'
DATA=ROOT/'Plugins/BackyardMMO/Content/Data'
PRELUDE=rail.PRELUDE.replace('#include "BYMLabPresentation.h"','#include "BYMLabPresentation.h"\n#include "BYMChaosPresentation.h"')
PRELUDE=PRELUDE.replace('bool Equals(const FVector&r,double e)const', 'bool ContainsNaN()const{return !std::isfinite(X)||!std::isfinite(Y)||!std::isfinite(Z);}bool Equals(const FVector&r,double e)const')
PRELUDE=PRELUDE.replace('struct USoundBase {FString Path;};','''struct USoundBase {virtual ~USoundBase()=default;FString Path;};
struct USoundWave:USoundBase{bool bLooping=false;};
template<class T,class U>T*Cast(U*p){return dynamic_cast<T*>(p);}
struct UAudioComponent {bool Playing=false;USoundBase*Sound=nullptr;float Volume=0;int Starts=0,Stops=0;bool IsPlaying()const{return Playing;}void Stop(){Playing=false;++Stops;}void SetSound(USoundBase*s){Sound=s;}void Play(){Playing=true;++Starts;}void SetVolumeMultiplier(float v){Volume=v;}};''')
CLASS=rail.CLASS.replace('FObject PresentationBuilding(int32 Type)const{return BuildingCatalog.FindRef(Type);}', 'FObject PresentationBuilding(int32)const;')
CLASS=CLASS.replace('void PutInfernoTowerLayers(const FString&,const FObject&,const FVector&,const FLinearColor&){}', 'void PutInfernoTowerLayers(const FString&,const FObject&,const FVector&,const FLinearColor&);')
CLASS=CLASS.replace(' TMap<FString,FBYMSpriteVisual>Sprites;', ''' FObject ChaosArt,ChaosState,CombatEffects,InfernoTowerBattle;TMap<int32,FObject>InfernoBuildingCatalog;
 TSet<FString>ChaosSpriteKeys,InfernoProjectileKeys,InfernoQuakeKeys;TArray<FBYMInfernoQuakeVisual>InfernoQuakes;
 FString ChaosIdentity,ChaosLoopRole;double ChaosServerTime=0,ChaosReceivedAt=0,InfernoTowerServerTime=0,InfernoTowerReceivedAt=0;int32 ChaosFrozenHoseFrame=-1;double ChaosLootObservedTotal=0,ChaosLootObservedAt=-1;
 UAudioComponent LoopComponent;UAudioComponent*ChaosLoop=&LoopComponent;int HoversCleared=0,PreviewCalls=0,EffectsSpawned=0;double PreviewDiameter=0;
 void ClearHover(){++HoversCleared;}void SetCatapultTargetPreview(const FVector2D&,float diameter,bool){++PreviewCalls;PreviewDiameter=diameter;}
 void SetChaosTargetPreview(const FVector2D&,double,bool);void ClearChaosPresentation();void ApplyChaosPresentation(const FObject&);void PresentChaosPresentation();
 void PutChaosSprite(const FString&,const FObject&,const FVector&,int32,const FLinearColor&,TSet<FString>&,bool=false);
 void PlayChaosSound(const FString&,const FString&,float,int32&);void SetChaosLoop(const FString&,bool);
 void PresentChaosEvent(const FObject&,const FObject&,float,int32&);
 void ApplyInfernoTowerPresentation(const FObject&);void PresentInfernoTowerPresentation();void ClearInfernoTowerPresentation();void PresentInfernoTowerEvent(const FObject&,const FObject&,float,int32&);
 void SpawnCombatEffect(const FObject&,const FVector2D&,const FVector2D&,float,bool){++EffectsSpawned;}
 TMap<FString,FBYMSpriteVisual>Sprites;''')
TESTS=r'''
FObject Read(const char*path){std::ifstream input(path);std::stringstream bytes;bytes<<input.rdbuf();FObject obj;FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(FString(bytes.str())),obj);return obj;}
void Load(ABYMBoard&b,const FObject&a,const FObject&c){b.ChaosArt=a;b.CombatEffects=Object(c,TEXT("effects"));b.CombatSounds=Object(c,TEXT("combatSounds"));const TArray<TSharedPtr<FJsonValue>>*rows=nullptr;for(const TCHAR*key:{TEXT("buildings"),TEXT("infernoBuildings")}){c->TryGetArrayField(key,rows);for(const auto&v:*rows){auto r=v->AsObject();(FString(key)==TEXT("buildings")?b.BuildingCatalog:b.InfernoBuildingCatalog).Add(Number(r,TEXT("id")),r);}}}
FObject State(const FString&type,const FString&id=TEXT("launch")){auto s=MakeShared<FJsonObject>();s->SetStringField(TEXT("id"),id);s->SetStringField(TEXT("type"),type);s->SetBoolField(TEXT("used"),true);s->SetNumberField(TEXT("startedAt"),100);s->SetNumberField(TEXT("now"),100);s->SetNumberField(TEXT("endsAt"),104);s->SetNumberField(TEXT("x"),10);s->SetNumberField(TEXT("y"),12);return s;}
FObject Battle(const FObject&s){auto b=MakeShared<FJsonObject>();b->SetObjectField(TEXT("chaosCombat"),s);b->SetNumberField(TEXT("serverTime"),Number(s,TEXT("now")));return b;}
FObject Building(int type){auto b=MakeShared<FJsonObject>();b->SetNumberField(TEXT("type"),type);b->SetNumberField(TEXT("level"),1);b->SetNumberField(TEXT("x"),10);b->SetNumberField(TEXT("y"),12);b->SetNumberField(TEXT("hp"),100);b->SetNumberField(TEXT("maxHp"),100);return b;}
void Array(const FObject&o,const TCHAR*k,const TArray<FObject>&list){TArray<TSharedPtr<FJsonValue>>rows;for(const auto&r:list)rows.Add(MakeShared<FJsonValueObject>(r));o->SetArrayField(k,rows);}
int main(int argc,char**argv){int assertions=0;
#define CHECK(c) do{++assertions;if(!(c)){std::cerr<<"line "<<__LINE__<<": "<<#c<<'\n';return 1;}}while(false)
 CHECK(argc==4);auto art=Read(argv[1]),catalog=Read(argv[2]),manifest=Read(argv[3]);CHECK(art&&catalog&&manifest);
 const TArray<TSharedPtr<FJsonValue>>*assets=nullptr;manifest->TryGetArrayField(TEXT("assets"),assets);for(const auto&v:*assets){auto o=v->AsObject();if(Number(o,TEXT("width"))>0)TextureObjects.Add(String(o,TEXT("source")),{static_cast<int>(Number(o,TEXT("width"))),static_cast<int>(Number(o,TEXT("height")))});}
 ABYMBoard b;Load(b,art,catalog);auto decoy=State(TEXT("decoy"));auto battle=Battle(decoy);b.ApplyChaosPresentation(battle);CHECK(b.Sprites.Num()==2);CHECK(b.ChaosLoopRole.IsEmpty());
 const auto Origin=b.GridToLocal(FVector2D(10,12),20.15f);CHECK(std::abs(b.Sprites.FindChecked(TEXT("chaos_decoy_wave")).Target.Y-(Origin.Y-1500))<.001);
 b.BunkerClock=.6;b.PresentChaosPresentation();CHECK(b.ChaosLoopRole==TEXT("decoyLoop"));CHECK(b.LoopComponent.Starts==1);
 b.ApplyChaosPresentation(battle);CHECK(b.ChaosReceivedAt==0.);CHECK(b.LoopComponent.Starts==1);
 b.BunkerClock=1.7;b.PresentChaosPresentation();const auto&wave=b.Sprites.FindChecked(TEXT("chaos_decoy_wave"));CHECK(wave.bExplicitFrame);CHECK(wave.Material->Params.FindRef(TEXT("UVOffset")).R>.95);
 decoy->SetBoolField(TEXT("finished"),true);decoy->SetBoolField(TEXT("exploded"),true);decoy->SetNumberField(TEXT("finishedAt"),104);decoy->SetNumberField(TEXT("now"),104);b.BunkerClock=4;b.ApplyChaosPresentation(battle);CHECK(b.Sprites.Num()==1);CHECK(b.Sprites.Contains(TEXT("chaos_decoy_explosion")));CHECK(!b.LoopComponent.IsPlaying());
 b.BunkerClock=4.9;b.ApplyChaosPresentation(battle);CHECK(b.Sprites.IsEmpty());CHECK(b.ChaosReceivedAt==4.);b.ClearChaosPresentation();CHECK(b.ChaosIdentity.IsEmpty());
 auto jars=State(TEXT("jars"),TEXT("jars1"));auto jar=MakeShared<FJsonObject>();jar->SetStringField(TEXT("building"),TEXT("tower"));jar->SetNumberField(TEXT("crackFrame"),2);Array(jars,TEXT("jars"),{jar});b.Buildings.Add(TEXT("tower"),Building(21));b.BunkerClock=0;b.ApplyChaosPresentation(Battle(jars));CHECK(b.Sprites.Num()==1);auto&j=b.Sprites.FindChecked(TEXT("chaos_jar_tower"));CHECK(j.Material->Params.FindRef(TEXT("UVOffset")).R>2./23.);
 jars->SetNumberField(TEXT("now"),100.6);jar->SetBoolField(TEXT("breaking"),true);jar->SetNumberField(TEXT("breakAt"),100.6);jar->SetNumberField(TEXT("breakFrame"),2);b.BunkerClock=.6;b.ApplyChaosPresentation(Battle(jars));b.BunkerClock=.9;b.PresentChaosPresentation();CHECK(b.Sprites.IsEmpty());
 auto vacuum=State(TEXT("vacuum"),TEXT("hose"));vacuum->SetStringField(TEXT("target"),TEXT("hall"));b.Buildings.Add(TEXT("hall"),Building(14));b.BunkerClock=0;b.ApplyChaosPresentation(Battle(vacuum));CHECK(b.Sprites.Num()==65);
 b.BunkerClock=2;b.PresentChaosPresentation();CHECK(std::abs(b.Sprites.FindChecked(TEXT("chaos_vacuum_end")).Target.Y-(Origin.Y-117*5-26*5))<.001);
 vacuum->SetNumberField(TEXT("lootCap"),10);vacuum->SetNumberField(TEXT("lootTotal"),10);vacuum->SetNumberField(TEXT("now"),102);b.ApplyChaosPresentation(Battle(vacuum));const int Frozen=b.ChaosFrozenHoseFrame;CHECK(Frozen>=0);b.BunkerClock=3;b.PresentChaosPresentation();CHECK(b.ChaosFrozenHoseFrame==Frozen);
 vacuum->SetBoolField(TEXT("finished"),true);vacuum->SetNumberField(TEXT("finishedAt"),103);vacuum->SetNumberField(TEXT("now"),103);b.ApplyChaosPresentation(Battle(vacuum));b.BunkerClock=5.1;b.PresentChaosPresentation();CHECK(b.Sprites.IsEmpty());CHECK(!b.LoopComponent.IsPlaying());
 b.ApplyChaosPresentation(nullptr);CHECK(!b.ChaosState.IsValid());b.SetChaosTargetPreview(FVector2D(1,2),200,true);CHECK(b.PreviewCalls==1&&b.PreviewDiameter==200.);b.SetChaosTargetPreview(FVector2D(1,2),std::numeric_limits<double>::quiet_NaN(),true);CHECK(b.HoversCleared==1);
 int Sounds=0;auto Event=MakeShared<FJsonObject>();Event->SetStringField(TEXT("id"),TEXT("e1"));Event->SetStringField(TEXT("kind"),TEXT("chaosLaunch"));Event->SetStringField(TEXT("monsterType"),TEXT("jars"));b.AnimationClock=10;b.CombatSoundsInWindow=0;b.PresentChaosEvent(Event,battle,0,Sounds);CHECK(Sounds==1);CHECK(UGameplayStatics::Played.Last().Contains(TEXT("jar_land")));b.PresentChaosEvent(Event,battle,10,Sounds);CHECK(Sounds==1);
 b.bInfernoYard=true;b.ApplyChaosPresentation(Battle(State(TEXT("decoy"))));CHECK(b.Sprites.IsEmpty());CHECK(b.PresentationBuilding(14)!=b.BuildingCatalog.FindRef(14));
 auto Tower=Building(129);b.Buildings.Add(TEXT("quake"),Tower);b.PutBuildingSprite(TEXT("b_quake"),Tower,FLinearColor::White);CHECK(b.Sprites.Contains(TEXT("lab_layer_0_b_quake")));CHECK(b.Sprites.FindChecked(TEXT("b_quake")).TexturePath.Contains(TEXT("base")));
 auto ib=MakeShared<FJsonObject>();ib->SetNumberField(TEXT("serverTime"),100);auto q=MakeShared<FJsonObject>();q->SetStringField(TEXT("building"),TEXT("quake"));q->SetNumberField(TEXT("type"),129);q->SetBoolField(TEXT("windup"),true);q->SetNumberField(TEXT("animationFrame"),27);q->SetNumberField(TEXT("sourceTick"),162);Array(ib,TEXT("infernoTowers"),{q});b.BunkerClock=0;b.ApplyInfernoTowerPresentation(ib);auto&qs=b.Sprites.FindChecked(TEXT("lab_layer_0_b_quake"));CHECK(qs.Material->Params.FindRef(TEXT("UVOffset")).R>26./33.);b.BunkerClock=.3;b.PresentInfernoTowerPresentation();CHECK(qs.Material->Params.FindRef(TEXT("UVOffset")).R>31./33.);
 auto shot=MakeShared<FJsonObject>();shot->SetStringField(TEXT("id"),TEXT("projectile"));shot->SetNumberField(TEXT("type"),132);shot->SetNumberField(TEXT("x"),10);shot->SetNumberField(TEXT("y"),12);Array(ib,TEXT("infernoTowerShots"),{shot});b.ApplyInfernoTowerPresentation(ib);CHECK(b.InfernoProjectileKeys.Num()==1);CHECK(b.Sprites.FindChecked(TEXT("inferno_projectile_projectile")).bMoving);
 Event->SetStringField(TEXT("kind"),TEXT("quakeImpact"));Event->SetStringField(TEXT("actor"),TEXT("quake"));b.PresentInfernoTowerEvent(Event,ib,0,Sounds);b.PresentInfernoTowerPresentation();CHECK(b.InfernoQuakeKeys.Num()==192);b.BunkerClock+=1.1;b.PresentInfernoTowerPresentation();CHECK(b.InfernoQuakeKeys.IsEmpty());
 b.ClearInfernoTowerPresentation();CHECK(b.InfernoProjectileKeys.IsEmpty());CHECK(!b.Sprites.Contains(TEXT("inferno_projectile_projectile")));b.ReleaseSprite(TEXT("b_quake"));CHECK(b.Sprites.IsEmpty());
 // Invalid sheets never become visible, then recover when the same source asset is ready.
 b.bInfernoYard=false;TexturesReady=false;b.ApplyChaosPresentation(Battle(State(TEXT("decoy"),TEXT("retry"))));CHECK(!b.Sprites.FindChecked(TEXT("chaos_decoy_wave")).bAtlasReady);TexturesReady=true;b.PresentChaosPresentation();CHECK(b.Sprites.FindChecked(TEXT("chaos_decoy_wave")).bAtlasReady);
 std::cout<<assertions<<" actual Chaos and Inferno Board assertions passed\n";return 0;}
'''

def run(cxx:str)->dict:
    paths={Path(__file__).resolve(),Path(rail.__file__),BOARD,HEADER,CHAOS,INFERNO, RUNTIME/'Public/BYMChaosPresentation.h'}
    paths.update(ADAPTERS.rglob('*.h'));paths.update(DATA/name for name in ('chaos-art.json','inferno-art.json','catalog.json','asset-manifest.json'))
    paths.update(RUNTIME/'Private'/name for name in ('BYMSpriteAtlas.cpp','BYMBuildingAnimation.cpp'))
    before={str(p.relative_to(ROOT)):hashlib.sha256(p.read_bytes()).hexdigest() for p in sorted(paths)}
    source=BOARD.read_text();helpers='\n'.join(member(source,sig) for sig in ('    int32 SpriteSortPriority(','    double Number(','    FString String(','    TSharedPtr<FJsonObject> Object(','    bool Boolean(','void ABYMBoard::PutSprite(','FVector ABYMBoard::GridToLocal(','void ABYMBoard::ReleaseSprite(','void ABYMBoard::SetAtlas(','bool ABYMBoard::TryConfigureAtlas(','void ABYMBoard::SetAnimation(','void ABYMBoard::UpdateSpriteFrame(','void ABYMBoard::PutBuildingSprite(','void ABYMBoard::PlayCombatSound('))
    declarations='\n'.join(member(HEADER.read_text(),'struct '+name)+';' for name in ('FBYMSpriteVisual','FBYMRailgunBeamVisual','FBYMInfernoQuakeVisual'))
    # This checker owns the new source tower layers; pre-existing Railgun behavior has its own runner.
    cls=CLASS.replace('void PutRailgunBuildingLayer(const FString&,const FObject&,const FVector&,const FLinearColor&);','void PutRailgunBuildingLayer(const FString&,const FObject&,const FVector&,const FLinearColor&){}')
    wiring={'snapshot Chaos': 'ApplyChaosPresentation(Battle);' in source,'tick Chaos':'PresentChaosPresentation();' in member(source,'void ABYMBoard::Tick('),'snapshot Inferno':'ApplyInfernoTowerPresentation(Battle);' in source,'explicit frame guard':'||Visual.bExplicitFrame)return;' in source,'no normal-map regression':'Mesh->SetRenderCustomDepth(true);' in source}
    if not all(wiring.values()):raise RuntimeError(str(wiring))
    with tempfile.TemporaryDirectory(prefix='bym-chaos-board-') as temp:
        target=Path(temp);(target/'main.cpp').write_text(PRELUDE+declarations+cls+helpers+CHAOS.read_text()+INFERNO.read_text()+TESTS)
        flags=['-std=c++17','-O1','-Wall','-Wextra','-Wshadow','-Werror','-Wno-unused-parameter','-Wno-misleading-indentation','-DWITH_EDITOR=1']
        compiled=subprocess.run([cxx,*flags,'-I'+str(ADAPTERS),'-I'+str(RUNTIME/'Public'),str(target/'main.cpp'),str(RUNTIME/'Private/BYMSpriteAtlas.cpp'),str(RUNTIME/'Private/BYMBuildingAnimation.cpp'),'-o',str(target/'check')],capture_output=True,text=True)
        if compiled.returncode:raise RuntimeError(compiled.stdout+compiled.stderr)
        tested=subprocess.run([str(target/'check'),str(DATA/'chaos-art.json'),str(DATA/'catalog.json'),str(DATA/'asset-manifest.json')],capture_output=True,text=True)
        if tested.returncode:raise RuntimeError(tested.stdout+tested.stderr)
        failures=[]
        originals=CHAOS.read_text()
        mutations=(('duplicate-clock','if(bNew||Now>ChaosServerTime)','if(true)','b.ChaosReceivedAt==0.'),
            ('explicit-atlas-frame','V->bExplicitFrame=true;','V->bExplicitFrame=false;','wave.bExplicitFrame'),
            ('realm-catalog','return bInfernoYard?InfernoBuildingCatalog.FindRef(Type):BuildingCatalog.FindRef(Type);','return BuildingCatalog.FindRef(Type);','b.PresentationBuilding(14)!=b.BuildingCatalog.FindRef(14)'))
        for name,old,new,expected in mutations:
            if old not in originals:raise RuntimeError('Negative-control target missing: '+name)
            variant=target/(name+'.cpp');executable=target/name
            variant.write_text(PRELUDE+declarations+cls+helpers+originals.replace(old,new)+INFERNO.read_text()+TESTS)
            rejected_build=subprocess.run([cxx,*flags,'-I'+str(ADAPTERS),'-I'+str(RUNTIME/'Public'),str(variant),str(RUNTIME/'Private/BYMSpriteAtlas.cpp'),str(RUNTIME/'Private/BYMBuildingAnimation.cpp'),'-o',str(executable)],capture_output=True,text=True)
            if rejected_build.returncode:raise RuntimeError('Negative control did not compile: '+name+'\n'+rejected_build.stderr)
            rejected=subprocess.run([str(executable),str(DATA/'chaos-art.json'),str(DATA/'catalog.json'),str(DATA/'asset-manifest.json')],capture_output=True,text=True)
            if not rejected.returncode or expected not in rejected.stderr:raise RuntimeError('Negative control escaped its intended assertion: '+name+'\n'+rejected.stdout+rejected.stderr)
            failures.append(name)
    after={str(p.relative_to(ROOT)):hashlib.sha256(p.read_bytes()).hexdigest() for p in sorted(paths)}
    if before!=after:raise RuntimeError('Inputs changed during validation')
    return {'result':'PASS','scope':__doc__.strip(),'output':tested.stdout,'source_wiring_checks':wiring,'required_behavior_negative_controls':failures,'sha256':before}
if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--cxx',default='g++');p.add_argument('--record',action='store_true');a=p.parse_args();r=run(a.cxx)
    if a.record:Path(__file__).with_name('chaos-presentation-results.json').write_text(json.dumps(r,indent=2)+'\n')
    print(r['output'],end='');print('No Unreal engine, native audio, render thread or Windows build executed.')
