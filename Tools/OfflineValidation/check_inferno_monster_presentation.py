#!/usr/bin/env python3
"""Compile actual Board Inferno monster pose/effect bodies with mesh/material substitutes.

Tests source interpolation, phase snapshots, underground visibility, original shadow,
burn variants and bounded dirt. No Unreal rendering, UHT/UBT or packaged game run.
"""
from __future__ import annotations
import argparse,hashlib,json,re,subprocess,tempfile
from pathlib import Path
from check_lab_presentation import member
import check_railgun_presentation as rail
ROOT=Path(__file__).resolve().parents[2];RUNTIME=ROOT/'Plugins/BackyardMMO/Source/BackyardMMO'
BOARD=RUNTIME/'Private/BYMBoard.cpp';HEADER=RUNTIME/'Public/BYMBoard.h';DATA=ROOT/'Plugins/BackyardMMO/Content/Data'
INL=RUNTIME/'Private/BYMBoardInfernoMonsterPresentation.inl';ADAPTERS=Path(__file__).resolve().parent/'Adapters'

def wiring(s):
 tick=member(s,'void ABYMBoard::Tick(');events=member(s,'void ABYMBoard::ApplyCombatEvents(')
 return {
  'original Inferno effect metadata loaded':'Data/inferno-monster-art.json' in s,
  'live event routing':'PresentInfernoMonsterEvent(Event,Battle,Age,SoundsInBatch);' in events,
  'IC7 only real magma projectile':'if(Type==TEXT("IC7")||' in events,
  'IC1 original burn replaces generic blood':'String(Event,TEXT("monsterType"))!=TEXT("IC1")' in events,
  'original frame baseline is not counted twice':'V.InfernoAltitudePixels-36.' in tick,
  'source flight phase interpolation':'BYMInfernoMonsterPresentation::FlightLift(' in tick,
  'source walljump easing':'BYMInfernoMonsterPresentation::WallJumpHeight(' in tick,
  'source emergence easing':'BYMInfernoMonsterPresentation::EmergeHeight(' in tick,
  'source flying deathfall':'BYMInfernoMonsterPresentation::DeathFall(' in tick,
  'dirt arcs share bounded effects':'Effect.bGiblet||Effect.bInfernoDirt' in tick,
  'all planes retain custom depth':'Mesh->SetRenderCustomDepth(true);' in member(s,'UStaticMeshComponent* ABYMBoard::MakePlane('),
 }
PRELUDE=rail.PRELUDE.replace('#include "BYMLabPresentation.h"','#include "BYMLabPresentation.h"\n#include "BYMInfernoMonsterPresentation.h"\n#include "Math/RandomStream.h"')
CLASS=rail.CLASS.replace(' TMap<FString,FBYMSpriteVisual>Sprites;', ''' FObject InfernoMonsterArt,CombatEffects;TMap<FString,FObject>MonsterCatalog;TArray<FBYMCombatEffect>EffectPool;TArray<FString>ScorchOrder;TMap<FString,float>ScorchExpiry;
 TMap<FString,FBYMSpriteVisual>Sprites;''').replace(' void ReleaseSprite(const FString&);',''' void PutMonsterSprite(const FString&,const FString&,const FVector2D&,const FVector2D&,const FString&,bool,bool);
 void PutChampionSprite(const FString&,const FString&,int32,const FVector2D&,const FVector2D&,const FString&,bool,bool){} // Separate champion body harness.
 void ApplyChampionAura(const FString&,const FObject&){} // Separate champion aura harness.
 void ApplyBattleMonsters(const FObject&,const TCHAR*,const FString&,double,TSet<FString>&,bool);
 void ApplyLabMonsterPresentation(const FString&,const FObject&,double);
 void SpawnInfernoDirt(const FString&,const FVector2D&,float,bool);
 void PresentInfernoMonsterEvent(const FObject&,const FObject&,float,int32&);
 void ReleaseSprite(const FString&);''')
TESTS=r'''
FObject ReadFile(const char*p){std::ifstream in(p);std::stringstream b;b<<in.rdbuf();FObject o;FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(FString(b.str())),o);return o;}
FObject Battle(const FObject&t=nullptr){auto b=MakeShared<FJsonObject>();b->SetStringField(TEXT("phase"),TEXT("active"));TArray<TSharedPtr<FJsonValue>>a;if(t)a.Add(MakeShared<FJsonValueObject>(t));b->SetArrayField(TEXT("troops"),a);return b;}
FObject Troop(const FString&type,const FString&phase=TEXT("walking")){auto t=MakeShared<FJsonObject>();t->SetStringField(TEXT("id"),TEXT("troop"));t->SetStringField(TEXT("type"),type);t->SetNumberField(TEXT("hp"),100);t->SetNumberField(TEXT("x"),10);t->SetNumberField(TEXT("y"),11);t->SetNumberField(TEXT("facingX"),1);t->SetNumberField(TEXT("facingY"),0);t->SetStringField(TEXT("state"),TEXT("moving"));auto i=MakeShared<FJsonObject>();i->SetStringField(TEXT("phase"),phase);i->SetBoolField(TEXT("burrowed"),phase==TEXT("burrowed"));i->SetNumberField(TEXT("altitudePixels"),76);i->SetNumberField(TEXT("sourceFrame"),0);t->SetObjectField(TEXT("inferno"),i);return t;}
FObject Event(const FString&id,const FString&kind){auto e=MakeShared<FJsonObject>();e->SetStringField(TEXT("id"),id);e->SetStringField(TEXT("kind"),kind);e->SetNumberField(TEXT("sourceX"),10);e->SetNumberField(TEXT("sourceY"),11);return e;}
void Load(ABYMBoard&b,const FObject&catalog,const FObject&art,const FObject&manifest){b.InfernoMonsterArt=art;b.CombatEffects=Object(catalog,TEXT("effects"));b.CombatSounds=Object(catalog,TEXT("combatSounds"));const TArray<TSharedPtr<FJsonValue>>*a=nullptr;catalog->TryGetArrayField(TEXT("monsters"),a);for(const auto&v:*a){auto d=v->AsObject();b.MonsterCatalog.Add(String(d,TEXT("id")),d);}manifest->TryGetArrayField(TEXT("assets"),a);for(const auto&v:*a){auto d=v->AsObject();TextureObjects.Add(String(d,TEXT("source")),{static_cast<int>(Number(d,TEXT("width"))),static_cast<int>(Number(d,TEXT("height")))});}}
int main(int argc,char**argv){int Assertions=0;
#define CHECK(c) do{++Assertions;if(!(c)){std::cerr<<"line "<<__LINE__<<": "<<#c<<'\n';return 1;}}while(false)
 CHECK(argc==4);auto catalog=ReadFile(argv[1]),art=ReadFile(argv[2]),manifest=ReadFile(argv[3]);CHECK(catalog&&art&&manifest);ABYMBoard b;Load(b,catalog,art,manifest);
 // Original flight and jump clocks, including finite guards and low-flight freeze.
 using namespace BYMInfernoMonsterPresentation;
 CHECK(WallJumpHeight(0)==0&&WallJumpHeight(.8)==0);CHECK(std::abs(WallJumpHeight(.4)-60)<1e-9);CHECK(std::abs(WallJumpHeight(.2)-60*std::sin(PI/4))<1e-9);
 CHECK(EmergeHeight(0)==0&&EmergeHeight(.9)==0);CHECK(std::abs(EmergeHeight(.3)-15)<1e-9);CHECK(std::abs(EmergeHeight(.15)-15*(1-std::cos(PI/4)))<1e-9);
 CHECK(DeathFall(0)==1&&std::abs(DeathFall(.4))<1e-9);CHECK(WallJumpHeight(-1)==0&&WallJumpHeight(std::numeric_limits<double>::infinity())==0&&EmergeHeight(std::numeric_limits<double>::quiet_NaN())==0);
 CHECK(FlightLift(76,0,.5,false)==76);CHECK(std::abs(FlightLift(76,0,.5,true)-(76-10*std::sin(.72)))<1e-9);CHECK(FlightLift(76,0,60,true)==FlightLift(76,0,.5,true));
 // Actual troop and shadow sprites use original atlases and host phases.
 TSet<FString>seen;auto troop=Troop(TEXT("IC4"),TEXT("burrowed"));b.BunkerClock=10;b.ApplyBattleMonsters(Battle(troop),TEXT("troops"),TEXT("m_"),100,seen,false);
 auto&v=b.Sprites.FindChecked(TEXT("m_troop"));CHECK(v.bInfernoMotion&&v.bInfernoBurrowed&&!v.Mesh->Visible&&!v.bPresentationVisible&&v.bAtlasReady);CHECK(v.InfernoReceivedAt==10);
 b.BunkerClock=11;b.ApplyBattleMonsters(Battle(troop),TEXT("troops"),TEXT("m_"),100,seen,false);CHECK(v.InfernoReceivedAt==10);CHECK(!v.Mesh->Visible);
 auto i=Object(troop,TEXT("inferno"));i->SetBoolField(TEXT("burrowed"),false);i->SetStringField(TEXT("phase"),TEXT("emerging"));i->SetNumberField(TEXT("emergeStartedAt"),100.2);b.ApplyBattleMonsters(Battle(troop),TEXT("troops"),TEXT("m_"),100.4,seen,false);CHECK(v.Mesh->Visible&&!v.bInfernoBurrowed&&v.InfernoReceivedAt==11&&v.InfernoEmergeStartedAt==100.2);
 b.ReleaseSprite(TEXT("m_troop"));troop=Troop(TEXT("IC5"),TEXT("flying"));b.ApplyBattleMonsters(Battle(troop),TEXT("troops"),TEXT("m_"),101,seen,false);CHECK(b.Sprites.Num()==2);
 auto&fly=b.Sprites.FindChecked(TEXT("m_troop"));auto&shadow=b.Sprites.FindChecked(TEXT("s_m_troop"));CHECK(fly.InfernoAltitudePixels==76&&fly.bInfernoMotion);CHECK(shadow.TexturePath==TEXT("monsters/flyingshadow.png"));CHECK(shadow.Mesh->Size.X==155&&shadow.Mesh->Size.Y==100);const auto anchor=b.GridToLocal(FVector2D(10,11),.02f);CHECK(shadow.BasePosition.Equals(anchor+FVector(27.5,100,0),.00001));CHECK(shadow.Mesh->Visible);CHECK(fly.HoverBaseOffset==-40);CHECK(std::abs(fly.BasePosition.X+fly.ShadowOffset.X-shadow.BasePosition.X)<1e-9&&std::abs(fly.BasePosition.Y+fly.ShadowOffset.Y-shadow.BasePosition.Y)<1e-9);
 troop->SetNumberField(TEXT("hp"),0);b.ApplyBattleMonsters(Battle(troop),TEXT("troops"),TEXT("m_"),102,seen,false);CHECK(fly.DeathStartedAt==b.AnimationClock&&fly.RequestedState==TEXT("death"));b.ReleaseSprite(TEXT("m_troop"));CHECK(b.Sprites.IsEmpty());
 b.ApplyBattleMonsters(Battle(Troop(TEXT("C1"),TEXT("burrowed"))),TEXT("troops"),TEXT("m_"),103,seen,false);CHECK(!b.Sprites.FindChecked(TEXT("m_troop")).bInfernoMotion&&b.Sprites.FindChecked(TEXT("m_troop")).Mesh->Visible);b.ReleaseSprite(TEXT("m_troop"));
 // Every original Inferno pose resolves to bounded source frames at all facings.
 for(int type=1;type<=8;++type){const auto id=FString::Printf(TEXT("IC%d"),type);b.PutMonsterSprite(TEXT("m_pose"),id,FVector2D(1,1),FVector2D(1,0),TEXT("attack"),false,false);auto&pose=b.Sprites.FindChecked(TEXT("m_pose"));CHECK(pose.bAtlasReady);for(int degree=0;degree<360;++degree){pose.LogicalFacing=FVector2D(std::cos(degree*PI/180),std::sin(degree*PI/180));b.UpdateSpriteFrame(pose,false);CHECK(pose.Facing>=0&&pose.Facing<pose.Columns);}b.ReleaseSprite(TEXT("m_pose"));}
 CHECK(String(b.MonsterCatalog.FindRef(TEXT("IC7")),TEXT("projectileKey"))==TEXT("magma"));
 // Spurtz source has one blank choice plus three exact80x40 marks, bounded128.
 int sounds=0;TSet<int32>choices;
 for(int n=0;n<500;++n){auto id=FString::Printf(TEXT("burn:%d"),n);const auto choice=static_cast<int32>(GetTypeHash(id)%4);choices.Add(choice);const int before=b.Sprites.Num();b.PresentInfernoMonsterEvent(Event(id,TEXT("infernoBurn")),Battle(),0,sounds);const FString key=TEXT("scorch_inferno_")+id;if(choice==0){CHECK(!b.Sprites.Contains(key)&&b.Sprites.Num()==before);}else{CHECK(b.Sprites.Contains(key));auto&mark=b.Sprites.FindChecked(key);CHECK(mark.TexturePath==FString::Printf(TEXT("derived/inferno/effects/spurtz_burn_%d.png"),choice-1));CHECK(mark.Mesh->Size.X==400&&mark.Mesh->Size.Y==200);const int count=b.Sprites.Num();b.PresentInfernoMonsterEvent(Event(id,TEXT("infernoBurn")),Battle(),0,sounds);CHECK(b.Sprites.Num()==count);}CHECK(b.ScorchOrder.Num()<=128&&b.Sprites.Num()<=128);}
 CHECK(choices.Num()==4&&b.ScorchOrder.Num()==128);const int burns=b.Sprites.Num();b.PresentInfernoMonsterEvent(Event(TEXT("expired"),TEXT("infernoBurn")),Battle(),172800,sounds);CHECK(b.Sprites.Num()==burns);
 // Original dirt source produces20 particles per dig; global80 and pool128 bound.
 ABYMBoard dirt;Load(dirt,catalog,art,manifest);dirt.SpawnInfernoDirt(TEXT("late"),FVector2D(10,11),2,true);CHECK(dirt.EffectPool.IsEmpty());
 for(int n=0;n<8;++n)dirt.SpawnInfernoDirt(FString::FromInt(n),FVector2D(10,11),.1f,true);CHECK(dirt.EffectPool.Num()==80&&dirt.Sprites.Num()==80);
 for(const auto&e:dirt.EffectPool){CHECK(e.bActive&&e.bInfernoDirt&&!e.bGiblet&&e.bProjectile);CHECK(e.Duration>=.3&&e.Duration<1.);const auto&p=dirt.Sprites.FindChecked(e.Key);CHECK(p.bAtlasReady&&p.Columns==3&&p.Rows==1&&p.Frames==3);CHECK(p.TexturePath==TEXT("derived/inferno/effects/dig_particles.png"));CHECK(p.Mesh->Size.X>=40&&p.Mesh->Size.X<=60);}
 const auto allocated=dirt.AllMeshes.Num();for(auto&e:dirt.EffectPool)e.bActive=false;dirt.SpawnInfernoDirt(TEXT("reused"),FVector2D(10,11),0,true);CHECK(dirt.EffectPool.Num()==80&&dirt.AllMeshes.Num()==allocated);int active=0;for(const auto&e:dirt.EffectPool)if(e.bActive)++active;CHECK(active==20);
 for(auto&e:dirt.EffectPool)e.bActive=false;dirt.SpawnInfernoDirt(TEXT("burrow"),FVector2D(10,11),0,false);active=0;for(const auto&e:dirt.EffectPool)if(e.bActive)++active;CHECK(active==3);
 // Event sound follows existing original audio/rate budget and stale rejection.
 UGameplayStatics::Played.Empty();ABYMBoard audio;Load(audio,catalog,art,manifest);int heard=0;audio.PresentInfernoMonsterEvent(Event(TEXT("dig"),TEXT("infernoBurrow")),Battle(),0,heard);CHECK(audio.EffectPool.Num()==20&&heard==1);CHECK(UGameplayStatics::Played[0].EndsWith(TEXT("/wormzer_dig.wav")));
 std::cout<<Assertions<<" actual Inferno monster presentation assertions passed\n";
}
'''
def run(cxx):
 s=BOARD.read_text();checks=wiring(s)
 if not all(checks.values()):raise RuntimeError('Inferno Board wiring: '+str([k for k,v in checks.items() if not v]))
 sigs=['    int32 SpriteSortPriority(','    double Number(','    FString String(','    TSharedPtr<FJsonObject> Object(','    bool Boolean(', 'void ABYMBoard::PutSprite(','FVector ABYMBoard::GridToLocal(','void ABYMBoard::ReleaseSprite(','void ABYMBoard::PlayCombatSound(','void ABYMBoard::SetAtlas(','bool ABYMBoard::TryConfigureAtlas(','void ABYMBoard::SetAnimation(','void ABYMBoard::UpdateSpriteFrame(','void ABYMBoard::PutMonsterSprite(','void ABYMBoard::ApplyBattleMonsters(','void ABYMBoard::ApplyLabMonsterPresentation(']
 helpers='\n'.join(member(s,sig) for sig in sigs)+INL.read_text()
 declarations='\n'.join(member(HEADER.read_text(),'struct '+n)+';' for n in ('FBYMSpriteVisual','FBYMRailgunBeamVisual','FBYMCombatEffect'))
 paths={Path(__file__).resolve(),BOARD,HEADER,INL,DATA/'catalog.json',DATA/'inferno-monster-art.json',DATA/'asset-manifest.json',RUNTIME/'Public/BYMInfernoMonsterPresentation.h'}
 paths.update(ADAPTERS.rglob('*.h'));before={str(p.relative_to(ROOT)):hashlib.sha256(p.read_bytes()).hexdigest() for p in sorted(paths)}
 with tempfile.TemporaryDirectory(prefix='bym-inferno-monster-board-') as temp:
  b=Path(temp);flags=['-std=c++17','-O1','-Wall','-Wextra','-Wshadow','-Werror','-Wno-unused-parameter','-Wno-misleading-indentation','-DWITH_EDITOR=1']
  def execute(body,name):
   file=b/(name+'.cpp');file.write_text(PRELUDE+declarations+CLASS+body+TESTS)
   result=subprocess.run([cxx,*flags,'-I'+str(ADAPTERS),'-I'+str(RUNTIME/'Public'),str(file),str(RUNTIME/'Private/BYMSpriteAtlas.cpp'),str(RUNTIME/'Private/BYMBuildingAnimation.cpp'),'-o',str(b/name)],capture_output=True,text=True)
   if result.returncode:raise RuntimeError(name+' compile: '+result.stdout+result.stderr)
   return subprocess.run([str(b/name),str(DATA/'catalog.json'),str(DATA/'inferno-monster-art.json'),str(DATA/'asset-manifest.json')],capture_output=True,text=True)
  result=execute(helpers,'check')
  if result.returncode:raise RuntimeError(result.stdout+result.stderr)
  negatives={'underground_visibility':('Visual->bPresentationVisible=!Visual->bInfernoBurrowed;','Visual->bPresentationVisible=true;','!v.Mesh->Visible'),
             'duplicate_clock':('Visual->InfernoServerTime<0.||ServerTime>Visual->InfernoServerTime||Phase!=Visual->InfernoPhase','true','v.InfernoReceivedAt==10')}
  for name,(old,new,failure) in negatives.items():
   if old not in helpers:raise RuntimeError('Negative control missing: '+name)
   bad=execute(helpers.replace(old,new),name)
   if not bad.returncode or failure not in bad.stderr:raise RuntimeError('Negative control escaped: '+name+' '+bad.stdout+bad.stderr)
 changed=[p for p,h in before.items() if hashlib.sha256((ROOT/p).read_bytes()).hexdigest()!=h]
 if changed:raise RuntimeError('Inputs changed: '+str(changed))
 match=re.search(r'(\d+) actual Inferno monster presentation assertions passed',result.stdout)
 return {'result':'PASS','assertions':int(match[1]),'source_wiring_checks':len(checks),'required_behavior_negative_controls':len(negatives),'scope':__doc__.strip(),'output':result.stdout,'inputs_changed_during_run':changed,'sha256':before}
if __name__=='__main__':
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('--cxx',default='g++');p.add_argument('--record',action='store_true');a=p.parse_args();r=run(a.cxx)
 if a.record:Path(__file__).with_name('inferno-monster-presentation-results.json').write_text(json.dumps(r,indent=2)+'\n')
 print(r['output'],end='');print('Eleven source wiring checks and two actual-method negative controls passed. Not an Unreal run.')
