#!/usr/bin/env python3
"""Execute actual champion Board methods using explicit mesh/material/texture substitutes.

Covers source atlases/pivots, async retries, cage residents, shared combat routing,
aura cleanup, shared Store glow budget/colours, projectile reconciliation and original food/Chamber/Juicer journeys. No Unreal engine, rendering, UHT/UBT
or network session is executed by this portable C++ harness.
"""
from __future__ import annotations
import argparse, hashlib, json, re, subprocess, tempfile
from pathlib import Path
from check_lab_presentation import member
import check_railgun_presentation as rail
ROOT=Path(__file__).resolve().parents[2]
RUNTIME=ROOT/'Plugins/BackyardMMO/Source/BackyardMMO'
BOARD=RUNTIME/'Private/BYMBoard.cpp';HEADER=RUNTIME/'Public/BYMBoard.h'
ART=ROOT/'Plugins/BackyardMMO/Content/Data/champions-art.json'
CATALOG=ROOT/'Plugins/BackyardMMO/Content/Data/catalog.json'
ADAPTERS=Path(__file__).resolve().parent/'Adapters'

def wiring(s):
 snap=member(s,'void ABYMBoard::ApplySnapshot(');tick=member(s,'void ABYMBoard::Tick(')
 battle=member(s,'void ABYMBoard::ApplyBattleMonsters(');events=member(s,'void ABYMBoard::ApplyCombatEvents(')
 return {
 'local champion original art loaded':'Data/champions-art.json' in s and 'ChampionEffects=Object(ChampionCatalog,TEXT("effects"))' in s,
 'displayed yard champion reconciled separately':'UpdateChampionResident(Yard);' in snap and 'ClearChampionResident();' in snap,
 'champion cage only local motion':'PresentChampionResident(DeltaSeconds);' in tick,
 'champions share battle route without ordinary catalog':'if(bChampion)PutChampionSprite(' in battle,
 'host aura removal applied':'ApplyChampionAura(Key,T);' in battle and 'PresentChampionAuras();' in tick,
 'champion projectiles precede event fallback':'ApplyChampionProjectiles(Battle);' in snap and snap.index('ApplyChampionProjectiles(Battle);')<snap.index('ApplyCombatEvents(Battle,ServerTime);'),
 'source Fomor event uses dedicated third frame':'Object(ChampionEffects,TEXT("fomorProjectile"))' in events and 'SeenChampionProjectiles.Contains(ProjectileId)' in events,
 'all battle transitions clear projectiles':'ClearChampionProjectiles();' in member(s,'void ABYMBoard::ClearCombatEffects('),
 'aura lifetime follows parent':'champion_aura_%d_%s' in member(s,'void ABYMBoard::ReleaseSprite('),
 'no phantom champion death pose':'if(Visual->bChampion){ReleaseSprite(Key);continue;}' in snap,
 'source frame clock does not reset':'Visual.bChampion?Visual.ChampionClockStartedAt:' in member(s,'void ABYMBoard::SetAnimation('),
 'flying champions skip ground deployment bounce':'SpawnAge<.6f&&!(V.bChampion&&V.HoverAmplitude>0.f)' in tick,
 'lifecycle event data uses original descriptors':'ChampionLifecycle=Object(ChampionCatalog,TEXT(\"lifecycle\"))' in s,
 'host events precede resident roster reconciliation':all(token in snap for token in ('UpdateChampionLifecycle(Root,Yard,Number(Root,TEXT(\"now\")));','UpdateResidents(Yard);','UpdateChampionResident(Yard);')) and snap.index('UpdateChampionLifecycle(')<snap.index('UpdateResidents(Yard);')<snap.index('UpdateChampionResident(Yard);'),
 'lifecycle overlay precedes pen and sprite advancement':all(token in tick for token in ('PresentChampionLifecycle();','PresentJuicers();','PresentChampionResident(DeltaSeconds);','for(auto& Pair:Sprites)')) and tick.index('PresentJuicers();')<tick.index('PresentChampionLifecycle();')<tick.index('PresentChampionResident(DeltaSeconds);')<tick.index('for(auto& Pair:Sprites)'),
 'yard changes clear lifecycle identities':'ClearChampionLifecycle();' in snap,
 'travelling champion suppresses duplicate pen':'IsChampionTravelling(Id)' in member(s,'void ABYMBoard::UpdateChampionResident('),
 'original normals and depth retained':'Mesh->SetRenderCustomDepth(true);' in member(s,'UStaticMeshComponent* ABYMBoard::MakePlane('),
 'Hyper Speed affects ordinary resident movement only in yard': 'CellsPerSecond=FMath::Clamp(static_cast<float>(ScreenSpeed/20./FMath::Max(.5,ScreenLength)),.1f,8.f)*((YardStoreCombatMask&4)?1.5f:1.f);' in tick,
 'displayed yard owns Store resident glow':'YardStoreCombatMask=static_cast<uint8>(FMath::Clamp(static_cast<int32>(Number(Yard,TEXT("storeCombatMask"))),0,7));' in snap,
 }

PRELUDE=rail.PRELUDE.replace('#include "BYMLabPresentation.h"','#include "BYMLabPresentation.h"\n#include "Math/RandomStream.h"')
PRELUDE=PRELUDE.replace('#include \"Math/RandomStream.h\"','#include \"Math/RandomStream.h\"\n#include \"BYMWorkerMovement.h\"\n#include \"BYMYardResidents.h\"')
PRELUDE=PRELUDE.replace('using FMath::FloorToInt;','using FMath::FloorToInt;using FMath::Sqrt;static float Sqrt(float v){return std::sqrt(v);}')
PRELUDE=PRELUDE.replace('struct UBYMSettings {','struct UBYMSettings {int32 MaxVisibleYardMonsters=50;float YardSnapshotIntervalSeconds=2.f;')
PRELUDE=PRELUDE.replace('FVector GetComponentLocation()const{return Position;}','FVector GetComponentLocation()const{return Position;}FVector GetRelativeLocation()const{return Position;}')
CLASS=rail.CLASS.replace('FString CurrentBattle=TEXT("battle");','FString CurrentYard=TEXT("yard");FString CurrentBattle=TEXT("battle");')
CLASS=CLASS.replace('FString CurrentYard=TEXT("yard");','uint8 YardStoreCombatMask=0;FString CurrentYard=TEXT("yard");')
CLASS=CLASS.replace('TMap<FString,int>Residents;','TMap<FString,FBYMResidentVisual>Residents;BYMYardResidents::FGrid ResidentGrid;FString ResidentLayout;FIntRect YardBounds{0,0,50,40};')
CLASS=CLASS.replace(' TMap<FString,FBYMSpriteVisual>Sprites;', ''' TMap<FString,FObject>ChampionArt,MonsterCatalog;FObject ChampionEffects,CombatEffects,ChampionLifecycle;FBYMChampionResidentVisual ChampionResident;
 TMap<FString,FBYMChampionJourneyVisual>ChampionJourneys;TMap<FString,FBYMChampionJuiceVisual>ChampionJuiceCycles;TMap<FString,FBYMJuicerActivityVisual>JuicerActivities;
 TSet<FString>SeenChampionLifecycle;TArray<FString>ChampionLifecycleOrder;
 double ChampionLifecycleServerTime=0,ChampionLifecycleSnapshotClock=0,ChampionLifecycleBaselineAt=0,ChampionLifecycleLastPresentedTime=0;bool bChampionLifecycleBaseline=false;
 TSet<FString>ChampionProjectileKeys,SeenChampionProjectiles;TArray<FString>ChampionProjectileOrder;TArray<FBYMCombatEffect>EffectPool;
 TMap<FString,FBYMSpriteVisual>Sprites;''')
CLASS=CLASS.replace(' void PutRailgunBuildingLayer(const FString&,const FObject&,const FVector&,const FLinearColor&);',' void PutRailgunBuildingLayer(const FString&,const FObject&,const FVector&,const FLinearColor&){}')
CLASS=CLASS.replace(' void ReleaseSprite(const FString&);', ''' void PutChampionSprite(const FString&,const FString&,int32,const FVector2D&,const FVector2D&,const FString&,bool,bool);
 void PutMonsterSprite(const FString&,const FString&,const FVector2D&,const FVector2D&,const FString&,bool,bool);
 void UpdateChampionResident(const FObject&);void PresentChampionResident(float);void ClearChampionResident();
 bool IsChampionTravelling(const FString&)const;bool ChampionJourneyBuildingMatches(const FObject&)const;
 bool PlanChampionJourney(const FVector2D&,const FVector2D&,double,TArray<BYMWorkerMovement::FRoutePoint>&)const;
 void UpdateChampionLifecycle(const FObject&,const FObject&,double);void PresentChampionLifecycle();void ClearChampionLifecycle();
 void SpawnChampionLifecycleGiblets(const FVector2D&,int32,float,float,float,uint32);void UpdateResidents(const FObject&);
 void ApplyChampionAura(const FString&,const FObject&);void PresentChampionAuras();void ApplyChampionProjectiles(const FObject&);void ClearChampionProjectiles();
 void ApplyBattleMonsters(const FObject&,const TCHAR*,const FString&,double,TSet<FString>&,bool);
 void ApplyLabMonsterPresentation(const FString&,const FObject&,double){}
 void ReleaseSprite(const FString&);''')
TESTS=r'''
FObject ReadFile(const char*p){std::ifstream in(p);std::stringstream b;b<<in.rdbuf();FObject o;FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(FString(b.str())),o);return o;}
void AddTexture(const FObject&a){if(a)TextureObjects.Add(String(a,TEXT("texture")),{static_cast<int>(Number(a,TEXT("textureWidth"),Number(a,TEXT("pixelWidth")))),static_cast<int>(Number(a,TEXT("textureHeight"),Number(a,TEXT("pixelHeight"))))});}
void Load(ABYMBoard&b,const FObject&art,const FObject&catalog){const TArray<TSharedPtr<FJsonValue>>*cs=nullptr;art->TryGetArrayField(TEXT("champions"),cs);for(const auto&v:*cs){auto a=v->AsObject();b.ChampionArt.Add(String(a,TEXT("id")),a);const TArray<TSharedPtr<FJsonValue>>*ls=nullptr;a->TryGetArrayField(TEXT("levels"),ls);for(const auto&l:*ls)AddTexture(Object(l->AsObject(),TEXT("sprite")));}b.ChampionEffects=Object(art,TEXT("effects"));b.ChampionLifecycle=Object(art,TEXT("lifecycle"));b.CombatEffects=Object(catalog,TEXT("effects"));b.CombatSounds=Object(catalog,TEXT("combatSounds"));AddTexture(Object(b.CombatEffects,TEXT("juicerGiblet")));AddTexture(Object(b.ChampionEffects,TEXT("fomorProjectile")));TextureObjects.Add(TEXT("monsters/zafreeti-shadow.png"),{48,32});catalog->TryGetArrayField(TEXT("buildings"),cs);for(const auto&v:*cs){auto d=v->AsObject();b.BuildingCatalog.Add(static_cast<int>(Number(d,TEXT("id"))),d);if(Number(d,TEXT("id"))==114){const TArray<TSharedPtr<FJsonValue>>*ls=nullptr;d->TryGetArrayField(TEXT("levels"),ls);auto a=Object((*ls)[0]->AsObject(),TEXT("championCageComposites"));AddTexture(Object(a,TEXT("open")));AddTexture(Object(a,TEXT("closed")));}}catalog->TryGetArrayField(TEXT("monsters"),cs);for(const auto&v:*cs){auto d=v->AsObject();b.MonsterCatalog.Add(String(d,TEXT("id")),d);AddTexture(Object(d,TEXT("sprite")));}}
FObject Champion(const FString&type=TEXT("G1"),int level=1){auto c=MakeShared<FJsonObject>();c->SetStringField(TEXT("id"),TEXT("unique-champion"));c->SetStringField(TEXT("championId"),TEXT("unique-champion"));c->SetStringField(TEXT("type"),type);c->SetNumberField(TEXT("level"),level);c->SetNumberField(TEXT("hp"),100);c->SetNumberField(TEXT("x"),14);c->SetNumberField(TEXT("y"),15);c->SetNumberField(TEXT("facingX"),1);c->SetNumberField(TEXT("facingY"),0);c->SetStringField(TEXT("state"),TEXT("moving"));return c;}
FObject Yard(const FObject&c){auto y=MakeShared<FJsonObject>();y->SetStringField(TEXT("id"),TEXT("yard"));if(c)y->SetObjectField(TEXT("champion"),c);return y;}
FObject Cage(){auto c=MakeShared<FJsonObject>();c->SetStringField(TEXT("id"),TEXT("cage"));c->SetNumberField(TEXT("type"),114);c->SetNumberField(TEXT("x"),10);c->SetNumberField(TEXT("y"),11);c->SetNumberField(TEXT("size"),8);c->SetNumberField(TEXT("level"),1);c->SetNumberField(TEXT("hp"),100);c->SetNumberField(TEXT("maxHp"),100);return c;}
FObject Battle(const FObject&m,const TCHAR*field=TEXT("troops")){auto b=MakeShared<FJsonObject>();b->SetStringField(TEXT("phase"),TEXT("active"));TArray<TSharedPtr<FJsonValue>>a;if(m)a.Add(MakeShared<FJsonValueObject>(m));b->SetArrayField(field,a);return b;}
FObject Copy(const FObject&o){auto c=MakeShared<FJsonObject>();if(o)c->Values=o->Values;return c;}
FObject JourneyBuilding(const FString&id,int type,double x,double y){auto b=Cage();b->SetStringField(TEXT("id"),id);b->SetStringField(TEXT("building"),id);b->SetNumberField(TEXT("type"),type);b->SetNumberField(TEXT("x"),x);b->SetNumberField(TEXT("y"),y);return b;}
void LifecycleHome(ABYMBoard&b,const FObject&art,const FObject&catalog){Load(b,art,catalog);b.bHasBattle=false;b.Buildings.Add(TEXT("cage"),JourneyBuilding(TEXT("cage"),114,10,10));b.Buildings.Add(TEXT("chamber"),JourneyBuilding(TEXT("chamber"),119,23,10));b.Buildings.Add(TEXT("juicer"),JourneyBuilding(TEXT("juicer"),9,23,23));b.Buildings.Add(TEXT("housing"),JourneyBuilding(TEXT("housing"),15,10,23));const TArray<TSharedPtr<FJsonValue>>*levels=nullptr;b.BuildingCatalog.FindRef(9)->TryGetArrayField(TEXT("levels"),levels);auto l=(*levels)[0]->AsObject();AddTexture(Object(l,TEXT("animation")));AddTexture(Object(l,TEXT("composite")));b.PutBuildingSprite(TEXT("b_juicer"),b.Buildings.FindRef(TEXT("juicer")),FLinearColor::White);}
FObject LifecycleYard(bool active,int residents=3,const FString&type=TEXT("G1"),int level=1){auto y=Yard(active?Champion(type,level):nullptr);y->SetStringField(TEXT("residentYardId"),TEXT("yard"));TArray<TSharedPtr<FJsonValue>>roster;for(int i=0;i<residents;++i){auto r=MakeShared<FJsonObject>();r->SetStringField(TEXT("id"),FString::Printf(TEXT("C1:%d"),i));r->SetStringField(TEXT("type"),TEXT("C1"));roster.Add(MakeShared<FJsonValueObject>(r));}y->SetArrayField(TEXT("residentRoster"),roster);return y;}
FObject LifecycleEvent(ABYMBoard&b,const FString&kind,const FString&id,double at,const FString&type=TEXT("G1"),int level=1,int food=2){auto e=MakeShared<FJsonObject>();e->SetStringField(TEXT("id"),id);e->SetStringField(TEXT("kind"),kind);e->SetNumberField(TEXT("at"),at);e->SetStringField(TEXT("champion"),TEXT("unique-champion"));e->SetStringField(TEXT("type"),type);e->SetNumberField(TEXT("level"),level);e->SetNumberField(TEXT("bonus"),0);e->SetBoolField(TEXT("flying"),type==TEXT("G3")&&level>=3);e->SetNumberField(TEXT("sourceSpeedPixelsPerSecond"),40.5);e->SetObjectField(TEXT("source"),Copy(b.Buildings.FindRef(kind==TEXT("thaw")?TEXT("chamber"):TEXT("cage"))));e->SetObjectField(TEXT("target"),Copy(b.Buildings.FindRef(kind==TEXT("freeze")?TEXT("chamber"):(kind==TEXT("release")?TEXT("juicer"):TEXT("cage")))));TArray<TSharedPtr<FJsonValue>>houses;houses.Add(MakeShared<FJsonValueObject>(Copy(b.Buildings.FindRef(TEXT("housing")))));e->SetArrayField(TEXT("housing"),houses);TArray<TSharedPtr<FJsonValue>>foods;if(kind==TEXT("feed")){auto f=MakeShared<FJsonObject>();f->SetStringField(TEXT("type"),TEXT("C1"));f->SetNumberField(TEXT("count"),food);f->SetNumberField(TEXT("level"),1);f->SetNumberField(TEXT("speed"),36);f->SetNumberField(TEXT("goo"),100);f->SetBoolField(TEXT("flying"),false);foods.Add(MakeShared<FJsonValueObject>(f));}e->SetArrayField(TEXT("food"),foods);return e;}
FObject LifecycleRoot(std::initializer_list<FObject>events,const FString&self=TEXT("yard")){auto r=MakeShared<FJsonObject>(),c=MakeShared<FJsonObject>();r->SetStringField(TEXT("selfId"),self);TArray<TSharedPtr<FJsonValue>>items;for(const auto&e:events)if(e)items.Add(MakeShared<FJsonValueObject>(e));c->SetArrayField(TEXT("presentationEvents"),items);r->SetObjectField(TEXT("champions"),c);return r;}
void ApplyLifecycle(ABYMBoard&b,const FObject&r,const FObject&y,double at){b.LastYard=y;b.UpdateChampionLifecycle(r,y,at);b.UpdateResidents(y);b.UpdateChampionResident(y);}
void StepLifecycle(ABYMBoard&b,double seconds){while(seconds>0.){const float dt=static_cast<float>(std::min(.05,seconds));b.AnimationClock+=dt;b.BunkerClock+=dt;b.PresentChampionLifecycle();b.PresentChampionResident(dt);seconds-=dt;}}
int KindCount(const ABYMBoard&b,const FString&kind){int n=0;for(const auto&p:b.ChampionJourneys)if(p.Value.Kind==kind)++n;return n;}
int TextureCount(const ABYMBoard&b,const FString&path){int n=0;for(const auto&p:b.Sprites)if(p.Value.TexturePath==path)++n;return n;}

int main(int argc,char**argv){int Assertions=0;
#define CHECK(c) do{++Assertions;if(!(c)){std::cerr<<"line "<<__LINE__<<": "<<#c<<'\n';return 1;}}while(false)
 CHECK(argc==3);auto art=ReadFile(argv[1]),catalog=ReadFile(argv[2]);CHECK(art&&catalog);ABYMBoard b;Load(b,art,catalog);CHECK(b.ChampionArt.Num()==5);
 // Every original level, source row and direction must stay within one cell.
 for(const auto&pair:b.ChampionArt){const TArray<TSharedPtr<FJsonValue>>*ls=nullptr;pair.Value->TryGetArrayField(TEXT("levels"),ls);for(int li=0;li<ls->Num();++li){const auto a=Object((*ls)[li]->AsObject(),TEXT("sprite"));for(const TCHAR*state:{TEXT("idle"),TEXT("walk"),TEXT("attack")}){b.AnimationClock=0;b.PutChampionSprite(TEXT("m_test"),pair.Key,li+1,FVector2D(14,15),FVector2D(1,0),state,false,false);auto&v=b.Sprites.FindChecked(TEXT("m_test"));CHECK(v.bAtlasReady&&v.bChampion&&v.Directions==16);CHECK(std::abs(v.Mesh->Size.X-Number(a,TEXT("frameWidth"))*5)<.001);CHECK(std::abs(v.Mesh->Size.Y-Number(a,TEXT("frameHeight"))*5)<.001);auto anchor=b.GridToLocal(FVector2D(14,15),0);CHECK(std::abs(v.BasePosition.X-anchor.X-(Number(a,TEXT("frameWidth"))*.5-Number(a,TEXT("pivotX")))*5)<.001);CHECK(std::abs(v.BasePosition.Y-anchor.Y-(Number(a,TEXT("frameHeight"))*.5-Number(a,TEXT("pivotY")))*5)<.001);for(int frame=0;frame<70;++frame){b.AnimationClock=frame/9.f;b.UpdateSpriteFrame(v,false);const auto uv=v.Material->Params.FindRef(TEXT("UVOffset"));const auto scale=v.Material->Params.FindRef(TEXT("UVScale"));CHECK(uv.R>=0&&uv.G>=0&&uv.R+scale.R<=1.000001&&uv.G+scale.G<=1.000001);CHECK(v.Facing>=0&&v.Facing<16);}for(int facing=0;facing<16;++facing){const double angle=(facing*22.5+45.+.2)*3.141592653589793/180.;const double sx=std::cos(angle),sy=std::sin(angle);v.LogicalFacing=FVector2D(sy+sx*.5,sy-sx*.5);b.UpdateSpriteFrame(v,false);CHECK(v.Facing==facing);const auto uv=v.Material->Params.FindRef(TEXT("UVOffset"));CHECK(uv.R>=0&&uv.R+v.Material->Params.FindRef(TEXT("UVScale")).R<=1.000001);}b.ReleaseSprite(TEXT("m_test"));}}}
 // Source continuous clock survives a state switch and unchanged snapshots.
 b.AnimationClock=0;b.PutChampionSprite(TEXT("m_clock"),TEXT("G1"),1,FVector2D(1,1),FVector2D(1,0),TEXT("walk"),false,false);b.AnimationClock=.5;b.PutChampionSprite(TEXT("m_clock"),TEXT("G1"),1,FVector2D(1,1),FVector2D(1,0),TEXT("attack"),false,false);auto&clock=b.Sprites.FindChecked(TEXT("m_clock"));CHECK(clock.AnimationStartedAt==0&&clock.AnimationFrames[4]==12);const auto expected=BYMSpriteAtlas::FrameOffset(clock.AtlasLayout,clock.Facing,12);CHECK(std::abs(clock.Material->Params.FindRef(TEXT("UVOffset")).G-expected.Y)<1e-12);
 // Original fly body uses per-level pivots; ground shadow never rises with it.
 b.PutChampionSprite(TEXT("m_fly"),TEXT("G3"),6,FVector2D(4,8),FVector2D(1,1),TEXT("attack"),false,false);auto&fly=b.Sprites.FindChecked(TEXT("m_fly"));CHECK(fly.HoverBaseOffset==-46&&fly.HoverAmplitude==10);CHECK(std::abs(fly.HoverAngularSpeed-1.44f)<.00001);CHECK(b.Sprites.FindChecked(TEXT("s_m_fly")).TexturePath==TEXT("monsters/zafreeti-shadow.png"));b.PutChampionSprite(TEXT("m_fly"),TEXT("G3"),6,FVector2D(4,8),FVector2D(1,1),TEXT("idle"),false,true);CHECK(fly.HoverAmplitude==0&&fly.HoverBaseOffset==0);b.ReleaseSprite(TEXT("m_fly"));CHECK(!b.Sprites.Contains(TEXT("s_m_fly")));
 b.PutChampionSprite(TEXT("m_larva"),TEXT("G3"),2,FVector2D(4,8),FVector2D(1,1),TEXT("walk"),false,false);CHECK(b.Sprites.FindChecked(TEXT("m_larva")).HoverAmplitude==0&&!b.Sprites.Contains(TEXT("s_m_larva")));b.ReleaseSprite(TEXT("m_larva"));
 // Async resource placeholders must never commit an atlas or show full sheets.
 ABYMBoard retry;Load(retry,art,catalog);TexturesReady=false;retry.PutChampionSprite(TEXT("m_retry"),TEXT("G1"),1,FVector2D(1,1),FVector2D(1,0),TEXT("walk"),false,false);CHECK(!retry.Sprites.FindChecked(TEXT("m_retry")).bAtlasReady&&!retry.Sprites.FindChecked(TEXT("m_retry")).Mesh->Visible);TexturesReady=true;retry.UpdateSpriteFrame(retry.Sprites.FindChecked(TEXT("m_retry")),false);CHECK(retry.Sprites.FindChecked(TEXT("m_retry")).bAtlasReady);CHECK(retry.Sprites.FindChecked(TEXT("m_retry")).Columns==16);
 // Evolution while next sheet is compiling must hide the stale previous layout.
 TexturesReady=false;retry.PutChampionSprite(TEXT("m_retry"),TEXT("G1"),6,FVector2D(1,1),FVector2D(1,0),TEXT("walk"),false,false);CHECK(!retry.Sprites.FindChecked(TEXT("m_retry")).bAtlasReady&&!retry.Sprites.FindChecked(TEXT("m_retry")).Mesh->Visible);TexturesReady=true;retry.UpdateSpriteFrame(retry.Sprites.FindChecked(TEXT("m_retry")),false);CHECK(retry.Sprites.FindChecked(TEXT("m_retry")).Rows==16);
 ABYMBoard missing;Load(missing,art,catalog);TexturesMissing=true;missing.PutChampionSprite(TEXT("m_missing"),TEXT("G2"),1,FVector2D(1,1),FVector2D(1,0),TEXT("walk"),false,false);CHECK(!missing.Sprites.FindChecked(TEXT("m_missing")).Mesh->Visible);TexturesMissing=false;missing.PutChampionSprite(TEXT("m_missing"),TEXT("G2"),1,FVector2D(1,1),FVector2D(1,0),TEXT("walk"),false,false);CHECK(missing.Sprites.FindChecked(TEXT("m_missing")).Material->BoundTexture==TextureObjects.Find(TEXT("monsters/dragon_1.png")));CHECK(missing.Sprites.FindChecked(TEXT("m_missing")).bAtlasReady);
 // Same ordinary sprite setup still uses its own source layout, never champion rows.
 b.PutMonsterSprite(TEXT("m_pokey"),TEXT("C1"),FVector2D(1,1),FVector2D(1,0),TEXT("walk"),false,false);auto&pokey=b.Sprites.FindChecked(TEXT("m_pokey"));CHECK(!pokey.bChampion&&pokey.Columns==30&&pokey.Rows==1&&pokey.Mesh->Size.X==120);
 // Host aura attaches exact frame copies and disappears on power loss/death/release.
 auto recipient=Champion();recipient->SetStringField(TEXT("championAuraSource"),TEXT("fomor"));recipient->SetNumberField(TEXT("championAuraSpeed"),1.1);b.ApplyChampionAura(TEXT("m_pokey"),recipient);b.PresentChampionAuras();for(int i=0;i<8;++i){auto key=FString::Printf(TEXT("champion_aura_%d_m_pokey"),i);CHECK(b.Sprites.Contains(key));const auto&g=b.Sprites.FindChecked(key);CHECK(g.TexturePath==b.Sprites.FindChecked(TEXT("m_pokey")).TexturePath&&g.bAtlasReady);CHECK(g.Material->Params.FindRef(TEXT("UVOffset")).R==b.Sprites.FindChecked(TEXT("m_pokey")).Material->Params.FindRef(TEXT("UVOffset")).R);}
 recipient->SetStringField(TEXT("championAuraSource"),TEXT(""));recipient->SetNumberField(TEXT("championAuraSpeed"),1);b.ApplyChampionAura(TEXT("m_pokey"),recipient);b.PresentChampionAuras();CHECK(!b.Sprites.Contains(TEXT("champion_aura_0_m_pokey")));recipient->SetStringField(TEXT("championAuraSource"),TEXT("fomor"));recipient->SetNumberField(TEXT("championAuraSpeed"),1.1);b.ApplyChampionAura(TEXT("m_pokey"),recipient);b.PresentChampionAuras();b.ReleaseSprite(TEXT("m_pokey"));CHECK(!b.Sprites.Contains(TEXT("champion_aura_0_m_pokey")));
 // Glow cost is fixed even for a large invasion; stable IDs reuse the same meshes.
 ABYMBoard crowded;Load(crowded,art,catalog);for(int i=0;i<200;++i){auto actor=FString::Printf(TEXT("m_army_%03d"),i);crowded.PutMonsterSprite(actor,TEXT("C1"),FVector2D(1,1),FVector2D(1,0),TEXT("walk"),false,false);crowded.ApplyChampionAura(actor,recipient);}crowded.PresentChampionAuras();CHECK(crowded.Sprites.Num()==264);CHECK(crowded.Sprites.Contains(TEXT("champion_aura_0_m_army_000"))&&!crowded.Sprites.Contains(TEXT("champion_aura_0_m_army_008")));const auto* retained=crowded.Sprites.FindChecked(TEXT("champion_aura_0_m_army_000")).Mesh.Get();const int created=crowded.AllMeshes.Num();crowded.PresentChampionAuras();CHECK(crowded.AllMeshes.Num()==created&&crowded.Sprites.FindChecked(TEXT("champion_aura_0_m_army_000")).Mesh.Get()==retained);recipient->SetStringField(TEXT("championAuraSource"),TEXT(""));for(int i=0;i<200;++i)crowded.ApplyChampionAura(FString::Printf(TEXT("m_army_%03d"),i),recipient);crowded.PresentChampionAuras();CHECK(crowded.Sprites.Num()==200);
 // All seven active combinations use exact original OR colours and the actor's sampled frame.
 ABYMBoard storeGlow;Load(storeGlow,art,catalog);storeGlow.bHasBattle=true;
 for(int mask=1;mask<=7;++mask){auto unit=Champion(TEXT("C1"));unit->Values.Remove(TEXT("championId"));auto packet=Battle(unit);packet->SetNumberField(TEXT("attackerStoreCombatMask"),mask);TSet<FString>glowSeen;storeGlow.ApplyBattleMonsters(packet,TEXT("troops"),TEXT("m_"),10,glowSeen,false);storeGlow.AnimationClock=.5f;storeGlow.UpdateSpriteFrame(storeGlow.Sprites.FindChecked(TEXT("m_unique-champion")),false);storeGlow.PresentChampionAuras();CHECK(storeGlow.Sprites.FindChecked(TEXT("m_unique-champion")).StoreCombatMask==mask);CHECK(storeGlow.Sprites.Contains(TEXT("champion_aura_0_m_unique-champion")));uint32 expectedColor=0;if(mask&1)expectedColor|=0xcccc00;if(mask&2)expectedColor|=0x0000ff;if(mask&4)expectedColor|=0xff0000;for(int sample=0;sample<8;++sample){const auto&edge=storeGlow.Sprites.FindChecked(FString::Printf(TEXT("champion_aura_%d_m_unique-champion"),sample));const auto tint=edge.Material->Params.FindRef(TEXT("SpriteTint"));CHECK(std::abs(tint.R-((expectedColor>>16)&255)/255.f)<.00001&&std::abs(tint.G-((expectedColor>>8)&255)/255.f)<.00001&&std::abs(tint.B-(expectedColor&255)/255.f)<.00001&&std::abs(tint.A-.15f)<.00001);const auto parentUV=storeGlow.Sprites.FindChecked(TEXT("m_unique-champion")).Material->Params.FindRef(TEXT("UVOffset"));const auto edgeUV=edge.Material->Params.FindRef(TEXT("UVOffset"));CHECK(edgeUV.R==parentUV.R&&edgeUV.G==parentUV.G);}}
 // Authoritative mask expiry/removal clears ordinary and champion edges; the defender never inherits the attacker mask.
 auto boostedChampion=Champion();auto boostedPacket=Battle(boostedChampion);boostedPacket->SetNumberField(TEXT("attackerStoreCombatMask"),4);boostedPacket->SetNumberField(TEXT("defenderStoreCombatMask"),2);TSet<FString>boostedSeen;storeGlow.ApplyBattleMonsters(boostedPacket,TEXT("troops"),TEXT("m_"),10,boostedSeen,false);storeGlow.ApplyBattleMonsters(boostedPacket,TEXT("troops"),TEXT("d_"),10,boostedSeen,true);storeGlow.PresentChampionAuras();CHECK(storeGlow.Sprites.FindChecked(TEXT("m_unique-champion")).bChampion&&storeGlow.Sprites.FindChecked(TEXT("m_unique-champion")).StoreCombatMask==4);CHECK(storeGlow.Sprites.FindChecked(TEXT("d_unique-champion")).StoreCombatMask==2);boostedPacket->Values.Remove(TEXT("attackerStoreCombatMask"));boostedPacket->SetNumberField(TEXT("defenderStoreCombatMask"),0);storeGlow.ApplyBattleMonsters(boostedPacket,TEXT("troops"),TEXT("m_"),11,boostedSeen,false);storeGlow.ApplyBattleMonsters(boostedPacket,TEXT("troops"),TEXT("d_"),11,boostedSeen,true);storeGlow.PresentChampionAuras();CHECK(!storeGlow.Sprites.Contains(TEXT("champion_aura_0_m_unique-champion"))&&!storeGlow.Sprites.Contains(TEXT("champion_aura_0_d_unique-champion")));
 // Viewed-yard masks affect its ordinary/champion residents only outside a battle, then cleanly expire.
 ABYMBoard storeHome;Load(storeHome,art,catalog);storeHome.bHasBattle=false;storeHome.PutMonsterSprite(TEXT("r_local"),TEXT("C1"),FVector2D(1,1),FVector2D(1,0),TEXT("walk"),false,false);storeHome.PutChampionSprite(TEXT("champion_resident_local"),TEXT("G1"),1,FVector2D(2,2),FVector2D(1,0),TEXT("walk"),false,false);storeHome.YardStoreCombatMask=1;storeHome.PresentChampionAuras();CHECK(storeHome.Sprites.Contains(TEXT("champion_aura_0_r_local"))&&storeHome.Sprites.Contains(TEXT("champion_aura_0_champion_resident_local")));storeHome.bHasBattle=true;storeHome.PresentChampionAuras();CHECK(!storeHome.Sprites.Contains(TEXT("champion_aura_0_r_local"))&&!storeHome.Sprites.Contains(TEXT("champion_aura_0_champion_resident_local")));storeHome.bHasBattle=false;storeHome.PresentChampionAuras();storeHome.YardStoreCombatMask=0;storeHome.PresentChampionAuras();CHECK(storeHome.Sprites.Num()==2);
 // Store effects share the original fixed 64-quad pool; later Enrage recipients retain priority.
 ABYMBoard sharedGlow;Load(sharedGlow,art,catalog);for(int i=0;i<200;++i){const auto actor=FString::Printf(TEXT("m_shared_%03d"),i);sharedGlow.PutMonsterSprite(actor,TEXT("C1"),FVector2D(1,1),FVector2D(1,0),TEXT("walk"),false,false);sharedGlow.Sprites.FindChecked(actor).StoreCombatMask=7;}sharedGlow.Sprites.FindChecked(TEXT("m_shared_199")).bChampionAura=true;sharedGlow.PresentChampionAuras();CHECK(sharedGlow.Sprites.Num()==264);CHECK(sharedGlow.Sprites.Contains(TEXT("champion_aura_0_m_shared_199"))&&!sharedGlow.Sprites.Contains(TEXT("champion_aura_0_m_shared_007")));const int sharedAllocated=sharedGlow.AllMeshes.Num();sharedGlow.PresentChampionAuras();CHECK(sharedGlow.AllMeshes.Num()==sharedAllocated);for(int i=0;i<200;++i){auto&unit=sharedGlow.Sprites.FindChecked(FString::Printf(TEXT("m_shared_%03d"),i));unit.StoreCombatMask=0;unit.bChampionAura=false;}sharedGlow.PresentChampionAuras();CHECK(sharedGlow.Sprites.Num()==200);
 // Fifty ordinary residents neither consume nor prevent the one cage champion.
 ABYMBoard home;Load(home,art,catalog);home.bHasBattle=false;for(int i=0;i<50;++i)home.Residents.Add(FString::FromInt(i),FBYMResidentVisual());home.Buildings.Add(TEXT("cage"),Cage());auto yard=Yard(Champion());home.UpdateChampionResident(yard);CHECK(home.Residents.Num()==50&&!home.ChampionResident.Key.IsEmpty());const FString key=home.ChampionResident.Key;for(int tick=0;tick<1200;++tick){home.PresentChampionResident(.1f);CHECK(home.ChampionResident.Position.X>=12&&home.ChampionResident.Position.X<=14&&home.ChampionResident.Position.Y>=13&&home.ChampionResident.Position.Y<=15);}CHECK(home.Sprites.FindChecked(key).bAmbient);home.bHasBattle=true;home.UpdateChampionResident(yard);CHECK(home.ChampionResident.Key.IsEmpty()&&!home.Sprites.Contains(key));home.bHasBattle=false;home.UpdateChampionResident(yard);CHECK(!home.ChampionResident.Key.IsEmpty());home.UpdateChampionResident(Yard(nullptr));CHECK(home.ChampionResident.Key.IsEmpty());home.UpdateChampionResident(yard);yard->SetStringField(TEXT("id"),TEXT("rival"));home.UpdateChampionResident(yard);CHECK(home.ChampionResident.Key.IsEmpty());
 // Source Hyper Speed also changes pen wandering, then expires without rescaling combat interpolation.
 ABYMBoard ordinaryPen,fastPen;for(auto*pen:{&ordinaryPen,&fastPen}){Load(*pen,art,catalog);pen->bHasBattle=false;pen->Buildings.Add(TEXT("cage"),Cage());pen->UpdateChampionResident(Yard(Champion()));pen->ChampionResident.Position=FVector2D(12,12);pen->ChampionResident.Target=FVector2D(14,12);pen->ChampionResident.bMoving=true;pen->ChampionResident.SourceTicks=0;pen->ChampionResident.SourceAccumulator=0;}fastPen.YardStoreCombatMask=4;ordinaryPen.PresentChampionResident(.1f);fastPen.PresentChampionResident(.1f);const double normalTravel=ordinaryPen.ChampionResident.Position.X-12.,boostedTravel=fastPen.ChampionResident.Position.X-12.;CHECK(normalTravel>0&&std::abs(boostedTravel-normalTravel*1.5)<.000001);const double normalBefore=ordinaryPen.ChampionResident.Position.X,fastBefore=fastPen.ChampionResident.Position.X;fastPen.YardStoreCombatMask=0;ordinaryPen.PresentChampionResident(.1f);fastPen.PresentChampionResident(.1f);CHECK(std::abs((fastPen.ChampionResident.Position.X-fastBefore)-(ordinaryPen.ChampionResident.Position.X-normalBefore))<.000001);const auto stopped=fastPen.ChampionResident.Position;fastPen.YardStoreCombatMask=4;fastPen.bHasBattle=true;fastPen.PresentChampionResident(.1f);CHECK(fastPen.ChampionResident.Position.X==stopped.X&&fastPen.ChampionResident.Position.Y==stopped.Y);
 // Cage open/closed originals retain roof hit area and source pivots.
 home.LastYard=Yard(nullptr);home.PutBuildingSprite(TEXT("b_cage"),home.Buildings.FindRef(TEXT("cage")),FLinearColor::White);const auto closed=home.Sprites.FindChecked(TEXT("b_cage")).TexturePath;home.LastYard->SetBoolField(TEXT("championCageOpen"),true);home.PutBuildingSprite(TEXT("b_cage"),home.Buildings.FindRef(TEXT("cage")),FLinearColor::White);CHECK(home.Sprites.FindChecked(TEXT("b_cage")).TexturePath!=closed);CHECK(home.GetBuildingAtWorld(home.Sprites.FindChecked(TEXT("b_cage")).BasePosition)==TEXT("cage"));
 // Champion combat shares source actors but HP0 retreat never plays a fake death.
 ABYMBoard combat;Load(combat,art,catalog);TSet<FString>seen;auto champion=Champion(TEXT("G3"),4);combat.ApplyBattleMonsters(Battle(champion),TEXT("troops"),TEXT("m_"),10,seen,false);CHECK(combat.Sprites.FindChecked(TEXT("m_unique-champion")).bChampion);champion->SetNumberField(TEXT("hp"),0);champion->SetStringField(TEXT("state"),TEXT("retreating"));combat.ApplyBattleMonsters(Battle(champion),TEXT("troops"),TEXT("m_"),11,seen,false);CHECK(combat.Sprites.FindChecked(TEXT("m_unique-champion")).DeathStartedAt<0);CHECK(combat.Sprites.FindChecked(TEXT("m_unique-champion")).RequestedState==TEXT("walk"));champion->SetStringField(TEXT("state"),TEXT("retreated"));combat.ApplyBattleMonsters(Battle(champion),TEXT("troops"),TEXT("m_"),12,seen,false);CHECK(!combat.Sprites.Contains(TEXT("m_unique-champion"))&&!combat.Sprites.Contains(TEXT("s_m_unique-champion")));
 // Third-frame Fomor projectile records deduplicate and clean up at impact/exit.
 auto projectile=MakeShared<FJsonObject>();projectile->SetStringField(TEXT("id"),TEXT("shot"));projectile->SetStringField(TEXT("kind"),TEXT("fomor"));projectile->SetNumberField(TEXT("x"),3);projectile->SetNumberField(TEXT("y"),4);auto battle=Battle(projectile,TEXT("championProjectiles"));combat.ApplyChampionProjectiles(battle);CHECK(combat.ChampionProjectileKeys.Num()==1&&combat.SeenChampionProjectiles.Num()==1);CHECK(combat.Sprites.FindChecked(TEXT("champion_projectile_shot")).TexturePath==TEXT("source_client/shapes/2549.png"));CHECK(combat.Sprites.FindChecked(TEXT("champion_projectile_shot")).Mesh->Size.X==50);combat.ApplyChampionProjectiles(battle);CHECK(combat.ChampionProjectileKeys.Num()==1&&combat.ChampionProjectileOrder.Num()==1);combat.ApplyChampionProjectiles(Battle(nullptr,TEXT("championProjectiles")));CHECK(!combat.Sprites.Contains(TEXT("champion_projectile_shot")));combat.ApplyChampionProjectiles(battle);combat.ClearChampionProjectiles();CHECK(combat.ChampionProjectileKeys.IsEmpty()&&combat.SeenChampionProjectiles.IsEmpty()&&!combat.Sprites.Contains(TEXT("champion_projectile_shot")));
 // Private lifecycle history is quiet at bootstrap; old commands never replay.
 ABYMBoard lifecycle;LifecycleHome(lifecycle,art,catalog);auto initialFeed=LifecycleEvent(lifecycle,TEXT("feed"),TEXT("old-feed"),99);
 ApplyLifecycle(lifecycle,LifecycleRoot({initialFeed}),LifecycleYard(true,3),100);
 CHECK(lifecycle.bChampionLifecycleBaseline&&lifecycle.ChampionJourneys.IsEmpty()&&lifecycle.SeenChampionLifecycle.Contains(TEXT("old-feed")));
 CHECK(lifecycle.Residents.Num()==3&&TextureCount(lifecycle,TEXT("monsters/sprite.1.v1.png"))==3);
 TMap<FString,FVector2D>oldPositions;TMap<FString,UStaticMeshComponent*>oldMeshes;
 for(const auto&p:lifecycle.Residents){oldPositions.Add(p.Key,p.Value.Walker.Position);oldMeshes.Add(p.Key,lifecycle.Sprites.FindChecked(p.Key).Mesh.Get());}
 auto feeding=LifecycleEvent(lifecycle,TEXT("feed"),TEXT("new-feed"),101);
 ApplyLifecycle(lifecycle,LifecycleRoot({initialFeed,feeding}),LifecycleYard(true,1),101);
 CHECK(KindCount(lifecycle,TEXT("feed"))==2&&lifecycle.Residents.Num()==1);
 CHECK(TextureCount(lifecycle,TEXT("monsters/sprite.1.v1.png"))==3);
 int transferredMeshes=0;for(const auto&p:lifecycle.ChampionJourneys){CHECK(!p.Value.Route.IsEmpty()&&p.Value.TravelSeconds>0);bool fromResident=false;for(const auto&old:oldPositions)if((old.Value-p.Value.Route[0].Position).Size()<.00001)fromResident=true;CHECK(fromResident);for(const auto&old:oldMeshes)if(old.Value==lifecycle.Sprites.FindChecked(p.Key).Mesh.Get())++transferredMeshes;for(const auto&point:p.Value.Route)CHECK(!point.bHop);}
 CHECK(transferredMeshes==2);CHECK(lifecycle.Residents.Contains(TEXT("r_yard:C1:0")));
 const int foodMeshCount=lifecycle.AllMeshes.Num();auto firstJourney=lifecycle.ChampionJourneys.begin()->Value;StepLifecycle(lifecycle,.5);const auto foodPosition=lifecycle.Sprites.FindChecked(lifecycle.ChampionJourneys.begin()->Key).BasePosition;
 ApplyLifecycle(lifecycle,LifecycleRoot({initialFeed,feeding}),LifecycleYard(true,1),101);
 CHECK(lifecycle.Sprites.FindChecked(lifecycle.ChampionJourneys.begin()->Key).BasePosition.Equals(foodPosition,.00001));
 CHECK(lifecycle.AllMeshes.Num()==foodMeshCount&&KindCount(lifecycle,TEXT("feed"))==2);
 CHECK(lifecycle.ChampionJourneys.begin()->Value.StartedAt==firstJourney.StartedAt);
 StepLifecycle(lifecycle,60);CHECK(lifecycle.ChampionJourneys.IsEmpty()&&lifecycle.Residents.Num()==1);
 CHECK(TextureCount(lifecycle,TEXT("monsters/sprite.1.v1.png"))==1);
 CHECK(lifecycle.EffectPool.IsEmpty()); // GIBLETS.Create takes an int: Pokey goo100/400 truncates to zero.
 ApplyLifecycle(lifecycle,LifecycleRoot({feeding}),LifecycleYard(true,1),162);
 CHECK(lifecycle.ChampionJourneys.IsEmpty()&&TextureCount(lifecycle,TEXT("monsters/sprite.1.v1.png"))==1);
 // Missing sampled residents come from the captured original Housing offset box.
 ABYMBoard fromHousing;LifecycleHome(fromHousing,art,catalog);ApplyLifecycle(fromHousing,LifecycleRoot({}),LifecycleYard(true,0),100);
 auto housingFeed=LifecycleEvent(fromHousing,TEXT("feed"),TEXT("housing-feed"),101,TEXT("G1"),1,5);
 const TArray<TSharedPtr<FJsonValue>>*foodRows=nullptr;housingFeed->TryGetArrayField(TEXT("food"),foodRows);(*foodRows)[0]->AsObject()->SetNumberField(TEXT("goo"),800);ApplyLifecycle(fromHousing,LifecycleRoot({housingFeed}),LifecycleYard(true,0),101);CHECK(KindCount(fromHousing,TEXT("feed"))==5&&fromHousing.Residents.IsEmpty());
 for(const auto&p:fromHousing.ChampionJourneys){CHECK(String(p.Value.SourceBuilding,TEXT("building"))==TEXT("housing"));const auto d=p.Value.Route[0].Position-FVector2D(10,23);const double x=(d.X-d.Y)*20,y=(d.X+d.Y)*10;CHECK(x>=-60.00001&&x<=75.00001&&y>=64.99999&&y<=115.00001);}
 StepLifecycle(fromHousing,60);CHECK(fromHousing.ChampionJourneys.IsEmpty()&&!fromHousing.EffectPool.IsEmpty());
 // Freeze moves the actual champion mesh; no duplicate Cage resident can spawn.
 ABYMBoard freezing;LifecycleHome(freezing,art,catalog);ApplyLifecycle(freezing,LifecycleRoot({}),LifecycleYard(true,1),100);
 const auto penPosition=freezing.ChampionResident.Position;const auto*penMesh=freezing.Sprites.FindChecked(freezing.ChampionResident.Key).Mesh.Get();
 auto freeze=LifecycleEvent(freezing,TEXT("freeze"),TEXT("freeze"),101);ApplyLifecycle(freezing,LifecycleRoot({freeze}),LifecycleYard(false,1),101);
 CHECK(KindCount(freezing,TEXT("freeze"))==1&&freezing.ChampionResident.Key.IsEmpty());CHECK(TextureCount(freezing,TEXT("monsters/ape_1.png"))==1);
 CHECK(freezing.Sprites.FindChecked(TEXT("champion_journey_yard:freeze")).Mesh.Get()==penMesh);
 CHECK((freezing.ChampionJourneys.FindChecked(TEXT("champion_journey_yard:freeze")).Route[0].Position-penPosition).Size()<.00001);
 StepLifecycle(freezing,30);CHECK(freezing.ChampionJourneys.IsEmpty()&&TextureCount(freezing,TEXT("monsters/ape_1.png"))==0);
 ApplyLifecycle(freezing,LifecycleRoot({freeze}),LifecycleYard(false,1),132);CHECK(freezing.ChampionJourneys.IsEmpty());
 auto thaw=LifecycleEvent(freezing,TEXT("thaw"),TEXT("thaw"),133);ApplyLifecycle(freezing,LifecycleRoot({freeze,thaw}),LifecycleYard(true,1),133);
 CHECK(KindCount(freezing,TEXT("thaw"))==1&&freezing.ChampionResident.Key.IsEmpty());CHECK(TextureCount(freezing,TEXT("monsters/ape_1.png"))==1);
 const auto thawRoute=freezing.ChampionJourneys.FindChecked(TEXT("champion_journey_yard:thaw")).Route;
 CHECK((thawRoute[0].Position-FVector2D(27,14)).Size()<.00001);StepLifecycle(freezing,30);
 CHECK(freezing.ChampionJourneys.IsEmpty()&&!freezing.ChampionResident.Key.IsEmpty());CHECK(TextureCount(freezing,TEXT("monsters/ape_1.png"))==1);
 // Rapid freeze/thaw supersedes the former trip rather than cloning identity.
 ABYMBoard quick;LifecycleHome(quick,art,catalog);ApplyLifecycle(quick,LifecycleRoot({}),LifecycleYard(true,0),100);
 auto qf=LifecycleEvent(quick,TEXT("freeze"),TEXT("quick-freeze"),101),qt=LifecycleEvent(quick,TEXT("thaw"),TEXT("quick-thaw"),101.2);
 ApplyLifecycle(quick,LifecycleRoot({qf}),LifecycleYard(false,0),101);StepLifecycle(quick,.2);ApplyLifecycle(quick,LifecycleRoot({qf,qt}),LifecycleYard(true,0),101.2);
 CHECK(quick.ChampionJourneys.Num()==1&&KindCount(quick,TEXT("thaw"))==1);CHECK(!quick.Sprites.Contains(TEXT("champion_journey_yard:quick-freeze"))&&TextureCount(quick,TEXT("monsters/ape_1.png"))==1);

 // Equal-time commands in a single host frame preserve final chronological action.
 ABYMBoard coalesced;LifecycleHome(coalesced,art,catalog);ApplyLifecycle(coalesced,LifecycleRoot({}),LifecycleYard(true,0),100);
 auto cf=LifecycleEvent(coalesced,TEXT("freeze"),TEXT("coalesced-freeze"),101),ct=LifecycleEvent(coalesced,TEXT("thaw"),TEXT("coalesced-thaw"),101),cr=LifecycleEvent(coalesced,TEXT("release"),TEXT("coalesced-release"),101);
 ApplyLifecycle(coalesced,LifecycleRoot({cf,ct,cr}),LifecycleYard(false,0),101);CHECK(coalesced.ChampionJourneys.Num()==1&&KindCount(coalesced,TEXT("release"))==1);CHECK(coalesced.ChampionResident.Key.IsEmpty()&&TextureCount(coalesced,TEXT("monsters/ape_1.png"))==1);StepLifecycle(coalesced,60);CHECK(coalesced.ChampionJourneys.IsEmpty()&&TextureCount(coalesced,TEXT("monsters/ape_1.png"))==0);
 // A replacement of the same species owns a new identity while old one leaves.
 ABYMBoard replacement;LifecycleHome(replacement,art,catalog);ApplyLifecycle(replacement,LifecycleRoot({}),LifecycleYard(true,0),100);
 auto oldRelease=LifecycleEvent(replacement,TEXT("release"),TEXT("old-release"),101);auto newYard=LifecycleYard(true,0);Object(newYard,TEXT("champion"))->SetStringField(TEXT("id"),TEXT("replacement-champion"));Object(newYard,TEXT("champion"))->SetStringField(TEXT("championId"),TEXT("replacement-champion"));
 ApplyLifecycle(replacement,LifecycleRoot({oldRelease}),newYard,101);CHECK(replacement.ChampionJourneys.Num()==1&&replacement.ChampionResident.Key==TEXT("champion_resident_yard:replacement-champion"));CHECK(TextureCount(replacement,TEXT("monsters/ape_1.png"))==2);StepLifecycle(replacement,60);CHECK(replacement.ChampionJourneys.IsEmpty()&&replacement.ChampionResident.Key==TEXT("champion_resident_yard:replacement-champion")&&TextureCount(replacement,TEXT("monsters/ape_1.png"))==1);
 // A newer baseline rejects backwards clocks and events from before entry.
 const double quickClock=quick.ChampionLifecycleServerTime;const int quickMeshes=quick.AllMeshes.Num();quick.UpdateChampionLifecycle(LifecycleRoot({qf,qt}),LifecycleYard(true,0),100.5);CHECK(quick.ChampionLifecycleServerTime==quickClock&&quick.AllMeshes.Num()==quickMeshes);
 auto ancient=LifecycleEvent(quick,TEXT("release"),TEXT("ancient"),99);quick.UpdateChampionLifecycle(LifecycleRoot({ancient}),LifecycleYard(true,0),102);CHECK(KindCount(quick,TEXT("thaw"))==1&&KindCount(quick,TEXT("release"))==0);
 // Moving, destroying or removing either captured building cancels old paths.
 ABYMBoard moved;LifecycleHome(moved,art,catalog);ApplyLifecycle(moved,LifecycleRoot({}),LifecycleYard(true,0),100);auto mf=LifecycleEvent(moved,TEXT("freeze"),TEXT("moved"),101);ApplyLifecycle(moved,LifecycleRoot({mf}),LifecycleYard(false,0),101);CHECK(moved.ChampionJourneys.Num()==1);moved.Buildings.FindChecked(TEXT("chamber"))->SetNumberField(TEXT("x"),24);moved.PresentChampionLifecycle();CHECK(moved.ChampionJourneys.IsEmpty()&&!moved.Sprites.Contains(TEXT("champion_journey_yard:moved")));
 moved.Buildings.FindChecked(TEXT("chamber"))->SetNumberField(TEXT("x"),23);auto dead=LifecycleEvent(moved,TEXT("thaw"),TEXT("dead-target"),102);ApplyLifecycle(moved,LifecycleRoot({dead}),LifecycleYard(true,0),102);moved.Buildings.FindChecked(TEXT("cage"))->SetNumberField(TEXT("hp"),0);moved.PresentChampionLifecycle();CHECK(moved.ChampionJourneys.IsEmpty());
 // Release is original walking, takeoff/landing and one cosmetic Juicer cycle.
 ABYMBoard release;LifecycleHome(release,art,catalog);ApplyLifecycle(release,LifecycleRoot({}),LifecycleYard(true,0,TEXT("G3"),3),100);
 auto juice=LifecycleEvent(release,TEXT("release"),TEXT("release-flyer"),101,TEXT("G3"),3);UGameplayStatics::Played.Empty();ApplyLifecycle(release,LifecycleRoot({juice}),LifecycleYard(false,0),101);
 CHECK(release.ChampionJourneys.Num()==1&&release.ChampionResident.Key.IsEmpty());const FString releaseKey=TEXT("champion_journey_yard:release-flyer");const auto trip=release.ChampionJourneys.FindChecked(releaseKey);
 CHECK(trip.TakeoffSeconds==2.&&std::abs(trip.LandingSeconds-.9)<.00001);CHECK(release.Sprites.FindChecked(releaseKey).HoverScale==0);
 StepLifecycle(release,1);CHECK(std::abs(release.Sprites.FindChecked(releaseKey).HoverScale-(1-std::cos(PI/4)))<.001);
 StepLifecycle(release,1.1);CHECK(std::abs(release.Sprites.FindChecked(releaseKey).HoverScale-1)<.001);CHECK(release.Sprites.FindChecked(releaseKey).HoverAmplitude==10);CHECK(release.Sprites.FindChecked(TEXT("s_")+releaseKey).TexturePath==TEXT("monsters/zafreeti-shadow.png"));CHECK(release.Sprites.FindChecked(releaseKey).HoverBaseOffset==Number(release.Sprites.FindChecked(releaseKey).Atlas,TEXT("pivotY"))-144);
 StepLifecycle(release,trip.TravelSeconds-.1+.45);CHECK(release.ChampionJourneys.Num()==1);CHECK(release.Sprites.FindChecked(releaseKey).HoverScale>0&&release.Sprites.FindChecked(releaseKey).HoverScale<.4);
 StepLifecycle(release,.55);CHECK(release.ChampionJourneys.IsEmpty()&&release.ChampionJuiceCycles.Num()==1);CHECK(TextureCount(release,TEXT("monsters/fomor_3.png"))==0);
 StepLifecycle(release,3);CHECK(!release.EffectPool.IsEmpty());CHECK(UGameplayStatics::Played.IsEmpty());const int juiceSounds=UGameplayStatics::Played.Num();release.UpdateChampionLifecycle(LifecycleRoot({juice}),LifecycleYard(false,0),release.ChampionLifecycleServerTime+release.BunkerClock-release.ChampionLifecycleSnapshotClock);CHECK(UGameplayStatics::Played.Num()==juiceSounds);
 StepLifecycle(release,5);CHECK(release.ChampionJuiceCycles.Num()==1&&release.ChampionJuiceCycles.FindChecked(TEXT("juicer")).Clock.NextFrame==0);
 // The next release resumes the existing Juicer frame0 and emits its original cue once.
 const double nextAt=release.ChampionLifecycleLastPresentedTime+1;auto secondJuice=LifecycleEvent(release,TEXT("release"),TEXT("second-release"),nextAt);ApplyLifecycle(release,LifecycleRoot({juice,secondJuice}),LifecycleYard(false,0),nextAt);StepLifecycle(release,30);CHECK(UGameplayStatics::Played.Num()==1);CHECK(UGameplayStatics::Played[0]==TEXT("sounds/othersounds/sound_juice.wav"));

 // A later ordinary grind supersedes the completed champion's retained idle phase.
 const double ordinaryReleaseAt=release.ChampionLifecycleLastPresentedTime+1;
 auto ordinaryAfter=LifecycleEvent(release,TEXT("release"),TEXT("after-ordinary"),ordinaryReleaseAt);
 ApplyLifecycle(release,LifecycleRoot({ordinaryAfter}),LifecycleYard(false,0),ordinaryReleaseAt);
 const auto afterOrdinaryJourney=release.ChampionJourneys.FindChecked(TEXT("champion_journey_yard:after-ordinary"));
 const double ordinaryArrival=afterOrdinaryJourney.StartedAt+afterOrdinaryJourney.TakeoffSeconds+afterOrdinaryJourney.TravelSeconds+afterOrdinaryJourney.LandingSeconds;
 FBYMJuicerActivityVisual ordinaryActivity;BYMBuildingAnimation::QueueJuicer(ordinaryActivity.Clock,ordinaryArrival-.75,70);BYMBuildingAnimation::AdvanceJuicer(ordinaryActivity.Clock,ordinaryArrival);
 CHECK(ordinaryActivity.Clock.NextFrame==17&&ordinaryActivity.Clock.GibSequence==1);release.JuicerActivities.Add(TEXT("juicer"),ordinaryActivity);
 const double advanceToArrival=ordinaryArrival-release.ChampionLifecycleLastPresentedTime;
 release.BunkerClock+=advanceToArrival;release.AnimationClock+=static_cast<float>(advanceToArrival);release.PresentChampionLifecycle();
 CHECK(release.ChampionJourneys.IsEmpty()&&release.ChampionJuiceCycles.FindChecked(TEXT("juicer")).Clock.NextFrame==17);
 CHECK(release.ChampionJuiceCycles.FindChecked(TEXT("juicer")).Clock.PendingBlend==70&&UGameplayStatics::Played.Num()==1);
 // Missed completed arrivals do not replay old blend audio on delayed snapshots.
 ABYMBoard delayed;LifecycleHome(delayed,art,catalog);ApplyLifecycle(delayed,LifecycleRoot({}),LifecycleYard(true,0),100);auto late=LifecycleEvent(delayed,TEXT("release"),TEXT("late"),101);UGameplayStatics::Played.Empty();ApplyLifecycle(delayed,LifecycleRoot({late}),LifecycleYard(false,0),200);StepLifecycle(delayed,4);CHECK(UGameplayStatics::Played.IsEmpty()&&delayed.ChampionJuiceCycles.IsEmpty());
 // Food presentation is strictly bounded and cleanup never restores consumed units.
 ABYMBoard bounded;LifecycleHome(bounded,art,catalog);ApplyLifecycle(bounded,LifecycleRoot({}),LifecycleYard(true,0),100);auto huge=LifecycleEvent(bounded,TEXT("feed"),TEXT("large-food"),101,TEXT("G1"),1,10000);ApplyLifecycle(bounded,LifecycleRoot({huge}),LifecycleYard(true,0),101);CHECK(bounded.ChampionJourneys.Num()==64&&bounded.Residents.IsEmpty());bounded.ClearChampionLifecycle();CHECK(bounded.ChampionJourneys.IsEmpty()&&bounded.SeenChampionLifecycle.IsEmpty()&&!bounded.bChampionLifecycleBaseline);CHECK(TextureCount(bounded,TEXT("monsters/sprite.1.v1.png"))==0);

 // Food admission also respects the combined72 journey budget when old champions
 // are still departing:64 food alone must not raise12 existing trips to76.
 ABYMBoard mixedBudget;LifecycleHome(mixedBudget,art,catalog);ApplyLifecycle(mixedBudget,LifecycleRoot({}),LifecycleYard(true,0),100);
 for(int i=0;i<12;++i){const auto mixedId=FString::Printf(TEXT("departing-%d"),i);auto departure=LifecycleEvent(mixedBudget,TEXT("release"),mixedId,101+i*.001);departure->SetStringField(TEXT("champion"),mixedId);ApplyLifecycle(mixedBudget,LifecycleRoot({departure}),LifecycleYard(true,0),101+i*.001);CHECK(KindCount(mixedBudget,TEXT("release"))==i+1);}
 auto mixedFood=LifecycleEvent(mixedBudget,TEXT("feed"),TEXT("mixed-food"),101.02,TEXT("G1"),1,64);ApplyLifecycle(mixedBudget,LifecycleRoot({mixedFood}),LifecycleYard(true,0),101.02);
 CHECK(mixedBudget.ChampionJourneys.Num()==72&&KindCount(mixedBudget,TEXT("release"))==12&&KindCount(mixedBudget,TEXT("feed"))==60);
 mixedBudget.ClearChampionLifecycle();CHECK(mixedBudget.ChampionJourneys.IsEmpty()&&TextureCount(mixedBudget,TEXT("monsters/sprite.1.v1.png"))==0);
 // Private event input is ignored for remote yards and all battle transitions.
 quick.UpdateChampionLifecycle(LifecycleRoot({qt},TEXT("someone-else")),LifecycleYard(true,0),103);CHECK(quick.ChampionJourneys.IsEmpty()&&!quick.bChampionLifecycleBaseline);
 quick.UpdateChampionLifecycle(LifecycleRoot({qt}),LifecycleYard(true,0),104);CHECK(quick.ChampionJourneys.IsEmpty()&&quick.bChampionLifecycleBaseline);
 auto battleFreeze=LifecycleEvent(quick,TEXT("freeze"),TEXT("battle-freeze"),105);quick.bHasBattle=true;quick.UpdateChampionLifecycle(LifecycleRoot({battleFreeze}),LifecycleYard(false,0),105);CHECK(quick.ChampionJourneys.IsEmpty()&&!quick.bChampionLifecycleBaseline);quick.bHasBattle=false;
 // Current event identity limit bounds dedup memory through a long session.
 ABYMBoard history;LifecycleHome(history,art,catalog);ApplyLifecycle(history,LifecycleRoot({}),LifecycleYard(true,0),100);for(int i=0;i<300;++i){auto ignored=LifecycleEvent(history,TEXT("none"),FString::Printf(TEXT("id-%d"),i),101+i);history.UpdateChampionLifecycle(LifecycleRoot({ignored}),LifecycleYard(true,0),101+i);CHECK(history.SeenChampionLifecycle.Num()<=256&&history.ChampionLifecycleOrder.Num()<=256);}CHECK(history.SeenChampionLifecycle.Num()==256);

 std::cout<<Assertions<<" actual Champion Board assertions passed\n";return 0;
}
'''


def native_shared_ref_contract(cxx):
 # Unreal MakeShared returns TSharedRef. The broad portable adapters intentionally
 # use a pointer substitute; this strict isolated contract catches that gap.
 fixture=ROOT/'Plugins/BackyardMMO/Source/BackyardMMOEditor/Private/Tests/BYMChampionPresentationTests.cpp'
 source=fixture.read_text()
 declarations=re.findall(r'(?:const\s+)?auto\s+(\w+)\s*=\s*MakeShared<',source)
 invalid=[name for name in declarations if re.search(r'\b'+re.escape(name)+r'\.ToSharedRef\s*\(',source)]
 if invalid:raise RuntimeError('Unreal MakeShared/TSharedRef misuse in native fixture: '+str(invalid))
 declaration=re.search(r'auto Root=MakeShared<FJsonObject>\(\);',source)
 call=re.search(r'FJsonSerializer::Serialize\(Root[^;]+;',source)
 if not declaration or not call:raise RuntimeError('Native shared-reference contract source not found')
 prelude="""#include <string>
using FString=std::string;
struct FJsonObject{};
template<class T>struct TSharedRef{};
template<class T>TSharedRef<T> MakeShared(){return {};}
struct FWriter{};
template<class T=void>struct TJsonWriterFactory{static FWriter Create(FString*){return {};}};
struct FJsonSerializer{static void Serialize(const TSharedRef<FJsonObject>&,FWriter){}};
"""
 body=declaration[0]+'FString Text;'+call[0]
 with tempfile.TemporaryDirectory(prefix='bym-champion-native-ref-') as temp:
  path=Path(temp)/'reference.cpp'
  def compile_body(code):
   path.write_text(prelude+'int main(){'+code+'return 0;}')
   return subprocess.run([cxx,'-std=c++17','-Wall','-Wextra','-Werror','-fsyntax-only',str(path)],text=True,capture_output=True)
  good=compile_body(body)
  if good.returncode:raise RuntimeError('Native source TSharedRef contract: '+good.stderr)
  old=body.replace('Serialize(Root,','Serialize(Root.ToSharedRef(),',1)
  if old==body:raise RuntimeError('Native reference negative control did not apply')
  bad=compile_body(old)
  if not bad.returncode or 'ToSharedRef' not in bad.stderr:raise RuntimeError('MakeShared auto pointer-conversion regression escaped')
 return {'positive_compile_checks':1,'required_compile_failures':1,'scope':'Actual native fixture MakeShared declaration and serializer expression compiled with a reference-only substitute matching the Unreal MakeShared return category; not an engine build.'}

def run(cxx):
 reference_contract=native_shared_ref_contract(cxx)
 s=BOARD.read_text();checks=wiring(s)
 if not all(checks.values()):raise RuntimeError('Champion wiring '+str([k for k,v in checks.items() if not v]))
 neg=['UpdateChampionResident(Yard);','PresentChampionResident(DeltaSeconds);','ApplyChampionAura(Key,T);','PresentChampionAuras();','ApplyChampionProjectiles(Battle);','ClearChampionProjectiles();','&&!(V.bChampion&&V.HoverAmplitude>0.f)','UpdateChampionLifecycle(Root,Yard,Number(Root,TEXT(\"now\")));','PresentChampionLifecycle();','ClearChampionLifecycle();','IsChampionTravelling(Id)']
 neg.append('CellsPerSecond=FMath::Clamp(static_cast<float>(ScreenSpeed/20./FMath::Max(.5,ScreenLength)),.1f,8.f)*((YardStoreCombatMask&4)?1.5f:1.f);')
 neg.append('YardStoreCombatMask=static_cast<uint8>(FMath::Clamp(static_cast<int32>(Number(Yard,TEXT("storeCombatMask"))),0,7));')
 for token in neg:
  if all(wiring(s.replace(token,'')).values()):raise RuntimeError('Wiring negative escaped '+token)
 sigs=['    double Number(','    FString String(','    TSharedPtr<FJsonObject> Object(','    bool Boolean(','    int32 SpriteSortPriority(','FVector ABYMBoard::GridToLocal(','void ABYMBoard::PutSprite(','void ABYMBoard::SetAtlas(','bool ABYMBoard::TryConfigureAtlas(','void ABYMBoard::SetAnimation(','void ABYMBoard::UpdateSpriteFrame(','void ABYMBoard::PutChampionSprite(','void ABYMBoard::PutMonsterSprite(','void ABYMBoard::ClearChampionResident(','void ABYMBoard::UpdateChampionResident(','bool ABYMBoard::IsChampionTravelling(','bool ABYMBoard::ChampionJourneyBuildingMatches(','bool ABYMBoard::PlanChampionJourney(','void ABYMBoard::UpdateChampionLifecycle(','void ABYMBoard::PresentChampionLifecycle(','void ABYMBoard::ClearChampionLifecycle(','void ABYMBoard::SpawnChampionLifecycleGiblets(','void ABYMBoard::UpdateResidents(','void ABYMBoard::PlayCombatSound(','void ABYMBoard::PresentChampionResident(','void ABYMBoard::ApplyChampionAura(','void ABYMBoard::PresentChampionAuras(','void ABYMBoard::ApplyChampionProjectiles(','void ABYMBoard::ClearChampionProjectiles(','void ABYMBoard::ApplyBattleMonsters(','void ABYMBoard::ReleaseSprite(','void ABYMBoard::PutBuildingSprite(','FString ABYMBoard::GetBuildingAtWorld(']
 helpers='\n'.join(member(s,x) for x in sigs)
 declarations='\n'.join(member(HEADER.read_text(),'struct '+name)+';' for name in ('FBYMSpriteVisual','FBYMChampionResidentVisual','FBYMChampionJourneyVisual','FBYMChampionJuiceVisual','FBYMResidentVisual','FBYMJuicerActivityVisual','FBYMRailgunBeamVisual','FBYMCombatEffect'))
 paths={Path(__file__).resolve(),Path(rail.__file__),BOARD,HEADER,ART,CATALOG,ROOT/'Plugins/BackyardMMO/Source/BackyardMMOEditor/Private/Tests/BYMChampionPresentationTests.cpp'};paths.update(ADAPTERS.rglob('*.h'))
 for name in ('BYMSpriteAtlas','BYMBuildingAnimation','BYMLabPresentation','BYMWorkerMovement','BYMYardResidents'):
  paths.add(RUNTIME/'Public'/f'{name}.h')
  if (RUNTIME/'Private'/f'{name}.cpp').exists():paths.add(RUNTIME/'Private'/f'{name}.cpp')
 before={p.relative_to(ROOT).as_posix():hashlib.sha256(p.read_bytes()).hexdigest() for p in sorted(paths)}
 with tempfile.TemporaryDirectory(prefix='bym-champion-board-') as temp:
  d=Path(temp)
  def execute(name,body):
   source=d/(name+'.cpp');exe=d/name;source.write_text(PRELUDE+declarations+CLASS+body+TESTS)
   flags=['-std=c++17','-O1','-Wall','-Wextra','-Wshadow','-Werror','-Wno-unused-parameter','-Wno-misleading-indentation','-DWITH_EDITOR=1']
   r=subprocess.run([cxx,*flags,'-I'+str(ADAPTERS),'-I'+str(RUNTIME/'Public'),str(source),str(RUNTIME/'Private/BYMSpriteAtlas.cpp'),str(RUNTIME/'Private/BYMBuildingAnimation.cpp'),str(RUNTIME/'Private/BYMWorkerMovement.cpp'),str(RUNTIME/'Private/BYMYardResidents.cpp'),'-o',str(exe)],text=True,capture_output=True)
   if r.returncode:raise RuntimeError(name+' compilation failed: '+r.stdout+r.stderr)
   return subprocess.run([str(exe),str(ART),str(CATALOG)],text=True,capture_output=True)
  result=execute('champions',helpers)
  if result.returncode:raise RuntimeError(result.stdout+result.stderr)
  controls={
   'lifecycle_combined_budget_removed':('Index<Count&&ActiveFood<64&&ChampionJourneys.Num()<72','Index<Count&&ActiveFood<64', 'mixedBudget.ChampionJourneys.Num()==72'),
   'lifecycle_pen_suppression_removed':('||IsChampionTravelling(Id)','', 'KindCount(freezing,TEXT(\"thaw\"))==1&&freezing.ChampionResident.Key.IsEmpty()'),
   'lifecycle_dedup_removed':('if(EventId.IsEmpty()||SeenChampionLifecycle.Contains(EventId))continue;','if(EventId.IsEmpty())continue;','BasePosition.Equals(foodPosition,.00001)'),
   'lifecycle_owner_gate_removed':('||String(Root,TEXT(\"selfId\"))!=CurrentYard','', 'quick.ChampionJourneys.IsEmpty()&&!quick.bChampionLifecycleBaseline'),
   'stale_async_atlas':('if(!bTextureReady)','if(false&&!bTextureReady)','!retry.Sprites.FindChecked'),
   'lost_aura_cleanup':('Visual->bChampionAura=Number(Monster,TEXT("hp"))>0.','Visual->bChampionAura=Visual->bChampionAura?true:Number(Monster,TEXT("hp"))>0.','!b.Sprites.Contains(TEXT("champion_aura_0_m_pokey"))'),
   'resident_hyper_speed_ignored':('SourceStep*((YardStoreCombatMask&4)?1.5:1.);','SourceStep;', 'normalTravel>0&&std::abs(boostedTravel-normalTravel*1.5)<.000001'),
   'store_mask_ignored':(':(Parent?Parent->StoreCombatMask:0);',':0;', 'storeGlow.Sprites.Contains(TEXT("champion_aura_0_m_unique-champion"))'),
   'store_glow_expiry_ignored':('if(!bVisible){ReleaseSprite(AuraKey);continue;}','if(!bVisible){continue;}','!b.Sprites.Contains(TEXT("champion_aura_0_m_pokey"))'),
   'store_glow_color_wrong':('if(StoreMask&2)StoreColor|=0x0000ff;','if(StoreMask&2)StoreColor|=0x00ff00;', 'std::abs(tint.R-'),
   'enrage_priority_removed':('return FirstAura!=SecondAura?FirstAura:A<B;','return (FirstAura||SecondAura)?A<B:A<B;','sharedGlow.Sprites.Contains(TEXT("champion_aura_0_m_shared_199"))'),
   'lost_projectile_cleanup':('for(const FString& Key:ChampionProjectileKeys)ReleaseSprite(Key);','for(const FString& Key:ChampionProjectileKeys){(void)Key;}','!combat.Sprites.Contains(TEXT("champion_projectile_shot"))'),
  }
  for name,(old,new,assertion) in controls.items():
   if old not in helpers:raise RuntimeError('Negative target missing '+name)
   rejected=execute(name,helpers.replace(old,new,1))
   if not rejected.returncode or assertion not in rejected.stderr:raise RuntimeError('Negative failed to hit expected assertion '+name+': '+rejected.stdout+rejected.stderr)
 changed=[p for p,h in before.items() if hashlib.sha256((ROOT/p).read_bytes()).hexdigest()!=h]
 if changed:raise RuntimeError('Inputs changed during run '+str(changed))
 count=re.search(r'(\d+) actual Champion Board assertions passed',result.stdout)
 return {'result':'PASS','native_shared_reference_contract':reference_contract,'assertions':int(count[1]),'source_wiring_checks':len(checks),'required_wiring_negative_controls':len(neg),'required_behavior_negative_controls':len(controls),'scope':__doc__.strip(),'output':result.stdout,'inputs_changed_during_run':changed,'sha256':before}
if __name__=='__main__':
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('--cxx',default='g++');p.add_argument('--record',action='store_true');a=p.parse_args();r=run(a.cxx)
 if a.record:Path(__file__).with_name('champion-presentation-results.json').write_text(json.dumps(r,indent=2)+'\n')
 print(r['output'],end='');print(f"{r['source_wiring_checks']} source wiring checks, {r['required_wiring_negative_controls']} wiring negatives and {r['required_behavior_negative_controls']} behavior negatives passed. Not an Unreal engine run.")
