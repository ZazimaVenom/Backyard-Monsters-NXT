#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Dom/JsonObject.h"
#include "BYMYardResidents.h"
#include "BYMSpriteAtlas.h"
#include "BYMBuildingAnimation.h"
#include "BYMWorkerMovement.h"
#include "BYMCatapultRules.h"
#include "BYMBoard.generated.h"
class UStaticMesh;
class UStaticMeshComponent;
class UMaterialInterface;
class UMaterialInstanceDynamic;
class UTexture2D;
class UAudioComponent;
class USoundBase;

struct FBYMSpriteVisual
{
    TWeakObjectPtr<UStaticMeshComponent> Mesh;
    TWeakObjectPtr<UMaterialInstanceDynamic> Material;
    FVector Target = FVector::ZeroVector;
    FVector InterpolationStart = FVector::ZeroVector;
    FVector BasePosition = FVector::ZeroVector;
    FVector2D LastPlaneSize = FVector2D::ZeroVector;
    int32 LastSortPriority = -32769;
    int32 LastAtlasFrame = INDEX_NONE;
    FString AtlasMode;
    FVector2D LogicalFacing = FVector2D(0,1);
    FString TexturePath;
    FString RequestedState = TEXT("idle");
    FString DisplayedState;
    TSharedPtr<FJsonObject> Atlas;
    TSharedPtr<FJsonObject> PendingAtlas;
    FString AtlasTexturePath;
    BYMSpriteAtlas::FLayout AtlasLayout;
    bool bAtlasReady = false;
    bool bPresentationVisible = true;
    bool bCatapultFrame = false;
    bool bExplicitFrame = false;
    BYMBuildingAnimation::FClock ActivityClock;
    TArray<int32> ActivityFrames;
    uint32 ActivitySeed = 0;
    bool bActivityWorking = false;
    int32 ActivityFrameStep = 1;
    int32 FillFrame = 0;
    int32 DisplayedFillFrame = 0;
    int64 FillDisplayTick = -1;
    double BunkerDoorPhase = 0.;
    double BunkerDoorClock = 0.;
    bool bBunkerDoorOpening = false;
    bool bBunkerDoorMoving = false;
    int32 Frames = 1;
    int32 Columns = 1;
    int32 Rows = 1;
    int32 Directions = 1;
    float FPS = 12.f;
    bool bMoving = false;
    bool bDirectional = false;
    bool bInitialized = false;
    bool bMonster = false;
    bool bChampion = false;
    float ChampionClockStartedAt = 0.f;
    FVector ShadowOffset = FVector::ZeroVector;
    bool bChampionAura = false;
    bool bHasAuraSamples = false;
    uint8 StoreCombatMask = 0;
    bool bAmbient = false;
    bool bRanged = false;
    float HoverAmplitude = 0.f;
    float HoverBaseOffset = 0.f;
    float HoverScale = 1.f;
    float HoverAngularSpeed = 0.f;
    bool bLoop = true;
    float InterpolationElapsed = 0.f;
    float InterpolationDuration = .2f;
    float WalkPoseUntil = -1.f;
    float AnimationStartedAt = 0.f;
    float EffectStartedAt = 0.f;
    float EffectDuration = 0.f;
    float AttackStartedAt = -100.f;
    float FeedbackStartedAt = -100.f;
    float FeedbackExpiresAt = -100.f;
    bool bPendingAttackFeedback = false;
    float AttackInterval = 2.f;
    int64 AttackSequence = -1;
    float DeathStartedAt = -1.f;
    float SpawnedAt = -100.f;
    int32 Facing = 0;
    float FacingOffset = 0.f;
    TArray<int32> AnimationFrames;
    int32 LoopStartFrame = 0;
    int32 CoolingStartFrame = 41;
    double SourceStateStartedAt = -1.;
    int32 JuicerFrame = 0;
    bool bLabCloaked = false;
    int32 LabLevel = 0;
    bool bLabSpinning = false;
    float LabOpacity = 1.f;
    double LabSpinDegrees = 0.;
    double LabSpinStartDegrees = 0.;
    double LabJumpStartedAt = 0.;
    double LabServerTime = 0., LabReceivedAt = 0.;
    float LabJumpHeightPixels = 0.f;
    float LabJumpDuration = .4f;
    bool bInfernoMotion = false, bInfernoBurrowed = false;
    FString InfernoPhase;
    double InfernoServerTime = -1., InfernoReceivedAt = 0., InfernoEmergeStartedAt = 0.;
    double InfernoJumpStartedAt = 0., InfernoJumpDuration = .8, InfernoJumpHeight = 60.;
    double InfernoAltitudePixels = 0., InfernoSourceFrame = 0.;
    FString StatusParent;
    FVector StatusOffset = FVector::ZeroVector;
};

struct FBYMChampionResidentVisual
{
    FString Key, Type, Cage;
    int32 Level = 1;
    FVector2D Position = FVector2D::ZeroVector, Target = FVector2D::ZeroVector, Facing = FVector2D(0,1);
    FVector2D CageOrigin = FVector2D::ZeroVector;
    FRandomStream Random;
    double SourceAccumulator = 0.;
    int32 SourceTicks = 0;
    float SourcePenSpeedPixelsPerSecond = 12.f;
    bool bMoving = false;
};

/** Cosmetic only. Host commits food/roster changes before issuing the event. */
struct FBYMChampionJourneyVisual
{
    FString Kind, Champion, Type;
    int32 Level = 1;
    TSharedPtr<FJsonObject> SourceBuilding, TargetBuilding;
    TArray<BYMWorkerMovement::FRoutePoint> Route;
    double StartedAt = 0., TravelSeconds = 0., TakeoffSeconds = 0., LandingSeconds = 0.;
    double Goo = 0.;
    bool bFlying = false;
};

struct FBYMChampionJuiceVisual
{
    TSharedPtr<FJsonObject> Building;
    BYMBuildingAnimation::FJuicerClock Clock;
    double StartedAt = 0., LastPresentedAt = 0.;
    int64 PresentedSound = 0, PresentedGibs = 0;
    int64 OrdinarySoundSequence = 0, OrdinaryGibSequence = 0;
    int32 OrdinaryPendingBlend = 0;
    uint32 Seed = 0;
};

struct FBYMResidentVisual
{
    FString Type;
    BYMYardResidents::FWalker Walker;
};

struct FBYMWorkerVisual
{
    TArray<BYMWorkerMovement::FRoutePoint> Route;
    FVector2D Position = FVector2D::ZeroVector;
    FVector2D Facing = FVector2D(0,1);
    double StartedAt = 0.;
    FString State;
};

struct FBYMJuicerJourneyVisual
{
    FString Type, Building;
    TArray<BYMWorkerMovement::FRoutePoint> Route;
    double StartedAt = 0., ArrivalAt = 0.;
    int32 BlendAmount = 1;
    bool bFlying = false;
};

struct FBYMJuicerActivityVisual
{
    BYMBuildingAnimation::FJuicerClock Clock;
    double ClockAt = 0., ReceivedAt = 0.;
    int64 PresentedSound = 0, PresentedGibs = 0;
    bool bHasAuthorityClock = false;
};

struct FBYMCombatEffect
{
    FString Key;
    FVector Start = FVector::ZeroVector;
    FVector End = FVector::ZeroVector;
    float StartedAt = 0.f;
    float Duration = .3f;
    bool bProjectile = false;
    bool bGiblet = false;
    bool bInfernoDirt = false;
    FString FollowTarget;
    FString ProjectileIdentity;
    bool bActive = false;
    FLinearColor Tint = FLinearColor::White;
    float AlphaDivisorPerFrame = 1.f;
};

struct FBYMCatapultParticleVisual
{
    BYMCatapultRules::FParticle Particle;
    FString Key;
    bool bSettled = false;
};

struct FBYMCatapultBatchVisual
{
    FString Id, Item;
    uint32 Seed = 0;
    int32 Resource = 0;
    FVector2D Target = FVector2D::ZeroVector;
    double LaunchedAt = 0., PresentedAge = 0., StageHeight = 720.;
    TArray<FBYMCatapultParticleVisual> Particles;
};

struct FBYMRailgunBeamVisual
{
    FString Id, Actor;
    FVector2D Muzzle = FVector2D::ZeroVector, End = FVector2D::ZeroVector;
    float StartedAt = 0.f;
    bool bSpritesReady = false;
};

struct FBYMInfernoQuakeVisual
{
    FString Id;
    FVector2D Position=FVector2D::ZeroVector;
    double StartedAt=0.,RangePixels=0.;
};

/** Local presentation of the host's current yard snapshot. Never owns game economy or combat. */
UCLASS()
class BACKYARDMMO_API ABYMBoard : public AActor
{
    GENERATED_BODY()
public:
    ABYMBoard();
    virtual void PostRegisterAllComponents() override;
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;
    void ApplySnapshot(const FString& Json);
    // The controller already decoded this update. Shared snapshot data is read-only.
    void ApplySnapshot(const TSharedPtr<FJsonObject>& Root);
    static FString AssetObjectPath(const FString& RelativePath);
    FString GetBuildingAtCell(int32 X, int32 Y) const;
    FString GetBuildingAtWorld(const FVector& WorldPoint) const;
    int32 GetFootprint(int32 BuildingType) const;
    int32 GetExistingFootprint(const FString& BuildingId) const;
    int32 GetGridCells() const { return GridCells; }
    FIntRect GetYardBounds() const { return YardBounds; }
    void GetTerrainWorldBounds(FVector2D& OutMin,FVector2D& OutMax) const;
    bool GetWorkerFocusPosition(const FString& WorkerId,FVector& OutWorldPosition) const;
    float GetCellSize() const { return CellUnits; }
    /** Original GRID.ToISO / FromISO projection; gameplay coordinates remain logical cells. */
    FVector GridToWorld(const FVector2D& GridPoint, float Height = 0.f) const;
    FVector2D WorldToGrid(const FVector& WorldPoint) const;
    static float CalculateTerrainMargin(float CellSize);
    float GetTerrainMargin() const { return CalculateTerrainMargin(CellUnits); }
    const FString& GetPresentationError() const { return PresentationError; }
    bool CanPlacePreview(int32 X,int32 Y,int32 Size,const FString& IgnoreBuilding=TEXT("")) const;
    bool CanDeployPreview(int32 X, int32 Y, int32 Count = 1) const;
    void SetHoveredCell(int32 X, int32 Y, int32 Footprint, bool bValid,
        int32 BuildingType = 0, const FString& MovingBuilding = TEXT(""), bool bDeployment = false);
    /** Fractional source target point; source radius is in original pixels. */
    void SetCatapultTargetPreview(const FVector2D& GridPoint,float SourceRadius,bool bValid);
    void SetChaosTargetPreview(const FVector2D& GridPoint,double SourceDiameter,bool bValid);
    void ClearHover();
private:
    UPROPERTY() TObjectPtr<USceneComponent> BoardRoot;
    UPROPERTY() TObjectPtr<UStaticMesh> PlaneMesh;
    UPROPERTY() TObjectPtr<UMaterialInterface> SpriteMaterial;
    UPROPERTY() TObjectPtr<UMaterialInterface> AlphaSpriteMaterial;
    UPROPERTY(Transient, DuplicateTransient) TArray<TObjectPtr<UStaticMeshComponent>> VisualComponents;
    UPROPERTY() TObjectPtr<UAudioComponent> Music;
    UPROPERTY(Transient) TObjectPtr<USoundBase> BuildingMusic;
    UPROPERTY(Transient) TObjectPtr<USoundBase> BattleMusic;
    UPROPERTY(Transient) TObjectPtr<USoundBase> DefenseMusic;
    UPROPERTY(Transient) TObjectPtr<USoundBase> InfernoBuildingMusic;
    UPROPERTY(Transient) TObjectPtr<USoundBase> InfernoBattleMusic;
    UPROPERTY(Transient) TObjectPtr<USoundBase> InfernoDefenseMusic;
    UPROPERTY(Transient) TObjectPtr<UAudioComponent> ChaosLoop;
    FString MusicMode;
    void SetMusicMode(const FString& Mode);
    UPROPERTY(Transient) TMap<FString,TObjectPtr<UTexture2D>> TextureCache;
    TMap<FString, FBYMSpriteVisual> Sprites;
    TMap<FString,TSharedPtr<FJsonObject>> Buildings;
    TMap<int32,TSharedPtr<FJsonObject>> BuildingCatalog;
    TMap<int32,TSharedPtr<FJsonObject>> InfernoBuildingCatalog;
    bool bInfernoYard = false;
    TSharedPtr<FJsonObject> InfernoWorkerSprite;
    TSharedPtr<FJsonObject> ChaosArt, ChaosState;
    TSet<FString> ChaosSpriteKeys;
    FString ChaosIdentity, ChaosLoopRole;
    double ChaosServerTime = 0., ChaosReceivedAt = 0.;
    int32 ChaosFrozenHoseFrame = -1;
    double ChaosLootObservedTotal=0.,ChaosLootObservedAt=-1.;
    TSharedPtr<FJsonObject> InfernoTowerBattle;
    TSet<FString> InfernoProjectileKeys,InfernoQuakeKeys;
    TArray<FBYMInfernoQuakeVisual> InfernoQuakes;
    double InfernoTowerServerTime=0.,InfernoTowerReceivedAt=0.;
    TMap<FString,TSharedPtr<FJsonObject>> MonsterCatalog;
    TMap<FString,TSharedPtr<FJsonObject>> ChampionArt;
    TSharedPtr<FJsonObject> ChampionEffects;
    TSharedPtr<FJsonObject> ChampionLifecycle;
    TMap<FString,FBYMChampionJourneyVisual> ChampionJourneys;
    TMap<FString,FBYMChampionJuiceVisual> ChampionJuiceCycles;
    TSet<FString> SeenChampionLifecycle;
    TArray<FString> ChampionLifecycleOrder;
    double ChampionLifecycleServerTime = 0., ChampionLifecycleSnapshotClock = 0., ChampionLifecycleBaselineAt = 0., ChampionLifecycleLastPresentedTime = 0.;
    bool bChampionLifecycleBaseline = false;
    FBYMChampionResidentVisual ChampionResident;
    TSet<FString> ChampionProjectileKeys, SeenChampionProjectiles;
    TArray<FString> ChampionProjectileOrder;
    TSharedPtr<FJsonObject> WorkerSprite;
    TMap<FString,FBYMWorkerVisual> Workers;
    TMap<FString,FBYMJuicerJourneyVisual> JuicerJourneys;
    TMap<FString,FBYMJuicerActivityVisual> JuicerActivities;
    double JuicerServerTime = 0., JuicerSnapshotClock = 0.;
    TMap<FString,TSharedPtr<FJsonObject>> Mushrooms;
    bool bHasPickingMushroom = false;
    uint8 YardStoreCombatMask = 0;
    double WorkerToolsExpiresAt = 0.;
    double WorkerServerTime = 0.;
    double WorkerSnapshotClock = 0.;
    TSharedPtr<FJsonObject> CombatEffects;
    TSharedPtr<FJsonObject> InfernoMonsterArt;
    TSharedPtr<FJsonObject> CombatSounds;
    UPROPERTY(Transient) TMap<FString,TObjectPtr<USoundBase>> CombatSoundCache;
    TMap<FString,float> LastCombatSoundAt;
    float SoundWindowStartedAt = -100.f;
    int32 CombatSoundsInWindow = 0;
    TMap<FString,FBYMResidentVisual> Residents;
    BYMYardResidents::FGrid ResidentGrid;
    FString ResidentLayout;
    FString CurrentBattle;
    TSet<FString> SeenBattleEvents;
    TArray<FString> BattleEventOrder;
    TSet<FString> SeenTrapBlasts;
    TArray<FString> TrapBlastOrder;
    TArray<FBYMRailgunBeamVisual> RailgunBeams;
    TSet<FString> SeenRailgunShots;
    TArray<FString> RailgunShotOrder;
    TArray<FBYMCombatEffect> EffectPool;
    TSet<FString> LabProjectileKeys;
    TSet<FString> SeenLabProjectiles;
    TArray<FString> LabProjectileOrder;
    TArray<FBYMCatapultBatchVisual> CatapultBatches;
    TSet<FString> CatapultSpriteKeys;
    TMap<int32,TSharedPtr<FJsonObject>> CatapultAtlases;
    double CatapultServerTime = 0., CatapultReceivedAt = 0.;
    bool bCatapultPreview = false;
    TMap<FString,float> ScorchExpiry;
    TArray<FString> ScorchOrder;
    bool bHasBattle = false;
    bool bShowYardBoundary = false;
    double LastBattleServerTime = 0.;
    float SnapshotInterval = .2f;
    TSharedPtr<FJsonObject> LastYard;
    FString CurrentYard;
    float AnimationClock = 0.f;
    double BunkerClock = 0.;
    int32 GridCells = 40;
    FIntRect YardBounds = FIntRect(0,0,50,40);
    int32 ProjectionBaseCells = 40;
    float CellUnits = 100.f;
    FString PresentationError;
    bool bBuildingEditorPreview = false;
    void InitializePresentation();
    TSharedPtr<FJsonObject> PresentationBuilding(int32 Type) const;
    void ApplyChaosPresentation(const TSharedPtr<FJsonObject>& Battle);
    void PresentChaosPresentation();
    void PutInfernoTowerLayers(const FString& Key,const TSharedPtr<FJsonObject>& Variant,const FVector& Anchor,const FLinearColor& Tint);
    void ApplyInfernoTowerPresentation(const TSharedPtr<FJsonObject>& Battle);
    void PresentInfernoTowerPresentation();
    void ClearInfernoTowerPresentation();
    void PresentInfernoTowerEvent(const TSharedPtr<FJsonObject>& Event,const TSharedPtr<FJsonObject>& Battle,float Age,int32& SoundsInBatch);
    void PresentInfernoMonsterEvent(const TSharedPtr<FJsonObject>& Event,const TSharedPtr<FJsonObject>& Battle,float Age,int32& SoundsInBatch);
    void SpawnInfernoDirt(const FString& Identity,const FVector2D& Position,float Age,bool bDig);
    void ClearChaosPresentation();
    void PutChaosSprite(const FString& Key,const TSharedPtr<FJsonObject>& Art,const FVector& Anchor,
        int32 Frame,const FLinearColor& Tint,TSet<FString>& Seen,bool bSmooth=false);
    void PlayChaosSound(const FString& SoundRole,const FString& Seed,float Age,int32& SoundsInBatch);
    void SetChaosLoop(const FString& SoundRole,bool bPlay);
    void PresentChaosEvent(const TSharedPtr<FJsonObject>& Event,const TSharedPtr<FJsonObject>& Battle,
        float Age,int32& SoundsInBatch);
    void ReportPresentationError(const FString& Error);
    bool bGroundCreated = false;
    bool bLoggedMissingMaterial = false;
    UStaticMeshComponent* MakePlane(const FString& Key);
    void PutSprite(const FString& Key,const FString& Texture,const FVector& Location,const FVector2D& Size,const FLinearColor& Tint,bool bSmooth=false);
    FVector GridToLocal(const FVector2D& GridPoint, float Height = 0.f) const;
    void PutBuildingSprite(const FString& Key, const TSharedPtr<FJsonObject>& Building,
        const FLinearColor& Tint, bool bPreview = false);
    void PutLabBuildingLayers(const FString& Key, const TSharedPtr<FJsonObject>& Layers,
        const FVector& Anchor, bool bWorking, const FLinearColor& Tint);
    void PutRailgunBuildingLayer(const FString& Key, const TSharedPtr<FJsonObject>& Variant,
        const FVector& Anchor, const FLinearColor& Tint);
    void ApplyRailgunAims(const TSharedPtr<FJsonObject>& Battle);
    void PresentRailgunShot(const TSharedPtr<FJsonObject>& Event, const TSharedPtr<FJsonObject>& Battle,
        float Age, int32& SoundsInBatch);
    bool DrawRailgunBeam(const FBYMRailgunBeamVisual& Beam);
    void PutRailgunSprite(const FString& Key, const TSharedPtr<FJsonObject>& Art,
        const FVector& Position, const FVector2D& Size, const FLinearColor& Tint, float Angle);
    void PresentRailgunBeams();
    void ReleaseRailgunBeam(int32 Index);
    void ClearRailgunBeams();
    void MakeGround();
    void DrawYardBoundary();
    void UpdateWorkers(const TSharedPtr<FJsonObject>& Yard,double ServerTime);
    void PresentWorkers();
    void UpdateJuicers(const TSharedPtr<FJsonObject>& Yard,double ServerTime);
    void PresentJuicers();
    void SpawnJuicerGiblets(const FString& BuildingId,int32 Count,int64 Sequence);
    void UpdateMushrooms(const TSharedPtr<FJsonObject>& Yard,double ServerTime);
    void PresentMushrooms();
    void ReleaseSprite(const FString& Key);
    void SetAtlas(const FString& Key, const TSharedPtr<FJsonObject>& Data);
    bool TryConfigureAtlas(FBYMSpriteVisual& Visual, TSharedPtr<FJsonObject> Data);
    void SetAnimation(FBYMSpriteVisual& Visual, const FString& State);
    void UpdateSpriteFrame(FBYMSpriteVisual& Visual, bool bTravelling);
    void PutMonsterSprite(const FString& Key, const FString& Type, const FVector2D& Position,
        const FVector2D& Facing, const FString& State, bool bSmooth, bool bAmbient);
    void PutChampionSprite(const FString& Key,const FString& Type,int32 Level,const FVector2D& Position,
        const FVector2D& Facing,const FString& State,bool bSmooth,bool bAmbient);
    void UpdateChampionResident(const TSharedPtr<FJsonObject>& Yard);
    void PresentChampionResident(float DeltaSeconds);
    void ClearChampionResident();
    bool IsChampionTravelling(const FString& Id) const;
    bool ChampionJourneyBuildingMatches(const TSharedPtr<FJsonObject>& Captured) const;
    bool PlanChampionJourney(const FVector2D& Start,const FVector2D& Target,double Speed,
        TArray<BYMWorkerMovement::FRoutePoint>& Route) const;
    void UpdateChampionLifecycle(const TSharedPtr<FJsonObject>& Root,const TSharedPtr<FJsonObject>& Yard,double ServerTime);
    void PresentChampionLifecycle();
    void ClearChampionLifecycle();
    void SpawnChampionLifecycleGiblets(const FVector2D& Position,int32 Count,float Scale,float Distance,float Height,uint32 Seed);
    void ApplyChampionAura(const FString& Key,const TSharedPtr<FJsonObject>& Monster);
    void PresentChampionAuras();
    void ApplyChampionProjectiles(const TSharedPtr<FJsonObject>& Battle);
    void ClearChampionProjectiles();
    void UpdateResidents(const TSharedPtr<FJsonObject>& Yard);
    bool CanPresentBuilding(const TSharedPtr<FJsonObject>& Building, const FString& ViewerId, const FString& YardId, const TSharedPtr<FJsonObject>& Yard) const;
    void ApplyCombatEvents(const TSharedPtr<FJsonObject>& Battle, double ServerTime);
    void ApplyTrapBlasts(const TSharedPtr<FJsonObject>& Battle, double ServerTime);
    void PresentTrapBlast(const TSharedPtr<FJsonObject>& Event, const TSharedPtr<FJsonObject>& Battle, float Age, int32& SoundsInBatch);
    void SpawnTrapGiblets(const FString& EventId, const FVector2D& Position, int32 Killed);
    void ClearTrapBlasts();
    void ApplyLabProjectiles(const TSharedPtr<FJsonObject>& Battle);
    void ApplyCatapultBombardments(const TSharedPtr<FJsonObject>& Battle);
    void PresentCatapultBombardments();
    void ClearCatapultBombardments();
    double CatapultStageHeight() const;
    void ApplyLabMonsterPresentation(const FString& Key, const TSharedPtr<FJsonObject>& Monster, double ServerTime);
    void ApplyBattleMonsters(const TSharedPtr<FJsonObject>& Battle, const TCHAR* Field,
        const FString& Prefix, double ServerTime, TSet<FString>& Seen, bool bDefenders);
    void PlayCombatSound(const FString& SoundKey, const TSharedPtr<FJsonObject>& Battle,
        float Age, int32& SoundsInBatch);
    void SpawnCombatEffect(const TSharedPtr<FJsonObject>& Definition, const FVector2D& Start,
        const FVector2D& End, float Age, bool bProjectile, const FVector2D& MuzzleOffset = FVector2D::ZeroVector,
        float DurationOverride = -1.f, const FString& FollowTarget = FString(), const FString& ProjectileIdentity = FString());
    void ClearCombatEffects();
};
