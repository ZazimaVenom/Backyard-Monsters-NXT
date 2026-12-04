#!/usr/bin/env python3
"""Compile actual trap Board reconciliation/art/sound methods with substitutes.

This uses unchanged production method bodies and real local catalog/art metadata.
Texture, mesh, material, audio, RNG, resident grid/walkers and actor services are explicit substitutes;
no Unreal/UHT/UBT build, native rendering, audio playback or networking is claimed.
"""
from __future__ import annotations
import argparse
import hashlib
import json
from pathlib import Path
import re
import subprocess
import tempfile
from check_lab_presentation import member

ROOT = Path(__file__).resolve().parents[2]
RUNTIME = ROOT / 'Plugins/BackyardMMO/Source/BackyardMMO'
ADAPTERS = Path(__file__).resolve().parent / 'Adapters'
BOARD = RUNTIME / 'Private/BYMBoard.cpp'
HEADER = RUNTIME / 'Public/BYMBoard.h'
CATALOG = ROOT / 'Plugins/BackyardMMO/Content/Data/catalog.json'


def wiring(source: str) -> dict[str, bool]:
    snapshot = member(source, 'void ABYMBoard::ApplySnapshot(')
    events = member(source, 'void ABYMBoard::ApplyCombatEvents(')
    cleanup = member(source, 'void ABYMBoard::ClearCombatEffects(')
    tick = member(source, 'void ABYMBoard::Tick(')
    quad = member(source, 'UStaticMeshComponent* ABYMBoard::MakePlane(')
    return {
        'raw hidden traps cannot enter the displayed-building dictionary': 'if(!CanPresentBuilding(B,String(Root,TEXT("selfId")),YardId,Yard))continue;' in snapshot and snapshot.index('CanPresentBuilding(') < snapshot.index('Seen.Add(Key); Buildings.Add(Id,B);'),
        'post-blast history precedes the ordinary event fallback': 'ApplyTrapBlasts(Battle,ServerTime);' in snapshot and snapshot.index('ApplyTrapBlasts(') < snapshot.index('ApplyCombatEvents('),
        'ordinary trap event calls the same deduplicating presenter': 'else if(Kind==TEXT("trapBlast"))\n            PresentTrapBlast(Event,Battle,Age,SoundsInBatch);' in events,
        'battle and yard changes invoke shared cleanup': snapshot.count('ClearCombatEffects();') >= 2,
        'shared cleanup releases consumed trap sprites and identities': 'ClearTrapBlasts();' in cleanup,
        'source giblet state enters existing eased local flight': '(Effect.bGiblet||Effect.bInfernoDirt)?(1.f-FMath::Cos(PI*Progress))*.5f' in tick and 'if(Effect.bGiblet||Effect.bInfernoDirt)Visual->BasePosition.Y-=FMath::Sin(PI*Progress)*Effect.Duration*50.f*CellUnits/20.f' in tick,
        'giblet arrival emits the existing original splat': 'if(Effect.bGiblet)GibImpacts.Add(' in tick and 'for(const FVector2D& Position:GibImpacts)' in tick and 'PlayCombatSound(TEXT("splat5")' in tick,
        'all created planes retain custom depth': 'Mesh->SetRenderCustomDepth(true);' in quad,
    }


PRELUDE = r'''
#include "CoreMinimal.h"
#include "Dom/JsonObject.h"
#include "Math/IntRect.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonReader.h"
#include <fstream>
struct FBoardMath:FMath {using FMath::Sqrt;static float Sqrt(float v){return std::sqrt(v);}};
#define FMath FBoardMath
struct FVector {double X=0,Y=0,Z=0;FVector()=default;FVector(double x,double y,double z):X(x),Y(y),Z(z){}FVector operator+(const FVector&r)const{return {X+r.X,Y+r.Y,Z+r.Z};}FVector operator-(const FVector&r)const{return {X-r.X,Y-r.Y,Z-r.Z};}double Size2D()const{return std::sqrt(X*X+Y*Y);}static const FVector ZeroVector;};
const FVector FVector::ZeroVector={0,0,0};
struct FRotator {static const FRotator ZeroRotator;};const FRotator FRotator::ZeroRotator={};
struct FLinearColor {float R=1,G=1,B=1,A=1;static const FLinearColor White;};const FLinearColor FLinearColor::White={1,1,1,1};
struct FRandomStream {uint32 State;explicit FRandomStream(int32 Seed):State(static_cast<uint32>(Seed)){}float FRand(){State=State*196314165u+907633515u;return static_cast<float>(State&0x007fffffu)/8388608.f;}float FRandRange(float Min,float Max){return Min+(Max-Min)*FRand();}};
struct UStaticMeshComponent {bool Visible=true;void SetVisibility(bool V){Visible=V;}void SetRelativeRotation(const FRotator&){} };
struct UTexture2D {int W=1,H=1;int GetSizeX()const{return W;}int GetSizeY()const{return H;}};
struct USoundBase {FString Path;};
template<class T>struct TNativePtr {T* Value=nullptr;TNativePtr()=default;TNativePtr(T* P):Value(P){}T*Get()const{return Value;}bool operator!=(std::nullptr_t)const{return Value!=nullptr;}};
TMap<FString,UTexture2D> TextureObjects;TMap<FString,USoundBase> SoundObjects;bool TexturesReady=true;
template<class T>T*LoadObject(void*,const TCHAR*Path){if constexpr(std::is_same_v<T,UTexture2D>)return TexturesReady?TextureObjects.Find(FString(Path)):nullptr;else {auto&S=SoundObjects.FindOrAdd(FString(Path));S.Path=Path;return &S;}}
struct UBYMSettings {bool bCombatSoundsEnabled=true;float CombatSoundVolume=.7f;int32 MaxVisibleYardMonsters=50;};template<class T>T*GetMutableDefault(){static T Value;return &Value;}template<class T>const T*GetDefault(){return GetMutableDefault<T>();}
constexpr int NM_DedicatedServer=3;
struct UGameplayStatics {inline static TArray<FString> Played;inline static TArray<float> Volumes;template<class T>static void PlaySound2D(T*,USoundBase*Sound,float Volume){Played.Add(Sound->Path);Volumes.Add(Volume);}};
using FObject=TSharedPtr<FJsonObject>;
struct FBYMSpriteVisual {TSharedPtr<UStaticMeshComponent>Mesh;FObject Atlas;FString TexturePath,RequestedState,DisplayedState;FVector Position;FVector2D Size;bool bAtlasReady=true,bMonster=false,bAmbient=false,bPresentationVisible=true,bActivityWorking=false;uint32 ActivitySeed=0;int32 ActivityFrameStep=1,FillFrame=0;float EffectStartedAt=0,EffectDuration=0;};
// Explicit grid/walker adapters record the actual Board obstacle builder input.
// No resident pathfinding or walker movement is claimed by this focused check.
namespace BYMYardResidents {constexpr int32 MaximumResidents=50;struct FWalker {bool bInitialized=false,bMoving=false;FVector2D Position,Facing;};struct FGrid {TArray<FIntRect>Obstacles;int Resets=0;void Reset(const FIntRect&,const TArray<FIntRect>&In){Obstacles=In;++Resets;}};void RevalidateWalker(FWalker&,const FGrid&){}void InitializeWalker(FWalker&,const FGrid&,uint32){} }
struct FBYMResidentVisual {FString Type;BYMYardResidents::FWalker Walker;};
struct AActor {TArray<FString> Layers;};
'''

CLASS = r'''
struct FEffectPool:TArray<FBYMCombatEffect>{int32 AddDefaulted(){const int32 Index=Num();Add(FBYMCombatEffect());return Index;}};
struct ABYMBoard:AActor {
 bool bInfernoYard=false;
 FObject PresentationBuilding(int32 Type)const{return BuildingCatalog.FindRef(Type);}
 void PutInfernoTowerLayers(const FString&,const FObject&,const FVector&,const FLinearColor&){} // Separately checked Inferno layers.
 float CellUnits=100,SnapshotInterval=.2f,AnimationClock=0,SoundWindowStartedAt=-100;int32 ProjectionBaseCells=40,CombatSoundsInWindow=0,NetMode=0;
 FIntRect YardBounds={0,0,50,40};
 FString CurrentBattle=TEXT("battle"),CurrentYard=TEXT("owner"),ResidentLayout;bool bHasBattle=false;
 BYMYardResidents::FGrid ResidentGrid;TMap<FString,FBYMResidentVisual>Residents;TMap<FString,FObject>Buildings,MonsterCatalog;
 FObject CombatEffects,CombatSounds,LastYard;TMap<int32,FObject>BuildingCatalog;
 TMap<FString,FBYMSpriteVisual>Sprites;TMap<FString,TNativePtr<UTexture2D>>TextureCache;TMap<FString,TNativePtr<USoundBase>>CombatSoundCache;
 TMap<FString,float>LastCombatSoundAt,ScorchExpiry;TArray<FString>ScorchOrder,TrapBlastOrder;
 TSet<FString>SeenTrapBlasts;FEffectPool EffectPool;int SpriteWrites=0;
 void PutSprite(const FString&Key,const FString&Texture,const FVector&Position,const FVector2D&Size,const FLinearColor&){auto&V=Sprites.FindOrAdd(Key);if(!V.Mesh)V.Mesh=MakeShared<UStaticMeshComponent>();V.TexturePath=Texture;V.Position=Position;V.Size=Size;++SpriteWrites;}
 void SetAtlas(const FString&Key,const FObject&Atlas){Sprites.FindChecked(Key).Atlas=Atlas;}
 void UpdateSpriteFrame(FBYMSpriteVisual&,bool){}
 void PutLabBuildingLayers(const FString&,const FObject&,const FVector&,bool,const FLinearColor&){}
 void PutRailgunBuildingLayer(const FString&,const FObject&,const FVector&,const FLinearColor&){} // Covered by actual Railgun checker.
 void ReleaseSprite(const FString&Key){Sprites.Remove(Key);}
 FString AssetObjectPath(const FString&Path)const{return Path;}
 int GetNetMode()const{return NetMode;}
 FVector GridToLocal(const FVector2D&,float)const;
 bool CanPresentBuilding(const FObject&,const FString&,const FString&,const FObject&)const;
 void UpdateResidents(const FObject&);
 void PutMonsterSprite(const FString&,const FString&,const FVector2D&,const FVector2D&,const FString&,bool,bool){}
 void PutBuildingSprite(const FString&,const FObject&,const FLinearColor&,bool bPreview=false);
 void ApplyTrapBlasts(const FObject&,double);void PresentTrapBlast(const FObject&,const FObject&,float,int32&);
 void SpawnTrapGiblets(const FString&,const FVector2D&,int32);void ClearTrapBlasts();
 void PlayCombatSound(const FString&,const FObject&,float,int32&);
};
'''

TESTS = r'''
FObject ReadFile(const char*Path){std::ifstream In(Path);std::string Text((std::istreambuf_iterator<char>(In)),{});FObject Out;FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text),Out);return Out;}
FObject Blast(const FString&Id,double Type=24,double X=12.25,double Y=18.75,double At=100,bool Scorch=true,double Killed=1){auto O=MakeShared<FJsonObject>();O->SetStringField(TEXT("id"),Id);O->SetNumberField(TEXT("buildingType"),Type);O->SetNumberField(TEXT("sourceX"),X);O->SetNumberField(TEXT("sourceY"),Y);O->SetNumberField(TEXT("at"),At);O->SetBoolField(TEXT("scorch"),Scorch);O->SetNumberField(TEXT("killed"),Killed);return O;}
FObject Battle(const TArray<FObject>&Rows,const FString&Phase=TEXT("active")){auto B=MakeShared<FJsonObject>();TArray<TSharedPtr<FJsonValue>> Values;for(const auto&Row:Rows)Values.Add(MakeShared<FJsonValueObject>(Row));B->SetArrayField(TEXT("trapBlasts"),Values);B->SetStringField(TEXT("phase"),Phase);return B;}
void LoadCatalog(ABYMBoard&B,const FObject&Catalog){const TArray<TSharedPtr<FJsonValue>>*Buildings=nullptr;Catalog->TryGetArrayField(TEXT("buildings"),Buildings);for(const auto&Value:*Buildings){auto D=Value->AsObject();const int Type=Number(D,TEXT("id"));if(Type!=24&&Type!=117)continue;B.BuildingCatalog.Add(Type,D);const TArray<TSharedPtr<FJsonValue>>*Levels=nullptr;D->TryGetArrayField(TEXT("levels"),Levels);for(const auto&L:*Levels)for(const TCHAR*Kind:{TEXT("composite"),TEXT("destroyedComposite")}){const auto Art=Object(L->AsObject(),Kind);TextureObjects.Add(String(Art,TEXT("texture")),{static_cast<int>(Number(Art,TEXT("pixelWidth"))),static_cast<int>(Number(Art,TEXT("pixelHeight")))});}}B.CombatEffects=Object(Catalog,TEXT("effects"));B.CombatSounds=Object(Catalog,TEXT("combatSounds"));}
int main(int argc,char**argv){int Assertions=0;
#define CHECK(c) do{++Assertions;if(!(c)){std::cerr<<"line "<<__LINE__<<": "<<#c<<'\n';return 1;}}while(false)
 CHECK(argc==2);const auto Catalog=ReadFile(argv[1]);CHECK(Catalog);
 ABYMBoard B;LoadCatalog(B,Catalog);CHECK(B.BuildingCatalog.Num()==2);
 const auto Booby=Blast(TEXT("booby")),Heavy=Blast(TEXT("heavy"),117);
 // Owner-only normal building admission is real production filtering.
 for(int Type:{24,117}){auto Structure=MakeShared<FJsonObject>();Structure->SetNumberField(TEXT("type"),Type);CHECK(B.CanPresentBuilding(Structure,TEXT("owner"),TEXT("owner"),nullptr));CHECK(!B.CanPresentBuilding(Structure,TEXT("visitor"),TEXT("owner"),nullptr));CHECK(!B.CanPresentBuilding(Structure,TEXT(""),TEXT(""),nullptr));}
 auto Ordinary=MakeShared<FJsonObject>();Ordinary->SetNumberField(TEXT("type"),20);CHECK(B.CanPresentBuilding(Ordinary,TEXT("visitor"),TEXT("owner"),nullptr));
 // An owned Map Room site exposes its traps only through matching host metadata.
 auto Site=MakeShared<FJsonObject>();auto Cell=MakeShared<FJsonObject>();Site->SetObjectField(TEXT("mapCell"),Cell);Site->SetStringField(TEXT("mapRelationship"),TEXT("self"));Cell->SetStringField(TEXT("ownerId"),TEXT("owner"));Cell->SetStringField(TEXT("yardId"),TEXT("site"));
 for(int Type:{24,117}){auto Structure=MakeShared<FJsonObject>();Structure->SetNumberField(TEXT("type"),Type);CHECK(B.CanPresentBuilding(Structure,TEXT("owner"),TEXT("site"),Site));CHECK(!B.CanPresentBuilding(Structure,TEXT("visitor"),TEXT("site"),Site));Cell->SetStringField(TEXT("ownerId"),TEXT("visitor"));CHECK(!B.CanPresentBuilding(Structure,TEXT("owner"),TEXT("site"),Site));Cell->SetStringField(TEXT("ownerId"),TEXT("owner"));Cell->SetStringField(TEXT("yardId"),TEXT("other-site"));CHECK(!B.CanPresentBuilding(Structure,TEXT("owner"),TEXT("site"),Site));Cell->SetStringField(TEXT("yardId"),TEXT("site"));Site->SetStringField(TEXT("mapRelationship"),TEXT("enemy"));CHECK(!B.CanPresentBuilding(Structure,TEXT("owner"),TEXT("site"),Site));Site->SetStringField(TEXT("mapRelationship"),TEXT("self"));CHECK(!B.CanPresentBuilding(Structure,TEXT(""),TEXT("site"),Site));}
 UGameplayStatics::Played.Empty();UGameplayStatics::Volumes.Empty();B.ApplyTrapBlasts(Battle({Booby,Heavy}),100);
 CHECK(B.TrapBlastOrder.Num()==2);CHECK(B.SeenTrapBlasts.Num()==2);CHECK(B.ScorchOrder.Num()==2);CHECK(B.EffectPool.Num()==4);CHECK(UGameplayStatics::Played.Num()==1);
 CHECK(UGameplayStatics::Played[0]==TEXT("sounds/attacksounds/sound_trap.wav"));CHECK(std::abs(UGameplayStatics::Volumes[0]-.7f)<.0001);
 CHECK(B.Sprites.FindChecked(TEXT("trap_spent_booby")).TexturePath==TEXT("derived/buildings/composites/24_L1_destroyed.png"));
 CHECK(B.Sprites.FindChecked(TEXT("trap_spent_heavy")).TexturePath==TEXT("derived/buildings/composites/117_L1_destroyed.png"));
 const auto Anchor=B.GridToLocal(FVector2D(12.25,18.75),0);const auto&Spent=B.Sprites.FindChecked(TEXT("trap_spent_booby"));CHECK(Spent.Size.X==150.);CHECK(Spent.Size.Y==80.);CHECK(Spent.Position.X==Anchor.X);CHECK(Spent.Position.Y==Anchor.Y+50.);
 const auto&Mark=B.Sprites.FindChecked(TEXT("scorch_booby"));CHECK(Mark.TexturePath==TEXT("source_client/images/1820_ParticleScorch1_ParticleScorch1.png"));CHECK(Mark.Position.Y==Anchor.Y+25.);CHECK(Mark.Size.X==1000.&&Mark.Size.Y==500.);
 for(const auto&E:B.EffectPool){CHECK(E.bActive&&E.bProjectile&&E.bGiblet);CHECK(E.Duration>=.3f&&E.Duration<=1.162f);CHECK(E.FollowTarget.IsEmpty()&&E.ProjectileIdentity.IsEmpty());const auto&V=B.Sprites.FindChecked(E.Key);CHECK(V.TexturePath==TEXT("source_client/shapes/1707.png"));CHECK(std::abs(V.Size.X-24.)<.001);CHECK(E.StartedAt==0.f||E.StartedAt==.01f);}
 const auto Expiry=B.ScorchExpiry.FindRef(TEXT("scorch_booby"));B.AnimationClock=1;B.ApplyTrapBlasts(Battle({Booby,Heavy}),101);int32 Sounds=0;B.PresentTrapBlast(Booby,Battle({}),0,Sounds);
 CHECK(B.TrapBlastOrder.Num()==2&&B.EffectPool.Num()==4&&UGameplayStatics::Played.Num()==1);CHECK(B.ScorchExpiry.FindRef(TEXT("scorch_booby"))==Expiry);
 // Old and completed histories restore visible consumed traps without replay.
 ABYMBoard Late;LoadCatalog(Late,Catalog);UGameplayStatics::Played.Empty();Late.ApplyTrapBlasts(Battle({Booby,Heavy}),200);CHECK(Late.TrapBlastOrder.Num()==2);CHECK(Late.EffectPool.IsEmpty());CHECK(UGameplayStatics::Played.IsEmpty());CHECK(Late.ScorchExpiry.FindRef(TEXT("scorch_booby"))==172700.f);
 ABYMBoard Complete;LoadCatalog(Complete,Catalog);const auto Terminal=Battle({Booby},TEXT("completed"));Complete.ApplyTrapBlasts(Terminal,100.1);for(int I=0;I<30;++I){Complete.AnimationClock+=.1f;Complete.ApplyTrapBlasts(Terminal,100.1);}CHECK(Complete.TrapBlastOrder.Num()==1);CHECK(Complete.EffectPool.IsEmpty());CHECK(UGameplayStatics::Played.IsEmpty());
 // A restored age-zero blast is silent even on a brand-new client.
 ABYMBoard Restored;LoadCatalog(Restored,Catalog);auto Saved=Blast(TEXT("saved"),117);Saved->SetBoolField(TEXT("restored"),true);Restored.ApplyTrapBlasts(Battle({Saved}),100);CHECK(Restored.TrapBlastOrder.Num()==1);CHECK(Restored.Sprites.FindChecked(TEXT("trap_spent_saved")).TexturePath==TEXT("derived/buildings/composites/117_L1_destroyed.png"));CHECK(Restored.ScorchOrder.Num()==1);CHECK(Restored.EffectPool.IsEmpty());CHECK(UGameplayStatics::Played.IsEmpty());int32 SavedSounds=0;Restored.PresentTrapBlast(Saved,Battle({}),0,SavedSounds);CHECK(Restored.EffectPool.IsEmpty()&&SavedSounds==0&&UGameplayStatics::Played.IsEmpty());
 // Actual resident obstacle builder excludes both traps and keeps normal buildings.
 ABYMBoard Residents;auto Yard=MakeShared<FJsonObject>();Yard->SetStringField(TEXT("id"),TEXT("owner"));
 for(int Type:{24,117,20}){auto Structure=MakeShared<FJsonObject>();Structure->SetNumberField(TEXT("type"),Type);Structure->SetNumberField(TEXT("x"),Type==20?10:4);Structure->SetNumberField(TEXT("y"),Type==20?12:5);Structure->SetNumberField(TEXT("size"),Type==20?3:1);Residents.Buildings.Add(FString::FromInt(Type),Structure);}
 Residents.UpdateResidents(Yard);CHECK(Residents.ResidentGrid.Obstacles.Num()==1);CHECK(Residents.ResidentGrid.Obstacles[0].Min.X==10&&Residents.ResidentGrid.Obstacles[0].Min.Y==12);CHECK(Residents.ResidentGrid.Obstacles[0].Max.X==13&&Residents.ResidentGrid.Obstacles[0].Max.Y==15);CHECK(Residents.ResidentGrid.Resets==1);const auto FirstLayout=Residents.ResidentLayout;Residents.Buildings.FindChecked(TEXT("24"))->SetNumberField(TEXT("x"),8);Residents.Buildings.Remove(TEXT("117"));Residents.UpdateResidents(Yard);CHECK(Residents.ResidentLayout==FirstLayout&&Residents.ResidentGrid.Resets==1);Residents.Buildings.FindChecked(TEXT("20"))->SetNumberField(TEXT("x"),11);Residents.UpdateResidents(Yard);CHECK(Residents.ResidentGrid.Resets==2&&Residents.ResidentGrid.Obstacles[0].Min.X==11);
 // Destroyed artwork retries texture loading during repeated reconciliation.
 ABYMBoard Retry;LoadCatalog(Retry,Catalog);TexturesReady=false;Retry.ApplyTrapBlasts(Battle({Booby}),200);CHECK(Retry.Sprites.FindChecked(TEXT("trap_spent_booby")).Size.X==100.);TexturesReady=true;Retry.ApplyTrapBlasts(Battle({Booby}),200);CHECK(Retry.Sprites.FindChecked(TEXT("trap_spent_booby")).Size.X==150.);CHECK(Retry.SeenTrapBlasts.Num()==1);
 // Empty detonation still reveals its spent art/sound but no invented scorch.
 ABYMBoard Empty;LoadCatalog(Empty,Catalog);Empty.ApplyTrapBlasts(Battle({Blast(TEXT("empty"),24,4,5,100,false,0)}),100);CHECK(Empty.TrapBlastOrder.Num()==1);CHECK(Empty.ScorchOrder.IsEmpty());CHECK(Empty.EffectPool.IsEmpty());
 // Every resource guard prevents malformed records from allocating planes.
 ABYMBoard Invalid;LoadCatalog(Invalid,Catalog);TArray<FObject>Bad={Blast(TEXT("")),Blast(TEXT("wrong"),20),Blast(TEXT("outside"),24,50),Blast(TEXT("negative"),24,-1),Blast(TEXT("future"),24,1,1,101),Blast(TEXT("expired"),24,1,1,0),Blast(TEXT("nan"),24,std::numeric_limits<double>::quiet_NaN()),Blast(FString(161,'x'))};
 auto Missing=Blast(TEXT("missing"));Missing->RemoveField(TEXT("sourceX"));Bad.Add(Missing);Invalid.ApplyTrapBlasts(Battle(Bad),200000);CHECK(Invalid.Sprites.IsEmpty());CHECK(Invalid.SeenTrapBlasts.IsEmpty());
 ABYMBoard Bounds;LoadCatalog(Bounds,Catalog);Bounds.ApplyTrapBlasts(Battle({Blast(TEXT("outside"),24,50),Blast(TEXT("negative"),24,-1),Blast(TEXT("future"),24,1,1,101),Missing}),100);CHECK(Bounds.Sprites.IsEmpty());
 // Bounded late history and repeated event tail cannot recreate evicted art.
 ABYMBoard Many;LoadCatalog(Many,Catalog);TArray<FObject>History;for(int I=0;I<200;++I)History.Add(Blast(FString::FromInt(I),24,3,4,100,true,0));Many.ApplyTrapBlasts(Battle(History),200);CHECK(Many.TrapBlastOrder.Num()==128);CHECK(Many.ScorchOrder.Num()==128);CHECK(Many.SeenTrapBlasts.Num()==128);CHECK(!Many.Sprites.Contains(TEXT("trap_spent_0")));CHECK(Many.Sprites.Contains(TEXT("trap_spent_199")));
 for(int I=200;I<400;++I){int32 Batch=0;Many.PresentTrapBlast(Blast(FString::FromInt(I),24,3,4,100,true,0),Battle({}),100,Batch);CHECK(Many.TrapBlastOrder.Num()<=128);CHECK(Many.ScorchOrder.Num()<=128);}Many.ApplyTrapBlasts(Battle(History),200);CHECK(Many.TrapBlastOrder.Num()==128);CHECK(!Many.Sprites.Contains(TEXT("trap_spent_72")));CHECK(Many.Sprites.Contains(TEXT("trap_spent_399")));
 // The source giblet pool is shared and capped independently of kill counts.
 ABYMBoard Gibs;LoadCatalog(Gibs,Catalog);Gibs.SpawnTrapGiblets(TEXT("many"),FVector2D(3,4),10000);CHECK(Gibs.EffectPool.Num()==20);Gibs.SpawnTrapGiblets(TEXT("again"),FVector2D(3,4),10);CHECK(Gibs.EffectPool.Num()==20);for(auto&E:Gibs.EffectPool){E.bActive=false;E.bInfernoDirt=true;}Gibs.SpawnTrapGiblets(TEXT("reuse"),FVector2D(3,4),1);CHECK(Gibs.EffectPool.Num()==20);int Active=0;for(const auto&E:Gibs.EffectPool)if(E.bActive){++Active;CHECK(E.bGiblet&&!E.bInfernoDirt);}CHECK(Active==2);
 // Dedicated servers and user-muted sound remain silent through actual gate.
 ABYMBoard Dedicated;LoadCatalog(Dedicated,Catalog);Dedicated.NetMode=NM_DedicatedServer;UGameplayStatics::Played.Empty();Dedicated.ApplyTrapBlasts(Battle({Booby}),100);CHECK(UGameplayStatics::Played.IsEmpty());GetMutableDefault<UBYMSettings>()->bCombatSoundsEnabled=false;ABYMBoard Muted;LoadCatalog(Muted,Catalog);Muted.ApplyTrapBlasts(Battle({Booby}),100);CHECK(UGameplayStatics::Played.IsEmpty());GetMutableDefault<UBYMSettings>()->bCombatSoundsEnabled=true;
 Many.PutSprite(TEXT("unrelated"),TEXT("base"),FVector(0,0,0),FVector2D(1,1),FLinearColor::White);Many.ClearTrapBlasts();CHECK(Many.TrapBlastOrder.IsEmpty()&&Many.SeenTrapBlasts.IsEmpty());CHECK(Many.Sprites.Contains(TEXT("unrelated")));for(const auto&P:Many.Sprites)CHECK(!P.Key.StartsWith(TEXT("trap_spent_")));CHECK(Many.ScorchOrder.Num()==128);
 std::cout<<Assertions<<" actual Trap Board assertions passed\n";return 0;
}
'''


def run(cxx: str) -> dict:
    paths = {Path(__file__).resolve(), Path(__file__).with_name('check_lab_presentation.py'), BOARD, HEADER, CATALOG}
    paths.update(ADAPTERS.rglob('*.h'))
    asset_root = ROOT / 'Plugins/BackyardMMO/SourceAssets'
    for name in ['derived/buildings/composites/24_L1_normal.png', 'derived/buildings/composites/24_L1_destroyed.png',
                 'derived/buildings/composites/117_L1_normal.png', 'derived/buildings/composites/117_L1_destroyed.png',
                 'source_client/images/1820_ParticleScorch1_ParticleScorch1.png', 'source_client/shapes/1707.png',
                 'sounds/attacksounds/sound_trap.wav', 'sounds/attacksounds/sound_trap.mp3']:
        path = asset_root / name
        if not path.is_file(): raise RuntimeError('Missing original trap presentation asset: '+name)
        paths.add(path)
    def hashes(): return {p.relative_to(ROOT).as_posix():hashlib.sha256(p.read_bytes()).hexdigest() for p in sorted(paths)}
    before=hashes();source=BOARD.read_text();checks=wiring(source)
    if not all(checks.values()): raise RuntimeError('Trap wiring: '+', '.join(k for k,v in checks.items() if not v))
    negatives=['if(!CanPresentBuilding(B,String(Root,TEXT("selfId")),YardId,Yard))continue;', 'ApplyTrapBlasts(Battle,ServerTime);',
               'PresentTrapBlast(Event,Battle,Age,SoundsInBatch);','ClearTrapBlasts();','Mesh->SetRenderCustomDepth(true);',
               'Effect.bGiblet||','if(Effect.bGiblet)GibImpacts.Add(']
    for removed in negatives:
        if all(wiring(source.replace(removed,'')).values()):raise RuntimeError('Removed binding escaped negative control: '+removed)
    signatures=['    double Number(', '    FString String(', '    TSharedPtr<FJsonObject> Object(', '    bool Boolean(',
                'FVector ABYMBoard::GridToLocal(', 'void ABYMBoard::PutBuildingSprite(',
                'bool ABYMBoard::CanPresentBuilding(', 'void ABYMBoard::UpdateResidents(', 'void ABYMBoard::ApplyTrapBlasts(',
                'void ABYMBoard::PresentTrapBlast(', 'void ABYMBoard::SpawnTrapGiblets(',
                'void ABYMBoard::ClearTrapBlasts(', 'void ABYMBoard::PlayCombatSound(']
    helpers='\n'.join(member(source,sig) for sig in signatures)
    declaration=member(HEADER.read_text(),'struct FBYMCombatEffect')+';\n'
    with tempfile.TemporaryDirectory(prefix='bym-trap-board-') as temporary:
        build=Path(temporary);(build/'main.cpp').write_text(PRELUDE+declaration+CLASS+helpers+TESTS)
        flags=['-std=c++17','-O1','-Wall','-Wextra','-Wshadow','-Werror','-Wno-unused-parameter','-Wno-misleading-indentation']
        result=subprocess.run([cxx,*flags,'-I'+str(ADAPTERS),str(build/'main.cpp'),'-o',str(build/'validation')],capture_output=True,text=True)
        if result.returncode:raise RuntimeError(result.stdout+result.stderr)
        result=subprocess.run([str(build/'validation'),str(CATALOG)],capture_output=True,text=True)
        if result.returncode:raise RuntimeError(result.stdout+result.stderr)
        # Reusing a dirt-particle slot must restore genuine giblet flags.
        # Removing that reset must still compile and then fail the live pool assertion.
        broken=helpers.replace('Effect.bInfernoDirt=false;','')
        if broken==helpers:raise RuntimeError('Missing dirt-slot reset negative control')
        (build/'missing_reset.cpp').write_text(PRELUDE+declaration+CLASS+broken+TESTS)
        negative_compile=subprocess.run([cxx,*flags,'-I'+str(ADAPTERS),str(build/'missing_reset.cpp'),'-o',str(build/'missing_reset')],capture_output=True,text=True)
        if negative_compile.returncode:raise RuntimeError('Dirt-slot negative control failed compilation: '+negative_compile.stdout+negative_compile.stderr)
        rejected=subprocess.run([str(build/'missing_reset'),str(CATALOG)],capture_output=True,text=True)
        if not rejected.returncode or 'E.bGiblet&&!E.bInfernoDirt' not in rejected.stderr:
            raise RuntimeError('Removed dirt-slot reset escaped behavior control: '+rejected.stdout+rejected.stderr)
    changed=[p for p,v in before.items() if hashes().get(p)!=v]
    if changed:raise RuntimeError('Inputs changed during validation: '+', '.join(changed))
    match=re.search(r'(\d+) actual Trap Board assertions passed',result.stdout)
    if not match:raise RuntimeError('Missing completed assertion count')
    return {'result':'PASS','assertions':int(match[1]),'source_wiring_checks':len(checks),'required_wiring_negative_controls':len(negatives),'required_behavior_negative_controls':1,
            'scope':__doc__.strip(),'output':result.stdout,'inputs_changed_during_run':changed,'sha256':before}


if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__);parser.add_argument('--cxx',default='g++');parser.add_argument('--record',action='store_true');args=parser.parse_args()
    report=run(args.cxx)
    if args.record:Path(__file__).with_name('trap-presentation-results.json').write_text(json.dumps(report,indent=2)+'\n')
    print(report['output'],end='');print('Eight source wiring checks, seven wiring negative controls and one actual pool-reset negative control passed. Not an Unreal engine run.')
