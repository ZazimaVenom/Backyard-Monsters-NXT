#!/usr/bin/env python3
"""Compile actual Railgun Board art, aiming, beam and lifecycle methods.

Uses production method bodies and sprite-UV helpers with explicit substitutes
for textures, meshes, transforms, materials, audio and actor services. This is
not Unreal rendering, audio playback, UHT/UBT or a packaged-game test.
"""
from __future__ import annotations
import argparse,hashlib,json,re,subprocess,tempfile
from pathlib import Path
from check_lab_presentation import member
ROOT=Path(__file__).resolve().parents[2]
RUNTIME=ROOT/'Plugins/BackyardMMO/Source/BackyardMMO'
ADAPTERS=Path(__file__).resolve().parent/'Adapters'
BOARD=RUNTIME/'Private/BYMBoard.cpp';HEADER=RUNTIME/'Public/BYMBoard.h'
CATALOG=ROOT/'Plugins/BackyardMMO/Content/Data/catalog.json'

def wiring(s):
 snap=member(s,'void ABYMBoard::ApplySnapshot(');tick=member(s,'void ABYMBoard::Tick(')
 building=member(s,'void ABYMBoard::PutBuildingSprite(');events=member(s,'void ABYMBoard::ApplyCombatEvents(')
 clean=member(s,'void ABYMBoard::ClearCombatEffects(');release=member(s,'void ABYMBoard::ReleaseSprite(')
 return {
  'live original turret layer uses both healthy and damaged source variants':'Type==118&&HP>0&&!bPreview' in building and 'PutRailgunBuildingLayer(Key,RailgunVariant,Anchor,Tint);' in building,
  'host aim is applied before event effects':'ApplyRailgunAims(Battle);' in snap and snap.index('ApplyRailgunAims(Battle);')<snap.index('ApplyCombatEvents(Battle,ServerTime);'),
  'railgun event uses dedicated piercing-beam presenter':'else if(Kind==TEXT("railgunFire"))\n            PresentRailgunShot(Event,Battle,Age,SoundsInBatch);' in events,
  'local lifetime advances before main sprite traversal':'PresentRailgunBeams();' in tick and tick.index('PresentRailgunBeams();')<tick.index('for(auto& Pair:Sprites)'),
  'battle and yard switches share beam cleanup':snap.count('ClearCombatEffects();')>=2 and 'ClearRailgunBeams();' in clean,
  'building release removes independently aimed turret':'ReleaseSprite(TEXT("railgun_turret_")+Key);' in release,
  'original directional column is selected without looping':'?FMath::Clamp(Visual.Facing,0,Visual.Columns*Visual.Rows-1)' in member(s,'void ABYMBoard::UpdateSpriteFrame('),
  'all created planes retain custom depth':'Mesh->SetRenderCustomDepth(true);' in member(s,'UStaticMeshComponent* ABYMBoard::MakePlane('),
 }
PRELUDE=r'''
#include "CoreMinimal.h"
#include "Dom/JsonObject.h"
#include "Math/IntRect.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonReader.h"
#include "BYMSpriteAtlas.h"
#include "BYMBuildingAnimation.h"
#include "BYMLabPresentation.h"
#include <fstream>
struct FBoardMath:FMath {template<class T,class A>static T Lerp(const T&A0,const T&B0,A Alpha){return A0+(B0-A0)*Alpha;}static int FloorToInt(float v){return static_cast<int>(std::floor(v));}using FMath::FloorToInt;static double RadiansToDegrees(double v){return v*180./3.14159265358979323846;}static double Atan2(double y,double x){return std::atan2(y,x);}static int RoundToInt(double v){return static_cast<int>(std::round(v));}};
#define FMath FBoardMath
struct FVector {double X=0,Y=0,Z=0;FVector()=default;FVector(double x,double y,double z):X(x),Y(y),Z(z){}FVector operator+(const FVector&r)const{return {X+r.X,Y+r.Y,Z+r.Z};}FVector operator-(const FVector&r)const{return {X-r.X,Y-r.Y,Z-r.Z};}FVector operator*(double a)const{return {X*a,Y*a,Z*a};}FVector&operator+=(const FVector&r){X+=r.X;Y+=r.Y;Z+=r.Z;return *this;}double Size2D()const{return std::sqrt(X*X+Y*Y);}bool Equals(const FVector&r,double e)const{return std::abs(X-r.X)<=e&&std::abs(Y-r.Y)<=e&&std::abs(Z-r.Z)<=e;}static const FVector ZeroVector;};const FVector FVector::ZeroVector={0,0,0};
struct FRotator {double Yaw=0;FRotator()=default;FRotator(double,double y,double):Yaw(y){}static const FRotator ZeroRotator;};const FRotator FRotator::ZeroRotator={};
struct FColor {int R,G,B,A;FColor(int r,int g,int b,int a):R(r),G(g),B(b),A(a){}};
struct FLinearColor {double R=1,G=1,B=1,A=1;FLinearColor()=default;FLinearColor(double r,double g,double b,double a):R(r),G(g),B(b),A(a){}static FLinearColor FromSRGBColor(const FColor&v){return {v.R/255.,v.G/255.,v.B/255.,v.A/255.};}static const FLinearColor White;};const FLinearColor FLinearColor::White={1,1,1,1};
struct FTransform {FVector Position;FVector2D Size{100,100};FVector InverseTransformPosition(const FVector&p)const{return {(p.X-Position.X)*100./Size.X,(p.Y-Position.Y)*100./Size.Y,p.Z-Position.Z};}};
struct UStaticMeshComponent {bool Visible=true;FVector Position;FVector2D Size;FRotator Rotation;bool Destroyed=false;int SortPriority=0;void SetRelativeLocation(const FVector&p){Position=p;}void SetRelativeScale3D(const FVector&s){Size=FVector2D(s.X*100,s.Y*100);}void SetTranslucentSortPriority(int p){SortPriority=p;}void SetVisibility(bool v){Visible=v;}bool IsVisible()const{return Visible;}void SetRelativeRotation(const FRotator&r){Rotation=r;}void DestroyComponent(){Destroyed=true;}FTransform GetComponentTransform()const{return {Position,Size};}FVector GetComponentLocation()const{return Position;}};
struct UTexture2D;
struct UMaterialInstanceDynamic {UTexture2D*BoundTexture=nullptr;void SetTextureParameterValue(const TCHAR*,UTexture2D*t){BoundTexture=t;}TMap<FString,FLinearColor>Params;void SetVectorParameterValue(const TCHAR*k,const FLinearColor&v){Params.Add(k,v);}};
bool TexturesReady=true,TexturesMissing=false;
struct UTexture2D {int W=1,H=1;int GetSizeX()const{return W;}int GetSizeY()const{return H;}bool IsDefaultTexture()const{return !TexturesReady;}};
struct USoundBase {FString Path;};
template<class T>using TWeakObjectPtr=TSharedPtr<T>;
template<class T>struct TNativePtr {T*V=nullptr;TNativePtr()=default;TNativePtr(T*p):V(p){}T*Get()const{return V;}bool operator!=(std::nullptr_t)const{return V!=nullptr;}bool operator==(std::nullptr_t)const{return V==nullptr;}};
template<class T>using TObjectPtr=TNativePtr<T>;
TMap<FString,UTexture2D>TextureObjects;TMap<FString,USoundBase>SoundObjects;
template<class T>T*LoadObject(void*,const TCHAR*p){if constexpr(std::is_same_v<T,UTexture2D>)return TexturesMissing?nullptr:TextureObjects.Find(p);else{auto&s=SoundObjects.FindOrAdd(p);s.Path=p;return &s;}}
struct UBYMSettings {bool bCombatSoundsEnabled=true;float CombatSoundVolume=.7f;};template<class T>T*GetMutableDefault(){static T v;return &v;}template<class T>const T*GetDefault(){return GetMutableDefault<T>();}
constexpr int NM_DedicatedServer=3;
struct UGameplayStatics {inline static TArray<FString>Played;inline static TArray<float>Volumes;template<class T>static void PlaySound2D(T*,USoundBase*s,float v){Played.Add(s->Path);Volumes.Add(v);}};
using FObject=TSharedPtr<FJsonObject>;
struct AActor {TArray<FString>Layers;};
'''
CLASS=r'''
struct ABYMBoard:AActor {
 bool bInfernoYard=false;
 FObject PresentationBuilding(int32 Type)const{return BuildingCatalog.FindRef(Type);}
 void PutInfernoTowerLayers(const FString&,const FObject&,const FVector&,const FLinearColor&){} // Separately checked Inferno layers.
 float CellUnits=100,SnapshotInterval=.2f,AnimationClock=0,SoundWindowStartedAt=-100;double BunkerClock=0;int32 ProjectionBaseCells=40,CombatSoundsInWindow=0,NetMode=0;bool bHasBattle=true;
 FString CurrentBattle=TEXT("battle");FObject LastYard,CombatSounds;TMap<FString,int>Residents;TMap<int32,FObject>BuildingCatalog;TMap<FString,FObject>Buildings,Mushrooms;
 TMap<FString,FBYMSpriteVisual>Sprites;TMap<FString,TNativePtr<UTexture2D>>TextureCache;TMap<FString,TNativePtr<USoundBase>>CombatSoundCache;TMap<FString,float>LastCombatSoundAt;
 TArray<UStaticMeshComponent*>VisualComponents;TArray<TSharedPtr<UStaticMeshComponent>>AllMeshes;
 TArray<FBYMRailgunBeamVisual>RailgunBeams;TSet<FString>SeenRailgunShots;TArray<FString>RailgunShotOrder;int SpriteWrites=0;TArray<FString>Errors;
 UStaticMeshComponent*MakePlane(const FString&Key){++SpriteWrites;auto&V=Sprites.FindOrAdd(Key);if(!V.Mesh){V.Mesh=MakeShared<UStaticMeshComponent>();V.Material=MakeShared<UMaterialInstanceDynamic>();VisualComponents.Add(V.Mesh.Get());AllMeshes.Add(V.Mesh);}return V.Mesh.Get();}
 void PutSprite(const FString&,const FString&,const FVector&,const FVector2D&,const FLinearColor&,bool bSmooth=false);
 void ReportPresentationError(const FString&e){Errors.Add(e);}static FString AssetObjectPath(const FString&p){return p;}int GetNetMode()const{return NetMode;}
 FVector GridToLocal(const FVector2D&,float)const;FVector2D WorldToGrid(const FVector&p)const{return {(p.Y+(p.X-ProjectionBaseCells*CellUnits*.5)*.5)/CellUnits,(p.Y-(p.X-ProjectionBaseCells*CellUnits*.5)*.5)/CellUnits};}
 FString GetBuildingAtCell(int32,int32)const{return FString();}FString GetBuildingAtWorld(const FVector&)const;
 void SetAtlas(const FString&,const FObject&);bool TryConfigureAtlas(FBYMSpriteVisual&,FObject);void SetAnimation(FBYMSpriteVisual&,const FString&);void UpdateSpriteFrame(FBYMSpriteVisual&,bool);
 void PutLabBuildingLayers(const FString&,const FObject&,const FVector&,bool,const FLinearColor&){} // Separately checked actual Lab methods.
 void PutBuildingSprite(const FString&,const FObject&,const FLinearColor&,bool bPreview=false);
 void PutRailgunBuildingLayer(const FString&,const FObject&,const FVector&,const FLinearColor&);
 void PutRailgunSprite(const FString&,const FObject&,const FVector&,const FVector2D&,const FLinearColor&,float);
 void ApplyRailgunAims(const FObject&);void PresentRailgunShot(const FObject&,const FObject&,float,int32&);bool DrawRailgunBeam(const FBYMRailgunBeamVisual&);void PresentRailgunBeams();void ReleaseRailgunBeam(int32);void ClearRailgunBeams();
 void ReleaseSprite(const FString&);void PlayCombatSound(const FString&,const FObject&,float,int32&);
};
'''
TESTS=r'''
FObject ReadFile(const char*p){std::ifstream in(p);std::stringstream b;b<<in.rdbuf();FObject o;FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(FString(b.str())),o);return o;}
void AddTexture(const FObject&a){TextureObjects.Add(String(a,TEXT("texture")),{static_cast<int>(Number(a,TEXT("textureWidth"),Number(a,TEXT("pixelWidth")))),static_cast<int>(Number(a,TEXT("textureHeight"),Number(a,TEXT("pixelHeight"))))});}
FObject MakeBuilding(FString id=TEXT("gun"),double hp=100,double maxhp=100,double level=1){auto b=MakeShared<FJsonObject>();b->SetStringField(TEXT("id"),id);b->SetNumberField(TEXT("type"),118);b->SetNumberField(TEXT("level"),level);b->SetNumberField(TEXT("x"),10);b->SetNumberField(TEXT("y"),12);b->SetNumberField(TEXT("size"),4);b->SetNumberField(TEXT("hp"),hp);b->SetNumberField(TEXT("maxHp"),maxhp);return b;}
FObject MakeBattle(const FString&phase=TEXT("active")){auto b=MakeShared<FJsonObject>();b->SetStringField(TEXT("phase"),phase);return b;}
FObject MakeShot(const FString&id=TEXT("battle:1"),const FString&actor=TEXT("gun")){auto e=MakeShared<FJsonObject>();e->SetStringField(TEXT("id"),id);e->SetStringField(TEXT("actor"),actor);e->SetNumberField(TEXT("buildingType"),118);e->SetNumberField(TEXT("muzzleX"),10.75);e->SetNumberField(TEXT("muzzleY"),12.75);e->SetNumberField(TEXT("beamEndX"),50.75);e->SetNumberField(TEXT("beamEndY"),-27.25);return e;}
void LoadCatalog(ABYMBoard&b,const FObject&c){const TArray<TSharedPtr<FJsonValue>>*bs=nullptr;c->TryGetArrayField(TEXT("buildings"),bs);for(const auto&v:*bs)if(Number(v->AsObject(),TEXT("id"))==118){auto d=v->AsObject();b.BuildingCatalog.Add(118,d);const TArray<TSharedPtr<FJsonValue>>*ls=nullptr;d->TryGetArrayField(TEXT("levels"),ls);for(const auto&l:*ls){const auto level=l->AsObject();for(const TCHAR*k:{TEXT("composite"),TEXT("damagedComposite"),TEXT("destroyedComposite")})AddTexture(Object(level,k));const auto layers=Object(level,TEXT("railgunLayers"));for(const TCHAR*k:{TEXT("normal"),TEXT("damaged")}){AddTexture(Object(Object(layers,k),TEXT("base")));AddTexture(Object(Object(layers,k),TEXT("turret")));}}const auto p=Object(d,TEXT("combatPresentation"));AddTexture(Object(p,TEXT("railgunOrb")));AddTexture(Object(p,TEXT("railgunTrail")));}b.CombatSounds=Object(c,TEXT("combatSounds"));b.Buildings.Add(TEXT("gun"),MakeBuilding());}
FObject Aim(const FString&id,double frame){auto d=MakeShared<FJsonObject>();d->SetStringField(TEXT("id"),id);d->SetNumberField(TEXT("railgunAimFrame"),frame);auto b=MakeBattle();TArray<TSharedPtr<FJsonValue>>a;a.Add(MakeShared<FJsonValueObject>(d));b->SetArrayField(TEXT("defenses"),a);return b;}
int main(int argc,char**argv){int Assertions=0;
#define CHECK(c) do{++Assertions;if(!(c)){std::cerr<<"line "<<__LINE__<<": "<<#c<<'\n';return 1;}}while(false)
 CHECK(argc==2);auto c=ReadFile(argv[1]);CHECK(c);ABYMBoard b;LoadCatalog(b,c);CHECK(b.BuildingCatalog.Num()==1);
 auto building=b.Buildings.FindRef(TEXT("gun"));b.PutBuildingSprite(TEXT("b_gun"),building,FLinearColor::White);
 CHECK(b.Sprites.Num()==2);CHECK(b.Sprites.FindChecked(TEXT("b_gun")).TexturePath==TEXT("derived/buildings/railgun/118_base.png"));
 auto&turret=b.Sprites.FindChecked(TEXT("railgun_turret_b_gun"));CHECK(turret.TexturePath==TEXT("buildings/railguntower/anim.3.loaded.png"));CHECK(turret.bAtlasReady&&turret.Columns==32&&turret.Frames==32);CHECK(turret.Mesh->Size.X==480&&turret.Mesh->Size.Y==280);
 const auto anchor=b.GridToLocal(FVector2D(10,12),0);CHECK(turret.BasePosition.X==anchor.X-5&&turret.BasePosition.Y==anchor.Y+95);CHECK(b.GetBuildingAtWorld(FVector(anchor.X,anchor.Y-40,turret.BasePosition.Z))==TEXT("gun"));
 for(int frame=0;frame<=30;++frame){b.ApplyRailgunAims(Aim(TEXT("gun"),frame));const auto&v=b.Sprites.FindChecked(TEXT("railgun_turret_b_gun"));CHECK(v.Facing==frame);const auto uv=v.Material->Params.FindRef(TEXT("UVOffset"));const auto expected=BYMSpriteAtlas::FrameOffset(v.AtlasLayout,frame,0);CHECK(std::abs(uv.R-expected.X)<1e-12&&std::abs(uv.G-expected.Y)<1e-12);b.AnimationClock+=1; b.UpdateSpriteFrame(b.Sprites.FindChecked(TEXT("railgun_turret_b_gun")),false);CHECK(v.Facing==frame&&v.Material->Params.FindRef(TEXT("UVOffset")).R==uv.R);}
 for(double frame:{-1.,31.,.5,std::numeric_limits<double>::infinity()}){b.ApplyRailgunAims(Aim(TEXT("gun"),frame));CHECK(turret.Facing==30);}
 b.ApplyRailgunAims(Aim(TEXT("other"),2));CHECK(turret.Facing==30);
 building->SetNumberField(TEXT("hp"),50);b.PutBuildingSprite(TEXT("b_gun"),building,FLinearColor::White);CHECK(b.Sprites.FindChecked(TEXT("b_gun")).TexturePath==TEXT("derived/buildings/railgun/118_base.png"));
 building->SetNumberField(TEXT("hp"),49);b.PutBuildingSprite(TEXT("b_gun"),building,FLinearColor::White);CHECK(b.Sprites.FindChecked(TEXT("b_gun")).TexturePath==TEXT("derived/buildings/railgun/118_base_damaged.png"));CHECK(turret.TexturePath==TEXT("buildings/railguntower/anim.3.damaged.png"));CHECK(std::abs(turret.Mesh->Size.X-485)<.00001&&turret.Facing==30);const auto damagedUV=turret.Material->Params.FindRef(TEXT("UVOffset"));CHECK(std::abs(damagedUV.R-(30.*97.+.5)/3104.)<1e-12);
 for(int level=1;level<=8;++level){building->SetNumberField(TEXT("level"),level);b.PutBuildingSprite(TEXT("b_gun"),building,FLinearColor::White);CHECK(b.Sprites.Num()==2&&turret.Facing==30);}
 building->SetNumberField(TEXT("hp"),0);b.PutBuildingSprite(TEXT("b_gun"),building,FLinearColor::White);CHECK(!b.Sprites.Contains(TEXT("railgun_turret_b_gun")));CHECK(b.Sprites.FindChecked(TEXT("b_gun")).TexturePath==TEXT("derived/buildings/composites/118_L8_destroyed.png"));
 building->SetNumberField(TEXT("hp"),100);b.PutBuildingSprite(TEXT("b_gun"),building,FLinearColor::White,true);CHECK(!b.Sprites.Contains(TEXT("railgun_turret_b_gun")));CHECK(b.Sprites.FindChecked(TEXT("b_gun")).TexturePath==TEXT("derived/buildings/composites/118_L8_normal.png"));
 b.PutBuildingSprite(TEXT("b_gun"),building,FLinearColor::White);b.ReleaseSprite(TEXT("b_gun"));CHECK(b.Sprites.IsEmpty());
 // Completed battle snapshots retain the host turret pose but never beams.
 auto completedAim=Aim(TEXT("gun"),17);completedAim->SetStringField(TEXT("phase"),TEXT("completed"));b.PutBuildingSprite(TEXT("b_gun"),building,FLinearColor::White);b.ApplyRailgunAims(completedAim);CHECK(b.Sprites.FindChecked(TEXT("railgun_turret_b_gun")).Facing==17);b.ReleaseSprite(TEXT("b_gun"));
 // Original beam spans1600ISOpx and uses50 original dots at32px intervals.
 ABYMBoard beam;LoadCatalog(beam,c);int sounds=0;UGameplayStatics::Played.Empty();UGameplayStatics::Volumes.Empty();beam.PresentRailgunShot(MakeShot(),MakeBattle(),.1f,sounds);CHECK(beam.RailgunBeams.Num()==1&&beam.Sprites.Num()==54);CHECK(beam.SeenRailgunShots.Num()==1&&sounds==1);CHECK(UGameplayStatics::Played[0]==TEXT("sounds/attacksounds/sound_railgun1.wav"));CHECK(std::abs(UGameplayStatics::Volumes[0]-.56f)<.00001);
 const auto muzzle=beam.GridToLocal(FVector2D(10.75,12.75),20);for(int p=4;p<54;++p){const auto&v=beam.Sprites.FindChecked(FString::Printf(TEXT("railgun_fx_battle:1_%d"),p));CHECK(v.TexturePath==TEXT("source_client/shapes/1563.png"));CHECK(v.Mesh->Size.X==50&&v.Mesh->Size.Y==50);CHECK(std::abs(v.BasePosition.X-(muzzle.X+(p-3)*160.+2.5))<.001);CHECK(std::abs(v.BasePosition.Y-(muzzle.Y+2.5))<.001);CHECK(v.bAtlasReady);CHECK(v.BasePosition.Z>beam.Sprites.FindChecked(TEXT("railgun_fx_battle:1_3")).BasePosition.Z);}
 for(int p=0;p<4;++p){const auto&v=beam.Sprites.FindChecked(FString::Printf(TEXT("railgun_fx_battle:1_%d"),p));CHECK(v.TexturePath==TEXT("derived/effects/source_line.png"));CHECK(v.Mesh->Size.X==8000);CHECK(v.Mesh->Size.Y==(p==3?5:(7-p*2)*5));CHECK(v.Mesh->Rotation.Yaw==0);}
 const int writes=beam.SpriteWrites;beam.PresentRailgunShot(MakeShot(),MakeBattle(),0,sounds);CHECK(beam.Sprites.Num()==54&&beam.SpriteWrites==writes&&sounds==1);
 for(int frame=0;frame<=15;++frame){beam.AnimationClock=frame/40.f;beam.PresentRailgunBeams();CHECK(beam.RailgunBeams.Num()==1);const double alpha=frame<=10?1.:std::max(0.,1.-(frame-10)*.2);const auto&core=beam.Sprites.FindChecked(TEXT("railgun_fx_battle:1_3"));CHECK(std::abs(core.Material->Params.FindRef(TEXT("SpriteTint")).A-alpha)<.00001);CHECK(core.Mesh->Visible==(frame<15));CHECK(beam.SpriteWrites==writes);}
 beam.AnimationClock=.4f;beam.PresentRailgunBeams();CHECK(beam.Sprites.IsEmpty()&&beam.RailgunBeams.IsEmpty());beam.PresentRailgunShot(MakeShot(),MakeBattle(),0,sounds);CHECK(beam.Sprites.IsEmpty()&&sounds==1);
 // New event for samegun replaces, never duplicates, and owner destruction clears.
 beam.AnimationClock=1;beam.PresentRailgunShot(MakeShot(TEXT("battle:2")),MakeBattle(),0,sounds);CHECK(beam.Sprites.Num()==54);beam.PresentRailgunShot(MakeShot(TEXT("battle:3")),MakeBattle(),0,sounds);CHECK(beam.Sprites.Num()==54&&beam.RailgunBeams.Num()==1);CHECK(!beam.Sprites.Contains(TEXT("railgun_fx_battle:2_0")));beam.Buildings.FindChecked(TEXT("gun"))->SetNumberField(TEXT("hp"),0);beam.ApplyRailgunAims(MakeBattle());CHECK(beam.Sprites.IsEmpty());
 // Fresh event textures retry while age advances; audio does not replay.
 ABYMBoard retry;LoadCatalog(retry,c);TexturesMissing=true;TexturesReady=false;int retrySounds=0;UGameplayStatics::Played.Empty();retry.PresentRailgunShot(MakeShot(),MakeBattle(),0,retrySounds);CHECK(retry.RailgunBeams.Num()==1&&!retry.RailgunBeams[0].bSpritesReady);CHECK(retrySounds==1);for(const auto&p:retry.Sprites)CHECK(!p.Value.Mesh->Visible);TexturesMissing=false;TexturesReady=true;retry.AnimationClock=.275f;retry.PresentRailgunBeams();CHECK(retry.RailgunBeams[0].bSpritesReady&&retry.RailgunBeams[0].StartedAt==0);CHECK(retrySounds==1&&UGameplayStatics::Played.Num()==1);CHECK(std::abs(retry.Sprites.FindChecked(TEXT("railgun_fx_battle:1_3")).Material->Params.FindRef(TEXT("SpriteTint")).A-.8)<.00001);
 ABYMBoard async;LoadCatalog(async,c);TexturesReady=false;async.PutBuildingSprite(TEXT("b_gun"),async.Buildings.FindRef(TEXT("gun")),FLinearColor::White);async.ApplyRailgunAims(Aim(TEXT("gun"),22));CHECK(!async.Sprites.FindChecked(TEXT("railgun_turret_b_gun")).bAtlasReady);TexturesReady=true;async.UpdateSpriteFrame(async.Sprites.FindChecked(TEXT("railgun_turret_b_gun")),false);CHECK(async.Sprites.FindChecked(TEXT("railgun_turret_b_gun")).bAtlasReady&&async.Sprites.FindChecked(TEXT("railgun_turret_b_gun")).Facing==22);
 // A missing newbase must bind its actual loaded texture on the next snapshot.
 ABYMBoard baseRetry;LoadCatalog(baseRetry,c);TexturesMissing=true;baseRetry.PutBuildingSprite(TEXT("b_gun"),baseRetry.Buildings.FindRef(TEXT("gun")),FLinearColor::White);CHECK(baseRetry.Sprites.FindChecked(TEXT("b_gun")).Material->BoundTexture==nullptr);CHECK(!baseRetry.Sprites.FindChecked(TEXT("b_gun")).Mesh->Visible);TexturesMissing=false;baseRetry.PutBuildingSprite(TEXT("b_gun"),baseRetry.Buildings.FindRef(TEXT("gun")),FLinearColor::White);CHECK(baseRetry.Sprites.FindChecked(TEXT("b_gun")).Material->BoundTexture==TextureObjects.Find(TEXT("derived/buildings/railgun/118_base.png")));CHECK(baseRetry.Sprites.FindChecked(TEXT("b_gun")).Mesh->Visible);CHECK(baseRetry.Sprites.FindChecked(TEXT("railgun_turret_b_gun")).Material->BoundTexture==TextureObjects.Find(TEXT("buildings/railguntower/anim.3.loaded.png")));
 // Expired/completed/reloaded/malformed shots allocate nothing and stay silent.
 ABYMBoard bad;LoadCatalog(bad,c);int rejected=0;UGameplayStatics::Played.Empty();bad.PresentRailgunShot(MakeShot(),MakeBattle(),1,rejected);bad.PresentRailgunShot(MakeShot(),MakeBattle(TEXT("completed")),0,rejected);auto restored=MakeShot();restored->SetBoolField(TEXT("restored"),true);bad.PresentRailgunShot(restored,MakeBattle(),0,rejected);
 for(const TCHAR*field:{TEXT("muzzleX"),TEXT("muzzleY"),TEXT("beamEndX"),TEXT("beamEndY")}){auto e=MakeShot();e->RemoveField(field);bad.PresentRailgunShot(e,MakeBattle(),0,rejected);e=MakeShot();e->SetNumberField(field,std::numeric_limits<double>::infinity());bad.PresentRailgunShot(e,MakeBattle(),0,rejected);}
 auto wrong=MakeShot();wrong->SetNumberField(TEXT("buildingType"),20);bad.PresentRailgunShot(wrong,MakeBattle(),0,rejected);wrong=MakeShot();wrong->SetNumberField(TEXT("beamEndX"),10.75);bad.PresentRailgunShot(wrong,MakeBattle(),0,rejected);wrong=MakeShot();wrong->SetNumberField(TEXT("muzzleX"),10);bad.PresentRailgunShot(wrong,MakeBattle(),0,rejected);bad.PresentRailgunShot(MakeShot(TEXT("")),MakeBattle(),0,rejected);bad.PresentRailgunShot(MakeShot(FString(161,'x')),MakeBattle(),0,rejected);bad.PresentRailgunShot(MakeShot(TEXT("x"),TEXT("absent")),MakeBattle(),0,rejected);CHECK(bad.Sprites.IsEmpty()&&bad.RailgunBeams.IsEmpty()&&rejected==0&&UGameplayStatics::Played.IsEmpty());
 // Eightactive-beam bound, originalbounds do not truncate farend, and clear.
 ABYMBoard many;LoadCatalog(many,c);int manySounds=0;for(int i=0;i<12;++i){const auto id=FString::FromInt(i);many.Buildings.Add(id,MakeBuilding(id));many.PresentRailgunShot(MakeShot(TEXT("many:")+id,id),MakeBattle(),0,manySounds);CHECK(many.RailgunBeams.Num()<=8&&many.Sprites.Num()<=432);}CHECK(many.RailgunBeams.Num()==8&&many.Sprites.Num()==432);CHECK(!many.Sprites.Contains(TEXT("railgun_fx_many:0_0")));many.ApplyRailgunAims(MakeBattle(TEXT("completed")));CHECK(many.Sprites.IsEmpty()&&many.SeenRailgunShots.IsEmpty());
 // Mute and dedicatedservers suppress actual audio.
 ABYMBoard dedicated;LoadCatalog(dedicated,c);dedicated.NetMode=NM_DedicatedServer;UGameplayStatics::Played.Empty();dedicated.PresentRailgunShot(MakeShot(),MakeBattle(),0,manySounds);CHECK(UGameplayStatics::Played.IsEmpty());GetMutableDefault<UBYMSettings>()->bCombatSoundsEnabled=false;ABYMBoard muted;LoadCatalog(muted,c);muted.PresentRailgunShot(MakeShot(),MakeBattle(),0,manySounds);CHECK(UGameplayStatics::Played.IsEmpty());GetMutableDefault<UBYMSettings>()->bCombatSoundsEnabled=true;
 // Invalid atlas geometry is hidden instead of sampling neighboring poses.
 ABYMBoard invalidArt;LoadCatalog(invalidArt,c);const TArray<TSharedPtr<FJsonValue>>*levels=nullptr;invalidArt.BuildingCatalog.FindRef(118)->TryGetArrayField(TEXT("levels"),levels);auto variant=Object(Object((*levels)[0]->AsObject(),TEXT("railgunLayers")),TEXT("normal"));Object(variant,TEXT("turret"))->SetNumberField(TEXT("frameWidth"),97);invalidArt.PutRailgunBuildingLayer(TEXT("b_invalid"),variant,FVector(0,0,0),FLinearColor::White);CHECK(!invalidArt.Sprites.FindChecked(TEXT("railgun_turret_b_invalid")).bAtlasReady);CHECK(!invalidArt.Sprites.FindChecked(TEXT("railgun_turret_b_invalid")).Mesh->Visible);CHECK(!invalidArt.Errors.IsEmpty());
 std::cout<<Assertions<<" actual Railgun Board assertions passed\n";return 0;
}
'''
def run(cxx):
 paths={Path(__file__).resolve(),Path(__file__).with_name('check_lab_presentation.py'),BOARD,HEADER,CATALOG}
 paths.update(ADAPTERS.rglob('*.h'))
 for n in ('BYMSpriteAtlas','BYMBuildingAnimation','BYMLabPresentation'):
  paths.add(RUNTIME/'Public'/f'{n}.h')
  if (RUNTIME/'Private'/f'{n}.cpp').exists():paths.add(RUNTIME/'Private'/f'{n}.cpp')
 art=ROOT/'Plugins/BackyardMMO/Content/Data/railgun-art.json';paths.add(art)
 assets=ROOT/'Plugins/BackyardMMO/SourceAssets'
 for n in ['derived/buildings/railgun/118_base.png','derived/buildings/railgun/118_base_damaged.png','buildings/railguntower/anim.3.loaded.png','buildings/railguntower/anim.3.damaged.png','source_client/shapes/1563.png','derived/effects/source_line.png','sounds/attacksounds/sound_railgun1.wav']:paths.add(assets/n)
 def hashes():return {p.relative_to(ROOT).as_posix():hashlib.sha256(p.read_bytes()).hexdigest() for p in sorted(paths)}
 before=hashes();s=BOARD.read_text();checks=wiring(s)
 if not all(checks.values()):raise RuntimeError('Railgun wiring: '+str([k for k,v in checks.items() if not v]))
 negatives=['PutRailgunBuildingLayer(Key,RailgunVariant,Anchor,Tint);','ApplyRailgunAims(Battle);','PresentRailgunShot(Event,Battle,Age,SoundsInBatch);','PresentRailgunBeams();','ClearRailgunBeams();','ReleaseSprite(TEXT("railgun_turret_")+Key);','Mesh->SetRenderCustomDepth(true);']
 for removed in negatives:
  if all(wiring(s.replace(removed,'')).values()):raise RuntimeError('Removed binding escaped: '+removed)
 sigs=['    int32 SpriteSortPriority(','void ABYMBoard::PutSprite(','    double Number(','    FString String(','    TSharedPtr<FJsonObject> Object(','    bool Boolean(', 'FVector ABYMBoard::GridToLocal(','void ABYMBoard::PutBuildingSprite(','void ABYMBoard::PutRailgunBuildingLayer(','void ABYMBoard::PutRailgunSprite(','void ABYMBoard::ApplyRailgunAims(','void ABYMBoard::PresentRailgunShot(','bool ABYMBoard::DrawRailgunBeam(','void ABYMBoard::PresentRailgunBeams(','void ABYMBoard::ReleaseRailgunBeam(','void ABYMBoard::ClearRailgunBeams(','void ABYMBoard::ReleaseSprite(','void ABYMBoard::PlayCombatSound(','void ABYMBoard::SetAtlas(','bool ABYMBoard::TryConfigureAtlas(','void ABYMBoard::SetAnimation(','void ABYMBoard::UpdateSpriteFrame(','FString ABYMBoard::GetBuildingAtWorld(']
 helpers='\n'.join(member(s,sig) for sig in sigs)
 declarations='\n'.join(member(HEADER.read_text(),'struct '+name)+';' for name in ('FBYMSpriteVisual','FBYMRailgunBeamVisual'))
 with tempfile.TemporaryDirectory(prefix='bym-railgun-board-') as temp:
  b=Path(temp);(b/'main.cpp').write_text(PRELUDE+declarations+CLASS+helpers+TESTS)
  flags=['-std=c++17','-O1','-Wall','-Wextra','-Wshadow','-Werror','-Wno-unused-parameter','-Wno-misleading-indentation','-DWITH_EDITOR=1']
  result=subprocess.run([cxx,*flags,'-I'+str(ADAPTERS),'-I'+str(RUNTIME/'Public'),str(b/'main.cpp'),str(RUNTIME/'Private/BYMSpriteAtlas.cpp'),str(RUNTIME/'Private/BYMBuildingAnimation.cpp'),'-o',str(b/'check')],capture_output=True,text=True)
  if result.returncode:raise RuntimeError(result.stdout+result.stderr)
  result=subprocess.run([str(b/'check'),str(CATALOG)],capture_output=True,text=True)
  if result.returncode:raise RuntimeError(result.stdout+result.stderr)
  # The original null-cache retry loaded the texture but kept the old path,
  # so the actual PutSprite body never rebound it. Removing only this fix
  # must compile successfully and fail the new material-binding assertion.
  broken=helpers.replace('    const bool bRailgunBaseNeedsTextureBinding=Type==118&&!Image;\n','').replace('    if(bRailgunBaseNeedsTextureBinding&&Image)\n        if(auto* Visual=Sprites.Find(Key))Visual->TexturePath.Empty();\n','')
  if broken==helpers or 'bRailgunBaseNeedsTextureBinding' in broken:raise RuntimeError('Base-binding negative control did not remove the targeted fix')
  (b/'missing_binding.cpp').write_text(PRELUDE+declarations+CLASS+broken+TESTS)
  bad_build=subprocess.run([cxx,*flags,'-I'+str(ADAPTERS),'-I'+str(RUNTIME/'Public'),str(b/'missing_binding.cpp'),str(RUNTIME/'Private/BYMSpriteAtlas.cpp'),str(RUNTIME/'Private/BYMBuildingAnimation.cpp'),'-o',str(b/'missing_binding')],capture_output=True,text=True)
  if bad_build.returncode:raise RuntimeError('Binding negative control failed compilation instead of its material assertion: '+bad_build.stdout+bad_build.stderr)
  rejected=subprocess.run([str(b/'missing_binding'),str(CATALOG)],capture_output=True,text=True)
  if not rejected.returncode or 'Material->BoundTexture==TextureObjects.Find' not in rejected.stderr:raise RuntimeError('Removed base-binding fix escaped actual-method regression: '+rejected.stdout+rejected.stderr)
 changed=[p for p,h in before.items() if hashes().get(p)!=h]
 if changed:raise RuntimeError('Inputs changed during validation: '+', '.join(changed))
 match=re.search(r'(\d+) actual Railgun Board assertions passed',result.stdout)
 if not match:raise RuntimeError('Missing complete assertion count')
 return {'result':'PASS','assertions':int(match[1]),'source_wiring_checks':len(checks),'required_wiring_negative_controls':len(negatives),'required_behavior_negative_controls':1,'scope':__doc__.strip(),'output':result.stdout,'inputs_changed_during_run':changed,'sha256':before}
if __name__=='__main__':
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('--cxx',default='g++');p.add_argument('--record',action='store_true');a=p.parse_args();r=run(a.cxx)
 if a.record:Path(__file__).with_name('railgun-presentation-results.json').write_text(json.dumps(r,indent=2)+'\n')
 print(r['output'],end='');print('Eight source wiring checks, seven wiring negatives and one actual material-binding negative passed. Not an Unreal engine run.')
