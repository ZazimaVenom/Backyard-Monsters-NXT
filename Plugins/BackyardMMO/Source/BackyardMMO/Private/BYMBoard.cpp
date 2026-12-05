#include "BYMBoard.h"
#include "BYMSettings.h"
#include "BYMLabPresentation.h"
#include "BYMCatapultPresentation.h"
#include "BYMChaosPresentation.h"
#include "BYMInfernoMonsterPresentation.h"
#include "Camera/CameraComponent.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Components/SceneComponent.h"
#include "Components/AudioComponent.h"
#include "Sound/SoundWave.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "UObject/ConstructorHelpers.h"
#include "Misc/Paths.h"
#include "Misc/FileHelper.h"
#include "Interfaces/IPluginManager.h"
#include "Kismet/GameplayStatics.h"

namespace
{
    double Number(const TSharedPtr<FJsonObject>& J,const TCHAR* K,double Default=0)
    {
        double V=Default; if(J.IsValid()) J->TryGetNumberField(K,V); return V;
    }
    FString String(const TSharedPtr<FJsonObject>& J,const TCHAR* K,const FString& Default=TEXT(""))
    {
        FString V=Default; if(J.IsValid()) J->TryGetStringField(K,V); return V;
    }
    TSharedPtr<FJsonObject> Object(const TSharedPtr<FJsonObject>& J,const TCHAR* K)
    {
        const TSharedPtr<FJsonObject>* O=nullptr; return J.IsValid()&&J->TryGetObjectField(K,O)?*O:nullptr;
    }
    bool Boolean(const TSharedPtr<FJsonObject>& J,const TCHAR* K,bool Default=false)
    {
        bool V=Default;if(J.IsValid())J->TryGetBoolField(K,V);return V;
    }
    int32 SpriteSortPriority(double Height)
    {
        // The render proxy stores this as int16. The previous Z*100000
        // overflowed, including the cursor, and could sort it under the yard.
        return FMath::Clamp(FMath::RoundToInt(Height*1000.),-32768,32767);
    }
    float SourceBounceOut(float T)
    {
        // The original deployment TweenLite uses Bounce.easeOut, from -90px.
        constexpr float Scale=7.5625f,Step=2.75f;
        if(T<1.f/Step)return Scale*T*T;
        if(T<2.f/Step){T-=1.5f/Step;return Scale*T*T+.75f;}
        if(T<2.5f/Step){T-=2.25f/Step;return Scale*T*T+.9375f;}
        T-=2.625f/Step;return Scale*T*T+.984375f;
    }
    FString SafeComponent(const FString& In)
    {
        FString Result;
        for(TCHAR Ch:In)
            Result.AppendChar(((Ch>=TEXT('A')&&Ch<=TEXT('Z'))||(Ch>=TEXT('a')&&Ch<=TEXT('z'))||(Ch>=TEXT('0')&&Ch<=TEXT('9'))||Ch==TEXT('_'))?Ch:TEXT('_'));
        if(Result.IsEmpty()) Result=TEXT("Asset");
        if(Result[0]>=TEXT('0')&&Result[0]<=TEXT('9')) Result=TEXT("T_")+Result;
        return Result;
    }
}

ABYMBoard::ABYMBoard()
{
    PrimaryActorTick.bCanEverTick=true;
    bReplicates=false;
    BoardRoot=CreateDefaultSubobject<USceneComponent>(TEXT("BoardRoot"));
    SetRootComponent(BoardRoot);
    Music=CreateDefaultSubobject<UAudioComponent>(TEXT("Music"));
    Music->SetupAttachment(BoardRoot);
    Music->bAutoActivate=false;
    Music->bAllowSpatialization=false;
    Music->bIsUISound=true;
    ChaosLoop=CreateDefaultSubobject<UAudioComponent>(TEXT("ChaosLoop"));
    ChaosLoop->SetupAttachment(BoardRoot);ChaosLoop->bAutoActivate=false;
    ChaosLoop->bAllowSpatialization=false;ChaosLoop->bIsUISound=true;
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Mesh(TEXT("/Engine/BasicShapes/Plane.Plane"));
    PlaneMesh=Mesh.Object;
}

FString ABYMBoard::AssetObjectPath(const FString& RelativePath)
{
    FString Path=RelativePath;
    Path.ReplaceInline(TEXT("\\"),TEXT("/"));
    if(Path.Contains(TEXT(".."))||Path.StartsWith(TEXT("/"))||Path.Contains(TEXT(":"))) return FString();
    TArray<FString> Parts; Path.ParseIntoArray(Parts,TEXT("/"),true);
    if(Parts.IsEmpty()) return FString();
    Parts.Last()=FPaths::GetBaseFilename(Parts.Last());
    FString Result=TEXT("/BackyardMMO/Art");
    for(const FString& Part:Parts) Result+=TEXT("/")+SafeComponent(Part);
    return Result+TEXT(".")+SafeComponent(Parts.Last());
}

void ABYMBoard::InitializePresentation()
{
    ProjectionBaseCells=FMath::Clamp(GetDefault<UBYMSettings>()->YardCells,40,100);
    YardBounds=FIntRect(0,0,FMath::CeilToInt(ProjectionBaseCells*1.25),ProjectionBaseCells);
    GridCells=YardBounds.Width();
    CellUnits=FMath::Clamp(GetDefault<UBYMSettings>()->CellSize,20.f,1000.f);
    SpriteMaterial=LoadObject<UMaterialInterface>(nullptr,TEXT("/BackyardMMO/Materials/M_Sprite.M_Sprite"));
    AlphaSpriteMaterial=LoadObject<UMaterialInterface>(nullptr,TEXT("/BackyardMMO/Materials/M_SpriteAlpha.M_SpriteAlpha"));
    if(!PlaneMesh) ReportPresentationError(TEXT("The board plane mesh could not be loaded."));
    if(!SpriteMaterial) ReportPresentationError(TEXT("The board sprite material could not be loaded."));
    if(!AlphaSpriteMaterial) ReportPresentationError(TEXT("The original-art alpha material could not be loaded."));
    if(GetNetMode()!=NM_DedicatedServer)
    {
        const auto Plugin=IPluginManager::Get().FindPlugin(TEXT("BackyardMMO"));
        FString Json;TSharedPtr<FJsonObject> Catalog;
        if(Plugin.IsValid()&&FFileHelper::LoadFileToString(Json,*(Plugin->GetContentDir()/TEXT("Data/catalog.json")))&&FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Json),Catalog)&&Catalog.IsValid())
        {
            const TArray<TSharedPtr<FJsonValue>>* Items=nullptr;
            if(Catalog->TryGetArrayField(TEXT("buildings"),Items))for(const auto& Value:*Items)
                if(Value.IsValid()&&Value->Type==EJson::Object){const auto O=Value->AsObject();BuildingCatalog.Add(static_cast<int32>(Number(O,TEXT("id"))),O);}
            if(Catalog->TryGetArrayField(TEXT("infernoBuildings"),Items))for(const auto& Value:*Items)
                if(Value.IsValid()&&Value->Type==EJson::Object){const auto O=Value->AsObject();InfernoBuildingCatalog.Add(static_cast<int32>(Number(O,TEXT("id"))),O);}
            if(Catalog->TryGetArrayField(TEXT("monsters"),Items))for(const auto& Value:*Items)
                if(Value.IsValid()&&Value->Type==EJson::Object){const auto O=Value->AsObject();MonsterCatalog.Add(String(O,TEXT("id")),O);}
            WorkerSprite=Object(Object(Catalog,TEXT("sprites")),TEXT("worker"));
            InfernoWorkerSprite=Object(Object(Catalog,TEXT("sprites")),TEXT("inferno_worker"));
            CombatEffects=Object(Catalog,TEXT("effects"));
            CombatSounds=Object(Catalog,TEXT("combatSounds"));
        }
        else ReportPresentationError(TEXT("The local artwork catalog is missing or invalid."));
        TSharedPtr<FJsonObject> ChampionCatalog;
        if(Plugin.IsValid()&&FFileHelper::LoadFileToString(Json,*(Plugin->GetContentDir()/TEXT("Data/champions-art.json")))
            &&FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Json),ChampionCatalog)&&ChampionCatalog.IsValid())
        {
            const TArray<TSharedPtr<FJsonValue>>* Champions=nullptr;
            if(ChampionCatalog->TryGetArrayField(TEXT("champions"),Champions))for(const auto& Value:*Champions)
                if(Value.IsValid()&&Value->Type==EJson::Object)
                {const auto Art=Value->AsObject();ChampionArt.Add(String(Art,TEXT("id")),Art);}
            ChampionEffects=Object(ChampionCatalog,TEXT("effects"));
            ChampionLifecycle=Object(ChampionCatalog,TEXT("lifecycle"));
        }
        else ReportPresentationError(TEXT("The original champion artwork catalog is missing or invalid."));
        if(!Plugin.IsValid()||!FFileHelper::LoadFileToString(Json,*(Plugin->GetContentDir()/TEXT("Data/chaos-art.json")))
            ||!FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Json),ChaosArt)||!ChaosArt.IsValid())
            ReportPresentationError(TEXT("The original Chaos artwork catalog is missing or invalid."));
        if(!Plugin.IsValid()||!FFileHelper::LoadFileToString(Json,*(Plugin->GetContentDir()/TEXT("Data/inferno-monster-art.json")))
            ||!FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Json),InfernoMonsterArt)||!InfernoMonsterArt.IsValid())
            ReportPresentationError(TEXT("The original Inferno monster artwork metadata is missing or invalid."));
    }
    if(GetNetMode()!=NM_DedicatedServer) MakeGround();
}

void ABYMBoard::PostRegisterAllComponents()
{
    Super::PostRegisterAllComponents();
#if WITH_EDITOR
    // Display the actual terrain in an opened map, without starting accounts or simulation.
    if(!IsTemplate() && GetWorld() && GetWorld()->WorldType==EWorldType::Editor && !bBuildingEditorPreview)
    {
        TGuardValue<bool> Guard(bBuildingEditorPreview,true);
        InitializePresentation();
    }
#endif
}

void ABYMBoard::ReportPresentationError(const FString& Error)
{
    if(!PresentationError.IsEmpty()) return;
    PresentationError=Error;
    UE_LOG(LogTemp,Error,TEXT("Backyard Monsters NXT artwork: %s"),*Error);
}

void ABYMBoard::BeginPlay()
{
    Super::BeginPlay();
    InitializePresentation();
    if(GetNetMode()!=NM_DedicatedServer)
    {
        MakeGround();
        auto LoadMusic=[](const FString& Relative)->USoundWave*
        {
            USoundWave* Wave=LoadObject<USoundWave>(nullptr,*ABYMBoard::AssetObjectPath(Relative));
            if(Wave) Wave->bLooping=true;
            return Wave;
        };
        BuildingMusic=LoadMusic(TEXT("sounds/music/Music_Building.wav"));
        BattleMusic=LoadMusic(TEXT("sounds/music/Music_Attack.wav"));
        DefenseMusic=LoadMusic(TEXT("sounds/music/Music_UnderAttack.wav"));
        InfernoBuildingMusic=LoadMusic(TEXT("sounds/infernomusic/Music_IBuild.wav"));
        InfernoBattleMusic=LoadMusic(TEXT("sounds/infernomusic/Music_IAttack.wav"));
        InfernoDefenseMusic=LoadMusic(TEXT("sounds/infernomusic/Music_IDefense.wav"));
        SetMusicMode(TEXT("building"));
    }
}

UStaticMeshComponent* ABYMBoard::MakePlane(const FString& Key)
{
    if(FBYMSpriteVisual* Existing=Sprites.Find(Key)) return Existing->Mesh.Get();
    // Ground is opaque. Original artwork needs true alpha to retain antialiased
    // edges and the source's partially transparent multiply-shadow conversion.
    UMaterialInterface* BaseMaterial=Key==TEXT("ground_field")?SpriteMaterial.Get():AlphaSpriteMaterial.Get();
    if(!PlaneMesh||!BaseMaterial)
    {
        if(!bLoggedMissingMaterial)
        {
            UE_LOG(LogTemp,Error,TEXT("Backyard Monsters NXT: generated sprite material is missing. Run Backyard Monsters NXT > Setup All before cooking."));
            bLoggedMissingMaterial=true;
        }
        return nullptr;
    }
    // Editor previews must not be saved into the map or copied into PIE.
    UStaticMeshComponent* Mesh=NewObject<UStaticMeshComponent>(this,NAME_None,RF_Transient|RF_DuplicateTransient);
    Mesh->SetupAttachment(BoardRoot);
    Mesh->SetStaticMesh(PlaneMesh);
    Mesh->SetMobility(EComponentMobility::Movable);
    Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Mesh->SetCastShadow(false);
    Mesh->SetRenderCustomDepth(true);
    Mesh->SetCustomDepthStencilValue(1);
    Mesh->SetGenerateOverlapEvents(false);
    Mesh->RegisterComponent();
    if(GetWorld() && GetWorld()->IsGameWorld()) AddInstanceComponent(Mesh);
    UMaterialInstanceDynamic* MID=UMaterialInstanceDynamic::Create(BaseMaterial,this);
    MID->SetVectorParameterValue(TEXT("UVScale"),FLinearColor(1,1,0,0));
    MID->SetVectorParameterValue(TEXT("UVOffset"),FLinearColor(0,0,0,0));
    MID->SetVectorParameterValue(TEXT("SpriteTint"),FLinearColor::White);
    Mesh->SetMaterial(0,MID);
    FBYMSpriteVisual Entry; Entry.Mesh=Mesh; Entry.Material=MID;
    Sprites.Add(Key,Entry); VisualComponents.Add(Mesh);
    return Mesh;
}

void ABYMBoard::PutSprite(const FString& Key,const FString& Texture,const FVector& Location,const FVector2D& Size,const FLinearColor& Tint,bool bSmooth)
{
    UStaticMeshComponent* Mesh=MakePlane(Key); if(!Mesh) return;
    FBYMSpriteVisual& Entry=Sprites.FindChecked(Key);
    if(Entry.TexturePath!=Texture)
    {
        UTexture2D* Tex=nullptr;
        if(const TObjectPtr<UTexture2D>* Found=TextureCache.Find(Texture)) Tex=Found->Get();
        else
        {
            FString Path=AssetObjectPath(Texture);
            if(!Path.IsEmpty()) Tex=LoadObject<UTexture2D>(nullptr,*Path);
            // An unavailable original image is shown as a missing visual, never a fabricated replacement.
            TextureCache.Add(Texture,Tex);
        }
        Entry.TexturePath=Texture;
        // A reused effect/building may change its texture without changing its
        // descriptor pointer. The old sheet layout must not survive that swap.
        Entry.bAtlasReady=false;
        Entry.AtlasTexturePath.Empty();
        if(!Tex) ReportPresentationError(TEXT("Artwork texture could not be loaded: ")+Texture);
        Mesh->SetVisibility(Entry.bPresentationVisible&&Tex!=nullptr);
        if(Tex&&Entry.Material.IsValid()) Entry.Material->SetTextureParameterValue(TEXT("SpriteTexture"),Tex);
    }
    const bool bNewTarget=!Entry.Target.Equals(Location,.001f);
    if(bNewTarget||!Entry.bInitialized)
    {
        Entry.InterpolationStart=Entry.BasePosition;
        Entry.InterpolationElapsed=0.f;
        Entry.InterpolationDuration=SnapshotInterval;
        // Keep the gait through the final display frame and a small amount
        // of packet jitter. Never extrapolate past the received position.
        if(bSmooth&&Entry.bInitialized&&(Location-Entry.BasePosition).Size2D()>1.)
            Entry.WalkPoseUntil=AnimationClock+SnapshotInterval+.05f;
        else Entry.WalkPoseUntil=-1.f;
    }
    Entry.Target=Location;
    Entry.bMoving=bSmooth;
    if(!bSmooth||!Entry.bInitialized)
    {
        Entry.BasePosition=Location;
        Entry.InterpolationStart=Location;
        Mesh->SetRelativeLocation(Location);
    }
    if(!Entry.bInitialized||Entry.LastPlaneSize.X!=Size.X||Entry.LastPlaneSize.Y!=Size.Y)
    {
        Entry.LastPlaneSize=Size;
        Mesh->SetRelativeScale3D(FVector(Size.X/100.f,Size.Y/100.f,1));
    }
    Entry.bInitialized=true;
    // Use the displayed depth for travelling sprites. Setting the final
    // priority here and the interpolated one in Tick churned the render state.
    const int32 DepthOrder=SpriteSortPriority(Entry.BasePosition.Z);
    if(Entry.LastSortPriority!=DepthOrder)
    {
        Entry.LastSortPriority=DepthOrder;
        Mesh->SetTranslucentSortPriority(DepthOrder);
    }
    if(Entry.Material.IsValid()) Entry.Material->SetVectorParameterValue(TEXT("SpriteTint"),Tint);
}

float ABYMBoard::CalculateTerrainMargin(float CellSize)
{
    return FMath::Max(8192.f*FMath::Clamp(CellSize,20.f,1000.f)/20.f,20000.f);
}

FVector ABYMBoard::GridToLocal(const FVector2D& GridPoint,float Height) const
{
    // Original GRID.ToISO projects ground coordinates, not the already-rendered
    // artwork. Keep the yard centre unchanged for existing saves and cameras.
    return FVector((GridPoint.X-GridPoint.Y)*CellUnits+ProjectionBaseCells*CellUnits*.5,
        (GridPoint.X+GridPoint.Y)*CellUnits*.5,Height);
}

FVector ABYMBoard::GridToWorld(const FVector2D& GridPoint,float Height) const
{
    return GetActorTransform().TransformPosition(GridToLocal(GridPoint,Height));
}

FVector2D ABYMBoard::WorldToGrid(const FVector& WorldPoint) const
{
    const FVector Local=GetActorTransform().InverseTransformPosition(WorldPoint);
    const double ProjectedX=(Local.X-ProjectionBaseCells*CellUnits*.5)/CellUnits;
    const double ProjectedY=Local.Y/CellUnits;
    return FVector2D(ProjectedY+ProjectedX*.5,ProjectedY-ProjectedX*.5);
}

void ABYMBoard::PutBuildingSprite(const FString& Key,const TSharedPtr<FJsonObject>& Building,
    const FLinearColor& Tint,bool bPreview)
{
    const int32 Type=static_cast<int32>(Number(Building,TEXT("type")));
    const auto Definition=PresentationBuilding(Type);
    FString Texture=String(Building,TEXT("texture"),String(Definition,TEXT("texture")));
    const int32 Level=FMath::Max(1,static_cast<int32>(Number(Building,TEXT("level"),1)));
    const TArray<TSharedPtr<FJsonValue>>* Levels=nullptr;
    TSharedPtr<FJsonObject> LevelDefinition;
    if(Definition.IsValid()&&Definition->TryGetArrayField(TEXT("levels"),Levels)&&Levels->IsValidIndex(Level-1))
    {
        LevelDefinition=(*Levels)[Level-1]->AsObject();
        Texture=String(LevelDefinition,TEXT("texture"),Texture);
    }
    const double HP=Number(Building,TEXT("hp"),1);
    const double MaxHP=FMath::Max(1.,Number(Building,TEXT("maxHp"),HP));
    TSharedPtr<FJsonObject> Composite=Object(LevelDefinition,
        HP<=0?TEXT("destroyedComposite"):(HP<MaxHP*.5?TEXT("damagedComposite"):TEXT("composite")));
    if(!Composite.IsValid()) Composite=Object(LevelDefinition,TEXT("composite"));
    Texture=Composite.IsValid()?String(Composite,TEXT("texture"),Texture):String(LevelDefinition,TEXT("compositeTexture"),Texture);
    TSharedPtr<FJsonObject> Animation=HP>0&&!bPreview?Object(LevelDefinition,TEXT("animation")):nullptr;
    if(Type==140&&HP>=MaxHP*.5&&HP>0&&!bPreview)
    {
        const auto Relationships=Object(LevelDefinition,TEXT("mapRoomRelationshipAnimations"));
        const FString Relationship=String(LastYard,TEXT("mapRelationship"),TEXT("neutral"));
        Animation=Object(Relationships,*Relationship);
        if(!Animation.IsValid())Animation=Object(Relationships,TEXT("neutral"));
    }
    if(Animation.IsValid()&&HP<MaxHP*.5)
    {
        const auto Damaged=Object(Animation,TEXT("damaged"));
        // A damaged building must use its original damaged art. Never cover it
        // with the normal tower's animation when no damaged atlas exists.
        Animation=Damaged;
    }
    if(Animation.IsValid())Texture=String(Animation,TEXT("texture"),Texture);
    const bool bLayeredBuilding=Type==116||Type==133||Type==134||(bInfernoYard&&Type>=1&&Type<=4);
    const auto Layered=bLayeredBuilding&&HP>=MaxHP*.5&&HP>0&&!bPreview
        ?Object(LevelDefinition,TEXT("layeredAnimation")):nullptr;
    if(Layered.IsValid())
    {
        Composite=Object(Layered,TEXT("base"));
        Texture=String(Composite,TEXT("texture"),Texture);
        Animation.Reset();
    }
    const auto RailgunLayers=Type==118&&HP>0&&!bPreview
        ?Object(LevelDefinition,TEXT("railgunLayers")):nullptr;
    const auto RailgunVariant=Object(RailgunLayers,HP<MaxHP*.5?TEXT("damaged"):TEXT("normal"));
    if(RailgunVariant.IsValid())
    {
        // Source top/shadow stay beneath the independently aimed turret. A
        // flattened preview containing frame zero would leave a second gun.
        Composite=Object(RailgunVariant,TEXT("base"));
        Texture=String(Composite,TEXT("texture"),Texture);Animation.Reset();
    }
    const auto InfernoLayers=bInfernoYard&&HP>0&&!bPreview?Object(LevelDefinition,TEXT("infernoTowerLayers")):nullptr;
    const auto InfernoVariant=Object(InfernoLayers,HP<MaxHP*.5?TEXT("damaged"):TEXT("normal"));
    if(InfernoVariant.IsValid())
    {Composite=Object(InfernoVariant,TEXT("base"));Texture=String(Composite,TEXT("texture"),Texture);Animation.Reset();}
    if(Type==114&&HP>0&&!bPreview)
    {
        const auto CageArt=Object(LevelDefinition,TEXT("championCageComposites"));
        // Original cage opens while visiting/attacking. It has two authored
        // static layers, not an invented looping building animation.
        const bool bOpen=Boolean(LastYard,TEXT("championCageOpen"));
        const auto CageComposite=Object(CageArt,bOpen?TEXT("open"):TEXT("closed"));
        if(CageComposite.IsValid())
        {Composite=CageComposite;Texture=String(Composite,TEXT("texture"),Texture);Animation.Reset();}
    }
    const float Footprint=static_cast<float>(Number(Building,TEXT("size"),
        FMath::Max(1.,Number(Definition,TEXT("size"),100)/20.)));
    const double X=Number(Building,TEXT("x")),Y=Number(Building,TEXT("y"));
    UTexture2D* Image=TextureCache.FindRef(Texture).Get();
    const bool bRailgunBaseNeedsTextureBinding=Type==118&&!Image;
    if(!Image)
    {
        const FString Path=AssetObjectPath(Texture);
        if(!Path.IsEmpty()) Image=LoadObject<UTexture2D>(nullptr,*Path);
        if(Image) TextureCache.Add(Texture,Image);
    }
    const float PixelUnits=CellUnits/20.f;
    const auto Geometry=Animation.IsValid()?Animation:Composite;
    const float Width=Animation.IsValid()?Number(Animation,TEXT("frameWidth"))*PixelUnits:(Image?Image->GetSizeX()*PixelUnits:Footprint*CellUnits);
    const float Height=Animation.IsValid()?Number(Animation,TEXT("frameHeight"))*PixelUnits:(Image?Image->GetSizeY()*PixelUnits:Footprint*CellUnits);
    const double OffsetX=Geometry.IsValid()?Width*.5-Number(Geometry,TEXT("pivotX"))*PixelUnits:0.;
    const double OffsetY=Geometry.IsValid()?Height*.5-Number(Geometry,TEXT("pivotY"))*PixelUnits:0.;
    // BFOUNDATION.Setup anchors the image at ToISO(saved X,Y), the back corner
    // of its footprint. Composite offsets are already screen-space pixels.
    // Source depth sorting uses projected Y plus half the footprint, then X.
    const float Depth=static_cast<float>((X+Y+Footprint)*.5+(X-Y)*.0005);
    const FVector Anchor=GridToLocal(FVector2D(X,Y),(bPreview?28.f:10.f)+Depth*.02f);
    if(bRailgunBaseNeedsTextureBinding&&Image)
        if(auto* Visual=Sprites.Find(Key))Visual->TexturePath.Empty();
    // A newly available Railgun base must rebind its material even when the
    // asset path matches an earlier failed load. Turret/beam retries do this
    // in PutRailgunSprite; other existing building paths retain their behavior.
    PutSprite(Key,Texture,Anchor+FVector(OffsetX,OffsetY,0),FVector2D(Width,Height),Tint);
    SetAtlas(Key,Animation);
    if(FBYMSpriteVisual* Visual=Sprites.Find(Key))
    {
        Visual->RequestedState=TEXT("idle");
        Visual->ActivitySeed=GetTypeHash(Key);
        Visual->ActivityFrameStep=Type>=1&&Type<=4?FMath::Clamp(static_cast<int32>(Number(Building,TEXT("activityFrameStep"),1)),1,2):1;
        Visual->bActivityWorking=Boolean(Building,TEXT("working"))
            ||(Type==140&&HP>=MaxHP*.5&&HP>0&&Animation.IsValid());
        if(String(Animation,TEXT("mode"))==TEXT("resource_fill"))
        {
            const auto Wallet=Object(LastYard,TEXT("resources"));
            const double Total=Number(Wallet,TEXT("twigs"))+Number(Wallet,TEXT("pebbles"))
                +Number(Wallet,TEXT("putty"))+Number(Wallet,TEXT("goo"));
            const double Capacity=Number(LastYard,TEXT("storageCapacity"))*4.;
            const double Ratio=Capacity>0.?FMath::Clamp(Total/Capacity,0.,1.):0.;
            Visual->FillFrame=FMath::FloorToInt(Number(Animation,TEXT("fillFrameScale"),26)*Ratio);
        }
        UpdateSpriteFrame(*Visual,false);
    }
    if(bLayeredBuilding)PutLabBuildingLayers(Key,Layered,Anchor,Boolean(Building,TEXT("working")),Tint);
    if(Type==118)PutRailgunBuildingLayer(Key,RailgunVariant,Anchor,Tint);
    if(bInfernoYard&&(Type==129||Type==130||Type==132))PutInfernoTowerLayers(Key,InfernoVariant,Anchor,Tint);
}

void ABYMBoard::PutLabBuildingLayers(const FString& Key,const TSharedPtr<FJsonObject>& Layered,
    const FVector& Anchor,bool bWorking,const FLinearColor& Tint)
{
    const TArray<TSharedPtr<FJsonValue>>* LabAnimationLayers=nullptr;
    const bool bAvailable=Layered.IsValid()&&Layered->TryGetArrayField(TEXT("layers"),LabAnimationLayers);
    const float PixelUnits=CellUnits/20.f;
    for(int32 Index=0;Index<3;++Index)
    {
        const FString LayerKey=FString::Printf(TEXT("lab_layer_%d_%s"),Index,*Key);
        if(!bAvailable||!LabAnimationLayers->IsValidIndex(Index)||!(*LabAnimationLayers)[Index].IsValid()
            ||(*LabAnimationLayers)[Index]->Type!=EJson::Object)
        {ReleaseSprite(LayerKey);continue;}
        const auto Layer=(*LabAnimationLayers)[Index]->AsObject();
        const float Width=Number(Layer,TEXT("frameWidth")),Height=Number(Layer,TEXT("frameHeight"));
        const FVector Offset((Width*.5-Number(Layer,TEXT("pivotX")))*PixelUnits,
            (Height*.5-Number(Layer,TEXT("pivotY")))*PixelUnits,(Index+1)*.001f);
        PutSprite(LayerKey,String(Layer,TEXT("texture")),Anchor+Offset,FVector2D(Width,Height)*PixelUnits,Tint);
        SetAtlas(LayerKey,Layer);
        if(auto* Visual=Sprites.Find(LayerKey))
        {
            // The32/5/5 strips have independent source counters and initial
            // poses. Their existing clocks survive repeated snapshots.
            Visual->ActivitySeed=GetTypeHash(LayerKey);
            if(Visual->bActivityWorking&&!bWorking&&String(Layer,TEXT("jobStopBehavior"))==TEXT("reset_primary_to_zero"))
                Visual->ActivityClock=BYMBuildingAnimation::FClock();
            Visual->ActivityFrameStep=1;Visual->bActivityWorking=bWorking;
            Visual->RequestedState=TEXT("idle");
            UpdateSpriteFrame(*Visual,false);
        }
    }
}

void ABYMBoard::PutRailgunBuildingLayer(const FString& Key,const TSharedPtr<FJsonObject>& Variant,
    const FVector& Anchor,const FLinearColor& Tint)
{
    const FString TurretKey=TEXT("railgun_turret_")+Key;
    const auto Turret=Object(Variant,TEXT("turret"));
    if(!Turret.IsValid()){ReleaseSprite(TurretKey);return;}
    const float PixelUnits=CellUnits/20.f;
    const double Width=Number(Turret,TEXT("frameWidth")),Height=Number(Turret,TEXT("frameHeight"));
    const FVector Offset((Width*.5-Number(Turret,TEXT("pivotX")))*PixelUnits,
        (Height*.5-Number(Turret,TEXT("pivotY")))*PixelUnits,.001f);
    PutRailgunSprite(TurretKey,Turret,Anchor+Offset,FVector2D(Width,Height)*PixelUnits,Tint,0.f);
    if(auto* Visual=Sprites.Find(TurretKey))
    {
        Visual->bMonster=false;Visual->bAmbient=false;Visual->RequestedState=TEXT("idle");
        // Host supplies the source-quantized frame. It must not loop through
        // the32-column sheet or be remapped into31 uniform angle sectors.
        UpdateSpriteFrame(*Visual,false);
    }
}

void ABYMBoard::PutRailgunSprite(const FString& Key,const TSharedPtr<FJsonObject>& Art,
    const FVector& Position,const FVector2D& Size,const FLinearColor& Tint,float Angle)
{
    const FString Texture=String(Art,TEXT("texture"));if(Texture.IsEmpty())return;
    if(TextureCache.Contains(Texture)&&TextureCache.FindRef(Texture)==nullptr)
    {
        // A first snapshot may precede asset availability. Retry this local
        // visual without replaying the sound or restarting the source clock.
        TextureCache.Remove(Texture);
        if(auto* Visual=Sprites.Find(Key))Visual->TexturePath.Empty();
    }
    PutSprite(Key,Texture,Position,Size,Tint);SetAtlas(Key,Art);
    if(auto* Visual=Sprites.Find(Key))
    {
        Visual->bMonster=false;Visual->bAmbient=false;Visual->bPresentationVisible=true;
        if(Visual->Mesh.IsValid())Visual->Mesh->SetRelativeRotation(FRotator(0,Angle,0));
    }
}

void ABYMBoard::ApplyRailgunAims(const TSharedPtr<FJsonObject>& Battle)
{
    if(String(Battle,TEXT("phase"))==TEXT("completed"))ClearRailgunBeams();
    else PresentRailgunBeams();
    const TArray<TSharedPtr<FJsonValue>>* Defenses=nullptr;
    if(!Battle.IsValid()||!Battle->TryGetArrayField(TEXT("defenses"),Defenses)||!Defenses)return;
    for(const auto& Value:*Defenses)
    {
        if(!Value.IsValid()||Value->Type!=EJson::Object)continue;
        const auto Defense=Value->AsObject();const FString Id=String(Defense,TEXT("id"));
        const auto Building=Buildings.FindRef(Id);
        const double Aim=Number(Defense,TEXT("railgunAimFrame"),-1.);
        if(Number(Building,TEXT("type"))!=118.||Number(Building,TEXT("hp"))<=0.
            ||!FMath::IsFinite(Aim)||Aim<0.||Aim>30.||Aim!=FMath::FloorToInt(Aim))continue;
        if(auto* Visual=Sprites.Find(TEXT("railgun_turret_b_")+Id))
        {Visual->Facing=static_cast<int32>(Aim);UpdateSpriteFrame(*Visual,false);}
    }
}

void ABYMBoard::PresentRailgunShot(const TSharedPtr<FJsonObject>& Event,const TSharedPtr<FJsonObject>& Battle,
    float Age,int32& SoundsInBatch)
{
    if(!Event.IsValid()||!Battle.IsValid()||String(Battle,TEXT("phase"))==TEXT("completed")
        ||Boolean(Event,TEXT("restored"))||!FMath::IsFinite(Age)||Age<0.f
        ||Age>FMath::Max(.4f,SnapshotInterval+.15f)||Number(Event,TEXT("buildingType"))!=118.)return;
    const FString Id=String(Event,TEXT("id")),Actor=String(Event,TEXT("actor"));
    if(Id.IsEmpty()||Id.Len()>160||Actor.IsEmpty()||SeenRailgunShots.Contains(Id))return;
    const auto Building=Buildings.FindRef(Actor);
    if(Number(Building,TEXT("type"))!=118.||Number(Building,TEXT("hp"))<=0.||Number(Building,TEXT("level"))<=0.)return;
    for(const TCHAR* Field:{TEXT("muzzleX"),TEXT("muzzleY"),TEXT("beamEndX"),TEXT("beamEndY")})
        if(!Event->HasField(Field)||!FMath::IsFinite(Number(Event,Field)))return;
    const FVector2D Muzzle(Number(Event,TEXT("muzzleX")),Number(Event,TEXT("muzzleY")));
    const FVector2D End(Number(Event,TEXT("beamEndX")),Number(Event,TEXT("beamEndY")));
    const float PixelUnits=CellUnits/20.f;
    const FVector From=GridToLocal(Muzzle,20.f),To=GridToLocal(End,20.f);
    const FVector Anchor=GridToLocal(FVector2D(Number(Building,TEXT("x")),Number(Building,TEXT("y"))),20.f);
    // Beam geometry is already authoritative ISO geometry expressed as grid
    // points. Its far end legitimately extends beyond the defended yard.
    if(!FMath::IsFinite(From.X)||!FMath::IsFinite(From.Y)||!FMath::IsFinite(To.X)||!FMath::IsFinite(To.Y)
        ||FMath::Abs((To-From).Size2D()/PixelUnits-1600.)>.05
        ||FMath::Abs(From.X-Anchor.X)>.01||FMath::Abs(From.Y-Anchor.Y-15.f*PixelUnits)>.01)return;
    SeenRailgunShots.Add(Id);RailgunShotOrder.Add(Id);
    while(RailgunShotOrder.Num()>512){SeenRailgunShots.Remove(RailgunShotOrder[0]);RailgunShotOrder.RemoveAt(0);}
    for(int32 Index=RailgunBeams.Num()-1;Index>=0;--Index)
        if(RailgunBeams[Index].Actor==Actor)ReleaseRailgunBeam(Index);
    while(RailgunBeams.Num()>=8)ReleaseRailgunBeam(0);
    FBYMRailgunBeamVisual Beam;Beam.Id=Id;Beam.Actor=Actor;Beam.Muzzle=Muzzle;Beam.End=End;
    // Like other short source flashes, one fresh received shot gets a bounded
    // local display despite snapshot cadence. Old event tails stay silent.
    Beam.StartedAt=AnimationClock-(Age<=SnapshotInterval+.15f?0.f:Age);
    RailgunBeams.Add(Beam);PresentRailgunBeams();
    PlayCombatSound(TEXT("railgun1"),Battle,Age,SoundsInBatch);
}

bool ABYMBoard::DrawRailgunBeam(const FBYMRailgunBeamVisual& Beam)
{
    const auto Presentation=Object(PresentationBuilding(118),TEXT("combatPresentation"));
    const auto Orb=Object(Presentation,TEXT("railgunOrb")),Trail=Object(Presentation,TEXT("railgunTrail"));
    if(!Orb.IsValid()||!Trail.IsValid())return false;
    const float PixelUnits=CellUnits/20.f;
    const FVector From=GridToLocal(Beam.Muzzle,20.f),To=GridToLocal(Beam.End,20.01f);
    const float Angle=FMath::RadiansToDegrees(FMath::Atan2((To-From).Y,(To-From).X));
    bool bReady=true;
    for(int32 Index=0;Index<54;++Index)
    {
        const FString Key=FString::Printf(TEXT("railgun_fx_%s_%d"),*Beam.Id,Index);
        FLinearColor Tint=FLinearColor::White;FVector Position;FVector2D Size;float Rotation=0.f;
        const bool bLine=Index<4;
        if(bLine)
        {
            Position=(From+To)*.5;Position.Z+=Index*.001f;Rotation=Angle;
            // The original50 trails are collinear. Native planes merge them
            // into one white core and three soft blue bands, an explicit
            // approximation of Flash's per-segment5..7pixel GlowFilter.
            const float Width=Index==3?1.f:(7.f-Index*2.f);
            Size=FVector2D((To-From).Size2D(),Width*PixelUnits);
            if(Index<3){Tint=FLinearColor::FromSRGBColor(FColor(0,136,187,255));Tint.A=.12f+Index*.12f;}
        }
        else
        {
            Position=FMath::Lerp(From,To,static_cast<double>(Index-3)/50.);
            // Original source inserts each orb after its trail. Keep every
            // dot above all merged glow/core planes, including near the muzzle.
            Position.Z=FMath::Max(From.Z,To.Z)+.01f;
            const double Width=Number(Orb,TEXT("frameWidth")),Height=Number(Orb,TEXT("frameHeight"));
            Position+=FVector((Width*.5-Number(Orb,TEXT("pivotX")))*PixelUnits,
                (Height*.5-Number(Orb,TEXT("pivotY")))*PixelUnits,0);
            Size=FVector2D(Width,Height)*PixelUnits;
        }
        PutRailgunSprite(Key,bLine?Trail:Orb,Position,Size,Tint,Rotation);
        const auto* Visual=Sprites.Find(Key);
        bReady=bReady&&Visual&&Visual->bAtlasReady;
    }
    return bReady;
}

void ABYMBoard::PresentRailgunBeams()
{
    for(int32 Index=RailgunBeams.Num()-1;Index>=0;--Index)
    {
        auto& Beam=RailgunBeams[Index];const auto Building=Buildings.FindRef(Beam.Actor);
        const float Age=AnimationClock-Beam.StartedAt;
        if(Age>=.4f||Age<0.f||Number(Building,TEXT("type"))!=118.||Number(Building,TEXT("hp"))<=0.)
        {ReleaseRailgunBeam(Index);continue;}
        if(!Beam.bSpritesReady)Beam.bSpritesReady=DrawRailgunBeam(Beam);
        const int32 SourceFrame=FMath::Max(0,FMath::FloorToInt(Age*40.f+.00001f));
        const float Alpha=SourceFrame<=10?1.f:FMath::Max(0.f,1.f-(SourceFrame-10)*.2f);
        for(int32 Piece=0;Piece<54;++Piece)
        {
            if(auto* Visual=Sprites.Find(FString::Printf(TEXT("railgun_fx_%s_%d"),*Beam.Id,Piece)))
            {
                FLinearColor Tint=FLinearColor::White;
                if(Piece<3){Tint=FLinearColor::FromSRGBColor(FColor(0,136,187,255));Tint.A=.12f+Piece*.12f;}
                Tint.A*=Alpha;Visual->bPresentationVisible=Alpha>0.f;
                if(Visual->Material.IsValid())Visual->Material->SetVectorParameterValue(TEXT("SpriteTint"),Tint);
                if(Visual->Mesh.IsValid())Visual->Mesh->SetVisibility(Visual->bAtlasReady&&Visual->bPresentationVisible);
            }
        }
    }
}

void ABYMBoard::ReleaseRailgunBeam(int32 Index)
{
    if(!RailgunBeams.IsValidIndex(Index))return;
    const FString Id=RailgunBeams[Index].Id;
    for(int32 Piece=0;Piece<54;++Piece)ReleaseSprite(FString::Printf(TEXT("railgun_fx_%s_%d"),*Id,Piece));
    RailgunBeams.RemoveAt(Index);
}

void ABYMBoard::ClearRailgunBeams()
{
    while(!RailgunBeams.IsEmpty())ReleaseRailgunBeam(RailgunBeams.Num()-1);
    SeenRailgunShots.Empty();RailgunShotOrder.Empty();
}

void ABYMBoard::MakeGround()
{
    if(bGroundCreated||!SpriteMaterial) return;
    bGroundCreated=true;
    const FVector A=GridToLocal(FVector2D(YardBounds.Min.X,YardBounds.Max.Y),0);
    const FVector B=GridToLocal(FVector2D(YardBounds.Max.X,YardBounds.Min.Y),0);
    const double MinY=GridToLocal(FVector2D(YardBounds.Min.X,YardBounds.Min.Y),0).Y;
    const double MaxY=GridToLocal(FVector2D(YardBounds.Max.X,YardBounds.Max.Y),0).Y;
    // MAPBG composes a 1000 x 500 image; MAP repeats it without stretching its
    // already-projected pixels. Use the same 20-source-pixels-per-cell scale as
    // buildings and continue the terrain beyond the playable grid, like MAP's
    // 8192-pixel outer-ground frame. The world-unit minimum covers camera zoom.
    const float PixelUnits=CellUnits/20.f;
    const float Margin=GetTerrainMargin();
    const FVector2D GroundSize(B.X-A.X+2.f*Margin,MaxY-MinY+2.f*Margin);
    const FString Texture=bInfernoYard?TEXT("derived/inferno/terrain/lava_blended_tile.png"):TEXT("derived/terrain/grass_blended_tile.png");
    PutSprite(TEXT("ground_field"),Texture,FVector((A.X+B.X)*.5,(MinY+MaxY)*.5,-10),GroundSize,FLinearColor::White);
    FBYMSpriteVisual* Ground=Sprites.Find(TEXT("ground_field"));
    UTexture2D* Tile=TextureCache.FindRef(Texture).Get();
    if(Ground&&Ground->Material.IsValid()&&Tile&&Tile->GetSizeX()>0&&Tile->GetSizeY()>0)
    {
        const float TileWidth=Tile->GetSizeX()*PixelUnits;
        const float TileHeight=Tile->GetSizeY()*PixelUnits;
        Ground->Material->SetVectorParameterValue(TEXT("UVScale"),FLinearColor(GroundSize.X/TileWidth,GroundSize.Y/TileHeight,0,0));
        // Keep world zero at the same texture phase when server grid settings change.
        Ground->Material->SetVectorParameterValue(TEXT("UVOffset"),FLinearColor((A.X-Margin)/TileWidth,(MinY-Margin)/TileHeight,0,0));
    }
}

void ABYMBoard::SetAtlas(const FString& Key,const TSharedPtr<FJsonObject>& Data)
{
    FBYMSpriteVisual* Visual=Sprites.Find(Key); if(!Visual||!Visual->Material.IsValid()) return;
    if(Visual->bAtlasReady&&Visual->Atlas==Data&&Visual->AtlasTexturePath==Visual->TexturePath)return;
    Visual->PendingAtlas=Data;
    Visual->bAtlasReady=false;
    TryConfigureAtlas(*Visual,Data);
}

bool ABYMBoard::TryConfigureAtlas(FBYMSpriteVisual& Visual,TSharedPtr<FJsonObject> Data)
{
    if(!Visual.Material.IsValid())return false;
    // OutpostDefender swaps only its relationship light bitmap. Its source
    // frame number continues when ownership changes; do not restart that cycle.
    const bool bKeepRelationshipClock=String(Visual.Atlas,TEXT("activityGate"))==TEXT("relationship_light")
        &&String(Data,TEXT("activityGate"))==TEXT("relationship_light")
        &&static_cast<double>(Visual.Frames)==Number(Data,TEXT("frames"));
    // Never commit a descriptor pointer before initialization succeeds. An
    // asynchronously compiling texture can initially expose a default resource;
    // caching those dimensions used to permanently compress several poses into
    // one resident's quad while later residents initialized correctly.
    if(Data.IsValid())
    {
        UTexture2D* Texture=TextureCache.FindRef(Visual.TexturePath).Get();
        bool bTextureReady=Texture!=nullptr;
#if WITH_EDITOR
        // Async texture-compilation placeholders and this API are editor-only.
        // Retain the retry in the editor without referencing it in cooked games.
        if(bTextureReady)bTextureReady=!Texture->IsDefaultTexture();
#endif
        if(!bTextureReady)
        {
            if(Visual.Mesh.IsValid())Visual.Mesh->SetVisibility(false);
            return false;
        }
        // Exact original PNG dimensions also preserve trailing sheet padding.
        // GetSize is a compatibility fallback only, after the resource is ready.
        const double SheetWidth=Number(Data,TEXT("textureWidth"),Texture->GetSizeX());
        const double SheetHeight=Number(Data,TEXT("textureHeight"),Texture->GetSizeY());
        const auto ReadCount=[&Data](const TCHAR* Field,int32& Count)
        {
            const double Value=Number(Data,Field,0);
            if(!FMath::IsFinite(Value)||Value<0||Value>65536.)return false;
            if(Value!=static_cast<int32>(Value))return false;
            Count=static_cast<int32>(Value);return true;
        };
        int32 Columns=0,Rows=0,Frames=0,Directions=0;
        BYMSpriteAtlas::FLayout Layout;
        if(!ReadCount(TEXT("columns"),Columns)||!ReadCount(TEXT("rows"),Rows)
            ||!ReadCount(TEXT("frames"),Frames)||!ReadCount(TEXT("directions"),Directions)
            ||!BYMSpriteAtlas::MakeLayout(Number(Data,TEXT("frameWidth")),Number(Data,TEXT("frameHeight")),
                SheetWidth,SheetHeight,Columns,Rows,Frames,Layout))
        {
            if(Visual.Mesh.IsValid())Visual.Mesh->SetVisibility(false);
            ReportPresentationError(TEXT("Invalid sprite frame layout: ")+Visual.TexturePath);
            return false;
        }
        Visual.AtlasLayout=Layout;
        Visual.Columns=Layout.Columns;Visual.Rows=Layout.Rows;Visual.Frames=Layout.Frames;
        Visual.Directions=FMath::Clamp(Directions>0?Directions:Layout.Columns,1,Layout.Columns);
        Visual.bDirectional=String(Data,TEXT("layout")).Contains(TEXT("facing"))||Directions>1;
        Visual.FacingOffset=Number(Data,TEXT("sourceFacingOffsetDegrees"),0);
        Visual.FPS=FMath::Clamp(static_cast<float>(Number(Data,TEXT("fps"),12)),0.f,72.f);
        Visual.Material->SetVectorParameterValue(TEXT("UVScale"),FLinearColor(Layout.Scale.X,Layout.Scale.Y,0,0));
        Visual.Material->SetVectorParameterValue(TEXT("UVOffset"),FLinearColor(Layout.Inset.X,Layout.Inset.Y,0,0));
    }
    else
    {
        Visual.AtlasLayout=BYMSpriteAtlas::FLayout();
        Visual.Columns=1;Visual.Rows=1;Visual.Frames=1;Visual.Directions=1;
        Visual.bDirectional=false;Visual.FacingOffset=0;
        Visual.Material->SetVectorParameterValue(TEXT("UVScale"),FLinearColor(1,1,0,0));
        Visual.Material->SetVectorParameterValue(TEXT("UVOffset"),FLinearColor(0,0,0,0));
    }
    Visual.Atlas=Data;
    Visual.AtlasMode=String(Data,TEXT("mode"));
    Visual.LastAtlasFrame=INDEX_NONE;
    if(!bKeepRelationshipClock)Visual.ActivityClock=BYMBuildingAnimation::FClock();
    Visual.FillDisplayTick=-1;
    Visual.DisplayedFillFrame=0;
    Visual.ActivityFrames.Empty();
    const TArray<TSharedPtr<FJsonValue>>* SourceCycle=nullptr;
    if(Data.IsValid()&&Data->TryGetArrayField(TEXT("sourceFrameCycle"),SourceCycle))
        for(const auto& FrameValue:*SourceCycle)
            if(FrameValue.IsValid()&&FrameValue->Type==EJson::Number)
                Visual.ActivityFrames.Add(FMath::Clamp(static_cast<int32>(FrameValue->AsNumber()),0,Visual.Frames-1));
    Visual.PendingAtlas.Reset();
    Visual.AtlasTexturePath=Visual.TexturePath;
    Visual.bAtlasReady=true;
    Visual.DisplayedState.Empty();Visual.AnimationFrames.Empty();
    if(Visual.Mesh.IsValid())Visual.Mesh->SetVisibility(Visual.bPresentationVisible&&TextureCache.FindRef(Visual.TexturePath)!=nullptr);
    return true;
}

void ABYMBoard::SetAnimation(FBYMSpriteVisual& Visual,const FString& State)
{
    if(Visual.DisplayedState==State)return;
    const FString PreviousState=Visual.DisplayedState;
    Visual.DisplayedState=State;
    // ChampionBase keeps one frameNumber across walking, idle and attacks.
    // Do not reset the source clock at every server snapshot or pose change.
    Visual.AnimationStartedAt=Visual.bChampion?Visual.ChampionClockStartedAt:
        (Visual.bMonster&&State==TEXT("attack")?Visual.AttackStartedAt:AnimationClock);
    Visual.AnimationFrames.Empty();
    Visual.LoopStartFrame=0;
    Visual.bLoop=true;
    const auto Animation=Object(Object(Visual.Atlas,TEXT("animations")),*State);
    const TArray<TSharedPtr<FJsonValue>>* Frames=nullptr;
    if(Visual.bMonster)
    {
        // The original sheets have explicit state rows. Facing columns are
        // never played as an animation; many source monsters have one pose.
        if(Animation.IsValid()&&Animation->TryGetArrayField(TEXT("rows"),Frames))
            for(const auto& V:*Frames)if(V.IsValid()&&V->Type==EJson::Number)
                Visual.AnimationFrames.Add(FMath::Clamp(static_cast<int32>(V->AsNumber()),0,Visual.Rows-1));
        if(Visual.AnimationFrames.IsEmpty())Visual.AnimationFrames.Add(0);
        Visual.FPS=FMath::Clamp(static_cast<float>(Number(Animation,TEXT("fps"),Number(Visual.Atlas,TEXT("fps"),0))),0.f,72.f);
        Visual.bLoop=Boolean(Animation,TEXT("loop"),true);
    }
    else if(Visual.Atlas.IsValid())
    {
        const bool bFiring=String(Visual.Atlas,TEXT("mode"))==TEXT("firing");
        const bool bCooling=bFiring&&(State==TEXT("cool")||(State==TEXT("idle")&&PreviousState==TEXT("attack")));
        const bool bCharging=bFiring&&State==TEXT("charge");
        if(bCooling)
            for(int32 Frame=FMath::Clamp(Visual.CoolingStartFrame,0,Visual.Frames-1);Frame<Visual.Frames;++Frame)
                Visual.AnimationFrames.Add(Frame);
        const TCHAR* Field=bCharging?TEXT("startFrames"):(State==TEXT("attack")?TEXT("attackFrames"):TEXT("idleFrames"));
        if(Visual.Atlas->TryGetArrayField(Field,Frames))
            for(const auto& V:*Frames)if(V.IsValid()&&V->Type==EJson::Number)
                Visual.AnimationFrames.Add(FMath::Clamp(static_cast<int32>(V->AsNumber()),0,Visual.Columns*Visual.Rows-1));
        if(Visual.AnimationFrames.IsEmpty())
        {
            if(bFiring)Visual.AnimationFrames.Add(0);
            else for(int32 Frame=0;Frame<Visual.Frames;++Frame)Visual.AnimationFrames.Add(Frame);
        }
        Visual.FPS=FMath::Clamp(static_cast<float>(Number(Visual.Atlas,bCooling?TEXT("endFps"):TEXT("fps"),12)),0.f,72.f);
        Visual.bLoop=!bCooling&&!bCharging&&Boolean(Visual.Atlas,TEXT("loop"),true);
    }
}

void ABYMBoard::UpdateSpriteFrame(FBYMSpriteVisual& Visual,bool bTravelling)
{
    if(!Visual.Material.IsValid()||Visual.bCatapultFrame||Visual.bExplicitFrame)return;
    if(!Visual.bAtlasReady&&Visual.PendingAtlas.IsValid())TryConfigureAtlas(Visual,Visual.PendingAtlas);
    if(!Visual.bAtlasReady||!Visual.Atlas.IsValid())return;
    // An atlas often advances at 12 Hz while the board ticks at 60 Hz.
    // Preserve its source clock and submit a new material value only on a
    // real frame change. TryConfigureAtlas invalidates this cache on swaps.
    const auto ShowFrame=[&Visual](int32 FrameColumn,int32 FrameRow)
    {
        const int32 FrameId=FrameRow*Visual.Columns+FrameColumn;
        if(Visual.LastAtlasFrame==FrameId)return;
        Visual.LastAtlasFrame=FrameId;
        const FVector2D Offset=BYMSpriteAtlas::FrameOffset(Visual.AtlasLayout,FrameColumn,FrameRow);
        Visual.Material->SetVectorParameterValue(TEXT("UVOffset"),FLinearColor(Offset.X,Offset.Y,0,0));
    };
    const FString& AtlasMode=Visual.AtlasMode;
    if(AtlasMode==TEXT("juicer"))
    {
        const int32 Frame=FMath::Clamp(Visual.JuicerFrame,0,Visual.Frames-1);
        ShowFrame(Frame%Visual.Columns,Frame/Visual.Columns);
        return;
    }
    if(AtlasMode==TEXT("bunker_door"))
    {
        const double Phase=BYMBuildingAnimation::BunkerDoorPhase(Visual.BunkerDoorPhase,
            FMath::Max(0.,BunkerClock-Visual.BunkerDoorClock),Visual.bBunkerDoorOpening,Visual.bBunkerDoorMoving);
        const int32 Frame=BYMBuildingAnimation::BunkerDoorFrame(Phase,Visual.Frames);
        ShowFrame(Frame%Visual.Columns,Frame/Visual.Columns);
        return;
    }
    if(AtlasMode==TEXT("activity")||AtlasMode==TEXT("resource_fill"))
    {
        int32 Frame=Visual.FillFrame;
        if(AtlasMode==TEXT("activity"))
        {
            const int32 CycleLength=FMath::Max(1,Visual.ActivityFrames.Num());
            const bool bRandom=Boolean(Visual.Atlas,TEXT("sourceRandomStart"));
            const int32 StartFrames=FMath::Clamp(static_cast<int32>(Number(Visual.Atlas,TEXT("sourceRandomStartFrames"),FMath::Max(1,CycleLength-2))),1,CycleLength);
            const int32 PhaseCount=FMath::Clamp(static_cast<int32>(Number(Visual.Atlas,TEXT("sourceDisplayPhaseCount"),1)),1,40);
            const int32 Ordinal=BYMBuildingAnimation::SelectFrame(Visual.ActivityClock,AnimationClock,
                Number(Visual.Atlas,TEXT("sourceDisplayHz"),40),
                static_cast<int32>(Number(Visual.Atlas,TEXT("fastTickDivisor"),3)),
                static_cast<int32>(Number(Visual.Atlas,TEXT("slowTickDivisor"),10)),CycleLength,
                Visual.bActivityWorking,bHasBattle||!Residents.IsEmpty(),
                String(Visual.Atlas,TEXT("pausedFrameBehavior"))==TEXT("reset"),
                bRandom?static_cast<int32>(Visual.ActivitySeed%StartFrames):0,
                static_cast<int32>(Visual.ActivitySeed%PhaseCount),Visual.ActivityFrameStep);
            Frame=Visual.ActivityFrames.IsValidIndex(Ordinal)?Visual.ActivityFrames[Ordinal]:0;
        }
        else
        {
            const double DisplayHz=FMath::Clamp(Number(Visual.Atlas,TEXT("sourceDisplayHz"),40),1.,120.);
            const int64 FillTick=static_cast<int64>(FMath::Max(0.,static_cast<double>(AnimationClock))*DisplayHz);
            const int64 RefreshTicks=FMath::Clamp(static_cast<int64>(Number(Visual.Atlas,TEXT("refreshDisplayTicks"),3)),static_cast<int64>(1),static_cast<int64>(120));
            if(Visual.FillDisplayTick<0||FillTick<Visual.FillDisplayTick||FillTick/RefreshTicks>Visual.FillDisplayTick/RefreshTicks)
            {
                Visual.DisplayedFillFrame=Visual.FillFrame;
                Visual.FillDisplayTick=FillTick;
            }
            Frame=Visual.DisplayedFillFrame;
        }
        Frame=FMath::Clamp(Frame,0,Visual.Frames-1);
        ShowFrame(Frame%Visual.Columns,Frame/Visual.Columns);
        return;
    }
    if(Visual.bMonster)
    {
        // MonsterBase.render uses screen/isometric _xd/_yd, while BTOWER.Rotate
        // uses logical coordinates. Do not infer facing from interpolated mesh
        // locations: pivots and snapshot latency would turn sprites incorrectly.
        const FVector2D Heading(Visual.LogicalFacing.X-Visual.LogicalFacing.Y,
            (Visual.LogicalFacing.X+Visual.LogicalFacing.Y)*.5);
        const double Angle=FMath::Fmod(FMath::RadiansToDegrees(FMath::Atan2(Heading.Y,Heading.X))+Visual.FacingOffset+360.,360.);
        Visual.Facing=FMath::FloorToInt(Angle/360.*Visual.Directions)%Visual.Directions;
        if(Visual.bLabSpinning)
        {
            const double SpinProgress=FMath::Clamp((BunkerClock-Visual.LabReceivedAt)/FMath::Max(.01,static_cast<double>(SnapshotInterval)),0.,1.);
            const double Spin=FMath::Fmod(FMath::Lerp(Visual.LabSpinStartDegrees,Visual.LabSpinDegrees,SpinProgress)+Visual.FacingOffset+360.,360.);
            Visual.Facing=FMath::Clamp(FMath::FloorToInt(Spin/360.*Visual.Directions),0,Visual.Directions-1);
        }
    }
    FString State=Visual.RequestedState;
    if(Visual.DeathStartedAt>=0)State=TEXT("death");
    else if(Visual.bMonster&&!Visual.bAmbient)
    {
        // PutMonsterSprite also samples immediately upon packet receipt,
        // before Tick computes travel. Do not reset the walk strip to idle on
        // each such sample. A stopped or stale unit still exits walk promptly.
        if(Visual.bMoving&&State==TEXT("walk")&&AnimationClock<Visual.WalkPoseUntil)bTravelling=true;
        State=BYMLabPresentation::MonsterPose(State,Visual.bLabCloaked,bTravelling);
    }
    SetAnimation(Visual,State);
    if(Visual.EffectDuration>0.f)
    {
        // Delayed texture readiness must not restart a projectile's timeline
        // or discard smoke's lifetime-selected frame rate.
        Visual.AnimationStartedAt=Visual.EffectStartedAt;
        if(String(Visual.Atlas,TEXT("animationMode"))==TEXT("particle_life_selects_frame"))
            Visual.FPS=Visual.Frames/Visual.EffectDuration;
    }
    const int32 Count=Visual.AnimationFrames.Num();
    const int32 Tick=FMath::Max(0,FMath::FloorToInt((AnimationClock-Visual.AnimationStartedAt)*Visual.FPS));
    const int32 LoopStart=FMath::Clamp(Visual.LoopStartFrame,0,FMath::Max(0,Count-1));
    const int32 Index=Count>0?(Visual.bLoop&&Tick>=Count?LoopStart+(Tick-LoopStart)%(Count-LoopStart):FMath::Min(Tick,Count-1)):0;
    int32 Column=0,Row=0;
    if(Visual.bMonster)
    {
        Column=FMath::Clamp(Visual.Facing,0,Visual.Columns-1);
        Row=Count>0?Visual.AnimationFrames[Index]:0;
    }
    else
    {
        const int32 Frame=AtlasMode==TEXT("directional")
            ?FMath::Clamp(Visual.Facing,0,Visual.Columns*Visual.Rows-1)
            :(Count>0?Visual.AnimationFrames[Index]:0);
        Column=Frame%Visual.Columns;Row=Frame/Visual.Columns;
    }
    ShowFrame(Column,Row);
}

void ABYMBoard::PutMonsterSprite(const FString& Key,const FString& Type,const FVector2D& Position,
    const FVector2D& Facing,const FString& State,bool bSmooth,bool bAmbient)
{
    const auto Definition=MonsterCatalog.FindRef(Type);if(!Definition.IsValid())return;
    const auto Sprite=Object(Definition,TEXT("sprite"));
    const float Width=Number(Sprite,TEXT("frameWidth"),Number(Definition,TEXT("frameWidth"),32));
    const float Height=Number(Sprite,TEXT("frameHeight"),Number(Definition,TEXT("frameHeight"),32));
    const float PixelUnits=CellUnits/20.f;
    const FVector Offset((Width*.5-Number(Sprite,TEXT("pivotX"),Width*.5))*PixelUnits,
        (Height*.5-Number(Sprite,TEXT("pivotY"),Height*.5))*PixelUnits,0);
    const float Depth=(Position.X+Position.Y)*.5f+(Position.X-Position.Y)*.0005f;
    PutSprite(Key,String(Definition,TEXT("texture")),GridToLocal(Position,10.01f+Depth*.02f)+Offset,
        FVector2D(Width,Height)*PixelUnits,FLinearColor::White,bSmooth);
    SetAtlas(Key,Sprite.IsValid()?Sprite:Definition);
    if(FBYMSpriteVisual* Visual=Sprites.Find(Key))
    {
        Visual->bMonster=true;Visual->bChampion=false;Visual->bAmbient=bAmbient;Visual->RequestedState=State;
        const auto Hover=Object(Object(Definition,TEXT("presentation")),TEXT("hover"));
        Visual->HoverAmplitude=Number(Hover,TEXT("amplitudePixels"));
        Visual->HoverBaseOffset=Number(Hover,TEXT("baseOffsetPixels"));
        Visual->HoverScale=1.f;
        Visual->HoverAngularSpeed=Number(Hover,TEXT("angularSpeedRadiansPerSecond"));
        if(!Facing.IsNearlyZero())Visual->LogicalFacing=Facing.GetSafeNormal();
        UpdateSpriteFrame(*Visual,false);
    }
    if(Type==TEXT("IC5")||Type==TEXT("C16"))
    {
        // CreepBase shadow bitmap (52x50) is registered at (-21,-16);
        // SpriteData offset is (26-15,36-10), then the 31x20 plane is centered.
        PutSprite(TEXT("s_")+Key,TEXT("monsters/flyingshadow.png"),
            GridToLocal(Position,.02f)+FVector(5.5,20,0)*PixelUnits,
            FVector2D(31,20)*PixelUnits,FLinearColor::White);
        SetAtlas(TEXT("s_")+Key,nullptr);
        if(auto* Visual=Sprites.Find(Key))Visual->ShadowOffset=FVector(5.5*PixelUnits-Offset.X,20*PixelUnits-Offset.Y,0);
    }
    if(Type==TEXT("C15"))
    {
        // Zafreeti's original separate shadow stays on the ground while its
        // body is raised by CreepBase's altitude/graphic offset.
        PutSprite(TEXT("s_")+Key,TEXT("monsters/zafreeti-shadow.png"),GridToLocal(Position,.02f),
            FVector2D(48,32)*PixelUnits,FLinearColor::White);
        SetAtlas(TEXT("s_")+Key,nullptr);
    }
}

void ABYMBoard::PutChampionSprite(const FString& Key,const FString& Type,int32 Level,const FVector2D& Position,
    const FVector2D& Facing,const FString& State,bool bSmooth,bool bAmbient)
{
    const auto Definition=ChampionArt.FindRef(Type);
    const TArray<TSharedPtr<FJsonValue>>* Levels=nullptr;
    if(!Definition.IsValid()||!Definition->TryGetArrayField(TEXT("levels"),Levels)||!Levels->IsValidIndex(Level-1))
    {ReleaseSprite(Key);return;}
    const auto LevelArt=(*Levels)[Level-1]->AsObject();const auto Atlas=Object(LevelArt,TEXT("sprite"));
    const double Width=Number(Atlas,TEXT("frameWidth")),Height=Number(Atlas,TEXT("frameHeight"));
    if(!Atlas.IsValid()||!FMath::IsFinite(Position.X)||!FMath::IsFinite(Position.Y)||Width<=0.||Height<=0.)
    {ReleaseSprite(Key);return;}
    const FString Texture=String(LevelArt,TEXT("texture"),String(Atlas,TEXT("texture")));
    // Retrying a previously unavailable/compiling asset must also rebind the
    // material; committing its name alone caused the old resident atlas bug.
    UTexture2D* Image=TextureCache.FindRef(Texture).Get();
    if(!Image)
    {
        const FString Path=AssetObjectPath(Texture);if(!Path.IsEmpty())Image=LoadObject<UTexture2D>(nullptr,*Path);
        if(Image){TextureCache.Add(Texture,Image);if(auto* Old=Sprites.Find(Key))Old->TexturePath.Empty();}
    }
    const float PixelUnits=CellUnits/20.f;
    const FVector Offset((Width*.5-Number(Atlas,TEXT("pivotX")))*PixelUnits,
        (Height*.5-Number(Atlas,TEXT("pivotY")))*PixelUnits,0);
    const float Depth=(Position.X+Position.Y)*.5f+(Position.X-Position.Y)*.0005f;
    const bool bNew=!Sprites.Contains(Key);
    PutSprite(Key,Texture,GridToLocal(Position,10.011f+Depth*.02f)+Offset,
        FVector2D(Width,Height)*PixelUnits,FLinearColor::White,bSmooth);
    SetAtlas(Key,Atlas);
    if(auto* Visual=Sprites.Find(Key))
    {
        Visual->bMonster=true;Visual->bChampion=true;Visual->bAmbient=bAmbient;
        Visual->RequestedState=State;Visual->bPresentationVisible=true;Visual->DeathStartedAt=-1.f;
        if(bNew)Visual->ChampionClockStartedAt=AnimationClock;
        if(!Facing.IsNearlyZero())Visual->LogicalFacing=Facing.GetSafeNormal();
        Visual->HoverScale=1.f;Visual->HoverAmplitude=0;Visual->HoverBaseOffset=0;Visual->HoverAngularSpeed=0;
        if(Type==TEXT("G3")&&Level>=3&&!bAmbient)
        {
            // ChampionBase replaces graphic.y while flying: -144 + 10*sin(frame/50).
            // Subtract its level's ground offset only once, leaving the body pivot intact.
            Visual->HoverBaseOffset=Number(Atlas,TEXT("pivotY"))-144.f;
            Visual->HoverAmplitude=10.f;Visual->HoverAngularSpeed=72.f/50.f;
        }
        Visual->ShadowOffset=FVector(-Offset.X+5.f*PixelUnits,-Offset.Y+10.f*PixelUnits,0);
        UpdateSpriteFrame(*Visual,false);
    }
    if(Type==TEXT("G3")&&Level>=3)
    {
        // Source bigshadow copy offset (2,20) plus champion child (-21,-26)
        // gives image top-left (-19,-6), not the centre of the flying raster.
        PutSprite(TEXT("s_")+Key,TEXT("monsters/zafreeti-shadow.png"),
            GridToLocal(Position,.02f)+FVector(5.f*PixelUnits,10.f*PixelUnits,0),
            FVector2D(48,32)*PixelUnits,FLinearColor::White);
        SetAtlas(TEXT("s_")+Key,nullptr);
    }
    else ReleaseSprite(TEXT("s_")+Key);
}

void ABYMBoard::ClearChampionResident()
{
    if(!ChampionResident.Key.IsEmpty())ReleaseSprite(ChampionResident.Key);
    ChampionResident=FBYMChampionResidentVisual();
}

void ABYMBoard::UpdateChampionResident(const TSharedPtr<FJsonObject>& Yard)
{
    const auto Champion=Object(Yard,TEXT("champion"));
    const FString Id=String(Champion,TEXT("id")),Type=String(Champion,TEXT("type"));
    TSharedPtr<FJsonObject> Cage;
    for(const auto& Pair:Buildings)
        if(Number(Pair.Value,TEXT("type"))==114.&&Number(Pair.Value,TEXT("hp"))>0.
            &&Number(Pair.Value,TEXT("level"),1)>0.){Cage=Pair.Value;break;}
    // Public champion belongs only to the displayed yard. It never consumes an
    // ordinary resident slot or survives a scouting/combat/freeze transition.
    if(bHasBattle||String(Yard,TEXT("id"))!=CurrentYard||!Cage.IsValid()||Id.IsEmpty()
        ||IsChampionTravelling(Id)
        ||!ChampionArt.Contains(Type)||Number(Champion,TEXT("hp"))<=0.)
    {ClearChampionResident();return;}
    const FString Key=TEXT("champion_resident_")+CurrentYard+TEXT(":")+Id;
    const FVector2D Origin(Number(Cage,TEXT("x")),Number(Cage,TEXT("y")));
    if(ChampionResident.Key!=Key||ChampionResident.Type!=Type||ChampionResident.Cage!=String(Cage,TEXT("id"))
        ||ChampionResident.CageOrigin.X!=Origin.X||ChampionResident.CageOrigin.Y!=Origin.Y)
    {
        ClearChampionResident();ChampionResident.Key=Key;ChampionResident.Type=Type;
        ChampionResident.Cage=String(Cage,TEXT("id"));ChampionResident.CageOrigin=Origin;
        ChampionResident.Random.Initialize(GetTypeHash(Key));
        // CHAMPIONCAGE.PointInCage uses logical Rect(40,40,40,40) source pixels.
        ChampionResident.Position=Origin+FVector2D(2.+ChampionResident.Random.FRandRange(0.f,1.f)*2.,2.+ChampionResident.Random.FRandRange(0.f,1.f)*2.);
        ChampionResident.Target=ChampionResident.Position;
    }
    ChampionResident.Level=FMath::Clamp(static_cast<int32>(Number(Champion,TEXT("level"),1)),1,6);
    ChampionResident.SourcePenSpeedPixelsPerSecond=FMath::Clamp(
        static_cast<float>(Number(Champion,TEXT("sourcePenSpeedPixelsPerSecond"),12)),0.f,1000.f);
    PutChampionSprite(Key,Type,ChampionResident.Level,ChampionResident.Position,ChampionResident.Facing,
        ChampionResident.bMoving?TEXT("walk"):TEXT("idle"),false,true);
}

void ABYMBoard::PresentChampionResident(float DeltaSeconds)
{
    if(bHasBattle||ChampionResident.Key.IsEmpty())return;
    auto& Resident=ChampionResident;
    // Original pen movement runs at 72 Hz. After the first 240 source ticks,
    // each tick has a 1/150 chance of selecting a new PointInCage destination.
    // Advancing a bounded local clock keeps this independent of rendering FPS.
    constexpr double SourceStep=1./72.;
    Resident.SourceAccumulator+=FMath::Clamp(DeltaSeconds,0.f,.25f);
    while(Resident.SourceAccumulator>=SourceStep)
    {
        Resident.SourceAccumulator-=SourceStep;
        Resident.SourceTicks=FMath::Min(Resident.SourceTicks+1,1000);
        if(Resident.SourceTicks>240&&Resident.Random.RandRange(0,149)==1)
        {
            Resident.Target=Resident.CageOrigin+FVector2D(2.+Resident.Random.FRandRange(0.f,1.f)*2.,2.+Resident.Random.FRandRange(0.f,1.f)*2.);
            Resident.bMoving=true;
        }
        if(!Resident.bMoving)continue;
        const FVector2D Difference=Resident.Target-Resident.Position;
        const double Distance=Difference.Size();
        Resident.Facing=Difference.IsNearlyZero()?Resident.Facing:Difference.GetSafeNormal();
        const FVector2D Projected(Resident.Facing.X-Resident.Facing.Y,(Resident.Facing.X+Resident.Facing.Y)*.5);
        // The host includes the exact current evolution and daily food bonus.
        // Source pixels are already isometric; do not double-project the speed.
        const double Step=Resident.SourcePenSpeedPixelsPerSecond/20./FMath::Max(.5,Projected.Size())*SourceStep*((YardStoreCombatMask&4)?1.5:1.);
        if(Distance<=Step){Resident.Position=Resident.Target;Resident.bMoving=false;}
        else Resident.Position+=Resident.Facing*Step;
    }
    PutChampionSprite(Resident.Key,Resident.Type,Resident.Level,Resident.Position,Resident.Facing,
        Resident.bMoving?TEXT("walk"):TEXT("idle"),false,true);
}

bool ABYMBoard::IsChampionTravelling(const FString& Id) const
{
    if(Id.IsEmpty())return false;
    for(const auto& Pair:ChampionJourneys)
        if(Pair.Value.Kind!=TEXT("feed")&&Pair.Value.Champion==Id)return true;
    return false;
}

bool ABYMBoard::ChampionJourneyBuildingMatches(const TSharedPtr<FJsonObject>& Captured) const
{
    const auto Current=Buildings.FindRef(String(Captured,TEXT("building")));
    return Captured.IsValid()&&Current.IsValid()&&Number(Current,TEXT("hp"))>0.
        &&Number(Current,TEXT("level"))>0.&&Number(Current,TEXT("type"))==Number(Captured,TEXT("type"))
        &&FMath::Abs(Number(Current,TEXT("x"))-Number(Captured,TEXT("x")))<.001
        &&FMath::Abs(Number(Current,TEXT("y"))-Number(Captured,TEXT("y")))<.001;
}

bool ABYMBoard::PlanChampionJourney(const FVector2D& Start,const FVector2D& Target,double Speed,
    TArray<BYMWorkerMovement::FRoutePoint>& Route) const
{
    if(!FMath::IsFinite(Speed)||Speed<=0.||Speed>2000.)return false;
    TArray<FIntRect> Occupied;
    for(const auto& Pair:Buildings)
    {
        const auto B=Pair.Value;const int32 Type=static_cast<int32>(Number(B,TEXT("type")));
        if(Type==17||Type==18||Type==24||Type==117||Number(B,TEXT("hp"))<=0.)continue;
        const double X=Number(B,TEXT("x")),Y=Number(B,TEXT("y"));
        bool bFootprint=false;const TArray<TSharedPtr<FJsonValue>>* Rectangles=nullptr;
        const auto Def=PresentationBuilding(Type);
        if(Def.IsValid()&&Def->TryGetArrayField(TEXT("collisionFootprints"),Rectangles))
            for(const auto& Value:*Rectangles)
            {
                if(!Value.IsValid()||Value->Type!=EJson::Array)continue;
                const auto& R=Value->AsArray();if(R.Num()!=4)continue;
                const double Left=X+(R[1]->AsNumber()+R[0]->AsNumber()*.5)/20.;
                const double Top=Y+(R[1]->AsNumber()-R[0]->AsNumber()*.5)/20.;
                const double Width=R[2]->AsNumber()/20.,Height=R[3]->AsNumber()/20.;
                if(Width<=0.||Height<=0.)continue;
                Occupied.Add(FIntRect(FMath::FloorToInt(Left),FMath::FloorToInt(Top),
                    FMath::CeilToInt(Left+Width),FMath::CeilToInt(Top+Height)));bFootprint=true;
            }
        if(!bFootprint)
        {
            const double Size=FMath::Max(1.,Number(B,TEXT("size"),1));
            Occupied.Add(FIntRect(FMath::FloorToInt(X),FMath::FloorToInt(Y),FMath::CeilToInt(X+Size),FMath::CeilToInt(Y+Size)));
        }
    }
    // Reuse NXT's bounded weighted route planner, retaining building footprints
    // and ignoring wall blocks. Retiming removes worker acceleration and hops;
    // this is a grid adaptation, not a port of Flash PATHING's exact solver.
    double Duration=0.;
    if(!BYMWorkerMovement::PlanRoute(Start,Target,YardBounds,Occupied,Route,Duration)||Route.IsEmpty())return false;
    double At=0.;
    for(int32 Index=0;Index<Route.Num();++Index)
    {
        if(Index>0)
        {
            const FVector2D D=Route[Index].Position-Route[Index-1].Position;
            At+=FVector2D(D.X-D.Y,(D.X+D.Y)*.5).Size()*20./Speed;
        }
        Route[Index].AtSeconds=At;Route[Index].bHop=false;
    }
    return At<=300.;
}

void ABYMBoard::ClearChampionLifecycle()
{
    TArray<FString> Keys;ChampionJourneys.GetKeys(Keys);
    for(const FString& Key:Keys)ReleaseSprite(Key);
    ChampionJourneys.Empty();ChampionJuiceCycles.Empty();SeenChampionLifecycle.Empty();ChampionLifecycleOrder.Empty();
    ChampionLifecycleServerTime=0.;ChampionLifecycleSnapshotClock=0.;ChampionLifecycleBaselineAt=0.;ChampionLifecycleLastPresentedTime=0.;bChampionLifecycleBaseline=false;
    for(auto& Effect:EffectPool)
        if(Effect.ProjectileIdentity==TEXT("champion_lifecycle"))
        {
            Effect.bActive=false;
            if(auto* Visual=Sprites.Find(Effect.Key))
            {Visual->bPresentationVisible=false;if(Visual->Mesh.IsValid())Visual->Mesh->SetVisibility(false);}
        }
}

void ABYMBoard::UpdateChampionLifecycle(const TSharedPtr<FJsonObject>& Root,const TSharedPtr<FJsonObject>& Yard,double ServerTime)
{
    const auto Champions=Object(Root,TEXT("champions"));
    const TArray<TSharedPtr<FJsonValue>>* Events=nullptr;
    if(bHasBattle||CurrentYard.IsEmpty()||String(Root,TEXT("selfId"))!=CurrentYard
        ||String(Yard,TEXT("id"))!=CurrentYard||!FMath::IsFinite(ServerTime)
        ||!Champions.IsValid()||!Champions->TryGetArrayField(TEXT("presentationEvents"),Events))
    {ClearChampionLifecycle();return;}
    if(bChampionLifecycleBaseline&&ServerTime<ChampionLifecycleServerTime)return;
    const bool bFirst=!bChampionLifecycleBaseline;
    if(bFirst){bChampionLifecycleBaseline=true;ChampionLifecycleBaselineAt=ServerTime;}
    if(bFirst||ServerTime>ChampionLifecycleServerTime)
    {ChampionLifecycleServerTime=ServerTime;ChampionLifecycleSnapshotClock=BunkerClock;}
    TSet<FString> IncomingResidents;
    const TArray<TSharedPtr<FJsonValue>>* Roster=nullptr;
    if(Yard->TryGetArrayField(TEXT("residentRoster"),Roster))
        for(const auto& Value:*Roster)if(Value.IsValid()&&Value->Type==EJson::Object)
            IncomingResidents.Add(TEXT("r_")+CurrentYard+TEXT(":")+String(Value->AsObject(),TEXT("id")));
    const auto IsoDelta=[](double X,double Y){return FVector2D((X*.5+Y)/20.,(Y-X*.5)/20.);};
    int32 Inspected=0;
    for(const auto& Value:*Events)
    {
        if(++Inspected>16)break;
        if(!Value.IsValid()||Value->Type!=EJson::Object)continue;
        const auto Event=Value->AsObject();const FString EventId=String(Event,TEXT("id"));
        if(EventId.IsEmpty()||SeenChampionLifecycle.Contains(EventId))continue;
        SeenChampionLifecycle.Add(EventId);ChampionLifecycleOrder.Add(EventId);
        while(ChampionLifecycleOrder.Num()>256)
        {SeenChampionLifecycle.Remove(ChampionLifecycleOrder[0]);ChampionLifecycleOrder.RemoveAt(0);}
        const double At=Number(Event,TEXT("at"),-1.);
        // Baseline events are never replayed on login/scouting return. Repeated
        // and delayed snapshots cannot restart an already displayed sequence.
        if(bFirst||!FMath::IsFinite(At)||At<ChampionLifecycleBaselineAt||At>ServerTime+.001||ServerTime-At>=120.)continue;
        const FString Kind=String(Event,TEXT("kind")),Id=String(Event,TEXT("champion")),Type=String(Event,TEXT("type"));
        const auto Source=Object(Event,TEXT("source")),Target=Object(Event,TEXT("target"));
        if(Id.IsEmpty()||!ChampionArt.Contains(Type)||!ChampionJourneyBuildingMatches(Source)||!ChampionJourneyBuildingMatches(Target))continue;
        const FVector2D SourceOrigin(Number(Source,TEXT("x")),Number(Source,TEXT("y")));
        const FVector2D TargetOrigin(Number(Target,TEXT("x")),Number(Target,TEXT("y")));
        FRandomStream Random(static_cast<int32>(GetTypeHash(CurrentYard+EventId)));
        if(Kind==TEXT("feed"))
        {
            const TArray<TSharedPtr<FJsonValue>>* Food=nullptr;const TArray<TSharedPtr<FJsonValue>>* Housing=nullptr;
            if(!Event->TryGetArrayField(TEXT("food"),Food)||!Event->TryGetArrayField(TEXT("housing"),Housing))continue;
            FVector2D Destination=TargetOrigin+FVector2D(3,3);
            if(ChampionResident.Key==TEXT("champion_resident_")+CurrentYard+TEXT(":")+Id)Destination=ChampionResident.Position;
            TArray<TSharedPtr<FJsonObject>> Houses;
            for(const auto& House:*Housing)if(House.IsValid()&&House->Type==EJson::Object&&ChampionJourneyBuildingMatches(House->AsObject()))Houses.Add(House->AsObject());
            int32 Ordinal=0,ActiveFood=0;
            for(const auto& Pair:ChampionJourneys)if(Pair.Value.Kind==TEXT("feed"))++ActiveFood;
            for(const auto& EntryValue:*Food)
            {
                if(!EntryValue.IsValid()||EntryValue->Type!=EJson::Object)continue;
                const auto Entry=EntryValue->AsObject();const FString FoodType=String(Entry,TEXT("type"));
                if(!MonsterCatalog.Contains(FoodType))continue;
                const int32 Count=FMath::Clamp(static_cast<int32>(Number(Entry,TEXT("count"))),0,64);
                TArray<FString> Candidates;Residents.GetKeys(Candidates);
                Candidates.Sort([&](const FString& A,const FString& B)
                {const bool KeepA=IncomingResidents.Contains(A),KeepB=IncomingResidents.Contains(B);return KeepA!=KeepB?!KeepA:A<B;});
                for(int32 Index=0;Index<Count&&ActiveFood<64&&ChampionJourneys.Num()<72;++Index)
                {
                    FString ExistingKey;FVector2D Start=SourceOrigin+FVector2D(3,3);TSharedPtr<FJsonObject> StartBuilding=Source;
                    for(const FString& Key:Candidates)
                        if(const auto* Existing=Residents.Find(Key))
                            if(Existing->Type==FoodType&&Existing->Walker.bInitialized)
                            {ExistingKey=Key;Start=Existing->Walker.Position;break;}
                    if(ExistingKey.IsEmpty())
                    {
                        if(Houses.IsEmpty())continue;
                        StartBuilding=Houses[Random.RandRange(0,Houses.Num()-1)];
                        Start=FVector2D(Number(StartBuilding,TEXT("x")),Number(StartBuilding,TEXT("y")))
                            +IsoDelta(Random.FRandRange(-60.f,75.f),Random.FRandRange(65.f,115.f));
                    }
                    FBYMChampionJourneyVisual Journey;Journey.Kind=Kind;Journey.Champion=Id;Journey.Type=FoodType;
                    Journey.Level=FMath::Clamp(static_cast<int32>(Number(Entry,TEXT("level"),1)),1,10);
                    Journey.SourceBuilding=StartBuilding;Journey.TargetBuilding=Target;Journey.StartedAt=At;
                    Journey.Goo=FMath::Max(0.,Number(Entry,TEXT("goo")));Journey.bFlying=Boolean(Entry,TEXT("flying"));
                    if(!PlanChampionJourney(Start,Destination,Number(Entry,TEXT("speed")),Journey.Route))continue;
                    Journey.TravelSeconds=Journey.Route.Last().AtSeconds;
                    const FString Key=TEXT("champion_journey_")+CurrentYard+TEXT(":")+EventId+FString::Printf(TEXT(":%d"),Ordinal++);
                    // The original consumes visible residents first. Move the
                    // mesh and its clock, while the new host roster alone decides
                    // which ordinary residents remain after consumption.
                    if(!ExistingKey.IsEmpty())
                    {
                        if(auto* ExistingVisual=Sprites.Find(ExistingKey))
                        {FBYMSpriteVisual Moved=*ExistingVisual;Sprites.Remove(ExistingKey);Sprites.Add(Key,MoveTemp(Moved));}
                        const FString OldShadow=TEXT("s_")+ExistingKey;
                        if(auto* Shadow=Sprites.Find(OldShadow))
                        {FBYMSpriteVisual Moved=*Shadow;Sprites.Remove(OldShadow);Sprites.Add(TEXT("s_")+Key,MoveTemp(Moved));}
                        Residents.Remove(ExistingKey);
                    }
                    ChampionJourneys.Add(Key,MoveTemp(Journey));++ActiveFood;
                }
            }
        }
        else if(Kind==TEXT("freeze")||Kind==TEXT("thaw")||Kind==TEXT("release"))
        {
            FVector2D Start=SourceOrigin+FVector2D(3,3);
            const FString ResidentKey=TEXT("champion_resident_")+CurrentYard+TEXT(":")+Id;
            if(ChampionResident.Key==ResidentKey)Start=ChampionResident.Position;
            TArray<FString> OldKeys;ChampionJourneys.GetKeys(OldKeys);
            for(const FString& OldKey:OldKeys)
                if(ChampionJourneys.FindChecked(OldKey).Kind!=TEXT("feed")&&ChampionJourneys.FindChecked(OldKey).Champion==Id)
                {
                    const auto& Previous=ChampionJourneys.FindChecked(OldKey);
                    Start=BYMWorkerMovement::SampleRoute(Previous.Route,FMath::Max(0.,ServerTime-Previous.StartedAt-Previous.TakeoffSeconds)).Position;
                    ReleaseSprite(OldKey);ChampionJourneys.Remove(OldKey);
                }
            if(ChampionJourneys.Num()>=72)continue;
            FBYMChampionJourneyVisual Journey;Journey.Kind=Kind;Journey.Champion=Id;Journey.Type=Type;
            Journey.Level=FMath::Clamp(static_cast<int32>(Number(Event,TEXT("level"),1)),1,6);
            Journey.SourceBuilding=Source;Journey.TargetBuilding=Target;Journey.StartedAt=At;Journey.bFlying=Boolean(Event,TEXT("flying"));
            FVector2D Destination;
            if(Kind==TEXT("thaw"))
            {
                Start=SourceOrigin+IsoDelta(0,80);
                // Flash's changeModeCage accidentally uses its previous house
                // for the waypoint. Return to the actual Cage door in NXT.
                Destination=TargetOrigin+IsoDelta(50,60);
                Journey.LandingSeconds=Journey.bFlying?Number(Object(ChampionLifecycle,TEXT("thaw")),TEXT("flyingLandingSeconds"),1.2):0.;
            }
            else
            {
                const FVector2D Delta=Start-TargetOrigin;
                Destination=TargetOrigin+IsoDelta(FMath::Clamp((Delta.X-Delta.Y)*20.,0.,80.),FMath::Clamp((Delta.X+Delta.Y)*10.,0.,80.));
                if(Kind==TEXT("release")&&Journey.bFlying)
                {Journey.TakeoffSeconds=Number(Object(ChampionLifecycle,TEXT("release")),TEXT("flyingTakeoffSeconds"),2.);Journey.LandingSeconds=Number(Object(ChampionLifecycle,TEXT("release")),TEXT("flyingLandingSeconds"),.9);}
            }
            if(!PlanChampionJourney(Start,Destination,Number(Event,TEXT("sourceSpeedPixelsPerSecond")),Journey.Route))continue;
            Journey.TravelSeconds=Journey.Route.Last().AtSeconds;
            const FString Key=TEXT("champion_journey_")+CurrentYard+TEXT(":")+EventId;
            if(ChampionResident.Key==ResidentKey)
            {
                if(auto* ExistingVisual=Sprites.Find(ResidentKey))
                {FBYMSpriteVisual Moved=*ExistingVisual;Sprites.Remove(ResidentKey);Sprites.Add(Key,MoveTemp(Moved));}
                ReleaseSprite(TEXT("s_")+ResidentKey);ChampionResident=FBYMChampionResidentVisual();
            }
            ChampionJourneys.Add(Key,MoveTemp(Journey));
        }
    }
    // Reconcile cosmetic journeys against the final state of this snapshot,
    // including multiple accepted commands sharing the same host timestamp.
    const auto CurrentChampion=Object(Yard,TEXT("champion"));
    const FString CurrentChampionId=String(CurrentChampion,TEXT("id"));
    TArray<FString> JourneyKeys;ChampionJourneys.GetKeys(JourneyKeys);
    for(const FString& Key:JourneyKeys)
    {
        auto* Journey=ChampionJourneys.Find(Key);if(!Journey||Journey->Kind==TEXT("feed"))continue;
        const bool bNowActive=Journey->Champion==CurrentChampionId;
        if((Journey->Kind==TEXT("thaw")&&!bNowActive)||(Journey->Kind!=TEXT("thaw")&&bNowActive))
        {ChampionJourneys.Remove(Key);ReleaseSprite(Key);continue;}
        if(Journey->Kind==TEXT("thaw"))
        {
            Journey->Level=FMath::Clamp(static_cast<int32>(Number(CurrentChampion,TEXT("level"),Journey->Level)),1,6);
            Journey->bFlying=Journey->Type==TEXT("G3")&&Journey->Level>=3;
            Journey->LandingSeconds=Journey->bFlying?Number(Object(ChampionLifecycle,TEXT("thaw")),TEXT("flyingLandingSeconds"),1.2):0.;
        }
    }
    PresentChampionLifecycle();
}

void ABYMBoard::PresentChampionLifecycle()
{
    if(bHasBattle||!bChampionLifecycleBaseline)return;
    const double Now=FMath::Max(ChampionLifecycleLastPresentedTime,ChampionLifecycleServerTime+BunkerClock-ChampionLifecycleSnapshotClock);
    ChampionLifecycleLastPresentedTime=Now;
    const double EffectGrace=FMath::Clamp(static_cast<double>(GetDefault<UBYMSettings>()->YardSnapshotIntervalSeconds),.1,5.)+.15;
    TArray<FString> Keys;ChampionJourneys.GetKeys(Keys);
    Keys.Sort([&](const FString& A,const FString& B)
    {
        const auto& JA=ChampionJourneys.FindChecked(A);const auto& JB=ChampionJourneys.FindChecked(B);
        const double AtA=JA.StartedAt+JA.TakeoffSeconds+JA.TravelSeconds+JA.LandingSeconds;
        const double AtB=JB.StartedAt+JB.TakeoffSeconds+JB.TravelSeconds+JB.LandingSeconds;
        return AtA==AtB?A<B:AtA<AtB;
    });
    for(const FString& Key:Keys)
    {
        auto* Found=ChampionJourneys.Find(Key);if(!Found)continue;
        const FBYMChampionJourneyVisual& Journey=*Found;
        const double Age=FMath::Max(0.,Now-Journey.StartedAt);
        if(!ChampionJourneyBuildingMatches(Journey.SourceBuilding)||!ChampionJourneyBuildingMatches(Journey.TargetBuilding)||Age>305.)
        {ChampionJourneys.Remove(Key);ReleaseSprite(Key);continue;}
        const double TravelAge=FMath::Clamp(Age-Journey.TakeoffSeconds,0.,Journey.TravelSeconds);
        const auto Sample=BYMWorkerMovement::SampleRoute(Journey.Route,TravelAge);
        const double ArrivalAt=Journey.StartedAt+Journey.TakeoffSeconds+Journey.TravelSeconds+Journey.LandingSeconds;
        const bool bArrived=Now>=ArrivalAt;
        if(bArrived)
        {
            FBYMChampionJourneyVisual Completed=MoveTemp(*Found);
            ChampionJourneys.Remove(Key);ReleaseSprite(Key);
            if(Completed.Kind==TEXT("feed")&&Now-ArrivalAt<=EffectGrace)
            {
                const auto Sacrifice=Object(Object(ChampionLifecycle,TEXT("food")),TEXT("sacrifice"));
                SpawnChampionLifecycleGiblets(Sample.Position,FMath::Clamp(static_cast<int32>(Completed.Goo/Number(Sacrifice,TEXT("gooDivisor"),400)),0,98),
                    Number(Sacrifice,TEXT("scale"),.8),Number(Sacrifice,TEXT("distance"),100),Number(Sacrifice,TEXT("height"),36),GetTypeHash(Key));
            }
            else if(Completed.Kind==TEXT("thaw"))
            {
                UpdateChampionResident(LastYard);
                if(ChampionResident.Key==TEXT("champion_resident_")+CurrentYard+TEXT(":")+Completed.Champion)
                {ChampionResident.Position=Sample.Position;ChampionResident.Target=Sample.Position;ChampionResident.Facing=Sample.Facing;ChampionResident.bMoving=false;}
            }
            else if(Completed.Kind==TEXT("release")&&Now-ArrivalAt<=6.)
            {
                const FString BuildingId=String(Completed.TargetBuilding,TEXT("building"));
                FBYMChampionJuiceVisual Cycle;
                const auto* Previous=ChampionJuiceCycles.Find(BuildingId);
                if(Previous)Cycle=*Previous;
                if(const auto* Ordinary=JuicerActivities.Find(BuildingId))
                {
                    // Ordinary blending can run after a champion's cosmetic
                    // cycle. A newer actual machine activity supersedes that
                    // retained idle phase instead of replaying the old one.
                    const bool bNewOrdinaryActivity=Ordinary->Clock.SoundSequence>Cycle.OrdinarySoundSequence
                        ||Ordinary->Clock.GibSequence>Cycle.OrdinaryGibSequence
                        ||Ordinary->Clock.PendingBlend>Cycle.OrdinaryPendingBlend;
                    if(!Previous||(Cycle.Clock.PendingBlend==0&&Cycle.Clock.NextFrame<=2&&bNewOrdinaryActivity))Cycle.Clock=Ordinary->Clock;
                    Cycle.OrdinarySoundSequence=Ordinary->Clock.SoundSequence;Cycle.OrdinaryGibSequence=Ordinary->Clock.GibSequence;
                    Cycle.OrdinaryPendingBlend=Ordinary->Clock.PendingBlend;
                }
                Cycle.Building=Completed.TargetBuilding;Cycle.StartedAt=ArrivalAt;Cycle.LastPresentedAt=Now;Cycle.Seed=GetTypeHash(Key);
                // Retain the source's copy-before-increment phase. The first
                // cycle begins at frame2; later idle cycles begin at frame0 and
                // can emit the original juice cue instead of being reset silent.
                Cycle.PresentedSound=Cycle.Clock.SoundSequence;Cycle.PresentedGibs=Cycle.Clock.GibSequence;
                const double QueueAt=FMath::Max(ArrivalAt,Cycle.Clock.DisplayTick>=0?Cycle.Clock.DisplayTick/20.:ArrivalAt);
                BYMBuildingAnimation::QueueJuicer(Cycle.Clock,QueueAt,70);
                if(Now-ArrivalAt>EffectGrace)
                {
                    BYMBuildingAnimation::AdvanceJuicer(Cycle.Clock,Now);
                    Cycle.PresentedSound=Cycle.Clock.SoundSequence;Cycle.PresentedGibs=Cycle.Clock.GibSequence;
                }
                ChampionJuiceCycles.Add(BuildingId,MoveTemp(Cycle));
            }
            continue;
        }
        const bool Moving=Age>=Journey.TakeoffSeconds&&Age<Journey.TakeoffSeconds+Journey.TravelSeconds;
        if(Journey.Kind==TEXT("feed"))PutMonsterSprite(Key,Journey.Type,Sample.Position,Sample.Facing,Moving?TEXT("walk"):TEXT("idle"),false,true);
        else
        {
            PutChampionSprite(Key,Journey.Type,Journey.Level,Sample.Position,Sample.Facing,Moving?TEXT("walk"):TEXT("idle"),false,true);
            if(auto* Visual=Sprites.Find(Key))
            {
                // A caged flyer remains grounded while freezing. Thaw starts
                // aloft; release has the source two-second takeoff and landing.
                double FlightBlend=Journey.bFlying&&Journey.Kind!=TEXT("freeze")?1.:0.;
                if(Journey.TakeoffSeconds>0.&&Age<Journey.TakeoffSeconds)
                    FlightBlend*=1.-FMath::Cos(Age/Journey.TakeoffSeconds*PI*.5);
                const double LandingAge=Age-Journey.TakeoffSeconds-Journey.TravelSeconds;
                if(Journey.LandingSeconds>0.&&LandingAge>0.)FlightBlend*=1.-FMath::Sin(FMath::Clamp(LandingAge/Journey.LandingSeconds,0.,1.)*PI*.5);
                // Use the same original airborne graphic.y as combat, at every
                // evolution pivot. Blend to the actual ground pose rather than
                // reproducing Flash's competing tween/tickState offset snap.
                Visual->HoverBaseOffset=Number(Visual->Atlas,TEXT("pivotY"))-144.f;
                Visual->HoverAmplitude=10.f;Visual->HoverAngularSpeed=72.f/50.f;
                Visual->HoverScale=static_cast<float>(FlightBlend);
            }
        }
    }
    if(AnimationClock-SoundWindowStartedAt>=1.f){SoundWindowStartedAt=AnimationClock;CombatSoundsInWindow=0;}
    int32 SoundsInBatch=0;
    ChampionJuiceCycles.GetKeys(Keys);
    for(const FString& Id:Keys)
    {
        auto* Cycle=ChampionJuiceCycles.Find(Id);if(!Cycle)continue;
        if(!ChampionJourneyBuildingMatches(Cycle->Building))
        {ChampionJuiceCycles.Remove(Id);continue;}
        BYMBuildingAnimation::AdvanceJuicer(Cycle->Clock,Now);
        if(Now-Cycle->StartedAt>6.)
        {
            // Preserve only the resting machine phase for a future release.
            // The normal authoritative Juicer presentation owns its idle frame.
            Cycle->PresentedSound=Cycle->Clock.SoundSequence;Cycle->PresentedGibs=Cycle->Clock.GibSequence;Cycle->LastPresentedAt=Now;
            continue;
        }
        if(Now-Cycle->LastPresentedAt>EffectGrace)
        {Cycle->PresentedSound=Cycle->Clock.SoundSequence;Cycle->PresentedGibs=Cycle->Clock.GibSequence;}
        Cycle->LastPresentedAt=Now;
        if(Cycle->Clock.PendingBlend==0&&Cycle->Clock.NextFrame<=2)
            if(const auto* Ordinary=JuicerActivities.Find(Id))
                if(Ordinary->Clock.SoundSequence>Cycle->OrdinarySoundSequence||Ordinary->Clock.GibSequence>Cycle->OrdinaryGibSequence
                    ||Ordinary->Clock.PendingBlend>Cycle->OrdinaryPendingBlend)continue;
        if(auto* Visual=Sprites.Find(TEXT("b_")+Id))
        {Visual->JuicerFrame=BYMBuildingAnimation::JuicerFrame(Cycle->Clock,Visual->Frames);UpdateSpriteFrame(*Visual,false);}
        if(Cycle->Clock.SoundSequence>Cycle->PresentedSound)PlayCombatSound(TEXT("juice"),nullptr,0.f,SoundsInBatch);
        if(Cycle->Clock.GibSequence>Cycle->PresentedGibs)
        {
            const auto Definition=Object(ChampionLifecycle,TEXT("release"));
            const auto Building=Buildings.FindRef(Id);const int32 Level=FMath::Clamp(static_cast<int32>(Number(Building,TEXT("level"),1)),1,3);
            const int32 Count=FMath::Clamp(static_cast<int32>(Cycle->Clock.LastGibCount*(Level==3?1.4:(Level==2?1.2:1.))),0,98);
            SpawnChampionLifecycleGiblets(FVector2D(Number(Building,TEXT("x"))+.6,Number(Building,TEXT("y"))+.6),Count,
                Number(Definition,TEXT("gibletScale"),2),Number(Definition,TEXT("gibletDistance"),1000),28,Cycle->Seed);
        }
        Cycle->PresentedSound=Cycle->Clock.SoundSequence;Cycle->PresentedGibs=Cycle->Clock.GibSequence;
    }
}

void ABYMBoard::SpawnChampionLifecycleGiblets(const FVector2D& Position,int32 Count,float Scale,float Distance,float Height,uint32 Seed)
{
    const auto Definition=Object(CombatEffects,TEXT("juicerGiblet"));if(!Definition||Count<=0)return;
    int32 Active=0;for(const auto& Effect:EffectPool)if(Effect.bActive&&Effect.bGiblet)++Active;
    if(Active>=20)return;
    Count=FMath::Clamp(Count,0,98);Scale=FMath::Clamp(Scale,.1f,2.f);Distance=FMath::Clamp(Distance,0.f,1000.f);
    const FString Texture=String(Definition,TEXT("texture"));if(Texture.IsEmpty())return;
    const float PixelUnits=CellUnits/20.f;
    const float Width=Number(Definition,TEXT("frameWidth"),6),HeightPixels=Number(Definition,TEXT("frameHeight"),6);
    const FVector Offset((Width*.5-Number(Definition,TEXT("pivotX"),2.55))*PixelUnits*Scale,
        (HeightPixels*.5-Number(Definition,TEXT("pivotY"),2.8))*PixelUnits*Scale,0);
    const FVector Anchor=GridToLocal(Position,20.f);FRandomStream Random(static_cast<int32>(Seed));
    for(int32 Index=0;Index<Count;++Index)
    {
        int32 Slot=INDEX_NONE;
        for(int32 I=0;I<EffectPool.Num();++I)if(!EffectPool[I].bActive){Slot=I;break;}
        if(Slot==INDEX_NONE&&EffectPool.Num()<128)Slot=EffectPool.AddDefaulted();
        if(Slot==INDEX_NONE)break;
        float Radius=Random.FRandRange(Distance*.2f,Distance);if(Random.FRand()<=.3f)Radius*=1.5f;
        const float Angle=Random.FRandRange(0.f,360.f);
        const float X=FMath::Cos(Angle)*Radius,Y=FMath::Sin(Angle)*Radius;
        const FVector Start=Anchor+FVector(Random.FRandRange(-3.f,3.f)*PixelUnits,Random.FRandRange(-2.f,2.f)*PixelUnits,0)+Offset;
        auto& Effect=EffectPool[Slot];Effect.Key=FString::Printf(TEXT("fx_%d"),Slot);
        Effect.Start=Start;Effect.End=Start+FVector((X-Y)*PixelUnits,((X+Y)*.5f+Height)*PixelUnits,0);
        Effect.StartedAt=AnimationClock+Index*.01f;Effect.Duration=FMath::Max(.3f,FMath::Sqrt(Radius*.3f)*.2f);
        Effect.bProjectile=true;Effect.bGiblet=true;Effect.bInfernoDirt=false;Effect.bActive=true;Effect.FollowTarget.Empty();
        Effect.ProjectileIdentity=TEXT("champion_lifecycle");Effect.Tint=FLinearColor::White;Effect.AlphaDivisorPerFrame=1.f;
        PutSprite(Effect.Key,Texture,Effect.Start,FVector2D(Width,HeightPixels)*PixelUnits*Scale,FLinearColor::White);
        SetAtlas(Effect.Key,Definition);
        if(auto* Visual=Sprites.Find(Effect.Key))
        {
            Visual->bMonster=false;Visual->bAmbient=false;Visual->EffectStartedAt=Effect.StartedAt;
            Visual->EffectDuration=Effect.Duration;Visual->RequestedState=TEXT("idle");Visual->DisplayedState.Empty();Visual->bPresentationVisible=Index==0;
            if(Visual->Mesh.IsValid()){Visual->Mesh->SetVisibility(Index==0&&Visual->bAtlasReady);Visual->Mesh->SetRelativeRotation(FRotator::ZeroRotator);}
        }
    }
}

void ABYMBoard::ApplyChampionAura(const FString& Key,const TSharedPtr<FJsonObject>& Monster)
{
    if(auto* Visual=Sprites.Find(Key))
        Visual->bChampionAura=Number(Monster,TEXT("hp"))>0.
            &&!String(Monster,TEXT("championAuraSource")).IsEmpty()
            &&(Number(Monster,TEXT("championAuraSpeed"),1)>1.||Number(Monster,TEXT("championAuraArmor"))>0.);
}

void ABYMBoard::PresentChampionAuras()
{
    // Flash Enrage uses GlowFilter(0xff32ff,.6,8,8,4,3). The native flat-sprite
    // renderer approximates its soft edge with eight offset samples of the
    // SAME original atlas frame. This is not a fabricated aura/range-ring asset.
    // Gather first: PutSprite may grow the map and invalidate its iterators.
    TArray<FString> Parents;
    for(const auto& Pair:Sprites)
    {
        // Keep recipients requiring cleanup, too. Most units have no glow.
        // Previously every unbuffed unit built and released eight nonexistent
        // child keys on every frame, plus a shadow lookup for each child.
        const auto& V=Pair.Value;
        if(!V.bMonster)continue;
        const bool bResident=Pair.Key.StartsWith(TEXT("r_"))||Pair.Key.StartsWith(TEXT("champion_resident_"));
        if(!bResident&&!Pair.Key.StartsWith(TEXT("m_"))&&!Pair.Key.StartsWith(TEXT("d_")))continue;
        if(V.bHasAuraSamples||V.bChampionAura||(bResident?(!bHasBattle&&YardStoreCombatMask!=0):V.StoreCombatMask!=0))
            Parents.Add(Pair.Key);
    }
    if(Parents.IsEmpty())return;
    // A 200-unit default invasion must not allocate 1600 extra meshes. Keep
    // at most eight stable recipient identities (64 simple sample quads).
    // This is solely a local renderer budget; every server buff still applies.
    Parents.Sort([this](const FString& A,const FString& B)
    {
        // Preserve Enrage's existing recipients before spending the shared
        // 64-quad budget on Store glows. No second effect pool is allocated.
        const auto* First=Sprites.Find(A);const auto* Second=Sprites.Find(B);
        const bool FirstAura=First&&First->bChampionAura,SecondAura=Second&&Second->bChampionAura;
        return FirstAura!=SecondAura?FirstAura:A<B;
    });
    int32 VisibleRecipients=0;
    for(const FString& Key:Parents)
    {
        auto* Parent=Sprites.Find(Key);
        const bool Resident=Key.StartsWith(TEXT("r_"))||Key.StartsWith(TEXT("champion_resident_"));
        const uint8 StoreMask=Resident?(bHasBattle?0:YardStoreCombatMask):(Parent?Parent->StoreCombatMask:0);
        const bool bVisible=VisibleRecipients<8&&Parent&&(Parent->bChampionAura||StoreMask!=0)&&Parent->bAtlasReady&&Parent->Mesh.IsValid()
            &&Parent->Mesh->IsVisible()&&Parent->DeathStartedAt<0.f;
        if(!Parent||(!bVisible&&!Parent->bHasAuraSamples))continue;
        Parent->bHasAuraSamples=bVisible;
        if(bVisible)++VisibleRecipients;
        const FString Texture=Parent?Parent->TexturePath:FString();
        const auto Atlas=Parent?Parent->Atlas:nullptr;
        const BYMSpriteAtlas::FLayout Layout=Parent?Parent->AtlasLayout:BYMSpriteAtlas::FLayout();
        const int32 Column=Parent?Parent->Facing:0;
        // Read the same sampled UV from source state/clock, including level changes.
        int32 Row=0;
        if(Parent&&!Parent->AnimationFrames.IsEmpty())
        {
            const int32 Count=Parent->AnimationFrames.Num();
            const int32 Tick=FMath::Max(0,FMath::FloorToInt((AnimationClock-Parent->AnimationStartedAt)*Parent->FPS));
            Row=Parent->AnimationFrames[Parent->bLoop?Tick%Count:FMath::Min(Tick,Count-1)];
        }
        const FVector Position=bVisible?Parent->Mesh->GetRelativeLocation():FVector::ZeroVector;
        const float PixelUnits=CellUnits/20.f;
        const FVector2D Size(Number(Atlas,TEXT("frameWidth"))*PixelUnits,Number(Atlas,TEXT("frameHeight"))*PixelUnits);
        const FVector2D Offsets[]={FVector2D(-3,0),FVector2D(3,0),FVector2D(0,-3),FVector2D(0,3),
            FVector2D(-2,-2),FVector2D(2,-2),FVector2D(-2,2),FVector2D(2,2)};
        // MonsterBase ORs the original MOD yellow, MDOD blue and MSOD red.
        // Sampled atlas edges approximate Flash blur; the base sprite stays white.
        uint32 StoreColor=0;if(StoreMask&1)StoreColor|=0xcccc00;if(StoreMask&2)StoreColor|=0x0000ff;if(StoreMask&4)StoreColor|=0xff0000;
        const FLinearColor GlowColor=StoreMask!=0?FLinearColor(((StoreColor>>16)&255)/255.f,((StoreColor>>8)&255)/255.f,(StoreColor&255)/255.f,.15f):FLinearColor(1.f,50.f/255.f,1.f,.15f);
        for(int32 Sample=0;Sample<8;++Sample)
        {
            const FString AuraKey=FString::Printf(TEXT("champion_aura_%d_%s"),Sample,*Key);
            if(!bVisible){ReleaseSprite(AuraKey);continue;}
            PutSprite(AuraKey,Texture,Position+FVector(Offsets[Sample].X*PixelUnits,Offsets[Sample].Y*PixelUnits,-.002f),
                Size,GlowColor);
            SetAtlas(AuraKey,Atlas);
            if(auto* Glow=Sprites.Find(AuraKey))
            {
                Glow->bCatapultFrame=true;Glow->bMonster=false;Glow->bMoving=false;
                if(Glow->bAtlasReady&&Glow->Material.IsValid())
                {
                    const FVector2D UV=BYMSpriteAtlas::FrameOffset(Layout,Column,Row);
                    Glow->Material->SetVectorParameterValue(TEXT("UVOffset"),FLinearColor(UV.X,UV.Y,0,0));
                }
            }
        }
    }
}

void ABYMBoard::ApplyChampionProjectiles(const TSharedPtr<FJsonObject>& Battle)
{
    TSet<FString> Seen;
    const auto Art=Object(ChampionEffects,TEXT("fomorProjectile"));
    const TArray<TSharedPtr<FJsonValue>>* Items=nullptr;
    if(Art.IsValid()&&Battle.IsValid()&&String(Battle,TEXT("phase"))!=TEXT("completed")
        &&Battle->TryGetArrayField(TEXT("championProjectiles"),Items))for(const auto& Value:*Items)
    {
        if(Seen.Num()>=64)break;
        if(!Value.IsValid()||Value->Type!=EJson::Object)continue;
        const auto Projectile=Value->AsObject();const FString Id=String(Projectile,TEXT("id"));
        if(Id.IsEmpty()||Id.Len()>160||String(Projectile,TEXT("kind"))!=TEXT("fomor"))continue;
        const FVector2D Position(Number(Projectile,TEXT("x")),Number(Projectile,TEXT("y")));
        if(!FMath::IsFinite(Position.X)||!FMath::IsFinite(Position.Y))continue;
        const FString Key=TEXT("champion_projectile_")+Id;if(Seen.Contains(Key))continue;
        Seen.Add(Key);
        if(!SeenChampionProjectiles.Contains(Id)){SeenChampionProjectiles.Add(Id);ChampionProjectileOrder.Add(Id);}
        while(ChampionProjectileOrder.Num()>512){SeenChampionProjectiles.Remove(ChampionProjectileOrder[0]);ChampionProjectileOrder.RemoveAt(0);}
        for(auto& Effect:EffectPool)if(Effect.bActive&&Effect.ProjectileIdentity==Id){Effect.bActive=false;ReleaseSprite(Effect.Key);}
        const float Pixels=CellUnits/20.f,Scale=Number(Art,TEXT("sourceScale"),1);
        const double Width=Number(Art,TEXT("frameWidth")),Height=Number(Art,TEXT("frameHeight"));
        const FVector Offset((Width*.5-Number(Art,TEXT("pivotX")))*Pixels*Scale,
            (Height*.5-Number(Art,TEXT("pivotY")))*Pixels*Scale,0);
        const FString Texture=String(Art,TEXT("texture"));
        if(!TextureCache.FindRef(Texture).Get())
        {
            const FString Path=AssetObjectPath(Texture);
            UTexture2D* Image=Path.IsEmpty()?nullptr:LoadObject<UTexture2D>(nullptr,*Path);
            if(Image){TextureCache.Add(Texture,Image);if(auto* Old=Sprites.Find(Key))Old->TexturePath.Empty();}
        }
        // Host x/y already includes source altitude and interpolation launch
        // offset. Applying another flying offset here would double the height.
        PutSprite(Key,Texture,GridToLocal(Position,20.f)+Offset,
            FVector2D(Width,Height)*Pixels*Scale,FLinearColor::White);
        SetAtlas(Key,Art);
        if(auto* Visual=Sprites.Find(Key))
        {
            const FVector2D Target(Number(Projectile,TEXT("targetX")),Number(Projectile,TEXT("targetY")));
            const FVector2D Velocity(Number(Projectile,TEXT("velocityX")),Number(Projectile,TEXT("velocityY")));
            const FVector2D DisplayTarget=BYMLabPresentation::ProjectileDisplayTarget(Position,Target,Velocity,SnapshotInterval);
            Visual->bMonster=false;Visual->RequestedState=TEXT("idle");
            Visual->InterpolationStart=Visual->BasePosition;Visual->Target=GridToLocal(DisplayTarget,20.f)+Offset;
            Visual->InterpolationElapsed=0.f;Visual->InterpolationDuration=FMath::Min(SnapshotInterval,.25f);Visual->bMoving=true;
            UpdateSpriteFrame(*Visual,false);
        }
    }
    for(const FString& Key:ChampionProjectileKeys)if(!Seen.Contains(Key))ReleaseSprite(Key);
    ChampionProjectileKeys=MoveTemp(Seen);
}

void ABYMBoard::ClearChampionProjectiles()
{
    for(const FString& Key:ChampionProjectileKeys)ReleaseSprite(Key);
    ChampionProjectileKeys.Empty();SeenChampionProjectiles.Empty();ChampionProjectileOrder.Empty();
}

void ABYMBoard::UpdateResidents(const TSharedPtr<FJsonObject>& Yard)
{
    // A roster belongs to the displayed yard, never the visiting player's home.
    // Discard walkers during combat instead of retaining a hidden previous army
    // that can reappear while battle/view snapshots are changing.
    const FString RosterYard=String(Yard,TEXT("residentYardId"),String(Yard,TEXT("id")));
    if(bHasBattle||CurrentYard.IsEmpty()||RosterYard!=CurrentYard)
    {
        TArray<FString> ResidentKeys;Residents.GetKeys(ResidentKeys);
        for(const FString& Key:ResidentKeys)ReleaseSprite(Key);
        Residents.Empty();
        return;
    }
    // Keep pathfinding out of the snapshot hot path unless the yard layout
    // actually changed. Ready-army changes only reconcile the bounded roster.
    TArray<FString> BuildingIds;Buildings.GetKeys(BuildingIds);BuildingIds.Sort();
    FString Layout=FString::Printf(TEXT("%d:%d:%d:%d"),YardBounds.Min.X,YardBounds.Min.Y,YardBounds.Max.X,YardBounds.Max.Y);
    TArray<FIntRect> Obstacles;
    for(const FString& Id:BuildingIds)
    {
        const auto B=Buildings.FindRef(Id);
        const double X=Number(B,TEXT("x")),Y=Number(B,TEXT("y"));
        const int32 Type=Number(B,TEXT("type"));
        // Traps do not block source pathing, including friendly yard residents.
        if(Type==24||Type==117)continue;
        Layout+=FString::Printf(TEXT("|%s:%d:%.3f:%.3f:%.3f"),*Id,Type,X,Y,Number(B,TEXT("size")));
        const auto Def=PresentationBuilding(Type);
        const TArray<TSharedPtr<FJsonValue>>* Rectangles=nullptr;
        bool bAdded=false;
        if(Def.IsValid()&&Def->TryGetArrayField(TEXT("collisionFootprints"),Rectangles))
            for(const auto& Value:*Rectangles)
            {
                if(!Value.IsValid()||Value->Type!=EJson::Array)continue;
                const auto& R=Value->AsArray();if(R.Num()!=4)continue;
                const double RX=R[0]->AsNumber(),RY=R[1]->AsNumber();
                const double Left=X+(RY+RX*.5)/20.,Top=Y+(RY-RX*.5)/20.;
                const double Width=R[2]->AsNumber()/20.,Height=R[3]->AsNumber()/20.;
                if(Width<=0||Height<=0)continue;
                Obstacles.Add(FIntRect(FMath::FloorToInt(Left),FMath::FloorToInt(Top),
                    FMath::CeilToInt(Left+Width),FMath::CeilToInt(Top+Height)));bAdded=true;
            }
        if(!bAdded)
        {
            const int32 Size=FMath::Max(1,static_cast<int32>(Number(B,TEXT("size"),1)));
            Obstacles.Add(FIntRect(FMath::FloorToInt(X),FMath::FloorToInt(Y),FMath::CeilToInt(X+Size),FMath::CeilToInt(Y+Size)));
        }
    }
    if(ResidentLayout!=Layout)
    {
        ResidentLayout=Layout;ResidentGrid.Reset(YardBounds,Obstacles);
        for(auto& Pair:Residents)BYMYardResidents::RevalidateWalker(Pair.Value.Walker,ResidentGrid);
    }
    const int32 Limit=FMath::Clamp(GetDefault<UBYMSettings>()->MaxVisibleYardMonsters,0,BYMYardResidents::MaximumResidents);
    TSet<FString> Seen;
    const TArray<TSharedPtr<FJsonValue>>* Roster=nullptr;
    // This is the server's public presentation roster, never a fabricated army.
    if(Yard.IsValid()&&Yard->TryGetArrayField(TEXT("residentRoster"),Roster))
        for(const auto& Value:*Roster)
        {
            if(Seen.Num()>=Limit)break;
            if(!Value.IsValid()||Value->Type!=EJson::Object)continue;
            const auto Resident=Value->AsObject();
            const FString Id=String(Resident,TEXT("id")),Type=String(Resident,TEXT("type"));
            if(Id.IsEmpty()||!MonsterCatalog.Contains(Type))continue;
            // Different yards often own C1:0, C1:1 etc. Keep their visual
            // identity separate even across rapid scouting/snapshot changes.
            const FString Key=TEXT("r_")+CurrentYard+TEXT(":")+Id;Seen.Add(Key);
            FBYMResidentVisual* Existing=Residents.Find(Key);
            if(Existing&&Existing->Type!=Type)
            {
                ReleaseSprite(Key);Residents.Remove(Key);Existing=nullptr;
            }
            if(!Existing)
            {
                FBYMResidentVisual NewResident;NewResident.Type=Type;
                BYMYardResidents::InitializeWalker(NewResident.Walker,ResidentGrid,GetTypeHash(CurrentYard+TEXT(":")+Id));
                Residents.Add(Key,MoveTemp(NewResident));Existing=Residents.Find(Key);
            }
            if(Existing&&Existing->Walker.bInitialized)
                PutMonsterSprite(Key,Existing->Type,Existing->Walker.Position,Existing->Walker.Facing,
                    Existing->Walker.bMoving?TEXT("walk"):TEXT("idle"),false,true);
            if(FBYMSpriteVisual* Visual=Sprites.Find(Key))if(Visual->Mesh.IsValid())
            {
                Visual->bPresentationVisible=!bHasBattle&&Existing&&Existing->Walker.bInitialized;
                Visual->Mesh->SetVisibility(Visual->bPresentationVisible&&Visual->bAtlasReady&&TextureCache.FindRef(Visual->TexturePath)!=nullptr);
            }
        }
    TArray<FString> Keys;Residents.GetKeys(Keys);
    for(const FString& Key:Keys)if(!Seen.Contains(Key)){Residents.Remove(Key);ReleaseSprite(Key);}
}

void ABYMBoard::GetTerrainWorldBounds(FVector2D& OutMin,FVector2D& OutMax) const
{
    OutMin=FVector2D(TNumericLimits<double>::Max(),TNumericLimits<double>::Max());
    OutMax=-OutMin;
    const FVector2D Corners[]={FVector2D(YardBounds.Min.X,YardBounds.Min.Y),FVector2D(YardBounds.Max.X,YardBounds.Min.Y),
        FVector2D(YardBounds.Max.X,YardBounds.Max.Y),FVector2D(YardBounds.Min.X,YardBounds.Max.Y)};
    for(const FVector2D& Corner:Corners)
    {
        const FVector P=GridToWorld(Corner);
        OutMin.X=FMath::Min(OutMin.X,P.X);OutMin.Y=FMath::Min(OutMin.Y,P.Y);
        OutMax.X=FMath::Max(OutMax.X,P.X);OutMax.Y=FMath::Max(OutMax.Y,P.Y);
    }
}

void ABYMBoard::DrawYardBoundary()
{
    // MAP.Edge draws the true yard rectangle with a two-pixel, half-alpha
    // white line in build mode. A narrow dark underlay keeps it legible on
    // the original bright grass. Construction retains its host-validated inset.
    const double L=YardBounds.Min.X,T=YardBounds.Min.Y,R=YardBounds.Max.X,B=YardBounds.Max.Y;
    const FVector2D Corners[]={FVector2D(L,T),FVector2D(R,T),FVector2D(R,B),FVector2D(L,B)};
    for(int32 Edge=0;Edge<4;++Edge)for(int32 Layer=0;Layer<2;++Layer)
    {
        const FString Key=FString::Printf(TEXT("yard_boundary_%d_%d"),Edge,Layer);
        if(!bShowYardBoundary){ReleaseSprite(Key);continue;}
        const FVector A=GridToLocal(Corners[Edge],1.f+Layer*.01f),Z=GridToLocal(Corners[(Edge+1)%4],1.f+Layer*.01f);
        PutSprite(Key,TEXT("derived/effects/source_line.png"),(A+Z)*.5,
            FVector2D((Z-A).Size2D(),CellUnits*(Layer==0?.16:.1)),
            Layer==0?FLinearColor(0,0,0,.35f):FLinearColor(1,1,1,.5f));
        if(auto* V=Sprites.Find(Key))if(V->Mesh.IsValid())
            V->Mesh->SetRelativeRotation(FRotator(0,FMath::RadiansToDegrees(FMath::Atan2((Z-A).Y,(Z-A).X)),0));
    }
}

bool ABYMBoard::GetWorkerFocusPosition(const FString& WorkerId,FVector& OutWorldPosition) const
{
    const auto* Worker=Workers.Find(WorkerId);if(!Worker)return false;
    FVector2D Position=Worker->Position;
    if(!Worker->Route.IsEmpty())Position=BYMWorkerMovement::SampleRoute(Worker->Route,
        WorkerServerTime+BunkerClock-WorkerSnapshotClock-Worker->StartedAt).Position;
    OutWorldPosition=GridToWorld(Position);return true;
}

void ABYMBoard::UpdateWorkers(const TSharedPtr<FJsonObject>& Yard,double ServerTime)
{
    WorkerServerTime=ServerTime;WorkerSnapshotClock=BunkerClock;
    const auto Data=Object(Yard,TEXT("workers"));
    WorkerToolsExpiresAt=Number(Data,TEXT("toolsExpiresAt"));
    const TArray<TSharedPtr<FJsonValue>>* Entries=nullptr;TSet<FString> Seen;
    if(Data.IsValid()&&Data->TryGetArrayField(TEXT("entries"),Entries))
        for(const auto& Value:*Entries)
        {
            if(Seen.Num()>=2048)break;
            if(!Value.IsValid()||Value->Type!=EJson::Object)continue;
            const auto Entry=Value->AsObject();const FString Id=String(Entry,TEXT("id"));if(Id.IsEmpty())continue;
            FBYMWorkerVisual Worker;Worker.Position=FVector2D(Number(Entry,TEXT("x")),Number(Entry,TEXT("y")));
            Worker.Facing=FVector2D(Number(Entry,TEXT("facingX")),Number(Entry,TEXT("facingY"),1));
            Worker.State=String(Entry,TEXT("state"));Worker.StartedAt=Number(Entry,TEXT("startedAt"));
            const TArray<TSharedPtr<FJsonValue>>* Route=nullptr;
            if(Entry->TryGetArrayField(TEXT("route"),Route)&&Route->Num()<=4096)
                for(const auto& Point:*Route)
                {
                    if(!Point.IsValid()||Point->Type!=EJson::Object)continue;
                    const auto P=Point->AsObject();BYMWorkerMovement::FRoutePoint RP;
                    RP.Position=FVector2D(Number(P,TEXT("x")),Number(P,TEXT("y")));
                    RP.AtSeconds=Number(P,TEXT("at"));RP.bHop=Boolean(P,TEXT("hop"));Worker.Route.Add(RP);
                }
            Workers.Add(Id,MoveTemp(Worker));Seen.Add(Id);
        }
    TArray<FString> Keys;Workers.GetKeys(Keys);
    for(const FString& Id:Keys)if(!Seen.Contains(Id)){Workers.Remove(Id);ReleaseSprite(TEXT("w_")+Id);}
    PresentWorkers();
}

void ABYMBoard::PresentWorkers()
{
    const auto ActiveWorkerSprite=bInfernoYard?InfernoWorkerSprite:WorkerSprite;
    if(!ActiveWorkerSprite.IsValid())return;
    const float PixelUnits=CellUnits/20.f;
    const float Width=Number(ActiveWorkerSprite,TEXT("frameWidth"),27),Height=Number(ActiveWorkerSprite,TEXT("frameHeight"),27);
    TArray<FString> WorkerIds;Workers.GetKeys(WorkerIds);
    WorkerIds.Sort([this](const FString& A,const FString& B)
    {
        const bool ActiveA=Workers.FindChecked(A).State!=TEXT("idle"),ActiveB=Workers.FindChecked(B).State!=TEXT("idle");
        return ActiveA!=ActiveB?ActiveA:A<B;
    });
    int32 VisibleCount=0;
    for(const FString& Id:WorkerIds)
    {
        if(VisibleCount++>=(bInfernoYard?1:5)){ReleaseSprite(TEXT("w_")+Id);continue;}
        auto& Worker=Workers.FindChecked(Id);double Hop=0.;
        if(!Worker.Route.IsEmpty())
        {
            const auto Sample=BYMWorkerMovement::SampleRoute(Worker.Route,
                WorkerServerTime+BunkerClock-WorkerSnapshotClock-Worker.StartedAt);
            Worker.Position=Sample.Position;Worker.Facing=Sample.Facing;Hop=Sample.HopHeightPixels;
        }
        const FVector2D P=Worker.Position;const FString Key=TEXT("w_")+Id;
        const float Depth=(P.X+P.Y)*.5f+(P.X-P.Y)*.0005f;
        const FVector Offset((Width*.5-Number(ActiveWorkerSprite,TEXT("pivotX"),9))*PixelUnits,
            (Height*.5-Number(ActiveWorkerSprite,TEXT("pivotY"),19)-Hop)*PixelUnits,0);
        PutSprite(Key,String(ActiveWorkerSprite,TEXT("texture")),GridToLocal(P,10.01f+Depth*.02f)+Offset,
            FVector2D(Width,Height)*PixelUnits,FLinearColor::White);
        SetAtlas(Key,ActiveWorkerSprite);
        if(auto* V=Sprites.Find(Key))
        {
            // Shared atlas validation preserves all thirty direction columns.
            // Sharper Tools selects the original yellow-hat row, not a tint or
            // animation across facing columns. Expiry is sampled from this yard.
            V->bMonster=true;V->bAmbient=true;V->LogicalFacing=Worker.Facing;
            V->RequestedState=!bInfernoYard&&WorkerToolsExpiresAt>WorkerServerTime+BunkerClock-WorkerSnapshotClock?TEXT("boosted"):TEXT("idle");
            V->bPresentationVisible=!bHasBattle;
            if(V->Mesh.IsValid())V->Mesh->SetVisibility(V->bPresentationVisible&&V->bAtlasReady&&TextureCache.FindRef(V->TexturePath)!=nullptr);
            UpdateSpriteFrame(*V,false);
        }
    }
}

void ABYMBoard::UpdateJuicers(const TSharedPtr<FJsonObject>& Yard,double ServerTime)
{
    if(ServerTime>JuicerServerTime||JuicerServerTime<=0.)
    {JuicerServerTime=ServerTime;JuicerSnapshotClock=BunkerClock;}
    TSet<FString> Seen;
    const TArray<TSharedPtr<FJsonValue>>* Entries=nullptr;
    if(!bHasBattle&&String(Yard,TEXT("id"))==CurrentYard&&Yard->TryGetArrayField(TEXT("juicerJourneys"),Entries))
        for(const auto& Value:*Entries)
        {
            if(Seen.Num()>=50)break;
            if(!Value.IsValid()||Value->Type!=EJson::Object)continue;
            const auto Entry=Value->AsObject();const FString Id=String(Entry,TEXT("id"));
            const FString Type=String(Entry,TEXT("type")),BuildingId=String(Entry,TEXT("building"));
            const auto Building=Buildings.FindRef(BuildingId);
            if(Id.IsEmpty()||!MonsterCatalog.Contains(Type)||static_cast<int32>(Number(Building,TEXT("type")))!=9)continue;
            FBYMJuicerJourneyVisual Journey;Journey.Type=Type;Journey.Building=BuildingId;
            Journey.StartedAt=Number(Entry,TEXT("startedAt"));Journey.ArrivalAt=Number(Entry,TEXT("arrivalAt"));
            Journey.BlendAmount=FMath::Clamp(static_cast<int32>(Number(Entry,TEXT("blendAmount"),1)),1,70);
            Journey.bFlying=Boolean(Entry,TEXT("flying"));
            const TArray<TSharedPtr<FJsonValue>>* Route=nullptr;
            if(Entry->TryGetArrayField(TEXT("route"),Route)&&Route->Num()<=4096)
                for(const auto& Point:*Route)
                {
                    if(!Point.IsValid()||Point->Type!=EJson::Object)continue;
                    const auto P=Point->AsObject();BYMWorkerMovement::FRoutePoint RP;
                    RP.Position=FVector2D(Number(P,TEXT("x")),Number(P,TEXT("y")));
                    RP.AtSeconds=Number(P,TEXT("seconds"));RP.bHop=Boolean(P,TEXT("hop"));
                    Journey.Route.Add(RP);
                }
            if(Journey.Route.IsEmpty()||Journey.ArrivalAt<Journey.StartedAt)continue;
            const FString Key=TEXT("j_")+CurrentYard+TEXT(":")+Id;
            JuicerJourneys.Add(Key,MoveTemp(Journey));Seen.Add(Key);
        }
    TArray<FString> Keys;JuicerJourneys.GetKeys(Keys);
    for(const FString& Key:Keys)if(!Seen.Contains(Key)){JuicerJourneys.Remove(Key);ReleaseSprite(Key);}

    // Keep a source clock for each built Juicer, including before its first
    // arrival, so the immediate command snapshot can predict the visual arrival.
    Seen.Empty();
    for(const auto& Pair:Buildings)
        if(static_cast<int32>(Number(Pair.Value,TEXT("type")))==9&&Number(Pair.Value,TEXT("level"))>0)
        {
            Seen.Add(Pair.Key);
            if(!JuicerActivities.Contains(Pair.Key))
            {
                FBYMJuicerActivityVisual Activity;Activity.ClockAt=ServerTime;Activity.ReceivedAt=BunkerClock;
                BYMBuildingAnimation::AdvanceJuicer(Activity.Clock,ServerTime);
                JuicerActivities.Add(Pair.Key,Activity);
            }
        }
    if(Yard->TryGetArrayField(TEXT("juicerActivity"),Entries))
        for(const auto& Value:*Entries)
        {
            if(!Value.IsValid()||Value->Type!=EJson::Object)continue;
            const auto Entry=Value->AsObject();const FString Id=String(Entry,TEXT("building"));
            auto* Activity=JuicerActivities.Find(Id);if(!Activity)continue;
            const double ClockAt=Number(Entry,TEXT("clockAt"),ServerTime);
            if(ClockAt<Activity->ClockAt)continue;
            Activity->Clock.DisplayTick=static_cast<int64>(Number(Entry,TEXT("displayTick"),-1));
            Activity->Clock.NextFrame=FMath::Clamp(static_cast<int32>(Number(Entry,TEXT("nextFrame"),2)),0,51);
            Activity->Clock.DisplayedFrame=FMath::Clamp(static_cast<int32>(Number(Entry,TEXT("displayedFrame"))),0,51);
            Activity->Clock.PendingBlend=FMath::Clamp(static_cast<int32>(Number(Entry,TEXT("pendingBlend"))),0,70);
            Activity->Clock.SoundSequence=static_cast<int64>(Number(Entry,TEXT("soundSequence")));
            Activity->Clock.GibSequence=static_cast<int64>(Number(Entry,TEXT("gibSequence")));
            Activity->Clock.LastGibCount=FMath::Clamp(static_cast<int32>(Number(Entry,TEXT("lastGibCount"))),0,70);
            if(!Activity->bHasAuthorityClock||ClockAt>Activity->ClockAt)
            {Activity->ClockAt=ClockAt;Activity->ReceivedAt=BunkerClock;}
            Activity->bHasAuthorityClock=true;
            // A newly viewed old cycle is reconstructed silently. Recent
            // arrivals may still be presented once on a delayed peaceful update.
            if(ServerTime-Number(Entry,TEXT("lastArrivalAt"))>2.5||bHasBattle)
            {
                Activity->PresentedSound=FMath::Max(Activity->PresentedSound,Activity->Clock.SoundSequence);
                Activity->PresentedGibs=FMath::Max(Activity->PresentedGibs,Activity->Clock.GibSequence);
            }
        }
    JuicerActivities.GetKeys(Keys);
    for(const FString& Key:Keys)if(!Seen.Contains(Key))JuicerActivities.Remove(Key);
    PresentJuicers();
}

void ABYMBoard::PresentJuicers()
{
    const double Now=JuicerServerTime+BunkerClock-JuicerSnapshotClock;
    TArray<FString> JourneyKeys;JuicerJourneys.GetKeys(JourneyKeys);
    JourneyKeys.Sort([this](const FString& A,const FString& B)
    {
        const double AtA=JuicerJourneys.FindChecked(A).ArrivalAt,AtB=JuicerJourneys.FindChecked(B).ArrivalAt;
        return AtA==AtB?A<B:AtA<AtB;
    });
    for(const FString& Key:JourneyKeys)
    {
        const auto& Journey=JuicerJourneys.FindChecked(Key);
        if(bHasBattle||Now>=Journey.ArrivalAt){ReleaseSprite(Key);continue;}
        const auto Sample=BYMWorkerMovement::SampleRoute(Journey.Route,Now-Journey.StartedAt);
        const bool bMoving=Now>Journey.StartedAt&&Now<Journey.ArrivalAt;
        PutMonsterSprite(Key,Journey.Type,Sample.Position,Sample.Facing,bMoving?TEXT("walk"):TEXT("idle"),false,true);
        if(FBYMSpriteVisual* Visual=Sprites.Find(Key))
        {
            if(Journey.bFlying&&Journey.Route.Num()>=2)
            {
                const auto& Before=Journey.Route[Journey.Route.Num()-2];const auto& End=Journey.Route.Last();
                if(Before.Position.Equals(End.Position,.001)&&End.AtSeconds>Before.AtSeconds)
                    Visual->HoverScale=1.f-FMath::Clamp(static_cast<float>((Now-Journey.StartedAt-Before.AtSeconds)
                        /(End.AtSeconds-Before.AtSeconds)),0.f,1.f);
            }
            if(Sample.HopHeightPixels>0.)
                Visual->BasePosition.Y-=Sample.HopHeightPixels*CellUnits/20.f;
        }
    }
    if(AnimationClock-SoundWindowStartedAt>=1.f){SoundWindowStartedAt=AnimationClock;CombatSoundsInWindow=0;}
    int32 SoundsInBatch=0;
    for(auto& Pair:JuicerActivities)
    {
        auto& Activity=Pair.Value;auto Predicted=Activity.Clock;
        const double At=Activity.ClockAt+BunkerClock-Activity.ReceivedAt;
        // Queue only arrivals newer than the authoritative base clock. The
        // server alone consumes monsters and grants Goo; this predicts artwork.
        for(const FString& Key:JourneyKeys)
        {
            const auto& Journey=JuicerJourneys.FindChecked(Key);
            if(Journey.Building==Pair.Key&&Journey.ArrivalAt>Activity.ClockAt&&Journey.ArrivalAt<=At)
                BYMBuildingAnimation::QueueJuicer(Predicted,Journey.ArrivalAt,Journey.BlendAmount);
        }
        BYMBuildingAnimation::AdvanceJuicer(Predicted,At);
        if(FBYMSpriteVisual* Visual=Sprites.Find(TEXT("b_")+Pair.Key))
        {
            Visual->JuicerFrame=BYMBuildingAnimation::JuicerFrame(Predicted,Visual->Frames);
            UpdateSpriteFrame(*Visual,false);
        }
        const auto Building=Buildings.FindRef(Pair.Key);
        const bool Visible=!bHasBattle&&Number(Building,TEXT("hp"))>0;
        if(Visible&&Predicted.SoundSequence>Activity.PresentedSound)
            PlayCombatSound(TEXT("juice"),nullptr,0.f,SoundsInBatch);
        if(Visible&&Predicted.GibSequence>Activity.PresentedGibs&&Predicted.LastGibCount>0)
            SpawnJuicerGiblets(Pair.Key,Predicted.LastGibCount,Predicted.GibSequence);
        Activity.PresentedSound=FMath::Max(Activity.PresentedSound,Predicted.SoundSequence);
        Activity.PresentedGibs=FMath::Max(Activity.PresentedGibs,Predicted.GibSequence);
    }
}

void ABYMBoard::SpawnJuicerGiblets(const FString& BuildingId,int32 Count,int64 Sequence)
{
    const auto Definition=Object(CombatEffects,TEXT("juicerGiblet"));
    const auto Building=Buildings.FindRef(BuildingId);if(!Definition||!Building)return;
    int32 Active=0;for(const auto& Effect:EffectPool)if(Effect.bActive&&Effect.bGiblet)++Active;
    if(Active>=20)return; // GIBLETS.Create's original global admission check.
    const int32 Level=FMath::Clamp(static_cast<int32>(Number(Building,TEXT("level"),1)),1,3);
    Count=FMath::Clamp(static_cast<int32>(FMath::Min(Count,70)*(Level==3?1.4:(Level==2?1.2:1.))),0,98);
    const float PixelUnits=CellUnits/20.f;
    const FString Texture=String(Definition,TEXT("texture"));if(Texture.IsEmpty())return;
    const float Scale=Number(Definition,TEXT("sourceScale"),.8);
    const float Width=Number(Definition,TEXT("frameWidth"),6),Height=Number(Definition,TEXT("frameHeight"),6);
    const FVector Offset((Width*.5-Number(Definition,TEXT("pivotX"),2.55))*PixelUnits*Scale,
        (Height*.5-Number(Definition,TEXT("pivotY"),2.8))*PixelUnits*Scale,0);
    const FVector Anchor=GridToLocal(FVector2D(Number(Building,TEXT("x")),Number(Building,TEXT("y"))),20.f);
    FRandomStream Random(static_cast<int32>(GetTypeHash(CurrentYard+BuildingId)^static_cast<uint32>(Sequence)));
    for(int32 Index=0;Index<Count;++Index)
    {
        int32 Slot=INDEX_NONE;
        for(int32 I=0;I<EffectPool.Num();++I)if(!EffectPool[I].bActive){Slot=I;break;}
        if(Slot==INDEX_NONE&&EffectPool.Num()<128)Slot=EffectPool.AddDefaulted();
        if(Slot==INDEX_NONE)break;
        float Distance=Random.FRandRange(20.f,100.f);if(Random.FRand()<=.3f)Distance*=1.5f;
        // Source passed its random0..360 value directly to cos/sin (radians).
        const float Angle=Random.FRandRange(0.f,360.f);
        const float X=FMath::Cos(Angle)*Distance,Y=FMath::Sin(Angle)*Distance;
        const FVector Start=Anchor+FVector(Random.FRandRange(-3.f,3.f)*PixelUnits,
            (12.f+Random.FRandRange(-2.f,2.f))*PixelUnits,0)+Offset;
        auto& Effect=EffectPool[Slot];Effect.Key=FString::Printf(TEXT("fx_%d"),Slot);
        Effect.Start=Start;Effect.End=Start+FVector((X-Y)*PixelUnits,((X+Y)*.5f+28.f)*PixelUnits,0);
        Effect.StartedAt=AnimationClock+Index*.01f;
        Effect.Duration=FMath::Max(.3f,FMath::Sqrt(Distance*.3f)*.2f);
        Effect.bProjectile=true;Effect.bGiblet=true;Effect.bInfernoDirt=false;Effect.bActive=true;Effect.FollowTarget.Empty();
        Effect.ProjectileIdentity.Empty();
        Effect.Tint=FLinearColor::White;Effect.AlphaDivisorPerFrame=1.f;
        PutSprite(Effect.Key,Texture,Effect.Start,FVector2D(Width,Height)*PixelUnits*Scale,FLinearColor::White);
        SetAtlas(Effect.Key,Definition);
        if(auto* Visual=Sprites.Find(Effect.Key))
        {
            Visual->bMonster=false;Visual->bAmbient=false;Visual->EffectStartedAt=Effect.StartedAt;
            Visual->EffectDuration=Effect.Duration;Visual->RequestedState=TEXT("idle");Visual->DisplayedState.Empty();
            Visual->bPresentationVisible=Index==0;
            if(Visual->Mesh.IsValid())
            {Visual->Mesh->SetVisibility(Index==0&&Visual->bAtlasReady);Visual->Mesh->SetRelativeRotation(FRotator::ZeroRotator);}
        }
    }
}

void ABYMBoard::UpdateMushrooms(const TSharedPtr<FJsonObject>& Yard,double ServerTime)
{
    (void)ServerTime;
    bHasPickingMushroom=false;
    const auto Economy=Object(Yard,TEXT("economy"));const TArray<TSharedPtr<FJsonValue>>* Entries=nullptr;
    TSet<FString> Seen;
    if(Economy.IsValid()&&Economy->TryGetArrayField(TEXT("mushrooms"),Entries))
        for(const auto& Value:*Entries)
        {
            if(Seen.Num()>=100)break;
            if(!Value.IsValid()||Value->Type!=EJson::Object)continue;
            const auto M=Value->AsObject();const FString Id=String(M,TEXT("id"));if(Id.IsEmpty())continue;
            Seen.Add(Id);Mushrooms.Add(Id,M);
            bHasPickingMushroom|=Boolean(M,TEXT("picking"));
        }
    TArray<FString> Keys;Mushrooms.GetKeys(Keys);
    for(const FString& Id:Keys)if(!Seen.Contains(Id))
    {Mushrooms.Remove(Id);ReleaseSprite(TEXT("shroom_top_")+Id);ReleaseSprite(TEXT("shroom_shadow_")+Id);}
    PresentMushrooms();
}

void ABYMBoard::PresentMushrooms()
{
    const auto Presentation=Object(PresentationBuilding(7),TEXT("mushroomPresentation"));
    const TArray<TSharedPtr<FJsonValue>>* Variants=nullptr;
    if(!Presentation.IsValid()||!Presentation->TryGetArrayField(TEXT("variants"),Variants))return;
    const double Now=WorkerServerTime+BunkerClock-WorkerSnapshotClock;const float PixelUnits=CellUnits/20.f;
    for(const auto& Pair:Mushrooms)
    {
        const auto M=Pair.Value;const int32 Frame=FMath::Clamp(static_cast<int32>(Number(M,TEXT("frame"),1)),1,5)-1;
        if(!Variants->IsValidIndex(Frame))continue;
        const auto Variant=(*Variants)[Frame]->AsObject();const FVector2D Position(Number(M,TEXT("x")),Number(M,TEXT("y")));
        const double Finish=Number(M,TEXT("pickFinishAt"));
        const bool bShake=Boolean(M,TEXT("picking"))&&Finish>Now&&Now>=Finish-1.55;
        // Original calls jitter every second display tick. A stable local hash
        // avoids changing poses whenever a network snapshot is repeated.
        const uint32 Tick=bShake?static_cast<uint32>(FMath::Clamp(Now-(Finish-1.55),0.,1.55)*20.):0;
        FRandomStream Random(static_cast<int32>(GetTypeHash(Pair.Key)^Tick));
        const FVector2D Jitter(bShake?Random.FRandRange(-1.f,1.f):0.,bShake?Random.FRandRange(-1.f,1.f):0.);
        for(int32 Layer=0;Layer<2;++Layer)
        {
            const TCHAR* Name=Layer==0?TEXT("shadow"):TEXT("top");const auto Art=Object(Variant,Name);
            const double W=Number(Art,TEXT("pixelWidth")),H=Number(Art,TEXT("pixelHeight"));
            const double Strength=Layer==0?1.:2.;
            const float Depth=(Position.X+Position.Y)*.5f+(Position.X-Position.Y)*.0005f;
            const FVector Offset((W*.5-Number(Art,TEXT("pivotX"))+Jitter.X*Strength)*PixelUnits,
                (H*.5-Number(Art,TEXT("pivotY"))+Jitter.Y*Strength)*PixelUnits,0);
            PutSprite(TEXT("shroom_")+FString(Name)+TEXT("_")+Pair.Key,String(Art,TEXT("texture")),
                GridToLocal(Position,Layer==0?0.f:10.f+Depth*.02f)+Offset,FVector2D(W,H)*PixelUnits,FLinearColor::White);
        }
    }
}

void ABYMBoard::ApplySnapshot(const TSharedPtr<FJsonObject>& Root)
{
    if(!Root.IsValid())return;
    TSharedPtr<FJsonObject> Yard=Object(Root,TEXT("yard")); if(!Yard.IsValid()) return;
    const bool bNewInferno=Boolean(Yard,TEXT("inferno"));
    const bool bSameRealm=bInfernoYard==bNewInferno;
    if(bInfernoYard!=bNewInferno){bInfernoYard=bNewInferno;bGroundCreated=false;MakeGround();}
    const auto Rules=Object(Root,TEXT("rules"));
    const int32 BaseCells=FMath::Clamp(static_cast<int32>(Number(Rules,TEXT("baseYardCells"),ProjectionBaseCells)),40,100);
    const auto Economy=Object(Yard,TEXT("economy"));
    const auto BoundsData=Yard->HasField(TEXT("minX"))?Yard:Economy;
    const int32 MinX=Number(BoundsData,TEXT("minX")),MinY=Number(BoundsData,TEXT("minY"));
    const int32 Width=FMath::Clamp(static_cast<int32>(Number(BoundsData,TEXT("width"),BaseCells*1.25)),3,256);
    const int32 Height=FMath::Clamp(static_cast<int32>(Number(BoundsData,TEXT("height"),BaseCells)),3,256);
    const FIntRect NewBounds(MinX,MinY,MinX+Width,MinY+Height);
    const float NewUnits=FMath::Clamp(static_cast<float>(Number(Rules,TEXT("cellSize"),CellUnits)),20.f,1000.f);
    const bool bProjectionChanged=NewBounds.Min!=YardBounds.Min||NewBounds.Max!=YardBounds.Max
        ||BaseCells!=ProjectionBaseCells||!FMath::IsNearlyEqual(NewUnits,CellUnits);
    if(bProjectionChanged)
    {YardBounds=NewBounds;GridCells=FMath::Max(Width,Height);ProjectionBaseCells=BaseCells;CellUnits=NewUnits;bGroundCreated=false;MakeGround();}
    if(TSharedPtr<FJsonObject> Catalog=Object(Root,TEXT("catalog")))
    {
        const TArray<TSharedPtr<FJsonValue>>* Array=nullptr;
        if(Catalog->TryGetArrayField(TEXT("buildings"),Array))
            for(const auto& V:*Array) if(V.IsValid()&&V->Type==EJson::Object)
            {const auto O=V->AsObject(); const int32 Id=Number(O,TEXT("id"));if(!BuildingCatalog.Contains(Id))BuildingCatalog.Add(Id,O);}
        if(Catalog->TryGetArrayField(TEXT("monsters"),Array))
            for(const auto& V:*Array) if(V.IsValid()&&V->Type==EJson::Object)
            {const auto O=V->AsObject(); const FString Id=String(O,TEXT("id"));if(!MonsterCatalog.Contains(Id))MonsterCatalog.Add(Id,O);}
    }
    const FString YardId=String(Yard,TEXT("id"));
    if(CurrentYard!=YardId)
    {
        ClearHover();ClearChampionResident();ClearChampionLifecycle();
        TArray<FString> Keys; Sprites.GetKeys(Keys);
        for(const auto& Key:Keys) if(Key.StartsWith(TEXT("b_"))||Key.StartsWith(TEXT("m_"))||Key.StartsWith(TEXT("d_"))||Key.StartsWith(TEXT("r_"))||Key.StartsWith(TEXT("w_"))||Key.StartsWith(TEXT("j_"))||Key.StartsWith(TEXT("shroom_"))||Key.StartsWith(TEXT("scorch_"))) ReleaseSprite(Key);
        ScorchExpiry.Empty();ScorchOrder.Empty();
        Residents.Empty();Workers.Empty();JuicerJourneys.Empty();JuicerActivities.Empty();JuicerServerTime=0.;Mushrooms.Empty();ResidentLayout.Empty();ClearCombatEffects();CurrentBattle.Empty();LastBattleServerTime=0.;
        CurrentYard=YardId;
    }
    // The display-only cage state must not leak into the shared controller
    // snapshot. Copy just the yard's field table and share nested data.
    LastYard=MakeShared<FJsonObject>();
    LastYard->Values=Yard->Values;
    LastYard->SetBoolField(TEXT("championCageOpen"),String(Root,TEXT("selfId"))!=YardId
        ||Object(Root,TEXT("battle")).IsValid());
    // Keep the last public records just for this reconciliation. The new
    // dictionary is authoritative even when static artwork is unchanged.
    auto PreviousBuildings=MoveTemp(Buildings);
    Buildings.Reset();
    TSet<FString> Seen;
    const TArray<TSharedPtr<FJsonValue>>* Items=nullptr;
    if(Yard->TryGetArrayField(TEXT("buildings"),Items))
    {
        Buildings.Reserve(Items->Num());
        Seen.Reserve(Items->Num());
        for(const auto& V:*Items)
        {
            if(!V.IsValid()||V->Type!=EJson::Object) continue;
            const auto B=V->AsObject(); const FString Id=String(B,TEXT("id")); if(Id.IsEmpty()) continue;
            // Host filtering is authoritative. Keep a presentation guard too,
            // including owner-to-visitor transitions in the same displayed yard.
            if(!CanPresentBuilding(B,String(Root,TEXT("selfId")),YardId,Yard))continue;
            const FString Key=TEXT("b_")+Id; Seen.Add(Key); Buildings.Add(Id,B);
            // Dense bases can have hundreds of static blocks. A new combat
            // snapshot need not rebuild each plane or reload its art metadata.
            // Animated and layered buildings still run their full presenters.
            const int32 Type=static_cast<int32>(Number(B,TEXT("type")));
            if((Type==17||Type==18)&&bSameRealm&&!bProjectionChanged)
            {
                const auto* Existing=Sprites.Find(Key);
                const auto Previous=PreviousBuildings.FindRef(Id);
                if(Previous&&Previous!=B&&Existing&&Existing->bAtlasReady&&!Existing->Atlas
                    &&Existing->Mesh.IsValid()&&Existing->Mesh->IsVisible()
                    &&Number(Previous,TEXT("type"))==Type
                    &&Number(Previous,TEXT("x"))==Number(B,TEXT("x"))
                    &&Number(Previous,TEXT("y"))==Number(B,TEXT("y"))
                    &&Number(Previous,TEXT("size"),-1)==Number(B,TEXT("size"),-1)
                    &&Number(Previous,TEXT("level"),1)==Number(B,TEXT("level"),1)
                    &&Number(Previous,TEXT("hp"),1)==Number(B,TEXT("hp"),1)
                    &&Number(Previous,TEXT("maxHp"),-1)==Number(B,TEXT("maxHp"),-1)
                    &&String(Previous,TEXT("texture"))==String(B,TEXT("texture")))
                {
                    const UTexture2D* Bound=TextureCache.FindRef(Existing->TexturePath).Get();
                    if(Bound&&Existing->LastPlaneSize.X==Bound->GetSizeX()*(CellUnits/20.f)
                        &&Existing->LastPlaneSize.Y==Bound->GetSizeY()*(CellUnits/20.f))continue;
                }
            }
            // Original normal/damaged/destroyed composites already define their
            // colors. Avoid an invented blue construction or red damage tint.
            PutBuildingSprite(Key,B,FLinearColor::White);
        }
    }
    YardStoreCombatMask=static_cast<uint8>(FMath::Clamp(static_cast<int32>(Number(Yard,TEXT("storeCombatMask"))),0,7));
    const auto ActiveBattle=Object(Root,TEXT("battle"));
    const auto Battle=ActiveBattle.IsValid()?ActiveBattle:Object(Root,TEXT("completedBattle"));
    bHasBattle=Battle.IsValid();
    bShowYardBoundary=(String(Root,TEXT("selfId"))==YardId
        ||(bInfernoYard&&String(Root,TEXT("selfId"))==String(Yard,TEXT("ownerId"))))&&!bHasBattle;
    const FString BattleId=String(Battle,TEXT("id"));
    if(CurrentBattle!=BattleId)
    {
        ClearCombatEffects();CurrentBattle=BattleId;LastBattleServerTime=0.;
        TArray<FString> TroopKeys;Sprites.GetKeys(TroopKeys);
        for(const FString& Key:TroopKeys)if(Key.StartsWith(TEXT("m_"))||Key.StartsWith(TEXT("d_")))ReleaseSprite(Key);
    }
    const double ServerTime=Number(Battle,TEXT("serverTime"));
    SnapshotInterval=FMath::Clamp(static_cast<float>(Number(Rules,TEXT("battleSnapshotIntervalSeconds"),
        GetDefault<UBYMSettings>()->BattleSnapshotIntervalSeconds)),.1f,1.f);
    if(LastBattleServerTime>0.&&ServerTime>LastBattleServerTime)
        SnapshotInterval=FMath::Clamp(static_cast<float>(ServerTime-LastBattleServerTime),.1f,1.f);
    if(ServerTime>LastBattleServerTime)LastBattleServerTime=ServerTime;
    SetMusicMode(ActiveBattle.IsValid()?(String(ActiveBattle,TEXT("attacker"))==String(Root,TEXT("selfId"))?TEXT("attack"):TEXT("defense")):TEXT("building"));
    // Doors close from their current phase when battle presentation ends.
    // Repeated peaceful snapshots preserve that closing clock.
    if(!ActiveBattle.IsValid())
        for(auto& Pair:Sprites)
        {
            FBYMSpriteVisual& Visual=Pair.Value;
            if(!Pair.Key.StartsWith(TEXT("b_"))
                ||static_cast<int32>(Number(Buildings.FindRef(Pair.Key.Mid(2)),TEXT("type")))!=22)continue;
            if(Visual.bBunkerDoorOpening||!Visual.bBunkerDoorMoving)
            {
                Visual.BunkerDoorPhase=BYMBuildingAnimation::BunkerDoorPhase(Visual.BunkerDoorPhase,
                    FMath::Max(0.,BunkerClock-Visual.BunkerDoorClock),Visual.bBunkerDoorOpening,Visual.bBunkerDoorMoving);
                Visual.BunkerDoorClock=BunkerClock;Visual.bBunkerDoorOpening=false;
                Visual.bBunkerDoorMoving=Visual.BunkerDoorPhase>0.;
            }
            UpdateSpriteFrame(Visual,false);
        }
    if(ActiveBattle.IsValid()&&Battle->TryGetArrayField(TEXT("bunkers"),Items))
        for(const auto& Value:*Items)
        {
            if(!Value.IsValid()||Value->Type!=EJson::Object)continue;
            const auto Bunker=Value->AsObject();
            FBYMSpriteVisual* Visual=Sprites.Find(TEXT("b_")+String(Bunker,TEXT("id")));
            // Keep the authoritative door clock even while damaged artwork or
            // a pending texture hides its animation; repair must not resurrect
            // an old door phase from before the damage.
            if(!Visual)continue;
            const FString DoorState=String(Bunker,TEXT("state"));
            Visual->bBunkerDoorOpening=DoorState==TEXT("opening");
            Visual->bBunkerDoorMoving=Visual->bBunkerDoorOpening||DoorState==TEXT("closing");
            const double Age=FMath::Max(0.,ServerTime-Number(Bunker,TEXT("doorAt"),ServerTime));
            Visual->BunkerDoorPhase=BYMBuildingAnimation::BunkerDoorPhase(Number(Bunker,TEXT("doorFrame")),Age,
                Visual->bBunkerDoorOpening,Visual->bBunkerDoorMoving);
            Visual->BunkerDoorClock=BunkerClock;
            UpdateSpriteFrame(*Visual,false);
        }
    if(Battle.IsValid()&&Battle->TryGetArrayField(TEXT("defenses"),Items))
        for(const auto& Value:*Items)
        {
            if(!Value.IsValid()||Value->Type!=EJson::Object)continue;
            const auto D=Value->AsObject();FBYMSpriteVisual* Visual=Sprites.Find(TEXT("b_")+String(D,TEXT("id")));
            if(!Visual||!Visual->Atlas.IsValid())continue;
            FVector2D Facing(Number(D,TEXT("facingX")),Number(D,TEXT("facingY")));
            if(String(Visual->Atlas,TEXT("facingSpace"))==TEXT("isometric_screen"))
                Facing=FVector2D(Facing.X-Facing.Y,(Facing.X+Facing.Y)*.5);
            if(!Facing.IsNearlyZero())
            {
                const int32 Directions=FMath::Clamp(static_cast<int32>(Number(Visual->Atlas,TEXT("directions"),Visual->Frames)),1,Visual->Frames);
                const double Angle=FMath::Fmod(FMath::RadiansToDegrees(FMath::Atan2(Facing.Y,Facing.X))+360.,360.);
                const double Step=Number(Visual->Atlas,TEXT("sourceDegreesPerDirection"),360./Directions);
                Visual->Facing=FMath::Clamp(FMath::FloorToInt(Angle/FMath::Max(.001,Step)),0,Directions-1);
            }
            const int64 Sequence=static_cast<int64>(Number(D,TEXT("attackSequence")));
            if(Sequence!=Visual->AttackSequence)
            {
                Visual->AttackSequence=Sequence;
                Visual->AttackStartedAt=AnimationClock-FMath::Max(0.,ServerTime-Number(D,TEXT("lastAttackAt")));
                if(String(Visual->Atlas,TEXT("mode"))!=TEXT("firing"))Visual->DisplayedState.Empty();
            }
            const FString Phase=String(D,TEXT("state"));
            Visual->CoolingStartFrame=static_cast<int32>(Number(D,TEXT("coolingStartFrame"),41));
            Visual->RequestedState=ActiveBattle.IsValid()?(Phase==TEXT("charging")?TEXT("charge"):
                (Phase==TEXT("attacking")?TEXT("attack"):(Phase==TEXT("cooling")?TEXT("cool"):TEXT("idle")))):
                (Visual->DisplayedState==TEXT("cool")?TEXT("cool"):TEXT("idle"));
            const double StateAt=Number(D,TEXT("stateStartedAt"));
            const bool bStateChanged=Visual->DisplayedState!=Visual->RequestedState;
            SetAnimation(*Visual,Visual->RequestedState);
            if(ActiveBattle.IsValid()&&StateAt>0.&&(bStateChanged||Visual->SourceStateStartedAt!=StateAt))
            {
                Visual->SourceStateStartedAt=StateAt;
                Visual->AnimationStartedAt=AnimationClock-FMath::Max(0.,ServerTime-StateAt);
            }
        }
    ApplyRailgunAims(Battle);
    ApplyBattleMonsters(Battle,TEXT("troops"),TEXT("m_"),ServerTime,Seen,false);
    ApplyBattleMonsters(Battle,TEXT("defenders"),TEXT("d_"),ServerTime,Seen,true);
    ApplyLabProjectiles(Battle);
    ApplyChampionProjectiles(Battle);
    ApplyCatapultBombardments(Battle);
    ApplyChaosPresentation(Battle);
    ApplyInfernoTowerPresentation(Battle);
    ApplyTrapBlasts(Battle,ServerTime);
    UpdateChampionLifecycle(Root,Yard,Number(Root,TEXT("now")));
    UpdateResidents(Yard);
    UpdateChampionResident(Yard);
    UpdateWorkers(Yard,Number(Root,TEXT("now")));
    UpdateJuicers(Yard,Number(Root,TEXT("now")));
    PresentChampionLifecycle();
    UpdateMushrooms(Yard,Number(Root,TEXT("now")));
    DrawYardBoundary();
    ApplyCombatEvents(Battle,ServerTime);
    TArray<FString> Keys; Sprites.GetKeys(Keys);
    for(const auto& Key:Keys)if((Key.StartsWith(TEXT("b_"))||Key.StartsWith(TEXT("m_"))||Key.StartsWith(TEXT("d_")))&&!Seen.Contains(Key))
    {
        FBYMSpriteVisual* Visual=Sprites.Find(Key);
        if((Key.StartsWith(TEXT("m_"))||Key.StartsWith(TEXT("d_")))&&bHasBattle&&Visual)
        {
            if(Visual->bChampion){ReleaseSprite(Key);continue;}
            if(Visual->DeathStartedAt<0)Visual->DeathStartedAt=AnimationClock;
            Visual->RequestedState=TEXT("death");Visual->bMoving=false;Visual->bPendingAttackFeedback=false;
        }
        else ReleaseSprite(Key);
    }
}

void ABYMBoard::ApplySnapshot(const FString& Json)
{
    TSharedPtr<FJsonObject> Root;
    if(FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Json),Root))ApplySnapshot(Root);
}

void ABYMBoard::ApplyBattleMonsters(const TSharedPtr<FJsonObject>& Battle,const TCHAR* Field,
    const FString& Prefix,double ServerTime,TSet<FString>& Seen,bool bDefenders)
{
    const TArray<TSharedPtr<FJsonValue>>* Items=nullptr;
    if(Battle.IsValid()&&Battle->TryGetArrayField(Field,Items))
    {
        for(const auto& V:*Items)
        {
            if(!V.IsValid()||V->Type!=EJson::Object) continue;
            const auto T=V->AsObject(); FString Id=String(T,TEXT("id"));
            if(Id.IsEmpty()) Id=FString::Printf(TEXT("%lld"),static_cast<long long>(Number(T,TEXT("uid"))));
            const FString Key=Prefix+Id;
            // Returning defenders are still alive; removing their visual must
            // never replay a death pose or a troop deployment bounce.
            if(bDefenders&&Boolean(T,TEXT("returned"))){ReleaseSprite(Key);continue;}
            if(String(T,TEXT("state"))==TEXT("retreated")){ReleaseSprite(Key);continue;}
            const bool bChampion=!String(T,TEXT("championId")).IsEmpty();
            if(Number(T,TEXT("hp"),1)<=0&&!(bChampion&&String(T,TEXT("state"))==TEXT("retreating")))
            {
                if(FBYMSpriteVisual* Visual=Sprites.Find(Key))
                {
                    if(Visual->DeathStartedAt<0)Visual->DeathStartedAt=AnimationClock;
                    Visual->RequestedState=TEXT("death");Visual->bMoving=false;Visual->bPendingAttackFeedback=false;Seen.Add(Key);
                }
                continue;
            }
            Seen.Add(Key);
            const FString Type=String(T,TEXT("type"));const auto Def=MonsterCatalog.FindRef(Type);
            const float X=Number(T,TEXT("x")),Y=Number(T,TEXT("y"));
            const FString State=String(T,TEXT("state"),TEXT("idle"));
            const bool bNew=!Sprites.Contains(Key);
            const FVector2D Facing(Number(T,TEXT("facingX")),Number(T,TEXT("facingY")));
            const FString Pose=State==TEXT("moving")||State==TEXT("retreating")?TEXT("walk"):
                (State==TEXT("attacking")||State==TEXT("healing")?TEXT("attack"):TEXT("idle"));
            if(bChampion)PutChampionSprite(Key,Type,static_cast<int32>(Number(T,TEXT("level"),1)),FVector2D(X,Y),Facing,Pose,true,false);
            else PutMonsterSprite(Key,Type,FVector2D(X,Y),Facing,Pose,true,false);
            if(FBYMSpriteVisual* Visual=Sprites.Find(Key))
            {
                Visual->StoreCombatMask=static_cast<uint8>(FMath::Clamp(static_cast<int32>(Number(Battle,bDefenders?TEXT("defenderStoreCombatMask"):TEXT("attackerStoreCombatMask"))),0,7));
                Visual->bRanged=Number(Def,TEXT("range"))>1;
                Visual->AttackInterval=FMath::Max(.1f,static_cast<float>(Number(T,TEXT("attackInterval"),1)));
                const int64 Sequence=static_cast<int64>(Number(T,TEXT("attackSequence")));
                if(Sequence!=Visual->AttackSequence)
                {
                    Visual->AttackSequence=Sequence;
                    Visual->AttackStartedAt=AnimationClock-FMath::Max(0.,ServerTime-Number(T,TEXT("lastAttackAt")));
                    Visual->bPendingAttackFeedback=Sequence>0&&AnimationClock-Visual->AttackStartedAt<.5f;
                    Visual->FeedbackExpiresAt=AnimationClock+FMath::Max(.3f,SnapshotInterval*2.f);
                    Visual->DisplayedState.Empty();
                }
                if(bNew&&!bDefenders&&Number(T,TEXT("deployedAt"))>0.)
                    Visual->SpawnedAt=AnimationClock-FMath::Max(0.,ServerTime-Number(T,TEXT("deployedAt")));
            }
            // Source realm phase belongs to this troop, including compound defenders.
            // A repeated completed-battle packet must not restart the visual clock.
            if(FBYMSpriteVisual* Visual=Sprites.Find(Key))
            {
                const auto Inferno=Object(T,TEXT("inferno"));
                Visual->bInfernoMotion=Type.StartsWith(TEXT("IC"))&&Inferno.IsValid();
                Visual->bInfernoBurrowed=Visual->bInfernoMotion&&Boolean(Inferno,TEXT("burrowed"));
                const FString Phase=Visual->bInfernoMotion?String(Inferno,TEXT("phase")):FString();
                if(Visual->InfernoServerTime<0.||ServerTime>Visual->InfernoServerTime||Phase!=Visual->InfernoPhase)
                {Visual->InfernoServerTime=ServerTime;Visual->InfernoReceivedAt=BunkerClock;}
                Visual->InfernoPhase=Phase;
                Visual->InfernoEmergeStartedAt=Number(Inferno,TEXT("emergeStartedAt"));
                Visual->InfernoJumpStartedAt=Number(Inferno,TEXT("jumpStartedAt"));
                Visual->InfernoJumpDuration=FMath::Clamp(Number(Inferno,TEXT("jumpDuration"),.8),.01,1.);
                Visual->InfernoJumpHeight=FMath::Clamp(Number(Inferno,TEXT("jumpHeightPixels"),60),0.,80.);
                Visual->InfernoAltitudePixels=FMath::Clamp(Number(Inferno,TEXT("altitudePixels")),0.,120.);
                Visual->InfernoSourceFrame=Number(Inferno,TEXT("sourceFrame"));
                Visual->bPresentationVisible=!Visual->bInfernoBurrowed;
                if(Visual->Mesh.IsValid())Visual->Mesh->SetVisibility(Visual->bPresentationVisible&&Visual->bAtlasReady);
                if(auto* Shadow=Sprites.Find(TEXT("s_")+Key))
                {Shadow->bPresentationVisible=Visual->bPresentationVisible;if(Shadow->Mesh.IsValid())Shadow->Mesh->SetVisibility(Shadow->bPresentationVisible&&Shadow->bAtlasReady);}
            }
            ApplyLabMonsterPresentation(Key,T,ServerTime);
            ApplyChampionAura(Key,T);
        }
    }
}

void ABYMBoard::ApplyLabMonsterPresentation(const FString& Key,const TSharedPtr<FJsonObject>& Monster,double ServerTime)
{
    const auto Lab=Object(Monster,TEXT("lab"));
    FBYMSpriteVisual* Visual=Sprites.Find(Key);if(!Visual)return;
    Visual->LabLevel=FMath::Clamp(static_cast<int32>(Number(Lab,TEXT("level"))),0,3);
    Visual->bLabCloaked=Boolean(Lab,TEXT("cloaked"));
    Visual->LabOpacity=Boolean(Lab,TEXT("blinking"))?.3f:1.f;
    const bool bSpinning=Boolean(Lab,TEXT("spinning"));
    const double Spin=Number(Lab,TEXT("spinDegrees"));
    const double SpinProgress=FMath::Clamp((BunkerClock-Visual->LabReceivedAt)/FMath::Max(.01,static_cast<double>(SnapshotInterval)),0.,1.);
    Visual->LabSpinStartDegrees=Visual->bLabSpinning&&bSpinning
        ?FMath::Lerp(Visual->LabSpinStartDegrees,Visual->LabSpinDegrees,SpinProgress):Spin;
    Visual->bLabSpinning=bSpinning;Visual->LabSpinDegrees=Spin;
    Visual->LabJumpStartedAt=Number(Lab,TEXT("jumpStartedAt"));
    Visual->LabJumpHeightPixels=FMath::Clamp(static_cast<float>(Number(Lab,TEXT("jumpHeightPixels"))),0.f,80.f);
    Visual->LabJumpDuration=FMath::Clamp(static_cast<float>(Number(Lab,TEXT("jumpDuration"),.4)),.01f,1.f);
    Visual->LabServerTime=ServerTime;Visual->LabReceivedAt=BunkerClock;
    if(Visual->Material.IsValid())Visual->Material->SetVectorParameterValue(TEXT("SpriteTint"),FLinearColor(1,1,1,Visual->LabOpacity));
    const FString StatusKey=TEXT("lab_status_")+Key;
    const auto Venom=Object(CombatEffects,TEXT("labVenom"));
    if(Number(Lab,TEXT("poisonStacks"))<=0||!Venom.IsValid())
    {ReleaseSprite(StatusKey);return;}
    // The source status bitmap sits above the monster's original raster,
    // with the original descriptor padding intact. It is not a UV-scaled tint.
    const float PixelUnits=CellUnits/20.f;
    const float Width=Number(Venom,TEXT("frameWidth"),16),Height=Number(Venom,TEXT("frameHeight"),26);
    const FVector Offset(0,-(Number(Visual->Atlas,TEXT("frameHeight"),24)*.5+Height*.5)*PixelUnits,20.02f-Visual->BasePosition.Z);
    const FVector Location=Visual->BasePosition+Offset;
    PutSprite(StatusKey,String(Venom,TEXT("texture")),Location,FVector2D(Width,Height)*PixelUnits,FLinearColor::White);
    SetAtlas(StatusKey,Venom);
    if(auto* Status=Sprites.Find(StatusKey)){Status->StatusParent=Key;Status->StatusOffset=Offset;}
}

void ABYMBoard::ApplyLabProjectiles(const TSharedPtr<FJsonObject>& Battle)
{
    TSet<FString> Seen;
    const TArray<TSharedPtr<FJsonValue>>* Projectiles=nullptr;
    if(Battle.IsValid()&&Battle->TryGetArrayField(TEXT("labProjectiles"),Projectiles))
        for(const auto& Value:*Projectiles)
        {
            if(Seen.Num()>=128)break;
            if(!Value.IsValid()||Value->Type!=EJson::Object)continue;
            const auto Projectile=Value->AsObject();const FString Id=String(Projectile,TEXT("id"));
            const FString Kind=String(Projectile,TEXT("projectile"));
            if(Id.IsEmpty()||(Kind!=TEXT("rocket")&&Kind!=TEXT("magma")))continue;
            const auto Definition=Object(CombatEffects,Kind==TEXT("rocket")?TEXT("labRocket"):TEXT("fireball"));
            if(!Definition.IsValid())continue;
            const FString Key=TEXT("lab_projectile_")+Id;
            if(Seen.Contains(Key))continue;
            Seen.Add(Key);
            for(auto& Effect:EffectPool)if(Effect.bActive&&Effect.ProjectileIdentity==Id)
            {Effect.bActive=false;ReleaseSprite(Effect.Key);}
            if(!SeenLabProjectiles.Contains(Id)){SeenLabProjectiles.Add(Id);LabProjectileOrder.Add(Id);}
            while(LabProjectileOrder.Num()>512){SeenLabProjectiles.Remove(LabProjectileOrder[0]);LabProjectileOrder.RemoveAt(0);}
            const FVector2D Position(Number(Projectile,TEXT("x")),Number(Projectile,TEXT("y")));
            const FVector2D Target(Number(Projectile,TEXT("targetX")),Number(Projectile,TEXT("targetY")));
            const FVector2D Velocity(Number(Projectile,TEXT("velocityX")),Number(Projectile,TEXT("velocityY")));
            const FVector2D DisplayTarget=BYMLabPresentation::ProjectileDisplayTarget(Position,Target,Velocity,SnapshotInterval);
            const float PixelUnits=CellUnits/20.f,Scale=Number(Definition,TEXT("sourceScale"),1);
            const float Width=Number(Definition,TEXT("frameWidth")),Height=Number(Definition,TEXT("frameHeight"));
            const FVector Offset((Width*.5-Number(Definition,TEXT("pivotX")))*PixelUnits*Scale,
                (Height*.5-Number(Definition,TEXT("pivotY")))*PixelUnits*Scale,0);
            PutSprite(Key,String(Definition,TEXT("texture")),GridToLocal(Position,20.f)+Offset,
                FVector2D(Width,Height)*PixelUnits*Scale,FLinearColor::White);
            SetAtlas(Key,Definition);
            if(auto* Visual=Sprites.Find(Key))
            {
                Visual->bMonster=false;Visual->bAmbient=false;Visual->RequestedState=TEXT("idle");
                Visual->Facing=Kind==TEXT("rocket")?BYMLabPresentation::RocketFrame(Position,Target):0;
                Visual->InterpolationStart=Visual->BasePosition;Visual->Target=GridToLocal(DisplayTarget,20.f)+Offset;
                Visual->InterpolationElapsed=0.f;Visual->InterpolationDuration=FMath::Min(SnapshotInterval,.25f);Visual->bMoving=true;
                UpdateSpriteFrame(*Visual,false);
            }
        }
    for(const FString& Key:LabProjectileKeys)if(!Seen.Contains(Key))ReleaseSprite(Key);
    LabProjectileKeys=MoveTemp(Seen);
}

double ABYMBoard::CatapultStageHeight() const
{
    // Flash starts above StageHeight. Convert the current orthographic viewport
    // height into source pixels, so falling sprites also enter from off-screen
    // when the native client is zoomed or uses a different aspect ratio.
    const APlayerController* Controller=UGameplayStatics::GetPlayerController(this,0);
    const APawn* Pawn=Controller?Controller->GetPawn():nullptr;
    const UCameraComponent* ViewCamera=Pawn?Pawn->FindComponentByClass<UCameraComponent>():nullptr;
    if(!ViewCamera||!FMath::IsFinite(ViewCamera->OrthoWidth)||ViewCamera->OrthoWidth<=0.)return 720.;
    int32 ViewWidth=0,ViewHeight=0;
    Controller->GetViewportSize(ViewWidth,ViewHeight);
    const double Aspect=ViewWidth>0&&ViewHeight>0?static_cast<double>(ViewWidth)/ViewHeight:
        (ViewCamera->AspectRatio>0.f?ViewCamera->AspectRatio:16./9.);
    return FMath::Max(1.,ViewCamera->OrthoWidth/Aspect/(CellUnits/20.));
}

void ABYMBoard::ApplyCatapultBombardments(const TSharedPtr<FJsonObject>& Battle)
{
    if(!Battle.IsValid()){ClearCatapultBombardments();return;}
    const double ServerTime=Number(Battle,TEXT("serverTime"));
    if(!FMath::IsFinite(ServerTime)||ServerTime<0.)return;
    // Completed-battle snapshots repeat the final host timestamp. Do not reset
    // the local clock on those duplicates: the terminal burst must finish.
    if(CatapultBatches.IsEmpty()||ServerTime>CatapultServerTime)
    {CatapultServerTime=ServerTime;CatapultReceivedAt=BunkerClock;}
    const TArray<TSharedPtr<FJsonValue>>* Bombardments=nullptr;
    if(!Battle->TryGetArrayField(TEXT("bombardments"),Bombardments))return;
    if(AnimationClock-SoundWindowStartedAt>=1.f){SoundWindowStartedAt=AnimationClock;CombatSoundsInWindow=0;}
    int32 SoundsInBatch=0;
    for(const auto& Value:*Bombardments)
    {
        if(!Value.IsValid()||Value->Type!=EJson::Object)continue;
        const auto Launch=Value->AsObject();
        const FString LaunchId=String(Launch,TEXT("id")),Item=String(Launch,TEXT("item"));
        const auto* Ammo=BYMCatapultRules::Find(Item);
        const double Seed=Number(Launch,TEXT("seed")),LaunchedAt=Number(Launch,TEXT("launchedAt"),-1.);
        const FVector2D Target(Number(Launch,TEXT("x")),Number(Launch,TEXT("y")));
        if(!Ammo||LaunchId.IsEmpty()||LaunchId.Len()>96||!FMath::IsFinite(Seed)||Seed<1.||Seed>4294967295.
            ||Seed!=static_cast<uint32>(Seed)||!FMath::IsFinite(LaunchedAt)||LaunchedAt<0.||LaunchedAt>ServerTime+.01
            ||ServerTime-LaunchedAt>BYMCatapultRules::VisualSeconds||!FMath::IsFinite(Target.X)||!FMath::IsFinite(Target.Y)
            ||Target.X<YardBounds.Min.X||Target.Y<YardBounds.Min.Y||Target.X>=YardBounds.Max.X||Target.Y>=YardBounds.Max.Y)continue;
        // Launch identities and resource families are immutable for this battle.
        // Retain at most one original salvo per family, including its ground
        // debris, even after compact public records age out of snapshots.
        bool bKnown=false;
        for(const auto& Existing:CatapultBatches)
            if(Existing.Id==LaunchId||Existing.Resource==Ammo->Resource){bKnown=true;break;}
        if(bKnown||CatapultBatches.Num()>=BYMCatapultPresentation::MaximumBatches)continue;
        FBYMCatapultBatchVisual Batch;
        Batch.Id=LaunchId;Batch.Item=Item;Batch.Seed=static_cast<uint32>(Seed);Batch.Resource=Ammo->Resource;
        Batch.Target=Target;Batch.LaunchedAt=LaunchedAt;Batch.PresentedAge=FMath::Max(0.,ServerTime-LaunchedAt);
        Batch.StageHeight=CatapultStageHeight();Batch.Particles.Reserve(Ammo->Particles);
        for(int32 Index=0;Index<Ammo->Particles;++Index)
        {
            FBYMCatapultParticleVisual ParticleVisual;
            ParticleVisual.Particle=BYMCatapultRules::Particle(Batch.Seed,*Ammo,Index);
            ParticleVisual.Key=FString::Printf(TEXT("catapult_particle_%d_%d"),Ammo->Resource,Index);
            Batch.Particles.Add(MoveTemp(ParticleVisual));
        }
        CatapultBatches.Add(MoveTemp(Batch));
        // Repeated snapshots never replay sound; catch-up launches use the same
        // age window as existing combat sounds and are otherwise silent.
        const TCHAR* Sound=Ammo->Resource==1?TEXT("twigbomb"):(Ammo->Resource==2?TEXT("pebblebomb"):TEXT("puttybomb"));
        PlayCombatSound(Sound,Battle,static_cast<float>(FMath::Max(0.,ServerTime-LaunchedAt)),SoundsInBatch);
    }
    PresentCatapultBombardments();
}

void ABYMBoard::PresentCatapultBombardments()
{
    const float PixelUnits=CellUnits/20.f;
    const double ServerTime=CatapultServerTime+FMath::Max(0.,BunkerClock-CatapultReceivedAt);
    for(auto& Batch:CatapultBatches)
    {
        // A delayed duplicate cannot rewind a falling sprite or replay impacts.
        Batch.PresentedAge=FMath::Max(Batch.PresentedAge,ServerTime-Batch.LaunchedAt);
        for(auto& ParticleVisual:Batch.Particles)
        {
            if(ParticleVisual.bSettled)continue;
            const auto& Particle=ParticleVisual.Particle;
            const auto Sample=BYMCatapultPresentation::Sample(Batch.Resource,Particle.Variant,Particle.ImpactVariant,
                Batch.PresentedAge,Particle.Delay,Particle.Duration,Batch.StageHeight);
            if(!Sample.bVisible)
            {
                if(Sample.bSettled)
                {ReleaseSprite(ParticleVisual.Key);CatapultSpriteKeys.Remove(ParticleVisual.Key);ParticleVisual.bSettled=true;}
                continue;
            }
            const auto& SpriteSheet=BYMCatapultPresentation::Sheet(Sample.SheetIndex);
            auto Atlas=CatapultAtlases.FindRef(Sample.SheetIndex);
            if(!Atlas.IsValid())
            {
                Atlas=MakeShared<FJsonObject>();
                Atlas->SetStringField(TEXT("texture"),SpriteSheet.Texture);
                Atlas->SetNumberField(TEXT("frameWidth"),SpriteSheet.FrameWidth);Atlas->SetNumberField(TEXT("frameHeight"),SpriteSheet.FrameHeight);
                Atlas->SetNumberField(TEXT("textureWidth"),SpriteSheet.Width);Atlas->SetNumberField(TEXT("textureHeight"),SpriteSheet.Height);
                Atlas->SetNumberField(TEXT("columns"),SpriteSheet.Columns);Atlas->SetNumberField(TEXT("rows"),SpriteSheet.Rows);
                Atlas->SetNumberField(TEXT("frames"),SpriteSheet.Columns*SpriteSheet.Rows);
                CatapultAtlases.Add(Sample.SheetIndex,Atlas);
            }
            const FVector Location=GridToLocal(Batch.Target+Particle.Offset,Sample.bAirborne?20.1f:.06f)
                +FVector(Sample.CenterOffset.X*PixelUnits,Sample.CenterOffset.Y*PixelUnits,0);
            PutSprite(ParticleVisual.Key,SpriteSheet.Texture,Location,
                FVector2D(SpriteSheet.FrameWidth,SpriteSheet.FrameHeight)*PixelUnits,FLinearColor::White);
            CatapultSpriteKeys.Add(ParticleVisual.Key);
            SetAtlas(ParticleVisual.Key,Atlas);
            if(auto* Visual=Sprites.Find(ParticleVisual.Key))
            {
                Visual->bCatapultFrame=true;Visual->bMoving=false;Visual->bMonster=false;Visual->bAmbient=false;
                if(Visual->bAtlasReady&&Visual->Material.IsValid())
                {
                    const FVector2D Offset=BYMSpriteAtlas::FrameOffset(Visual->AtlasLayout,Sample.Column,Sample.Row);
                    Visual->Material->SetVectorParameterValue(TEXT("UVOffset"),FLinearColor(Offset.X,Offset.Y,0,0));
                    ParticleVisual.bSettled=Sample.bSettled;
                }
            }
        }
    }
}

void ABYMBoard::ClearCatapultBombardments()
{
    for(const FString& Key:CatapultSpriteKeys)ReleaseSprite(Key);
    CatapultSpriteKeys.Empty();CatapultBatches.Empty();
    CatapultServerTime=0.;CatapultReceivedAt=BunkerClock;
}

bool ABYMBoard::CanPresentBuilding(const TSharedPtr<FJsonObject>& Building,const FString& ViewerId,
    const FString& YardId,const TSharedPtr<FJsonObject>& Yard) const
{
    const double Type=Number(Building,TEXT("type"));
    if(Type!=24.&&Type!=117.)return true;
    if(ViewerId.IsEmpty())return false;
    if(ViewerId==YardId)return true;
    // Owned Map Room sites have a site ID, not their account owner's yard ID.
    // Use only the matching ownership metadata in this authoritative snapshot.
    const auto Cell=Object(Yard,TEXT("mapCell"));
    return String(Yard,TEXT("mapRelationship"))==TEXT("self")
        &&String(Cell,TEXT("ownerId"))==ViewerId&&String(Cell,TEXT("yardId"))==YardId;
}

void ABYMBoard::ApplyTrapBlasts(const TSharedPtr<FJsonObject>& Battle,double ServerTime)
{
    if(!Battle.IsValid())return;
    const TArray<TSharedPtr<FJsonValue>>* History=nullptr;
    if(!Battle->TryGetArrayField(TEXT("trapBlasts"),History)||!History)return;
    if(AnimationClock-SoundWindowStartedAt>=1.f){SoundWindowStartedAt=AnimationClock;CombatSoundsInWindow=0;}
    int32 SoundsInBatch=0;
    // History reveals only consumed traps. It survives the short event tail,
    // allowing late viewers/reloads to reconstruct the original spent artwork.
    const int32 Start=FMath::Max(0,History->Num()-128);
    for(int32 Index=Start;Index<History->Num();++Index)
    {
        const auto& Value=(*History)[Index];
        if(!Value.IsValid()||Value->Type!=EJson::Object)continue;
        const auto Event=Value->AsObject();
        const double At=Number(Event,TEXT("at"),-1.);
        if(!FMath::IsFinite(At)||At<0.||!FMath::IsFinite(ServerTime)||At>ServerTime+.001)continue;
        PresentTrapBlast(Event,Battle,static_cast<float>(FMath::Max(0.,ServerTime-At)),SoundsInBatch);
    }
}

void ABYMBoard::PresentTrapBlast(const TSharedPtr<FJsonObject>& Event,const TSharedPtr<FJsonObject>& Battle,
    float Age,int32& SoundsInBatch)
{
    if(!Event.IsValid()||!Battle.IsValid()||!FMath::IsFinite(Age)||Age<0.f||Age>=172800.f)return;
    const FString Id=String(Event,TEXT("id"));
    const double Type=Number(Event,TEXT("buildingType"));
    const FVector2D Position(Number(Event,TEXT("sourceX")),Number(Event,TEXT("sourceY")));
    if(Id.IsEmpty()||Id.Len()>160||(Type!=24.&&Type!=117.)||!Event->HasField(TEXT("sourceX"))||!Event->HasField(TEXT("sourceY"))
        ||!FMath::IsFinite(Position.X)||!FMath::IsFinite(Position.Y)
        ||Position.X<YardBounds.Min.X||Position.Y<YardBounds.Min.Y||Position.X>=YardBounds.Max.X||Position.Y>=YardBounds.Max.Y)return;
    const FString Key=TEXT("trap_spent_")+Id;
    const bool bSeen=SeenTrapBlasts.Contains(Id);
    if(!bSeen)
    {
        // A battle has at most128 retained source trap records. A separate
        // bounded identity set also deduplicates the ordinary combat-event tail.
        if(SeenTrapBlasts.Num()>=1024)return;
        SeenTrapBlasts.Add(Id);
        while(TrapBlastOrder.Num()>=128){ReleaseSprite(TrapBlastOrder[0]);TrapBlastOrder.RemoveAt(0);}
        TrapBlastOrder.Add(Key);
    }
    else if(!TrapBlastOrder.Contains(Key))return;
    const auto Spent=MakeShared<FJsonObject>();
    Spent->SetNumberField(TEXT("type"),Type);Spent->SetNumberField(TEXT("level"),1);
    Spent->SetNumberField(TEXT("hp"),0);Spent->SetNumberField(TEXT("maxHp"),10);Spent->SetNumberField(TEXT("size"),1);
    Spent->SetNumberField(TEXT("x"),Position.X);Spent->SetNumberField(TEXT("y"),Position.Y);
    // This visual is deliberately absent from Buildings: it is no longer a
    // selectable/repairable structure. Reconcile again for texture readiness.
    PutBuildingSprite(Key,Spent,FLinearColor::White);
    if(bSeen)return;
    const FString ScorchKey=TEXT("scorch_")+Id;
    if(Boolean(Event,TEXT("scorch"),false)&&!ScorchExpiry.Contains(ScorchKey))
    {
        while(ScorchOrder.Num()>=128)
        {
            const FString Oldest=ScorchOrder[0];ScorchOrder.RemoveAt(0);
            ScorchExpiry.Remove(Oldest);ReleaseSprite(Oldest);
        }
        const float PixelUnits=CellUnits/20.f;
        PutSprite(ScorchKey,TEXT("source_client/images/1820_ParticleScorch1_ParticleScorch1.png"),
            GridToLocal(Position,0.f)+FVector(0,5.f*PixelUnits,0),FVector2D(200,100)*PixelUnits,FLinearColor::White);
        SetAtlas(ScorchKey,nullptr);
        ScorchOrder.Add(ScorchKey);ScorchExpiry.Add(ScorchKey,AnimationClock+172800.f-Age);
    }
    // A host reload can restore an age-zero blast. Its consumed art remains,
    // but its one-shot sound and airborne giblets must not replay on reconnect.
    const bool bRestored=Boolean(Event,TEXT("restored"),false);
    if(!bRestored)PlayCombatSound(TEXT("trap"),Battle,Age,SoundsInBatch);
    const double Killed=Number(Event,TEXT("killed"));
    if(!bRestored&&Age<=SnapshotInterval+.15f&&String(Battle,TEXT("phase"))!=TEXT("completed")&&FMath::IsFinite(Killed)&&Killed>0.)
        SpawnTrapGiblets(Id,Position,static_cast<int32>(FMath::Min(Killed,10.)));
}

void ABYMBoard::SpawnTrapGiblets(const FString& EventId,const FVector2D& Position,int32 Killed)
{
    const auto Definition=Object(CombatEffects,TEXT("juicerGiblet"));if(!Definition.IsValid())return;
    const FString Texture=String(Definition,TEXT("texture"));if(Texture.IsEmpty())return;
    int32 Active=0;for(const auto& Effect:EffectPool)if(Effect.bActive&&Effect.bGiblet)++Active;
    const int32 Count=FMath::Min(FMath::Clamp(Killed,0,10)*2,FMath::Max(0,20-Active));
    const float PixelUnits=CellUnits/20.f,Scale=.8f;
    const float Width=Number(Definition,TEXT("frameWidth"),6),Height=Number(Definition,TEXT("frameHeight"),6);
    const FVector Offset((Width*.5-Number(Definition,TEXT("pivotX"),2.55))*PixelUnits*Scale,
        (Height*.5-Number(Definition,TEXT("pivotY"),2.8))*PixelUnits*Scale,0);
    const FVector Anchor=GridToLocal(Position,20.f);
    FRandomStream Random(static_cast<int32>(GetTypeHash(CurrentBattle+EventId)));
    for(int32 Index=0;Index<Count;++Index)
    {
        int32 Slot=INDEX_NONE;
        for(int32 I=0;I<EffectPool.Num();++I)if(!EffectPool[I].bActive){Slot=I;break;}
        if(Slot==INDEX_NONE&&EffectPool.Num()<128)Slot=EffectPool.AddDefaulted();
        if(Slot==INDEX_NONE)break;
        // BTRAP/BHEAVYTRAP: GIBLETS.Create(anchor+(0,3),.8,75,2)
        // per kill. The supplied source passes0..360 directly to cos/sin.
        float Distance=Random.FRandRange(15.f,75.f);if(Random.FRand()<=.3f)Distance*=1.5f;
        const float Angle=Random.FRandRange(0.f,360.f);
        const float X=FMath::Cos(Angle)*Distance,Y=FMath::Sin(Angle)*Distance;
        const FVector Start=Anchor+FVector(Random.FRandRange(-3.f,3.f)*PixelUnits,
            (3.f+Random.FRandRange(-2.f,2.f))*PixelUnits,0)+Offset;
        auto& Effect=EffectPool[Slot];Effect.Key=FString::Printf(TEXT("fx_%d"),Slot);
        Effect.Start=Start;Effect.End=Start+FVector((X-Y)*PixelUnits,(X+Y)*.5f*PixelUnits,0);
        Effect.StartedAt=AnimationClock+(Index%2)*.01f;
        Effect.Duration=FMath::Max(.3f,FMath::Sqrt(Distance*.3f)*.2f);
        Effect.bProjectile=true;Effect.bGiblet=true;Effect.bInfernoDirt=false;Effect.bActive=true;
        Effect.FollowTarget.Empty();Effect.ProjectileIdentity.Empty();
        Effect.Tint=FLinearColor::White;Effect.AlphaDivisorPerFrame=1.f;
        PutSprite(Effect.Key,Texture,Effect.Start,FVector2D(Width,Height)*PixelUnits*Scale,FLinearColor::White);
        SetAtlas(Effect.Key,Definition);
        if(auto* Visual=Sprites.Find(Effect.Key))
        {
            Visual->bMonster=false;Visual->bAmbient=false;Visual->EffectStartedAt=Effect.StartedAt;
            Visual->EffectDuration=Effect.Duration;Visual->RequestedState=TEXT("idle");Visual->DisplayedState.Empty();
            Visual->bPresentationVisible=Index%2==0;
            if(Visual->Mesh.IsValid())
            {Visual->Mesh->SetVisibility(Visual->bPresentationVisible&&Visual->bAtlasReady);Visual->Mesh->SetRelativeRotation(FRotator::ZeroRotator);}
        }
    }
}

void ABYMBoard::ClearTrapBlasts()
{
    for(const FString& Key:TrapBlastOrder)ReleaseSprite(Key);
    TrapBlastOrder.Empty();SeenTrapBlasts.Empty();
}

void ABYMBoard::ClearCombatEffects()
{
    ClearChaosPresentation();
    ClearInfernoTowerPresentation();
    ClearCatapultBombardments();
    ClearTrapBlasts();
    ClearRailgunBeams();
    ClearChampionProjectiles();
    for(const auto& Effect:EffectPool)ReleaseSprite(Effect.Key);
    EffectPool.Empty();SeenBattleEvents.Empty();BattleEventOrder.Empty();
    for(const FString& Key:LabProjectileKeys)ReleaseSprite(Key);
    LabProjectileKeys.Empty();SeenLabProjectiles.Empty();LabProjectileOrder.Empty();
}

void ABYMBoard::SpawnCombatEffect(const TSharedPtr<FJsonObject>& Definition,const FVector2D& Start,
    const FVector2D& End,float Age,bool bProjectile,const FVector2D& MuzzleOffset,
    float DurationOverride,const FString& FollowTarget,const FString& ProjectileIdentity)
{
    if(!Definition.IsValid())return;
    const FString Texture=String(Definition,TEXT("texture"));if(Texture.IsEmpty())return;
    const float PixelUnits=CellUnits/20.f;
    const float Scale=Number(Definition,TEXT("sourceScale"),1);
    const FString Mode=String(Definition,TEXT("animationMode"));
    const bool bBeam=Mode==TEXT("source_vector_beam"),bBolt=Mode==TEXT("source_vector_bolt");
    const FVector From=GridToLocal(Start,20.f)+FVector(MuzzleOffset.X*PixelUnits,MuzzleOffset.Y*PixelUnits,0);
    const FVector To=GridToLocal(End,20.01f);
    const float FlightSeconds=FMath::Clamp(static_cast<float>((To-From).Size2D()/(PixelUnits*600.f)),.08f,.55f);
    const float Duration=FMath::Clamp(DurationOverride>0.f?DurationOverride:
        static_cast<float>(Number(Definition,TEXT("duration"),bProjectile?FlightSeconds:.6f)),.04f,3.f);
    // Present fresh events when they arrive, including source flashes shorter
    // than the network snapshot interval. Discard old catch-up effects.
    if(Age>FMath::Max(Duration,SnapshotInterval+.25f))return;
    const float PlaybackAge=Age<=SnapshotInterval+.15f?0.f:Age;
    const uint32 RGB=static_cast<uint32>(Number(Definition,TEXT("rgb"),0xffffff));
    const FLinearColor Tint=FLinearColor::FromSRGBColor(FColor((RGB>>16)&255,(RGB>>8)&255,RGB&255,255));
    auto Emit=[&](const FVector& A,const FVector& B,bool bLine,float Width)
    {
        constexpr int32 MaximumEffects=128;
        int32 Slot=INDEX_NONE;
        for(int32 I=0;I<EffectPool.Num();++I)if(!EffectPool[I].bActive){Slot=I;break;}
        if(Slot==INDEX_NONE&&EffectPool.Num()<MaximumEffects)Slot=EffectPool.AddDefaulted();
        if(Slot==INDEX_NONE)
        {
            Slot=0;
            for(int32 I=1;I<EffectPool.Num();++I)if(EffectPool[I].StartedAt<EffectPool[Slot].StartedAt)Slot=I;
        }
        FBYMCombatEffect& Effect=EffectPool[Slot];
        Effect.Key=FString::Printf(TEXT("fx_%d"),Slot);
        Effect.Start=A;Effect.End=B;Effect.StartedAt=AnimationClock-PlaybackAge;Effect.Duration=Duration;
        Effect.bProjectile=bProjectile&&!bLine;Effect.bGiblet=false;Effect.bInfernoDirt=false;Effect.FollowTarget=FollowTarget;
        Effect.ProjectileIdentity=ProjectileIdentity;
        Effect.bActive=true;Effect.Tint=Tint;
        Effect.AlphaDivisorPerFrame=Number(Definition,TEXT("alphaDivisorPerFrame"),1);
        const float FrameWidth=Number(Definition,TEXT("frameWidth"),1),FrameHeight=Number(Definition,TEXT("frameHeight"),1);
        const FVector Offset((FrameWidth*.5-Number(Definition,TEXT("pivotX"),FrameWidth*.5))*PixelUnits*Scale,
            (FrameHeight*.5-Number(Definition,TEXT("pivotY"),FrameHeight*.5))*PixelUnits*Scale,0);
        Effect.Start+=bLine?FVector::ZeroVector:Offset;Effect.End+=bLine?FVector::ZeroVector:Offset;
        const FVector Location=bLine?(A+B)*.5:(Effect.bProjectile?Effect.Start:Effect.End);
        const FVector2D Size=bLine?FVector2D(FMath::Max(1.,(B-A).Size2D()),Width*PixelUnits)
            :FVector2D(FrameWidth,FrameHeight)*PixelUnits*Scale;
        PutSprite(Effect.Key,Texture,Location,Size,Tint);
        SetAtlas(Effect.Key,Definition);
        if(FBYMSpriteVisual* Visual=Sprites.Find(Effect.Key))
        {
            Visual->bMonster=false;Visual->bAmbient=false;Visual->RequestedState=TEXT("idle");
            Visual->EffectStartedAt=Effect.StartedAt;Visual->EffectDuration=Duration;
            if(String(Definition,TEXT("mode"))==TEXT("directional"))
                Visual->Facing=BYMLabPresentation::RocketFrame(Start,End);
            Visual->DisplayedState.Empty();SetAnimation(*Visual,TEXT("idle"));
            Visual->AnimationStartedAt=Effect.StartedAt;
            if(Mode==TEXT("particle_life_selects_frame"))Visual->FPS=Visual->Frames/Duration;
            if(Visual->Mesh.IsValid())
            {
                Visual->bPresentationVisible=true;
                Visual->Mesh->SetVisibility(Visual->bAtlasReady&&TextureCache.FindRef(Texture)!=nullptr);
                Visual->Mesh->SetRelativeRotation(bLine?FRotator(0,FMath::RadiansToDegrees(FMath::Atan2((B-A).Y,(B-A).X)),0):FRotator::ZeroRotator);
            }
        }
    };
    if(bBolt)
    {
        // Original EFFECTS.Lightning builds a jittered, colored vector path.
        // Reproduce its segments with native planes; no replacement sprite art.
        const float SegmentPixels=FMath::Max(1.f,static_cast<float>(Number(Definition,TEXT("segmentPixels"),30)));
        const int32 Segments=FMath::Clamp(FMath::CeilToInt((To-From).Size2D()/(SegmentPixels*PixelUnits)),1,24);
        FRandomStream Random(GetTypeHash(CurrentBattle)^GetTypeHash(BattleEventOrder.Num()));
        FVector Previous=From;
        for(int32 I=1;I<=Segments;++I)
        {
            FVector Next=FMath::Lerp(From,To,static_cast<float>(I)/Segments);
            if(I<Segments)
            {
                const float Min=Number(Definition,TEXT("jitterMinimumPixels"),-7);
                const float Max=Min+Number(Definition,TEXT("jitterRangePixels"),15);
                Next.X+=Random.FRandRange(Min,Max)*PixelUnits;Next.Y+=Random.FRandRange(Min,Max)*PixelUnits;
            }
            Emit(Previous,Next,true,Number(Definition,TEXT("lineWidthPixels"),1));Previous=Next;
        }
    }
    else Emit(From,To,bBeam,bBeam?Number(Definition,TEXT("lineWidthMinPixels"),2):1);
}

void ABYMBoard::PlayCombatSound(const FString& SoundKey,const TSharedPtr<FJsonObject>& Battle,
    float Age,int32& SoundsInBatch)
{
    const auto* Settings=GetDefault<UBYMSettings>();
    const FString SoundPath=String(CombatSounds,*SoundKey);
    const float* LastSound=LastCombatSoundAt.Find(SoundKey);
    if(Settings->bCombatSoundsEnabled&&Settings->CombatSoundVolume>0&&GetNetMode()!=NM_DedicatedServer
        &&String(Battle,TEXT("phase"))!=TEXT("completed")&&Age<=SnapshotInterval+.15f
        &&!SoundPath.IsEmpty()&&SoundsInBatch<2&&CombatSoundsInWindow<12
        &&(!LastSound||AnimationClock-*LastSound>=.12f))
    {
        USoundBase* Sound=CombatSoundCache.FindRef(SoundKey).Get();
        if(!CombatSoundCache.Contains(SoundKey))
        {
            Sound=LoadObject<USoundBase>(nullptr,*AssetObjectPath(SoundPath));
            CombatSoundCache.Add(SoundKey,Sound);
        }
        if(Sound)
        {
            const float SourceGain=SoundKey==TEXT("railgun1")?.8f:1.f;
            UGameplayStatics::PlaySound2D(this,Sound,FMath::Clamp(Settings->CombatSoundVolume,0.f,1.f)*SourceGain);
            LastCombatSoundAt.Add(SoundKey,AnimationClock);++SoundsInBatch;++CombatSoundsInWindow;
        }
    }
}

void ABYMBoard::ApplyCombatEvents(const TSharedPtr<FJsonObject>& Battle,double ServerTime)
{
    const TArray<TSharedPtr<FJsonValue>>* Events=nullptr;
    if(!Battle.IsValid()||!Battle->TryGetArrayField(TEXT("events"),Events))return;
    if(AnimationClock-SoundWindowStartedAt>=1.f){SoundWindowStartedAt=AnimationClock;CombatSoundsInWindow=0;}
    int32 SoundsInBatch=0;
    for(const auto& Value:*Events)
    {
        if(!Value.IsValid()||Value->Type!=EJson::Object)continue;
        const auto Event=Value->AsObject();const FString Id=String(Event,TEXT("id"));
        if(Id.IsEmpty()||SeenBattleEvents.Contains(Id))continue;
        SeenBattleEvents.Add(Id);BattleEventOrder.Add(Id);
        while(BattleEventOrder.Num()>512){SeenBattleEvents.Remove(BattleEventOrder[0]);BattleEventOrder.RemoveAt(0);}
        const float Age=FMath::Max(0.,ServerTime-Number(Event,TEXT("at"),ServerTime));
        FVector2D From(Number(Event,TEXT("sourceX")),Number(Event,TEXT("sourceY")));
        const FVector2D To(Number(Event,TEXT("targetX")),Number(Event,TEXT("targetY")));
        const FString Kind=String(Event,TEXT("kind"));
        if(Kind==TEXT("infernoBurn")||Kind==TEXT("infernoBurrow")||Kind==TEXT("infernoEmerge"))
            PresentInfernoMonsterEvent(Event,Battle,Age,SoundsInBatch);
        else if(Kind.StartsWith(TEXT("chaos")))
            PresentChaosEvent(Event,Battle,Age,SoundsInBatch);
        else if(Kind.StartsWith(TEXT("quake"))||Kind==TEXT("infernoTowerImpact")
            ||(bInfernoYard&&Kind==TEXT("defenseAttack")&&(Number(Event,TEXT("buildingType"))==130.||Number(Event,TEXT("buildingType"))==132.)))
            PresentInfernoTowerEvent(Event,Battle,Age,SoundsInBatch);
        else if(Kind==TEXT("defenseAttack"))
        {
            const int32 BuildingType=static_cast<int32>(Number(Event,TEXT("buildingType")));
            const auto Def=PresentationBuilding(BuildingType);
            const auto Presentation=Object(Def,TEXT("combatPresentation"));
            PlayCombatSound(String(Presentation,TEXT("sound")),Battle,Age,SoundsInBatch);
            FVector2D Muzzle=FVector2D::ZeroVector;
            if(BuildingType!=138)
            {
                const TArray<TSharedPtr<FJsonValue>>* Offset=nullptr;
                if(Presentation.IsValid()&&Presentation->TryGetArrayField(TEXT("muzzleOffsetPixels"),Offset)&&Offset->Num()==2)
                    Muzzle=FVector2D((*Offset)[0]->AsNumber(),(*Offset)[1]->AsNumber());
                const auto Building=Buildings.FindRef(String(Event,TEXT("actor")));
                if(Building.IsValid())From=FVector2D(Number(Building,TEXT("x")),Number(Building,TEXT("y")));
            }
            // GuardTowerStronghold has four independently aimed source guns.
            // Their host-authored event positions already include each emitter;
            // replacing them with the building origin collapses all four beams.
            SpawnCombatEffect(Object(CombatEffects,*String(Presentation,TEXT("projectile"))),From,To,Age,true,Muzzle);
        }
        else if(Kind==TEXT("railgunFire"))
            PresentRailgunShot(Event,Battle,Age,SoundsInBatch);
        else if(Kind==TEXT("trapBlast"))
            PresentTrapBlast(Event,Battle,Age,SoundsInBatch);
        else if(Kind==TEXT("bunkerDoor"))
            PlayCombatSound(TEXT("bunkerdoor"),Battle,Age,SoundsInBatch);
        else if(Kind==TEXT("monsterHeal"))
        {
            const auto Def=MonsterCatalog.FindRef(String(Event,TEXT("monsterType")));
            // Negative source fireballs use the original green healing frame;
            // their launch is not a hostile hit and must never spawn damage smoke.
            SpawnCombatEffect(Object(CombatEffects,*String(Def,TEXT("projectileKey"),TEXT("healball"))),From,To,Age,true,
                FVector2D(0,-108),Number(Event,TEXT("travelSeconds"),.2),TEXT("m_")+String(Event,TEXT("target")));
        }
        else if(Kind==TEXT("monsterAttack")||Kind==TEXT("defenderAttack"))
        {
            const auto Def=MonsterCatalog.FindRef(String(Event,TEXT("monsterType")));
            const auto* Actor=Sprites.Find((Kind==TEXT("defenderAttack")?TEXT("d_"):TEXT("m_"))+String(Event,TEXT("actor")));
            const FString Type=String(Event,TEXT("monsterType"));
            if(Type==TEXT("IC7")||(Actor&&Actor->LabLevel>0&&(Type==TEXT("C12")||Type==TEXT("C14"))))continue;
            const FString Projectile=String(Def,TEXT("projectileKey"));
            if(!Projectile.IsEmpty())SpawnCombatEffect(Object(CombatEffects,*Projectile),From,To,Age,true);
            // Contact feedback uses the original particle, never client damage.
            SpawnCombatEffect(Object(CombatEffects,TEXT("smoke")),To,To,Age,false);
        }
        else if(Kind==TEXT("labProjectile"))
        {
            const FString ProjectileId=String(Event,TEXT("projectileId"));
            if(ProjectileId.IsEmpty()||SeenLabProjectiles.Contains(ProjectileId))continue;
            SeenLabProjectiles.Add(ProjectileId);LabProjectileOrder.Add(ProjectileId);
            while(LabProjectileOrder.Num()>512){SeenLabProjectiles.Remove(LabProjectileOrder[0]);LabProjectileOrder.RemoveAt(0);}
            const FString ProjectileKind=String(Event,TEXT("projectile"));
            if(ProjectileKind!=TEXT("rocket")&&ProjectileKind!=TEXT("magma"))continue;
            const auto Definition=Object(CombatEffects,ProjectileKind==TEXT("rocket")?TEXT("labRocket"):TEXT("fireball"));
            // A projectile which both launched and impacted between updates
            // still gets a bounded source-art flight. Live records above take
            // precedence, so they never produce a second event-driven copy.
            SpawnCombatEffect(Definition,From,To,Age,true,FVector2D::ZeroVector,Number(Event,TEXT("travelSeconds"),.2),FString(),ProjectileId);
        }
        else if(Kind==TEXT("championProjectile"))
        {
            const FString ProjectileId=String(Event,TEXT("projectileId"));
            if(ProjectileId.IsEmpty()||SeenChampionProjectiles.Contains(ProjectileId))continue;
            SeenChampionProjectiles.Add(ProjectileId);ChampionProjectileOrder.Add(ProjectileId);
            while(ChampionProjectileOrder.Num()>512){SeenChampionProjectiles.Remove(ChampionProjectileOrder[0]);ChampionProjectileOrder.RemoveAt(0);}
            if(String(Event,TEXT("projectile"))!=TEXT("fomor"))continue;
            SpawnCombatEffect(Object(ChampionEffects,TEXT("fomorProjectile")),From,To,Age,true,
                FVector2D::ZeroVector,Number(Event,TEXT("travelSeconds"),.2),FString(),ProjectileId);
        }
        else if(Kind==TEXT("monsterExplode"))
        {
            // Active-source Eye-Ra uses EFFECTS.Scorch, not a looping fireball.
            // Keep the original ground mark after transient battle FX expire.
            const FString Key=TEXT("scorch_")+Id;
            if(Boolean(Event,TEXT("scorch"),true)&&Number(Event,TEXT("damage"))>0.&&!ScorchExpiry.Contains(Key)&&Age<172800.f)
            {
                while(ScorchOrder.Num()>=128)
                {
                    const FString Oldest=ScorchOrder[0];ScorchOrder.RemoveAt(0);
                    ScorchExpiry.Remove(Oldest);ReleaseSprite(Oldest);
                }
                const float PixelUnits=CellUnits/20.f;
                PutSprite(Key,TEXT("source_client/images/1820_ParticleScorch1_ParticleScorch1.png"),
                    GridToLocal(From,0.f),FVector2D(200,100)*PixelUnits,FLinearColor::White);
                SetAtlas(Key,nullptr);
                ScorchOrder.Add(Key);ScorchExpiry.Add(Key,AnimationClock+172800.f-Age);
            }
        }
        else if(Kind==TEXT("buildingDestroyed"))
            SpawnCombatEffect(Object(CombatEffects,TEXT("smoke")),To,To,Age,false);
        else if((Kind==TEXT("troopDied")||Kind==TEXT("defenderDied"))&&String(Event,TEXT("monsterType"))!=TEXT("IC1"))
            SpawnCombatEffect(Object(CombatEffects,TEXT("splat")),To,To,Age,false);
    }
}

void ABYMBoard::ReleaseSprite(const FString& Key)
{
    if(Key.StartsWith(TEXT("b_")))ReleaseSprite(TEXT("railgun_turret_")+Key);
    if(Key.StartsWith(TEXT("b_")))for(int32 Index=0;Index<3;++Index)
        ReleaseSprite(FString::Printf(TEXT("lab_layer_%d_%s"),Index,*Key));
    if(Key.StartsWith(TEXT("m_"))||Key.StartsWith(TEXT("d_")))ReleaseSprite(TEXT("lab_status_")+Key);
    if(Key.StartsWith(TEXT("m_"))||Key.StartsWith(TEXT("d_"))||Key.StartsWith(TEXT("r_"))||Key.StartsWith(TEXT("champion_resident_")))
        for(int32 Sample=0;Sample<8;++Sample)ReleaseSprite(FString::Printf(TEXT("champion_aura_%d_%s"),Sample,*Key));
    if(!Key.StartsWith(TEXT("s_")))ReleaseSprite(TEXT("s_")+Key);
    if(FBYMSpriteVisual* V=Sprites.Find(Key))
        if(UStaticMeshComponent* M=V->Mesh.Get()) {VisualComponents.Remove(M);M->DestroyComponent();}
    Sprites.Remove(Key);
}

void ABYMBoard::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);AnimationClock+=DeltaSeconds;BunkerClock+=static_cast<double>(DeltaSeconds);
    for(int32 I=ScorchOrder.Num()-1;I>=0;--I)
        if(ScorchExpiry.FindRef(ScorchOrder[I])<=AnimationClock)
        {
            const FString Key=ScorchOrder[I];ScorchOrder.RemoveAt(I);
            ScorchExpiry.Remove(Key);ReleaseSprite(Key);
        }
    if(!bHasBattle)
        for(auto& Pair:Residents)
        {
            auto& Resident=Pair.Value;
            if(!Resident.Walker.bInitialized)continue;
            const auto Def=MonsterCatalog.FindRef(Resident.Type);
            const double ScreenSpeed=Number(Def,TEXT("sourceMovePixelsPerSecond"),Number(Def,TEXT("speed"),1)*18.);
            const FVector2D Heading=Resident.Walker.Facing;
            const double ScreenLength=FVector2D(Heading.X-Heading.Y,(Heading.X+Heading.Y)*.5).Size();
            const float CellsPerSecond=FMath::Clamp(static_cast<float>(ScreenSpeed/20./FMath::Max(.5,ScreenLength)),.1f,8.f)*((YardStoreCombatMask&4)?1.5f:1.f);
            BYMYardResidents::TickWalker(Resident.Walker,ResidentGrid,DeltaSeconds,CellsPerSecond);
            PutMonsterSprite(Pair.Key,Resident.Type,Resident.Walker.Position,Resident.Walker.Facing,
                Resident.Walker.bMoving?TEXT("walk"):TEXT("idle"),false,true);
        }
    PresentWorkers();
    PresentJuicers();
    PresentChampionLifecycle();
    PresentChampionResident(DeltaSeconds);
    // Static mushrooms were already positioned on receipt. Only the
    // final shake of a mushroom being picked needs a per-frame pose.
    if(bHasPickingMushroom)PresentMushrooms();
    PresentRailgunBeams();
    TArray<FVector2D> GibImpacts;
    for(FBYMCombatEffect& Effect:EffectPool)
    {
        if(!Effect.bActive)continue;
        FBYMSpriteVisual* Visual=Sprites.Find(Effect.Key);if(!Visual||!Visual->Mesh.IsValid())continue;
        const float Progress=(AnimationClock-Effect.StartedAt)/Effect.Duration;
        if(Progress<0.f){Visual->bPresentationVisible=false;Visual->Mesh->SetVisibility(false);continue;}
        if(Progress>=1.f)
        {
            if(Effect.bGiblet)GibImpacts.Add(WorldToGrid(GetActorTransform().TransformPosition(Effect.End)));
            Effect.bActive=false;Visual->bPresentationVisible=false;Visual->Mesh->SetVisibility(false);continue;
        }
        Visual->bPresentationVisible=true;
        Visual->Mesh->SetVisibility(Visual->bAtlasReady);
        if(Visual->Material.IsValid())
        {
            FLinearColor Tint=Effect.Tint;
            if(Effect.AlphaDivisorPerFrame>1.f)
                Tint.A/=FMath::Pow(Effect.AlphaDivisorPerFrame,FMath::Max(0.f,AnimationClock-Effect.StartedAt)*40.f);
            Visual->Material->SetVectorParameterValue(TEXT("SpriteTint"),Tint);
        }
        if(Effect.bProjectile)
        {
            if(!Effect.FollowTarget.IsEmpty())
            {
                const auto* Target=Sprites.Find(Effect.FollowTarget);
                if(!Target||Target->DeathStartedAt>=0.)
                {Effect.bActive=false;Visual->bPresentationVisible=false;Visual->Mesh->SetVisibility(false);continue;}
                Effect.End=FVector(Target->BasePosition.X,Target->BasePosition.Y,Effect.End.Z);
            }
            const float Alpha=(Effect.bGiblet||Effect.bInfernoDirt)?(1.f-FMath::Cos(PI*Progress))*.5f:FMath::Clamp(Progress,0.f,1.f);
            Visual->BasePosition=FMath::Lerp(Effect.Start,Effect.End,Alpha);
            if(Effect.bGiblet||Effect.bInfernoDirt)Visual->BasePosition.Y-=FMath::Sin(PI*Progress)*Effect.Duration*50.f*CellUnits/20.f;
            Visual->Mesh->SetRelativeLocation(Visual->BasePosition);
        }
    }
    // Never grow/reuse the pool while iterating it. Source splats are emitted
    // once on arrival, separately from the airborne original giblet sprite.
    int32 GibSounds=0;
    for(const FVector2D& Position:GibImpacts)
    {
        SpawnCombatEffect(Object(CombatEffects,TEXT("splat")),Position,Position,0.f,false);
        PlayCombatSound(TEXT("splat5"),nullptr,0.f,GibSounds);
    }
    TArray<FString> Expired;
    for(auto& Pair:Sprites)
    {
        FBYMSpriteVisual& V=Pair.Value; if(!V.Mesh.IsValid()) continue;
        bool bWalking=false;
        if(V.bMoving)
        {
            V.InterpolationElapsed=FMath::Min(V.InterpolationElapsed+DeltaSeconds,V.InterpolationDuration);
            const float Alpha=FMath::Clamp(V.InterpolationElapsed/FMath::Max(.01f,V.InterpolationDuration),0.f,1.f);
            bWalking=Alpha<1.f&&(V.Target-V.InterpolationStart).SizeSquared2D()>1.f;
            V.BasePosition=FMath::Lerp(V.InterpolationStart,V.Target,Alpha);
        }
        if(V.bMonster)
        {
            FVector Presented=V.BasePosition;
            const float PixelUnits=CellUnits/20.f;
            if(V.bPendingAttackFeedback&&!bWalking&&V.RequestedState==TEXT("attack"))
            {
                if(AnimationClock<=V.FeedbackExpiresAt)V.FeedbackStartedAt=AnimationClock;
                V.bPendingAttackFeedback=false;
            }
            const float AttackAge=AnimationClock-V.FeedbackStartedAt;
            const float StrikeDuration=FMath::Min(.28f,V.AttackInterval*.6f);
            const auto Attack=Object(Object(V.Atlas,TEXT("animations")),TEXT("attack"));
            const TArray<TSharedPtr<FJsonValue>>* AttackRows=nullptr;
            const bool bSourceAttack=Attack.IsValid()&&Attack->TryGetArrayField(TEXT("rows"),AttackRows)&&AttackRows->Num()>1;
            if(!V.bAmbient&&!bSourceAttack&&!bWalking&&V.RequestedState==TEXT("attack")&&AttackAge>=0&&AttackAge<StrikeDuration)
            {
                // NXT presentation feedback for original single-pose species.
                // This changes only the displayed offset, never server position,
                // damage, facing columns, range or the owned trained army.
                const FVector2D Direction=FVector2D(V.LogicalFacing.X-V.LogicalFacing.Y,
                    (V.LogicalFacing.X+V.LogicalFacing.Y)*.5).GetSafeNormal();
                const float Nudge=FMath::Sin(AttackAge/StrikeDuration*PI)*(V.bRanged?-2.f:4.f)*PixelUnits;
                Presented+=FVector(Direction.X*Nudge,Direction.Y*Nudge,0);
            }
            const float SpawnAge=AnimationClock-V.SpawnedAt;
            if(!V.bAmbient&&SpawnAge>=0&&SpawnAge<.6f&&!(V.bChampion&&V.HoverAmplitude>0.f))
                Presented.Y-=90.f*PixelUnits*(1.f-SourceBounceOut(SpawnAge/.6f));
            if(!V.bInfernoMotion)Presented.Y+=(V.HoverBaseOffset+FMath::Sin(AnimationClock*V.HoverAngularSpeed)*V.HoverAmplitude)*V.HoverScale*PixelUnits;
            else
            {
                const double Advance=FMath::Clamp(BunkerClock-V.InfernoReceivedAt,0.,FMath::Clamp(static_cast<double>(SnapshotInterval),.01,.5));
                const double Now=V.InfernoServerTime+FMath::Max(0.,BunkerClock-V.InfernoReceivedAt);
                // SpriteData already cancels the source graphicMC baseline (-36).
                double Lift=BYMInfernoMonsterPresentation::FlightLift(FMath::Max(0.,V.InfernoAltitudePixels-36.),V.InfernoSourceFrame,Advance,V.InfernoPhase==TEXT("flying"));
                if(V.InfernoJumpStartedAt>0.)Lift+=BYMInfernoMonsterPresentation::WallJumpHeight(Now-V.InfernoJumpStartedAt,V.InfernoJumpDuration,V.InfernoJumpHeight);
                if(V.InfernoPhase==TEXT("emerging"))Lift+=BYMInfernoMonsterPresentation::EmergeHeight(Now-V.InfernoEmergeStartedAt);
                if(V.DeathStartedAt>=0)Lift*=BYMInfernoMonsterPresentation::DeathFall(AnimationClock-V.DeathStartedAt);
                Presented.Y-=Lift*PixelUnits;
            }
            if(V.LabJumpStartedAt>0.)
                Presented.Y-=BYMLabPresentation::AirburstHeight(
                    V.LabServerTime+BunkerClock-V.LabReceivedAt-V.LabJumpStartedAt,
                    V.LabJumpDuration,V.LabJumpHeightPixels)*PixelUnits;
            if(auto* Shadow=Sprites.Find(TEXT("s_")+Pair.Key))
                if(Shadow->Mesh.IsValid())Shadow->Mesh->SetRelativeLocation(FVector(V.BasePosition.X+V.ShadowOffset.X,V.BasePosition.Y+V.ShadowOffset.Y,.02f));
            if(V.DeathStartedAt>=0)
            {
                const float Alpha=1.f-(AnimationClock-V.DeathStartedAt)/(V.bInfernoMotion&&V.InfernoAltitudePixels>0.?.4f:.35f);
                if(Alpha<=0){Expired.Add(Pair.Key);continue;}
                if(V.Material.IsValid())V.Material->SetVectorParameterValue(TEXT("SpriteTint"),FLinearColor(1,1,1,Alpha*V.LabOpacity));
                if(auto* Shadow=Sprites.Find(TEXT("s_")+Pair.Key))
                    if(Shadow->Material.IsValid())Shadow->Material->SetVectorParameterValue(TEXT("SpriteTint"),FLinearColor(1,1,1,Alpha));
            }
            V.Mesh->SetRelativeLocation(Presented);
            const int32 DepthOrder=SpriteSortPriority(V.BasePosition.Z);
            if(V.LastSortPriority!=DepthOrder)
            {
                V.LastSortPriority=DepthOrder;
                V.Mesh->SetTranslucentSortPriority(DepthOrder);
            }
        }
        else if(V.bMoving&&(Pair.Key.StartsWith(TEXT("lab_projectile_"))||Pair.Key.StartsWith(TEXT("champion_projectile_"))||Pair.Key.StartsWith(TEXT("chaos_projectile_"))||Pair.Key.StartsWith(TEXT("inferno_projectile_"))))V.Mesh->SetRelativeLocation(V.BasePosition);
        UpdateSpriteFrame(V,bWalking);
    }
    // Update status children after every monster's interpolation/hover/jump
    // has settled. No map insertions occur while iterating Sprites.
    for(auto& Pair:Sprites)
    {
        auto& Status=Pair.Value;if(Status.StatusParent.IsEmpty()||!Status.Mesh.IsValid())continue;
        const auto* Parent=Sprites.Find(Status.StatusParent);
        const bool bVisible=Parent&&Parent->Mesh.IsValid()&&Parent->DeathStartedAt<0&&Parent->Mesh->IsVisible();
        Status.bPresentationVisible=bVisible;Status.Mesh->SetVisibility(bVisible&&Status.bAtlasReady);
        if(bVisible)Status.Mesh->SetRelativeLocation(Parent->Mesh->GetRelativeLocation()+Status.StatusOffset);
    }
    for(const FString& Key:Expired)ReleaseSprite(Key);
    PresentChampionAuras();
    PresentCatapultBombardments();
    PresentChaosPresentation();
    PresentInfernoTowerPresentation();
}

FString ABYMBoard::GetBuildingAtCell(int32 X,int32 Y) const
{
    for(const auto& Pair:Mushrooms)
    {
        const double MX=Number(Pair.Value,TEXT("x")),MY=Number(Pair.Value,TEXT("y"));
        if(X>=MX&&Y>=MY&&X<MX+1.5&&Y<MY+1.5)return Pair.Key;
    }
    for(const auto& Pair:Buildings)
    {
        const auto& B=Pair.Value;
        const int32 BX=Number(B,TEXT("x")),BY=Number(B,TEXT("y"));
        const int32 Size=FMath::Max(1,static_cast<int32>(Number(B,TEXT("size"),5)));
        if(X>=BX&&Y>=BY&&X<BX+Size&&Y<BY+Size) return Pair.Key;
    }
    return FString();
}

FString ABYMBoard::GetBuildingAtWorld(const FVector& WorldPoint) const
{
    // Original buildings can rise well above their logical footprints. Hit the
    // visible sprite bounds first so clicking a roof selects that building.
    // This is a rectangular hit area, not an exported Flash hit silhouette.
    FString Result;
    double FrontDepth=-TNumericLimits<double>::Max();
    for(const auto& Pair:Mushrooms)
    {
        const auto* Visual=Sprites.Find(TEXT("shroom_top_")+Pair.Key);
        const auto* Mesh=Visual?Visual->Mesh.Get():nullptr;if(!Mesh||!Mesh->IsVisible())continue;
        const FVector Local=Mesh->GetComponentTransform().InverseTransformPosition(WorldPoint);
        if(FMath::Abs(Local.X)<=50.&&FMath::Abs(Local.Y)<=50.)
        {
            const double Depth=Mesh->GetComponentLocation().Z;
            if(Depth>FrontDepth){Result=Pair.Key;FrontDepth=Depth;}
        }
    }
    for(const auto& Pair:Buildings)
    {
        // Independently aimed Railgun artwork extends above its static base;
        // clicking either visible original layer selects the same building.
        for(const TCHAR* Prefix:{TEXT("b_"),TEXT("railgun_turret_b_"),TEXT("lab_layer_0_b_"),TEXT("lab_layer_1_b_"),TEXT("lab_layer_2_b_")})
        {
            const FBYMSpriteVisual* Visual=Sprites.Find(FString(Prefix)+Pair.Key);
            UStaticMeshComponent* Mesh=Visual?Visual->Mesh.Get():nullptr;
            if(!Mesh||!Mesh->IsVisible())continue;
            const FVector Local=Mesh->GetComponentTransform().InverseTransformPosition(WorldPoint);
            if(FMath::Abs(Local.X)<=50.&&FMath::Abs(Local.Y)<=50.)
            {
                const double Depth=Mesh->GetComponentLocation().Z;
                if(Depth>FrontDepth){FrontDepth=Depth;Result=Pair.Key;}
            }
        }
    }
    if(!Result.IsEmpty()) return Result;
    const FVector2D Cell=WorldToGrid(WorldPoint);
    return GetBuildingAtCell(FMath::FloorToInt(Cell.X+1.e-6),FMath::FloorToInt(Cell.Y+1.e-6));
}

void ABYMBoard::SetHoveredCell(int32 X,int32 Y,int32 Footprint,bool bValid,
    int32 BuildingType,const FString& MovingBuilding,bool bDeployment)
{
    if(bCatapultPreview)ClearHover();
    Footprint=FMath::Max(1,Footprint);
    const FVector2D Centre(X+Footprint*.5,Y+Footprint*.5);
    const FVector2D Size(Footprint*CellUnits*2.f,Footprint*CellUnits);
    const FLinearColor MarkerTint=bValid?FLinearColor(.1f,1.f,.35f,1):FLinearColor(1.f,.08f,.04f,1);
    // Explicit unlit layers keep the clicked logical cell visible over grass,
    // troops and buildings. The 2:1 diamond is the actual GRID projection.
    PutSprite(TEXT("hover_fill"),TEXT("derived/ui/placement_diamond_fill.png"),
        GridToLocal(Centre,30.f),Size,MarkerTint);
    PutSprite(TEXT("hover_outline_dark"),TEXT("derived/ui/placement_diamond_outline.png"),
        GridToLocal(Centre,31.f),Size*1.16,FLinearColor(0,0,0,1));
    PutSprite(TEXT("hover_outline_white"),TEXT("derived/ui/placement_diamond_outline.png"),
        GridToLocal(Centre,31.2f),Size*1.08,FLinearColor::White);
    PutSprite(TEXT("hover"),TEXT("derived/ui/placement_diamond_outline.png"),
        GridToLocal(Centre,31.4f),Size,MarkerTint);
    // Show both edges of the original outer-three-cell deployment band. This
    // is an interaction overlay, not a modification of the endless terrain.
    for(int32 Band=0;Band<2;++Band)
    {
        const double Inset=Band==0?0.:3.;
        const double LX=YardBounds.Min.X+Inset,LY=YardBounds.Min.Y+Inset,RX=YardBounds.Max.X-Inset,RY=YardBounds.Max.Y-Inset;
        const FVector2D Corners[]={FVector2D(LX,LY),FVector2D(RX,LY),FVector2D(RX,RY),FVector2D(LX,RY)};
        for(int32 Edge=0;Edge<4;++Edge)
        {
            const FString Key=FString::Printf(TEXT("hover_boundary_%d"),Band*4+Edge);
            if(!bDeployment){ReleaseSprite(Key);continue;}
            const FVector A=GridToLocal(Corners[Edge],29.8f),B=GridToLocal(Corners[(Edge+1)%4],29.8f);
            PutSprite(Key,TEXT("derived/effects/source_line.png"),(A+B)*.5,
                FVector2D((B-A).Size2D(),CellUnits*.10f),Band==0?FLinearColor(.8f,1.f,1.f,.8f):FLinearColor(1.f,.75f,.1f,.9f));
            if(FBYMSpriteVisual* Visual=Sprites.Find(Key))if(Visual->Mesh.IsValid())
                Visual->Mesh->SetRelativeRotation(FRotator(0,FMath::RadiansToDegrees(FMath::Atan2((B-A).Y,(B-A).X)),0));
        }
    }
    const auto Existing=Buildings.FindRef(MovingBuilding);
    if(BuildingType>0||Existing.IsValid())
    {
        TSharedRef<FJsonObject> Preview=MakeShared<FJsonObject>();
        if(Existing.IsValid()) Preview->Values=Existing->Values;
        else
        {
            Preview->SetNumberField(TEXT("type"),BuildingType);
            Preview->SetNumberField(TEXT("level"),1);
            Preview->SetNumberField(TEXT("hp"),1);
            Preview->SetNumberField(TEXT("maxHp"),1);
        }
        Preview->SetNumberField(TEXT("x"),X);
        Preview->SetNumberField(TEXT("y"),Y);
        Preview->SetNumberField(TEXT("size"),Footprint);
        PutBuildingSprite(TEXT("placement_preview"),Preview,
            bValid?FLinearColor::White:FLinearColor(1.f,.45f,.45f),true);
    }
    else ReleaseSprite(TEXT("placement_preview"));
}
void ABYMBoard::SetCatapultTargetPreview(const FVector2D& GridPoint,float SourceRadius,bool bValid)
{
    const FVector2D SourceSize=BYMCatapultPresentation::TargetSize(SourceRadius);
    if(!FMath::IsFinite(GridPoint.X)||!FMath::IsFinite(GridPoint.Y)||SourceSize.X<=0.){ClearHover();return;}
    if(!bCatapultPreview)ClearHover();
    bCatapultPreview=true;
    const float PixelUnits=CellUnits/20.f;
    const FVector Center=GridToLocal(GridPoint,31.f);
    const FLinearColor ValidColor=bValid?FLinearColor(.12f,1.f,.32f,1):FLinearColor(1.f,.08f,.03f,1);
    // The authored DROPZONE ring is 1.2*radius by .6*radius. Draw its exact
    // projected source shape with contrast at every terrain/building colour.
    // This is the original aiming indicator, not a fabricated damage boundary.
    for(int32 RingLayer=0;RingLayer<3;++RingLayer)
    {
        const float Width=RingLayer==0?7.f:(RingLayer==1?4.f:2.f);
        const FLinearColor Tint=RingLayer==0?FLinearColor(0,0,0,1):(RingLayer==1?FLinearColor::White:ValidColor);
        for(int32 Segment=0;Segment<BYMCatapultPresentation::TargetSegments;++Segment)
        {
            const double AngleA=2.*PI*Segment/BYMCatapultPresentation::TargetSegments;
            const double AngleB=2.*PI*(Segment+1)/BYMCatapultPresentation::TargetSegments;
            const FVector A=Center+FVector(FMath::Cos(AngleA)*SourceSize.X*.5*PixelUnits,
                FMath::Sin(AngleA)*SourceSize.Y*.5*PixelUnits,RingLayer*.2f);
            const FVector B=Center+FVector(FMath::Cos(AngleB)*SourceSize.X*.5*PixelUnits,
                FMath::Sin(AngleB)*SourceSize.Y*.5*PixelUnits,RingLayer*.2f);
            const FString Key=FString::Printf(TEXT("hover_catapult_%d_%d"),RingLayer,Segment);
            PutSprite(Key,TEXT("derived/effects/source_line.png"),(A+B)*.5,
                FVector2D((B-A).Size2D()+PixelUnits,Width*PixelUnits),Tint);
            if(auto* Visual=Sprites.Find(Key))if(Visual->Mesh.IsValid())
                Visual->Mesh->SetRelativeRotation(FRotator(0,FMath::RadiansToDegrees(FMath::Atan2((B-A).Y,(B-A).X)),0));
        }
    }
}

void ABYMBoard::ClearHover()
{
    // The camera requests this each frame during ordinary scrolling. A
    // normal grid preview always owns the hover plane, a ring sets the flag.
    if(!bCatapultPreview&&!Sprites.Contains(TEXT("hover"))&&!Sprites.Contains(TEXT("placement_preview")))return;
    bCatapultPreview=false;
    TArray<FString> Keys;Sprites.GetKeys(Keys);
    for(const FString& Key:Keys)if(Key.StartsWith(TEXT("hover")))ReleaseSprite(Key);
    ReleaseSprite(TEXT("placement_preview"));
}

int32 ABYMBoard::GetFootprint(int32 BuildingType) const
{
    const auto Definition=PresentationBuilding(BuildingType);
    return FMath::Max(1,FMath::CeilToInt(Number(Definition,bInfernoYard?TEXT("collisionFootprintWidth"):TEXT("size"),Number(Definition,TEXT("size"),20))/20.));
}
bool ABYMBoard::CanPlacePreview(int32 X,int32 Y,int32 Size,const FString& IgnoreBuilding) const
{
    // Match the host's construction/move boundary, including its one-cell inset.
    if(Size<1||X<YardBounds.Min.X+1||Y<YardBounds.Min.Y+1||X+Size>=YardBounds.Max.X||Y+Size>=YardBounds.Max.Y) return false;
    for(const auto& Pair:Mushrooms)
    {
        const double MX=Number(Pair.Value,TEXT("x")),MY=Number(Pair.Value,TEXT("y"));
        if(X<MX+1.5&&X+Size>MX&&Y<MY+1.5&&Y+Size>MY)return false;
    }
    for(const auto& Pair:Buildings)
    {
        if(Pair.Key==IgnoreBuilding) continue;
        const int32 BX=Number(Pair.Value,TEXT("x")),BY=Number(Pair.Value,TEXT("y")),BS=Number(Pair.Value,TEXT("size"),5);
        if(X<BX+BS&&X+Size>BX&&Y<BY+BS&&Y+Size>BY) return false;
    }
    return true;
}

bool ABYMBoard::CanDeployPreview(int32 X,int32 Y,int32 Count) const
{
    // Deployment has different rules from construction: the outside row is legal,
    // only the outer three cells are available, and destroyed buildings do not block.
    if(X<YardBounds.Min.X||Y<YardBounds.Min.Y||X>=YardBounds.Max.X||Y>=YardBounds.Max.Y) return false;
    if(X>=YardBounds.Min.X+3&&Y>=YardBounds.Min.Y+3&&X<YardBounds.Max.X-3&&Y<YardBounds.Max.Y-3) return false;
    for(const auto& Pair:Buildings)
    {
        if(Number(Pair.Value,TEXT("hp"))<=0) continue;
        const double BX=Number(Pair.Value,TEXT("x")),BY=Number(Pair.Value,TEXT("y"));
        const auto Def=PresentationBuilding(static_cast<int32>(Number(Pair.Value,TEXT("type"))));
        if(String(Def,TEXT("type"))==TEXT("decoration"))continue;
        const auto Footprint=Object(Def,TEXT("combatFootprint"));
        const TArray<TSharedPtr<FJsonValue>>* Rectangles=nullptr;
        if(Footprint.IsValid()&&Footprint->TryGetArrayField(TEXT("rectangles"),Rectangles))
            for(const auto& Value:*Rectangles)
            {
                if(!Value.IsValid()||Value->Type!=EJson::Array)continue;
                const auto& R=Value->AsArray();if(R.Num()!=4)continue;
                const double Left=BX+R[0]->AsNumber()/20.,Top=BY+R[1]->AsNumber()/20.;
                const double Right=Left+R[2]->AsNumber()/20.,Bottom=Top+R[3]->AsNumber()/20.;
                for(int32 I=0;I<FMath::Clamp(Count,1,9);++I)
                {
                    const double PX=X+.25+(I%3)*.2,PY=Y+.25+((I/3)%3)*.2;
                    if(PX>Left+.0001&&PX<Right-.0001&&PY>Top+.0001&&PY<Bottom-.0001)return false;
                }
            }
        else
        {
            const double Size=FMath::Max(1.,Number(Pair.Value,TEXT("size"),5));
            for(int32 I=0;I<FMath::Clamp(Count,1,9);++I)
            {
                const double PX=X+.25+(I%3)*.2,PY=Y+.25+((I/3)%3)*.2;
                if(PX>BX+.0001&&PX<BX+Size-.0001&&PY>BY+.0001&&PY<BY+Size-.0001)return false;
            }
        }
    }
    return true;
}

void ABYMBoard::SetMusicMode(const FString& Mode)
{
    const FString Key=FString(bInfernoYard?TEXT("inferno_"):TEXT(""))+Mode;
    if(!Music||MusicMode==Key||GetNetMode()==NM_DedicatedServer)return;
    MusicMode=Key;
    Music->Stop();
    const auto* S=GetDefault<UBYMSettings>();
    if(!S->bMusicEnabled)return;
    USoundBase* Sound=Mode==TEXT("attack")?BattleMusic.Get():(Mode==TEXT("defense")?DefenseMusic.Get():BuildingMusic.Get());
    if(bInfernoYard)Sound=Mode==TEXT("attack")?InfernoBattleMusic.Get():(Mode==TEXT("defense")?InfernoDefenseMusic.Get():InfernoBuildingMusic.Get());
    if(Sound){Music->SetSound(Sound);Music->SetVolumeMultiplier(FMath::Clamp(S->MusicVolume,0.f,1.f));Music->Play();}
}

int32 ABYMBoard::GetExistingFootprint(const FString& BuildingId) const
{
    return FMath::Max(1,static_cast<int32>(Number(Buildings.FindRef(BuildingId),TEXT("size"),1)));
}

#include "BYMBoardChaosPresentation.inl"

#include "BYMBoardInfernoPresentation.inl"
#include "BYMBoardInfernoMonsterPresentation.inl"
