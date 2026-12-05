#include "BYMSimulation.h"
#include "BYMStoreBoostTiming.h"
#include "BYMBuildInfo.h"
#include "BYMCombatRules.h"
#include "BYMInfernoMonsterRules.h"
#include "BYMEventCalendar.h"
#include "BYMHealingRules.h"
#include "BYMSettings.h"
#include "BYMYardResidents.h"
#include "BYMEconomy.h"
#include "BYMBuildingLifecycle.h"
#include "BYMBuildingAnimation.h"
#include "BYMExperience.h"
#include "BYMBunkerRules.h"
#include "BYMWorkerMovement.h"
#include "BYMMapRoomRules.h"
#include "BYMBotLayout.h"
#include "BYMCatapultRules.h"
#include "BYMTrapRules.h"
#include "BYMRailgunRules.h"
#include "BYMChampionRules.h"
#include "BYMChaosCombatRules.h"
#include "Containers/StringConv.h"
#include "Dom/JsonValue.h"
#include "Interfaces/IPluginManager.h"
#include "Misc/DateTime.h"
#include "Misc/FileHelper.h"
#include "Misc/Guid.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"

#include <cmath>
#include <queue>
#include <vector>

namespace BYMSim
{
    constexpr double ResourceLimit = 1000000000.0;
    int32 TroopLimit() { return FMath::Clamp(GetDefault<UBYMSettings>()->MaximumTroopsPerBattle, 1, 500); }
    int32 BattleLimit() { return FMath::Clamp(GetDefault<UBYMSettings>()->MaximumConcurrentBattles, 1, 100); }
    double BattleSeconds() { return FMath::Clamp(static_cast<double>(GetDefault<UBYMSettings>()->MaximumBattleSeconds), 30.0, 3600.0); }
    double ConstructionMultiplier() { return FMath::Clamp(static_cast<double>(GetDefault<UBYMSettings>()->ConstructionTimeMultiplier), 0.01, 100.0); }
    double TrainingMultiplier() { return FMath::Clamp(static_cast<double>(GetDefault<UBYMSettings>()->TrainingTimeMultiplier), 0.01, 100.0); }
    double ProgressionMultiplier() { return FMath::Clamp(static_cast<double>(GetDefault<UBYMSettings>()->MonsterProgressionTimeMultiplier), 0.01, 100.0); }
    double ProductionMultiplier() { return FMath::Clamp(static_cast<double>(GetDefault<UBYMSettings>()->ResourceProductionMultiplier), 0.0, 100.0); }
    double DamageMultiplier() { return FMath::Clamp(static_cast<double>(GetDefault<UBYMSettings>()->CombatDamageMultiplier), 0.01, 100.0); }
    double MovementMultiplier() { return FMath::Clamp(static_cast<double>(GetDefault<UBYMSettings>()->MonsterMovementMultiplier), 0.01, 10.0); }
    constexpr double SourcePixelsPerCell = 20.0;
    constexpr double SourceSimulationHz = 72.0; // Supplied refitted GLOBAL.SIM_STEPS_PER_MS.
    double ProjectedLength(const FVector2D& Delta)
    { const double X = Delta.X - Delta.Y, Y = (Delta.X + Delta.Y) * 0.5; return FMath::Sqrt(X * X + Y * Y); }
    double SourceGroundDistancePixels(const FVector2D& A, const FVector2D& B)
    {
        // Targeting.getCreepsInRange uses PATHING.FromISO int coordinates.
        // Truncate each endpoint before measuring; projected contact is separate.
        return FVector2D(std::trunc(A.X * SourcePixelsPerCell) - std::trunc(B.X * SourcePixelsPerCell),
            std::trunc(A.Y * SourcePixelsPerCell) - std::trunc(B.Y * SourcePixelsPerCell)).Size();
    }
    bool SegmentHitsRect(const FVector2D& Start, const FVector2D& End, const FVector2D& Minimum, const FVector2D& Maximum)
    {
        const FVector2D Delta = End - Start; double Entry = 0, Exit = 1;
        for (int32 Axis = 0; Axis < 2; ++Axis)
        {
            const double Origin = Axis == 0 ? Start.X : Start.Y, Direction = Axis == 0 ? Delta.X : Delta.Y;
            const double Min = (Axis == 0 ? Minimum.X : Minimum.Y) + 0.0001, Max = (Axis == 0 ? Maximum.X : Maximum.Y) - 0.0001;
            if (FMath::Abs(Direction) < 0.000001) { if (Origin <= Min || Origin >= Max) return false; }
            else
            {
                const double A = (Min - Origin) / Direction, C = (Max - Origin) / Direction;
                Entry = FMath::Max(Entry, FMath::Min(A, C)); Exit = FMath::Min(Exit, FMath::Max(A, C));
                if (Entry >= Exit) return false;
            }
        }
        return true;
    }
    const TCHAR* Resources[4] = { TEXT("twigs"), TEXT("pebbles"), TEXT("putty"), TEXT("goo") };
    using FObject = TSharedPtr<FJsonObject>;
    using FArray = TArray<TSharedPtr<FJsonValue>>;
    bool IsOperationalMonster(const FString& Type);

    FObject Obj() { return MakeShared<FJsonObject>(); }
    FObject Child(const FObject& O, const TCHAR* K)
    {
        const FObject* Value = nullptr;
        return O.IsValid() && O->TryGetObjectField(K, Value) && Value ? *Value : FObject();
    }
    const FArray& Array(const FObject& O, const TCHAR* K)
    {
        static const FArray Empty;
        const FArray* Value = nullptr;
        return O.IsValid() && O->TryGetArrayField(K, Value) && Value ? *Value : Empty;
    }
    double Number(const FObject& O, const TCHAR* K, double Fallback = 0)
    {
        double V = Fallback;
        if (!O.IsValid() || !O->TryGetNumberField(K, V) || !FMath::IsFinite(V)) return Fallback;
        return V;
    }
    FString Str(const FObject& O, const TCHAR* K, const FString& Fallback = FString())
    {
        FString V;
        return O.IsValid() && O->TryGetStringField(K, V) ? V : Fallback;
    }
    bool Flag(const FObject& O, const TCHAR* K, bool Fallback = false)
    {
        bool V = Fallback;
        return O.IsValid() && O->TryGetBoolField(K, V) ? V : Fallback;
    }
    bool Integer(const FObject& O, const TCHAR* K, int32 Min, int32 Max, int32& Out)
    {
        double V = 0;
        if (!O.IsValid() || !O->TryGetNumberField(K, V) || !FMath::IsFinite(V) || V < Min || V > Max || V != FMath::FloorToDouble(V)) return false;
        Out = static_cast<int32>(V);
        return true;
    }
    FString Encode(const FObject& O)
    {
        FString Out;
        const TSharedRef<TJsonWriter<TCHAR, TCondensedJsonPrintPolicy<TCHAR>>> Writer = TJsonWriterFactory<TCHAR, TCondensedJsonPrintPolicy<TCHAR>>::Create(&Out);
        FJsonSerializer::Serialize(O.ToSharedRef(), Writer);
        return Out;
    }
    bool Decode(const FString& Text, FObject& Out)
    {
        const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Text);
        return FJsonSerializer::Deserialize(Reader, Out) && Out.IsValid();
    }
    // Only a few retained records (logs, effects, rule fragments and completed
    // battles) predate a snapshot. Detach these at the insertion point. The
    // rest of the document is built afresh, so the listen host can consume it
    // directly without serializing and reparsing the entire yard for isolation.
    FObject CopySnapshotRecord(const FObject& Source);
    TSharedPtr<FJsonValue> CopySnapshotValue(const TSharedPtr<FJsonValue>& Source)
    {
        if (!Source) return MakeShared<FJsonValueNull>();
        switch (Source->Type)
        {
        case EJson::Object: return MakeShared<FJsonValueObject>(CopySnapshotRecord(Source->AsObject()));
        case EJson::Array:
        {
            FArray Items;
            Items.Reserve(Source->AsArray().Num());
            for (const auto& Item : Source->AsArray()) Items.Add(CopySnapshotValue(Item));
            return MakeShared<FJsonValueArray>(MoveTemp(Items));
        }
        case EJson::String: return MakeShared<FJsonValueString>(Source->AsString());
        case EJson::Number: return MakeShared<FJsonValueNumber>(Source->AsNumber());
        case EJson::Boolean: return MakeShared<FJsonValueBoolean>(Source->AsBool());
        default: return MakeShared<FJsonValueNull>();
        }
    }
    FObject CopySnapshotRecord(const FObject& Source)
    {
        if (!Source) return nullptr;
        FObject Copy = Obj();
        Copy->Values.Reserve(Source->Values.Num());
        for (const auto& Pair : Source->Values)
            Copy->SetField(FString(*Pair.Key), CopySnapshotValue(Pair.Value));
        return Copy;
    }

    FString Reply(bool Ok, const FString& Message)
    {
        FObject R = Obj(); R->SetBoolField(TEXT("ok"), Ok);
        R->SetStringField(Ok ? TEXT("message") : TEXT("error"), Message);
        return Encode(R);
    }
    FString NewId() { return FGuid::NewGuid().ToString(EGuidFormats::Digits); }
    FObject ResourceObject(const int64* Values)
    {
        FObject O = Obj(); for (int32 I = 0; I < 4; ++I) O->SetNumberField(Resources[I], static_cast<double>(Values[I])); return O;
    }
    bool ReadResources(const FObject& O, int64* Values)
    {
        if (!O.IsValid()) return false;
        for (int32 I = 0; I < 4; ++I)
        {
            double V = -1;
            if (!O->TryGetNumberField(Resources[I], V) || !FMath::IsFinite(V) || V < 0 || V > ResourceLimit || FMath::FloorToDouble(V) != V) return false;
            Values[I] = static_cast<int64>(V);
        }
        return true;
    }

    struct FRequirement { int32 Type = 0, Count = 0, Level = 0; };
    struct FLevel
    {
        int64 Cost[4] = {0, 0, 0, 0};
        int64 SourceSeconds = 0;
        double Seconds = 1, HP = 1, Production = 0, ProductionCycle = 10, Capacity = 0;
        double Damage = 0, Range = 0, Splash = 0, AttackInterval = 1, RepairSeconds = 30, ProjectileSpeed = 10;
        bool bInfernoCost = false;
        int32 BurstShots = 0;
        FString Texture;
        TArray<FRequirement> Requirements;
    };
    int64 SourceResourceCost(const FLevel& Level)
    {
        int64 Total = 0;
        for (const int64 Cost : Level.Cost) Total = BYMExperience::Add(Total, Cost);
        return Total;
    }
    struct FCombatRect { FVector2D Min = FVector2D::ZeroVector, Max = FVector2D(1, 1); };
    struct FBuildingDef
    {
        int32 Id = 0, Cells = 1, TargetFlyerMode = 1;
        double SourceSize = 20.;
        FString Name, Type, Texture;
        TArray<FLevel> Levels;
        TArray<int32> Quantities;
        TArray<FCombatRect> CombatRects;
        bool bBuildable = true, bInfernoCost = false;
    };
    struct FMonsterStats
    {
        double HP = 1, Damage = 1, Speed = 1, Range = 0.8, Seconds = 1, AttackInterval = 1;
        double SourceSpeed = 1, SourceRange = 0;
        int32 Housing = 1, TargetGroup = 1;
        int64 Goo = 0;
    };
    struct FMonsterResearchDef { int32 FromLevel = 1, ToLevel = 2, AcademyLevel = 1; int64 Putty = 0; double Seconds = 1; };
    struct FMonsterDef : FMonsterStats
    {
        FString Id, Name, Texture;
        int32 RequiredLevel = 1;
        int64 UnlockPutty = 0;
        double UnlockSeconds = 1;
        bool bInitiallyUnlocked = false, bSourceBlocked = false, bSourceFake = false;
        bool bFlying = false, bAntiHeal = false;
        double SourceSpriteWidth = 24.;
        FVector2D SourceSpriteMiddle = FVector2D::ZeroVector;
        TArray<FMonsterStats> Levels;
        TArray<FMonsterResearchDef> Research;
    };
    struct FBuilding
    {
        FString Id;
        bool bInferno = false;
        int32 Type = 0, Level = 1, TargetLevel = 1, Fortification = 0;
        double X = 0, Y = 0; // Original fixed territory layouts retain sub-cell source coordinates.
        double HP = 1, ReadyAt = 0, Stored = 0, ProductionRemaining = 0; // ReadyAt is legacy input only.
        FString JobId;
        int32 SpeedupRevision = 0;
        double WorkRemaining = 0;
        bool bRepairing = false;
        TMap<FString, int32> Garrison; // Ordinary Bunker stock includes living dispatched defenders.
    };
    bool HasWork(const FBuilding& B) { return B.TargetLevel > B.Level; }
    BYMEconomy::FCollectorRules CollectorRules(const FLevel& L)
    {
        BYMEconomy::FCollectorRules Rules;
        Rules.BaseCycle = L.ProductionCycle; Rules.Amount = L.Production;
        Rules.Capacity = L.Capacity; Rules.RateMultiplier = ProductionMultiplier();
        return Rules;
    }
    BYMEconomy::FRepairState RepairState(const FBuilding& B, const FLevel& L)
    {
        BYMEconomy::FRepairState State;
        State.Health = B.HP; State.MaxHealth = L.HP; State.bRepairing = B.bRepairing;
        State.Rate = BYMEconomy::RepairRate(L.HP, L.RepairSeconds, ConstructionMultiplier());
        return State;
    }
    BYMEconomy::FCollectorState CollectorState(const FBuilding& B)
    {
        BYMEconomy::FCollectorState State; State.Stored = B.Stored; State.Remaining = B.ProductionRemaining; return State;
    }
    struct FTraining
    {
        FString Id, Building, Type;
        int32 Count = 0, PriceScale = 1; // Paid before/after World Map entry; never retroactively repriced.
        double Remaining = 0, ReadyAt = 0; // ReadyAt is read only for schema-1/2 migration.
        bool bActive = false, bLegacy = false;
    };
    struct FMonsterJob
    {
        FString Type, Building, JobId;
        int32 SpeedupRevision = 0;
        int32 FromLevel = 0, ToLevel = 1;
        double StartedAt = 0, ReadyAt = 0;
        int64 PuttyPaid = 0;
    };
    struct FWorker
    {
        FString Id, Kind, Task, Job;
        bool bLegacy = false;
        FVector2D Position = FVector2D::ZeroVector;
        double StartedAt = 0, ArrivalAt = 0;
        TArray<BYMWorkerMovement::FRoutePoint> Route;
    };
    #include "BYMSimulationChampionState.inl"
    struct FYard
    {
        FString Id, Name;
        bool bBot = false, bInferno = false;
        FString OwnerId;
#include "BYMSimulationInfernoState.inl"
        int32 BeginnerVersion = 0; // Optional saved migration marker; the host derives the active role.
        int32 MapWidth = 0, MapHeight = 0, MapMinX = 0, MapMinY = 0; // Nonzero only for fixed MR3 sites.
        int64 RP = 0, Resource[4] = {0, 0, 0, 0};
        int64 Shiny = 0;
        int32 PurchasedWorkers = 0;
        TArray<FWorker> Workers;
#include "BYMSimulationEconomyState.inl"
        int64 EarnedExperience = 0, BaseValue = 0;
        int32 Wins = 0, Losses = 0, Decisions = 0, LayoutRevision = 0;
        double ShieldUntil = 0, LastEconomy = 0, NextDecision = 0;
        TArray<FChampion> Champions;
        int32 ChampionRevision = 0;
        // Cosmetic command receipts only. Never saved, never public yard state,
        // and never used to settle food, health, freezing or currency.
        TArray<FObject> ChampionPresentationEvents;
        TArray<FBuilding> Buildings;
        TMap<FString, int32> Army;
        TArray<FTraining> Queue;
#include "BYMSimulationMonsterManagementState.inl"
#include "BYMSimulationLabState.inl"
#include "BYMSimulationMissionsState.inl"
#include "BYMSimulationChaosState.inl"
        TMap<FString, int32> MonsterLevels;
        FMonsterJob MonsterUnlock;
        TArray<FMonsterJob> MonsterResearch;
        TArray<FObject> Log;
    };
    struct FTroop
    {
        FString Id, Type, Target, TargetCreep;
        int32 Level = 1;
        FVector2D Position = FVector2D::ZeroVector;
        double HP = 1, AttackCooldown = 0, LastAttackAt = 0, DeployedAt = 0;
        int32 AttackSequence = 0;
        FString State = TEXT("idle");
        FVector2D Facing = FVector2D(0, 1), TargetPosition = FVector2D::ZeroVector;
        TArray<FIntPoint> Path;
        int32 PathIndex = 0;
        double RepathAt = 0;
        // C15/C16 allied healing targets never use enemy-building or defender IDs.
        FString HealTarget;
        FVector2D SpawnPosition = FVector2D::ZeroVector;
        int32 HealFrame = 0, HealGiveUpSearches = 800, HealCooldownTicks = 0;
        bool bHealAtTarget = false, bHealAttacking = false, bRetreating = false, bRetreated = false;
#include "BYMSimulationLabTroopState.inl"
#include "BYMSimulationInfernoMonsterState.inl"
#include "BYMSimulationChampionTroopState.inl"
#include "BYMSimulationStoreCombatTroopState.inl"
        FString PuttyLaunch;
        double PuttyStartedAt = 0, PuttyUntil = 0, PuttySpeed = 1, PuttyArmor = 0;
    };
    struct FBunkerDefender : FTroop
    {
        FString Bunker;
        bool bInfernoHousing = false;
        bool bReturned = false, bDeathHandled = false;
        double RetargetRemaining = 150.0 / 40.0;
    };
    struct FBunkerState
    {
        double DoorFrame = 0, ReleaseRemaining = BYMBunkerRules::ReleaseIntervalSeconds;
        double StateStartedAt = 0, TargetRefreshRemaining = 0;
        FString State = TEXT("closed");
        TArray<FString> Targets, AirTargets;
    };
    struct FDefenseVisual
    {
        FString Target;
        FVector2D Facing = FVector2D(0, 1);
        double LastAttackAt = 0;
        int32 AttackSequence = 0;
    };
    struct FDefenseBurst
    {
        FString Phase = TEXT("idle");
        double Remaining = 0, PhaseSeconds = 0, StartedAt = 0;
        int32 ShotsRemaining = 0, CoolingStartFrame = 32;
    };
    struct FHealProjectile
    {
        FString Source, Target;
        FVector2D ScreenPosition = FVector2D::ZeroVector, ScreenVelocity = FVector2D::ZeroVector;
        double Amount = 0;
        int32 Frame = 0;
    };
#include "BYMSimulationMapCombatState.inl"
#include "BYMSimulationLabCombatState.inl"
#include "BYMSimulationCatapultState.inl"
#include "BYMSimulationRailgunState.inl"
#include "BYMSimulationChampionProjectileState.inl"
#include "BYMSimulationChaosCombatState.inl"
#include "BYMSimulationInfernoTowerState.inl"
    struct FBattle
    {
        FString Id, Attacker, Defender, MapCellId;
        TSet<FString> InfernoLootExhausted; // BRESOURCE._looted, scoped to this invasion.
        bool bSourceMapRoom3 = false; // Captured source-era ability branch; not inferred from realm.
        bool bTribeHallAliveAtStart = false; // Saved evidence for original tribe Town Hall objectives.
        double StartedAt = 0, EndsAt = 0;
        double ShieldConsentUntil = 0;
        int32 Deployed = 0;
        TArray<FTroop> Troops;
        TMap<FString, FMapTowerState> MapTowers;
        TArray<FBunkerDefender> Defenders;
        TMap<FString, FBunkerState> Bunkers;
        TMap<FString, double> DefenseCooldown;
        TMap<FString, FDefenseVisual> DefenseVisuals;
        TMap<FString, FDefenseBurst> DefenseBursts;
        double SimulatedAt = 0;
        int32 EventSequence = 0;
        FString EventEpoch = NewId(); // Do not reuse presentation event IDs after a host reload.
        TArray<FObject> Events; // Presentation only; damage and cooldowns remain authoritative.
        double HealingAccumulator = 0;
        TArray<FHealProjectile> HealingProjectiles;
        bool bHasLabCombat = false;
        double LabAccumulator = 0;
        TArray<FLabProjectile> LabProjectiles;
        double InitialBuildingHP = 1;
        int32 InitialBuildings = 0;
        int32 CatapultLevel = 0, CatapultUsed = 0;
        FString CatapultArmId, CatapultArmItem;
        double CatapultReadyAt = 0;
        TArray<FCatapultSalvo> Bombardments;
        double TrapAccumulator = 0;
        TMap<FString, BYMTrapRules::FClock> TrapClocks;
        TArray<FObject> TrapBlasts; // Only detonated positions, bounded presentation history.
        TMap<FString, FRailgunState> Railguns;
#include "BYMSimulationChampionBattleState.inl"
#include "BYMSimulationInfernoBattleState.inl"
#include "BYMSimulationInfernoMapBattleState.inl"
#include "BYMSimulationEventsBattleState.inl"
        FChaosBattle Chaos;
        TMap<FString, FInfernoTowerState> InfernoTowers;
        TArray<FInfernoTowerProjectile> InfernoTowerProjectiles;
        double InfernoTowerAccumulator = 0;
    };
#include "BYMSimulationMapState.inl"
    FObject MonsterJobJSON(const FMonsterJob& Job, bool bResearch)
    {
        FObject O = Obj(); if (Job.Type.IsEmpty()) return O;
        O->SetStringField(TEXT("type"), Job.Type); O->SetNumberField(TEXT("startedAt"), Job.StartedAt);
        O->SetNumberField(TEXT("readyAt"), Job.ReadyAt); O->SetNumberField(TEXT("puttyPaid"), static_cast<double>(Job.PuttyPaid));
        O->SetStringField(TEXT("jobId"),Job.JobId); O->SetNumberField(TEXT("speedupRevision"),Job.SpeedupRevision);
        O->SetStringField(TEXT("building"),Job.Building);
        if (bResearch)
        { O->SetStringField(TEXT("building"), Job.Building); O->SetNumberField(TEXT("fromLevel"), Job.FromLevel); O->SetNumberField(TEXT("toLevel"), Job.ToLevel); }
        return O;
    }
}

using namespace BYMSim;

struct FBYMSimulation::FImpl
{
    TMap<int32, FBuildingDef> Buildings;
    TMap<FString, FMonsterDef> Monsters;
    TMap<FString, FYard> Yards;
    TMap<FString, FBattle> Battles; // Key = attacking yard id. One outgoing battle per yard.
    TMap<FString, FObject> CompletedBattles; // Bounded, three-second presentation cache; never serialized.
    TArray<FString> BotIds;
    // Keep one deadline per active rival. Indices into the sorted roster are
    // stable even if registering a new player reallocates the yard table.
    struct FRivalTurn
    {
        double Due;
        int32 Index;
        bool operator<(const FRivalTurn& Other) const
        { return Due == Other.Due ? Index > Other.Index : Due > Other.Due; }
    };
    std::priority_queue<FRivalTurn> RivalTurns;
    TMap<FString, int32> RivalIndex;
    int32 ScheduledPopulation = -1, EconomyCursor = 0;
    TArray<FString> OnlineRaidTargets;
    TMap<FString, double> NextRivalDefense;
    int32 RaidTargetCursor = 0;
    void RunRivals(int32 Budget);
    bool TryBackyardRaid(FYard& Y, bool bBeginner);
    bool DeployRivalGroup(FYard& Y, const FYard& Target, const FString& Type, int32 Count);
    bool RivalBattleAvailable() const
    {
        // Leave slots for players and avoid saturating the combat step with AI.
        const int32 Limit = FMath::Clamp(BattleLimit() - 1, 1, 3);
        return Battles.Num() < Limit;
    }
    TArray<FString> YardIds;
    double Now = 0, CombatAccumulator = 0;
    double EventWallNow = 0;
#if WITH_DEV_AUTOMATION_TESTS
    double HostClockOverrideForAutomation = -1;
#endif
    BYMEventCalendar::FWindow CarnageWindow() const
    {
        const UBYMSettings* Settings = GetDefault<UBYMSettings>();
        return BYMEventCalendar::Resolve(EventWallNow, Settings->bCreatureCarnageEnabled,
            Settings->CreatureCarnageStartWeekday, Settings->CreatureCarnageStartHour, Settings->CreatureCarnageDurationDays);
    }
    bool bInitialized = false;
    // Monitoring is deliberately independent of saved and replicated gameplay state.
    mutable TArray<FBYMServerActivity> ServerActivity;
    mutable TMap<FString, int32> PendingBotActivity;
    mutable double LastBotActivityFlush = 0;
    void QueueServerActivity(const FString& Category, const FString& Actor, const FString& Message) const;
    void ReportActivity(const FYard& Actor, const FString& Message, const FString& BotKind = TEXT("actions"), const FYard* Other = nullptr) const;
    void FlushBotActivity() const;
    void ReportBattleStart(FBattle& Battle) const;
#include "BYMSimulationBeginnerDeclarations.inl"
#include "BYMSimulationInfernoDeclarations.inl"
#include "BYMSimulationInfernoMapDeclarations.inl"
#include "BYMSimulationEventsDeclarations.inl"

    int32 Cells() const { return FMath::Clamp(GetDefault<UBYMSettings>()->YardCells, 40, 100); }
    bool MonsterInYard(const FYard& Y, const FString& Type) const { return Type.StartsWith(TEXT("IC")) == Y.bInferno; }
    int32 MonsterLevel(const FYard& Y, const FString& Type) const { return Y.MonsterLevels.FindRef(Type); }
    const FMonsterStats& MonsterStats(const FMonsterDef& D, int32 Level) const
    {
        return D.Levels.IsEmpty() ? static_cast<const FMonsterStats&>(D) : D.Levels[FMath::Clamp(Level - 1, 0, D.Levels.Num() - 1)];
    }
    const FMonsterStats& MonsterStats(const FYard& Y, const FMonsterDef& D) const { return MonsterStats(D, MonsterLevel(Y, D.Id)); }
    bool AcademyBusy(const FYard& Y, const FString& Building) const
    {
        return Y.MonsterResearch.ContainsByPredicate([&Building](const FMonsterJob& Job) { return Job.Building == Building; });
    }
    const FBuilding* ResearchAcademy(const FYard& Y, int32 RequiredLevel) const
    {
        const FBuilding* Best = nullptr;
        for (const FBuilding& B : Y.Buildings)
            // ACADEMY.StartMonsterUpgrade is also reached through registered
            // front-page shortcuts, without BUILDINGINFO's health/work gate.
            if (B.Type == 26 && B.Level > 0 && B.Level >= RequiredLevel && !AcademyBusy(Y, B.Id)
                && (!Best || B.Level < Best->Level)) Best = &B;
        return Best;
    }
    const TMap<int32, FBuildingDef>& BuildingDefinitions(const FYard& Y) const { return Y.bInferno ? InfernoBuildings : Buildings; }
    const FBuildingDef* Definition(const FBuilding& B) const { return (B.bInferno ? InfernoBuildings : Buildings).Find(B.Type); }
    FYard* FindYard(const FString& Id)
    {
        if (FYard* Y = Yards.Find(Id)) return Y;
        if (Id.StartsWith(TEXT("inferno:"))) return InfernoYards.Find(Id.Mid(8));
        if (FYard* Y = InfernoSites.Find(Id)) return Y;
        if (auto* Y = InfernoWildYards.Find(Id)) return Y;
        if (auto* Y = CarnageYards.Find(Id)) return Y;
        return InfernoRaiders.Find(Id);
    }
    const FYard* FindYard(const FString& Id) const
    {
        if (const FYard* Y = Yards.Find(Id)) return Y;
        if (Id.StartsWith(TEXT("inferno:"))) return InfernoYards.Find(Id.Mid(8));
        if (const FYard* Y = InfernoSites.Find(Id)) return Y;
        if (auto* Y = InfernoWildYards.Find(Id)) return Y;
        if (auto* Y = CarnageYards.Find(Id)) return Y;
        return InfernoRaiders.Find(Id);
    }
    bool ReadYard(const FObject& O, FYard& Y, int32 Schema, FString& Error);
    const FLevel* Stats(const FBuilding& B) const
    {
        const FBuildingDef* D = this->Definition(B);
        return D && D->Levels.IsValidIndex(FMath::Max(1, B.Level) - 1) ? &D->Levels[FMath::Max(1, B.Level) - 1] : nullptr;
    }
    int32 Footprint(const FBuilding& B) const
    {
        const FBuildingDef* D = this->Definition(B); return D ? D->Cells : 1;
    }
    FVector2D CombatPoint(const FBuilding& B, const FVector2D& P) const
    {
        const FBuildingDef* D = this->Definition(B);
        FVector2D Result(B.X, B.Y); double Best = TNumericLimits<double>::Max();
        if (D && D->Type != TEXT("decoration")) for (const FCombatRect& R : D->CombatRects)
        {
            const FVector2D Min(B.X + R.Min.X, B.Y + R.Min.Y), Max(B.X + R.Max.X, B.Y + R.Max.Y);
            if (P.X >= Min.X && P.X <= Max.X && P.Y >= Min.Y && P.Y <= Max.Y) return P;
            const FVector2D Corners[4] = { Min, FVector2D(Max.X, Min.Y), Max, FVector2D(Min.X, Max.Y) };
            for (int32 I = 0; I < 4; ++I)
            {
                const FVector2D A = Corners[I], Edge = Corners[(I + 1) % 4] - A, Relative = P - A;
                const FVector2D ProjectedEdge(Edge.X - Edge.Y, (Edge.X + Edge.Y) * 0.5);
                const FVector2D ProjectedRelative(Relative.X - Relative.Y, (Relative.X + Relative.Y) * 0.5);
                const double Denominator = ProjectedEdge.X * ProjectedEdge.X + ProjectedEdge.Y * ProjectedEdge.Y;
                const double Fraction = Denominator > 0 ? FMath::Clamp((ProjectedRelative.X * ProjectedEdge.X + ProjectedRelative.Y * ProjectedEdge.Y) / Denominator, 0.0, 1.0) : 0;
                const FVector2D Point = A + Edge * Fraction;
                const double Distance = ProjectedLength(Point - P);
                if (Distance < Best) { Best = Distance; Result = Point; }
            }
        }
        return Result;
    }
    double CombatDistance(const FBuilding& B, const FVector2D& P) const { return ProjectedLength(CombatPoint(B, P) - P); }
    FVector2D CombatCenter(const FBuilding& B) const
    {
        const FBuildingDef* D = this->Definition(B);
        if (D && !D->CombatRects.IsEmpty()) return FVector2D(B.X, B.Y) + (D->CombatRects[0].Min + D->CombatRects[0].Max) * 0.5;
        return FVector2D(B.X + 0.5, B.Y + 0.5);
    }
    bool IsCombatObjective(const FBuilding& B) const
    {
        const FBuildingDef* D = this->Definition(B);
        return D && D->Type != TEXT("decoration") && D->Type != TEXT("immovable") && D->Type != TEXT("enemy") && D->Type != TEXT("trap") && D->Type != TEXT("cage");
    }
    bool InsideCombat(const FBuilding& B, const FVector2D& P) const
    {
        const FBuildingDef* D = this->Definition(B);
        if (D && D->Type != TEXT("trap")) for (const FCombatRect& R : D->CombatRects)
            if (P.X > B.X + R.Min.X + 0.0001 && P.X < B.X + R.Max.X - 0.0001 && P.Y > B.Y + R.Min.Y + 0.0001 && P.Y < B.Y + R.Max.Y - 0.0001) return true;
        return false;
    }
    bool ClearSegment(const FYard& Y, const FVector2D& Start, const FVector2D& End, const FString& Ignore = FString()) const
    {
        for (const FBuilding& B : Y.Buildings) if (B.HP > 0 && B.Id != Ignore)
        {
            const FBuildingDef* D = this->Definition(B); if (!D || D->Type == TEXT("decoration") || D->Type == TEXT("trap")) continue;
            for (const FCombatRect& R : D->CombatRects)
                if (SegmentHitsRect(Start, End, FVector2D(B.X, B.Y) + R.Min, FVector2D(B.X, B.Y) + R.Max)) return false;
        }
        return true;
    }
    bool CanAttack(const FYard& Y, const FBuilding& B, const FVector2D& P, double Range) const
    { return CombatDistance(B, P) <= Range + 0.0001 && ClearSegment(Y, P, CombatPoint(B, P), B.Id); }
    void CombatEvent(FBattle& B, const TCHAR* Kind, const FString& Actor, const FString& Target,
        const FVector2D& Source, const FVector2D& Destination, const FString& MonsterType, const FBuilding& Building, bool bRanged, double Damage)
    {
        FObject E = Obj(); E->SetStringField(TEXT("id"), B.Id + TEXT(":") + B.EventEpoch + TEXT(":") + FString::FromInt(++B.EventSequence));
        E->SetStringField(TEXT("kind"), Kind); E->SetNumberField(TEXT("at"), B.SimulatedAt);
        E->SetStringField(TEXT("actor"), Actor); E->SetStringField(TEXT("target"), Target);
        E->SetNumberField(TEXT("sourceX"), Source.X); E->SetNumberField(TEXT("sourceY"), Source.Y);
        E->SetNumberField(TEXT("targetX"), Destination.X); E->SetNumberField(TEXT("targetY"), Destination.Y);
        E->SetStringField(TEXT("monsterType"), MonsterType); E->SetNumberField(TEXT("buildingType"), Building.Type);
        E->SetNumberField(TEXT("buildingLevel"), Building.Level); E->SetBoolField(TEXT("ranged"), bRanged);
        E->SetNumberField(TEXT("damage"), Damage); E->SetNumberField(TEXT("travelSeconds"), 0);
        B.Events.Add(E);
        if (B.Events.Num() > 128) B.Events.RemoveAt(0, B.Events.Num() - 128);
    }
    FBuilding* FindBuilding(FYard& Y, const FString& Id)
    {
        return Y.Buildings.FindByPredicate([&Id](const FBuilding& B) { return B.Id == Id; });
    }
    const FBuilding* FindBuilding(const FYard& Y, const FString& Id) const
    {
        return Y.Buildings.FindByPredicate([&Id](const FBuilding& B) { return B.Id == Id; });
    }
    int32 LevelOf(const FYard& Y, int32 Type) const
    {
        int32 Result = 0;
        for (const FBuilding& B : Y.Buildings) if (B.Type == Type && B.HP > 0 && !HasWork(B) && !B.bRepairing) Result = FMath::Max(Result, B.Level);
        return Result;
    }
    int32 AttainedLevel(const FYard& Y, int32 Type) const
    {
        int32 Result = 0;
        for (const FBuilding& B : Y.Buildings) if (B.Type == Type) Result = FMath::Max(Result, B.Level);
        return Result;
    }
    int32 CountOf(const FYard& Y, int32 Type, int32 Level = 0) const
    {
        int32 Result = 0;
        for (const FBuilding& B : Y.Buildings) if (B.Type == Type && (Level == 0 || B.Level >= Level)) ++Result;
        return Result;
    }
    bool UnderAttack(const FString& Id) const
    {
        for (const TPair<FString, FBattle>& P : Battles) if (P.Value.Defender == Id) return true;
        return false;
    }
    bool Busy(const FString& Id) const { return Battles.Contains(Id) || UnderAttack(Id); }
    bool ActiveBot(const FString& Id) const
    {
        const int32* Index = RivalIndex.Find(Id);
        return Index && *Index < FMath::Clamp(GetDefault<UBYMSettings>()->RivalBotCount, 0, 10000);
    }
    bool CanAfford(const FYard& Y, const FLevel& L) const
    {
        for (int32 I = 0; I < 4; ++I) if ((L.bInfernoCost ? InfernoBalance(Y, I) : Y.Resource[I]) < L.Cost[I]) return false; return true;
    }
    void Pay(FYard& Y, const FLevel& L) { for (int32 I = 0; I < 4; ++I) { if (L.bInfernoCost) AddInfernoResource(Y, I, -L.Cost[I]); else Y.Resource[I] -= L.Cost[I]; } }
    bool RequirementsMet(const FYard& Y, const FLevel& L) const
    {
        for (const FRequirement& R : L.Requirements) if ((R.Type == 999 ? (UnderHallLevel(Y) >= R.Level ? 1 : 0) : CountOf(Y, R.Type, R.Level)) < R.Count) return false;
        return true;
    }
    bool ConstructionBusy(const FYard& Y) const { return AvailableWorkers(Y) <= 0; }
    int32 QuantityLimit(const FYard& Y, const FBuildingDef& D) const
    {
        return D.Quantities.IsEmpty() ? FMath::Clamp(GetDefault<UBYMSettings>()->MaxBuildingsPerYard, 1, 1000)
            : D.Quantities[FMath::Clamp((D.Id == 133 || D.Id == 134) ? UnderHallLevel(Y) : AttainedLevel(Y, 14), 0, D.Quantities.Num() - 1)];
    }
    int32 NextQuantityLevel(const FYard& Y, const FBuildingDef& D) const
    {
        const int32 Owned = CountOf(Y, D.Id);
        for (int32 Level = ((D.Id == 133 || D.Id == 134) ? UnderHallLevel(Y) : AttainedLevel(Y, 14)) + 1; Level < D.Quantities.Num(); ++Level)
            if (D.Quantities[Level] > Owned) return Level;
        return -1;
    }
    int64 FlingerCapacity(const FYard& Y) const
    {
        int64 Capacity = 0;
        for (const FBuilding& B : Y.Buildings) if (B.Type == 5 && B.HP > 0 && !HasWork(B) && !B.bRepairing)
        { const FLevel* L = Stats(B); if (L) Capacity = FMath::Max(Capacity, static_cast<int64>(L->Capacity)); }
        return Capacity;
    }
    int64 FlingerUsed(const FBattle& B) const
    {
        int64 Used = 0;
        // Original ATTACK.USE_CUMULATIVE_FLINGER_CAPACITY includes defeated units.
        for (const FTroop& T : B.Troops)
        { const FMonsterDef* M = Monsters.Find(T.Type); if (M) Used += MonsterStats(*M, T.Level).Housing; }
        return Used;
    }
    bool HasDeployableReserves(const FBattle& B) const;
    FString MissingRequirements(const FYard& Y, const FLevel& L) const;
    FString MissingResources(const FYard& Y, const FLevel& L) const;
    FString BuildReason(const FYard& Y, const FBuildingDef& D) const;
    FString UpgradeReason(const FYard& Y, const FBuilding& B) const;
    FObject BuildOptions(const FYard& Y) const;
    FString RepairReason(const FYard& Y, const FBuilding& B) const;
    FString CancelWorkReason(const FYard& Y, const FBuilding& B) const;
    FString MoveReason(const FYard& Y, const FBuilding& B) const;
    const FBuilding* PlannerBuilding(const FYard& Y) const;
    FString PlannerReason(const FYard& Y) const;
    void WorkRefund(const FYard& Y, const FBuilding& B, int64 (&Refund)[4]) const;
    double WorkReadyAt(const FYard& Y, const FBuilding& B) const;
    double RepairReadyAt(const FBuilding& B) const;
    FString UnlockReason(const FYard& Y, const FMonsterDef& D) const;
    FString ResearchReason(const FYard& Y, const FMonsterDef& D) const;
    FString TrainReason(const FYard& Y, const FMonsterDef& D, const FString& Building = FString()) const;
    int32 MaxTrainCount(const FYard& Y, const FMonsterDef& D, const FString& Building = FString()) const;
    const FBuilding* SelectHatchery(const FYard& Y, const FMonsterDef& D, const FString& Requested) const;
    FString HatcheryPauseReason(const FBuilding& B) const;
    int32 HatcherySpace(const FYard& Y, const FBuilding& B, const FString& Type) const;
    int32 QueuedMonsters(const FYard& Y) const;
    void AdvanceHatcheries(FYard& Y, double Elapsed);
    void DestroyHatcheryQueue(FYard& Y, const FString& BuildingId);
    FArray HatcheriesJSON(const FYard& Y, bool bSave) const;
#include "BYMSimulationMonsterManagementDeclarations.inl"
#include "BYMSimulationMissionsDeclarations.inl"
#include "BYMSimulationLabDeclarations.inl"
#include "BYMSimulationLabCombatDeclarations.inl"
#include "BYMSimulationInfernoMonsterDeclarations.inl"
#include "BYMSimulationStoreCombatDeclarations.inl"
#include "BYMSimulationCatapultDeclarations.inl"
#include "BYMSimulationTrapsDeclarations.inl"
#include "BYMSimulationBuildingRecycleDeclarations.inl"
#include "BYMSimulationRailgunDeclarations.inl"
#include "BYMSimulationChampionDeclarations.inl"
#include "BYMSimulationChampionCombatDeclarations.inl"
#include "BYMSimulationChaosDeclarations.inl"
#include "BYMSimulationChaosCombatDeclarations.inl"
#include "BYMSimulationInfernoTowerDeclarations.inl"
    FObject MonsterOptions(const FYard& Y) const;
    FObject MonsterStatsJSON(const FMonsterDef& D, int32 Level, int32 PriceScale = 1) const;
    int64 Storage(const FYard& Y) const
    {
        double Capacity = Y.bInferno ? 10000. : FMath::Clamp(static_cast<double>(GetDefault<UBYMSettings>()->ResourceStorageFloor), 0.0, ResourceLimit);
        for (const FBuilding& B : Y.Buildings) if (B.Type == 6 && B.Level > 0)
        {
            const FLevel* L = Stats(B); if (L) Capacity += BYMEconomy::StorageContribution(B.Level, L->Capacity);
        }
        if (Y.bInferno) return static_cast<int64>(FMath::Clamp(Capacity * (1. + .1 * FMath::Clamp(Y.PackingLevel, 0, 10)), 0.0, ResourceLimit));
        return static_cast<int64>(FMath::Clamp(Capacity * (1.0 + 0.1 * FMath::Clamp(Y.PackingLevel, 0, 10)) + static_cast<double>(MapStorage(Y.Id)), 0.0, ResourceLimit));
    }
    void RefreshBaseValue(FYard& Y) const
    {
        if (IsBeginnerRival(Y)) { Y.EarnedExperience = 0; Y.BaseValue = BeginnerBaseValue(); return; }
        int64 Total = 0;
        for (const FBuilding& B : Y.Buildings)
        {
            const FBuildingDef* D = this->Definition(B);
            if (!D || B.Level <= 0 || !D->Levels.IsValidIndex(B.Level - 1)
                || D->Type == TEXT("decoration") || D->Type == TEXT("enemy")
                || D->Type == TEXT("immovable") || D->Type == TEXT("trap")) continue;
            const FLevel& Completed = D->Levels[B.Level - 1];
            Total = BYMExperience::Add(Total, BYMExperience::Add(Completed.SourceSeconds, SourceResourceCost(Completed)));
        }
        // Round the sum once and retain the highest completed main-yard value.
        // Health and pending upgrades do not remove an attained level.
        Y.BaseValue = BYMExperience::RetainBaseValue(Y.BaseValue, Total);
    }
    FObject ExperienceJSON(const FYard& Y) const
    {
        const BYMExperience::FProgress Progress = BYMExperience::Progress(Y.EarnedExperience, Y.BaseValue);
        FObject Result = Obj();
        Result->SetNumberField(TEXT("level"), Progress.Level); Result->SetNumberField(TEXT("maxLevel"), Progress.MaxLevel);
        Result->SetNumberField(TEXT("earned"), static_cast<double>(Progress.Earned));
        Result->SetNumberField(TEXT("baseValue"), static_cast<double>(Progress.BaseValue));
        Result->SetNumberField(TEXT("points"), static_cast<double>(Progress.Points));
        Result->SetNumberField(TEXT("lower"), static_cast<double>(Progress.Lower));
        Result->SetNumberField(TEXT("upper"), static_cast<double>(Progress.Upper));
        Result->SetNumberField(TEXT("needed"), static_cast<double>(Progress.Needed));
        Result->SetNumberField(TEXT("progress"), Progress.Fraction); Result->SetBoolField(TEXT("atMaxLevel"), Progress.bAtMaxLevel);
        return Result;
    }
    int32 Housing(const FYard& Y) const
    {
        double Capacity = 0;
        for (const FBuilding& B : Y.Buildings) if (B.Type == (Y.bInferno ? 128 : 15) && B.Level > 0 && B.HP > 10)
        { const FLevel* L = Stats(B); if (L) Capacity += L->Capacity; }
        return static_cast<int32>(FMath::Clamp(Capacity, 0.0, 100000.0));
    }
    int32 UsedHousing(const FYard& Y) const
    {
        int64 Used = 0;
        for (const TPair<FString, int32>& P : Y.Army) { const FMonsterDef* D = Monsters.Find(P.Key); if (D) Used += static_cast<int64>(MonsterStats(Y, *D).Housing) * P.Value; }
        return static_cast<int32>(FMath::Min<int64>(Used, 1000000));
    }
    int32 ArmyCount(const FYard& Y) const { int32 N = 0; for (const TPair<FString, int32>& P : Y.Army) N += P.Value; return N; }
    bool Fits(const FYard& Y, double X, double PosY, int32 Size, const FString& Ignore = FString()) const
    {
        if (X < YardMinX(Y) + 1 || PosY < YardMinY(Y) + 1 || X + Size >= YardMinX(Y) + YardWidth(Y) || PosY + Size >= YardMinY(Y) + YardHeight(Y)) return false;
        if (!EconomyFits(Y, X, PosY, Size, Ignore)) return false;
        for (const FBuilding& B : Y.Buildings)
        {
            if (B.Id == Ignore) continue;
            // Original MR3 core collision squares are 130 source pixels,
            // independent of the catalog's nominal 100-pixel icon footprint.
            const double S = (B.Type == 138 || B.Type == 139 || B.Type == 140) ? 6.5 : static_cast<double>(Footprint(B));
            if (X < B.X + S && X + Size > B.X && PosY < B.Y + S && PosY + Size > B.Y) return false;
        }
        return true;
    }
    bool FitsDefinition(const FYard& Y, double X, double PosY, const FBuildingDef& D, const FString& Ignore = FString()) const
    {
        if (!Y.bInferno) return Fits(Y, X, PosY, D.Cells, Ignore);
        if (!FMath::IsFinite(X) || !FMath::IsFinite(PosY) || D.CombatRects.IsEmpty()) return false;
        // Inferno's original 70-pixel harvesters and 80-pixel silos touch at
        // half-cell coordinates. The source collision rectangles are authority.
        for (const FCombatRect& R : D.CombatRects)
        {
            const FVector2D Min = FVector2D(X, PosY) + R.Min, Max = FVector2D(X, PosY) + R.Max;
            if (Min.X < YardMinX(Y) + 1 || Min.Y < YardMinY(Y) + 1
                || Max.X >= YardMinX(Y) + YardWidth(Y) || Max.Y >= YardMinY(Y) + YardHeight(Y)) return false;
            for (const FBuilding& Other : Y.Buildings)
            {
                if (Other.Id == Ignore) continue;
                const FBuildingDef* OtherDef = this->Definition(Other); if (!OtherDef) return false;
                for (const FCombatRect& OtherRect : OtherDef->CombatRects)
                {
                    const FVector2D OtherMin = FVector2D(Other.X, Other.Y) + OtherRect.Min, OtherMax = FVector2D(Other.X, Other.Y) + OtherRect.Max;
                    if (Min.X < OtherMax.X && Max.X > OtherMin.X && Min.Y < OtherMax.Y && Max.Y > OtherMin.Y) return false;
                }
            }
        }
        return true;
    }
    bool FreeSpot(const FYard& Y, int32 Size, int32& X, int32& PosY, int32 Type = 0) const
    {
        // Scan outwards from the central town to leave an outer deployment band free.
        const int32 MinX = YardMinX(Y), MinY = YardMinY(Y), Width = YardWidth(Y), Height = YardHeight(Y);
        if (Y.bBot)
        {
            const BYMBotLayout::FPlan Plan = BYMBotLayout::MakePlan(Y.Id, Type, CountOf(Y, Type), FIntRect(MinX, MinY, MinX + Width, MinY + Height), Size);
            if (!Plan.bValid) return false;
            bool bFound = false; uint64 Best = TNumericLimits<uint64>::Max();
            for (int32 SY = MinY + 4; SY <= MinY + Height - Size - 4; ++SY) for (int32 SX = MinX + 4; SX <= MinX + Width - Size - 4; ++SX)
                if (Fits(Y, SX, SY, Size)) { const uint64 Score = BYMBotLayout::RankCandidate(Plan, SX, SY); if (!bFound || Score < Best) { Best = Score; X = SX; PosY = SY; bFound = true; } }
            return bFound;
        }
        const int32 MidX = MinX + Width / 2, MidY = MinY + Height / 2;
        for (int32 Radius = 0; Radius < FMath::Max(Width, Height); ++Radius)
            for (int32 SY = FMath::Max(MinY + 4, MidY - Radius); SY <= FMath::Min(MinY + Height - Size - 4, MidY + Radius); ++SY)
                for (int32 SX = FMath::Max(MinX + 4, MidX - Radius); SX <= FMath::Min(MinX + Width - Size - 4, MidX + Radius); ++SX)
                    if (Fits(Y, SX, SY, Size)) { X = SX; PosY = SY; return true; }
        return false;
    }
    bool MigrateBotLayout(FYard& Y);
    bool BotLayoutMove(FYard& Y);
    bool LoadCatalog(FString& Error);
    bool LoadSave(const FObject& Saved, FString& Error);
    FYard NewYard(const FString& Id, const FString& Name, bool bBot);
    void Advance(FYard& Y, double Until = -1.);
    FObject YardJSON(const FYard& Y, bool bSave, bool bPrivate = true, bool bRevealTraps = false, bool bHomeSummary = false) const;
    FObject BattleJSON(const FBattle& B, bool bSave) const;
    FString Execute(const FString& Id, const FString& Op, const FObject& P);
    FString ExecuteInternal(const FString& Id, const FString& Op, const FObject& P);
    void PruneCompletedBattles()
    {
        TArray<FString> Keys; CompletedBattles.GetKeys(Keys);
        for (const FString& Key : Keys) if (Number(CompletedBattles.FindChecked(Key), TEXT("finishedAt")) + 3.0 < Now) CompletedBattles.Remove(Key);
        while (CompletedBattles.Num() >= 100)
        {
            FString Oldest; double At = TNumericLimits<double>::Max();
            for (const TPair<FString, FObject>& P : CompletedBattles)
                if (Number(P.Value, TEXT("finishedAt")) < At) { At = Number(P.Value, TEXT("finishedAt")); Oldest = P.Key; }
            if (Oldest.IsEmpty()) break;
            CompletedBattles.Remove(Oldest);
        }
    }
    FVector2D BunkerDoorPoint(const FBuilding& Building, const FVector2D& DirectionPoint) const
    {
        // BUILDING22.EjectCreeps / CreepBase.changeModeBunker share the
        // target-quadrant exit in original projected pixels.
        const FVector2D Relative = DirectionPoint - FVector2D(Building.X, Building.Y);
        const double X = Relative.X - Relative.Y, Y = (Relative.X + Relative.Y) * .5;
        double Width = 90., Height = 90.;
        if(Building.bInferno&&Building.Type==128)if(const FBuildingDef* D=this->Definition(Building))if(!D->CombatRects.IsEmpty())
        {Width=(D->CombatRects[0].Max.X-D->CombatRects[0].Min.X)*20.;Height=(D->CombatRects[0].Max.Y-D->CombatRects[0].Min.Y)*20.;}
        const double DoorX = X <= 0 ? (Y <= 0 ? -Width / 3. : -Width / 4.) : Width / 2.;
        const double DoorY = Y <= 0 ? Height / 4. : Height / 2.;
        return FVector2D(Building.X, Building.Y) + FVector2D(DoorY + DoorX * .5, DoorY - DoorX * .5) / SourcePixelsPerCell;
    }
    int32 BunkerUsed(const FYard& Y, const FBuilding& Building) const;
    FString BunkerManageReason(const FYard& Y, const FBuilding& Building) const;
    FArray BunkersJSON(const FYard& Y) const;
    // Transient movement scratch. A battle step never moves a building, but an
    // earlier troop can destroy one. Track the exact live mask before reuse.
    struct FCohortRoute
    {
        int32 Start = INDEX_NONE;
        FString TargetId, Species, Substitute;
        double Range = 0.;
        bool bFound = false;
        TArray<FIntPoint> Reverse;
    };
    struct FRouteGrid
    {
        bool bReady = false;
        FString Ignore;
        TArray<uint8> Live, Edges;
        TArray<int32> BlockedBy;
        TArray<FCohortRoute> Routes;
        int32 StoredPoints = 0;
    };
    FRouteGrid RouteGrids[4]; // Structure / chase, with or without wall jumping.
    TArray<int32> RouteParents, RouteQueue;
    FRouteGrid& PrepareRouteGrid(const FYard& Yard, bool bChase, bool bJumps, const FString& Ignore);
    void BuildUnitPath(FTroop& Unit, const FYard& Yard, const FVector2D& Destination, double Range, const FString& Ignore);
    bool MoveToUnit(FTroop& Unit, const FYard& Yard, const FVector2D& Destination, double Range, double Speed, double Step, const FString& Ignore, double At);
    void TickBunkers(FBattle& B, FYard& Yard, double Step);
    void RemoveBunkerDefender(FBattle& B, FYard& Yard, FBunkerDefender& Unit);
    void DestroyBattleBuilding(FBattle& B, FYard& Yard, FBuilding& Victim, const FTroop& Source, double AppliedDamage);
    void ExplodeAttacker(FBattle& B, FYard& Yard, FTroop& Attacker, const FString& PrimaryDefender = FString());
    bool FightDefender(FBattle& B, FYard& Yard, FTroop& Attacker, double Step);
    void TickHealing(FBattle& B, const FYard& Yard, double Step);
    bool ReadHealing(FBattle& B, const FObject& O, FString& Error) const;
    void TickBattle(FBattle& B, double Step);
    void EndBattle(const FString& AttackerId, bool bAttackerWon, const FString& Reason, bool bContested = true);
    void BotAction(FYard& Y);
    void BuildPath(FTroop& T, const FYard& Defender, const FBuilding& Target, double Range);
    int32 WorkerCapacity(const FYard& Y) const { return 1 + FMath::Clamp(Y.PurchasedWorkers, 0, 4); }
    int32 AvailableWorkers(const FYard& Y) const;
    bool NeedsWorker(const FBuilding& B) const;
    FVector2D WorkerPosition(const FWorker& W, double At) const;
    FVector2D BuildingWorkerPoint(const FBuilding& B) const;
    void SyncWorkers(FYard& Y, double At);
    void CompleteBuildingWork(FYard& Y, FBuilding& B, double At);
    void MigrateWorkers(FYard& Y);
    bool ReadWorkers(FYard& Y, const FObject& Source, FString& Error);
    FObject WorkersJSON(const FYard& Y, bool bSave, bool bPrivate = true) const;
    bool AssignWorker(FYard& Y, const FString& Kind, const FString& Task, const FString& Job, const FVector2D& Target, double& OutArrivalAt);
    void ReleaseWorker(FYard& Y, const FString& Kind, const FString& Task, double At);
    bool BuildingWorkerReady(const FYard& Y, const FBuilding& B, double At) const;
    bool AssignMushroomWorker(FYard& Y, const FString& Id, const FVector2D& Position, double& OutArrivalAt);
    bool IsMushroomWorkerArrived(const FYard& Y, const FString& Id, double At) const;
    void ReleaseMushroomWorker(FYard& Y, const FString& Id, double At);
#include "BYMSimulationEconomyDeclarations.inl"
#include "BYMSimulationMapDeclarations.inl"
};

#include "BYMSimulationYardPersistence.inl"
#include "BYMSimulationStoreBoostRules.inl"
#include "BYMSimulationEconomy.inl"
#include "BYMSimulationMonsterSpeedups.inl"
#include "BYMSimulationRepair.inl"
#include "BYMSimulationProductionOverdrive.inl"
#include "BYMSimulationStoreBoosts.inl"

int32 FBYMSimulation::FImpl::AvailableWorkers(const FYard& Y) const
{
    int32 BusyCount = 0;
    for (const FWorker& W : Y.Workers) if (!W.Kind.IsEmpty()) ++BusyCount;
    return FMath::Max(0, WorkerCapacity(Y) - BusyCount);
}

bool FBYMSimulation::FImpl::NeedsWorker(const FBuilding& B) const
{
    if (!HasWork(B)) return false;
    const FBuildingDef* D = this->Definition(B);
    // Source BASE.addBuildingB exempts instant construction, not ordinary upgrades.
    return B.Level > 0 || !D || D->Levels.IsEmpty() || D->Levels[0].SourceSeconds > 0;
}

FVector2D FBYMSimulation::FImpl::WorkerPosition(const FWorker& W, double At) const
{
    return W.Route.IsEmpty() ? W.Position : BYMWorkerMovement::SampleRoute(W.Route, FMath::Max(0.0, At - W.StartedAt)).Position;
}

FVector2D FBYMSimulation::FImpl::BuildingWorkerPoint(const FBuilding& B) const
{
    return CombatCenter(B);
}

void FBYMSimulation::FImpl::SyncWorkers(FYard& Y, double At)
{
    Y.Workers.RemoveAll([](const FWorker& W) { return W.bLegacy && W.Kind.IsEmpty(); });
    for (int32 Index = 1; Index <= WorkerCapacity(Y); ++Index)
    {
        const FString Id = TEXT("worker_") + FString::FromInt(Index);
        if (Y.Workers.ContainsByPredicate([&](const FWorker& W) { return W.Id == Id; })) continue;
        FWorker W; W.Id = Id;
        const uint32 Seed = GetTypeHash(Y.Id + Id);
        W.Position = FVector2D(YardMinX(Y) + 2.5 + (Seed % FMath::Max(1, YardWidth(Y) - 5)),
            YardMinY(Y) + 2.5 + ((Seed / 997U) % FMath::Max(1, YardHeight(Y) - 5)));
        W.StartedAt = At; W.ArrivalAt = At;
        Y.Workers.Add(MoveTemp(W));
    }
}

void FBYMSimulation::FImpl::MigrateWorkers(FYard& Y)
{
    Y.Workers.Reset(); SyncWorkers(Y, Y.LastEconomy);
    for (const FBuilding& B : Y.Buildings) if (NeedsWorker(B))
    {
        FWorker* W = Y.Workers.FindByPredicate([](const FWorker& Entry) { return Entry.Kind.IsEmpty() && !Entry.bLegacy; });
        if (!W)
        {
            FWorker Legacy; Legacy.Id = TEXT("legacy_") + B.JobId; Legacy.bLegacy = true;
            Y.Workers.Add(MoveTemp(Legacy)); W = &Y.Workers.Last();
        }
        W->Kind = B.Level == 0 ? TEXT("construction") : TEXT("upgrade"); W->Task = B.Id; W->Job = B.JobId;
        W->Position = BuildingWorkerPoint(B); W->StartedAt = Y.LastEconomy; W->ArrivalAt = Y.LastEconomy;
    }
}

bool FBYMSimulation::FImpl::AssignWorker(FYard& Y, const FString& Kind, const FString& Task, const FString& Job, const FVector2D& Target, double& OutArrivalAt)
{
    SyncWorkers(Y, Now);
    if (AvailableWorkers(Y) <= 0 || Task.IsEmpty() || Job.IsEmpty()) return false;
    FWorker* Selected = nullptr; double Closest = TNumericLimits<double>::Max();
    for (FWorker& W : Y.Workers) if (!W.bLegacy && W.Kind.IsEmpty())
    {
        const double Distance = ProjectedLength(WorkerPosition(W, Now) - Target);
        if (Distance < Closest) { Closest = Distance; Selected = &W; }
    }
    if (!Selected) return false;
    TArray<FIntRect> Occupied;
    for (const FBuilding& B : Y.Buildings)
    {
        const FBuildingDef* D = this->Definition(B); if (!D || D->Type == TEXT("decoration") || D->Type == TEXT("trap") || B.HP <= 0) continue;
        for (const FCombatRect& R : D->CombatRects)
            Occupied.Add(FIntRect(FMath::FloorToInt(B.X + R.Min.X), FMath::FloorToInt(B.Y + R.Min.Y),
                FMath::CeilToInt(B.X + R.Max.X), FMath::CeilToInt(B.Y + R.Max.Y)));
    }
    const FVector2D Start = WorkerPosition(*Selected, Now);
    TArray<BYMWorkerMovement::FRoutePoint> Route; double Duration = 0;
    const FIntRect Bounds(YardMinX(Y), YardMinY(Y), YardMinX(Y) + YardWidth(Y), YardMinY(Y) + YardHeight(Y));
    if (!BYMWorkerMovement::PlanRoute(Start, Target, Bounds, Occupied, Route, Duration)) return false;
    Selected->Kind = Kind; Selected->Task = Task; Selected->Job = Job; Selected->Position = Start;
    Selected->StartedAt = Now; Selected->ArrivalAt = Now + Duration; Selected->Route = MoveTemp(Route);
    OutArrivalAt = Selected->ArrivalAt; return true;
}

void FBYMSimulation::FImpl::ReleaseWorker(FYard& Y, const FString& Kind, const FString& Task, double At)
{
    for (FWorker& W : Y.Workers) if (W.Kind == Kind && W.Task == Task)
    {
        W.Position = WorkerPosition(W, At); W.Kind.Reset(); W.Task.Reset(); W.Job.Reset(); W.Route.Reset();
        W.StartedAt = At; W.ArrivalAt = At;
    }
    SyncWorkers(Y, At);
}

bool FBYMSimulation::FImpl::BuildingWorkerReady(const FYard& Y, const FBuilding& B, double At) const
{
    if (!NeedsWorker(B)) return true;
    return Y.Workers.ContainsByPredicate([&](const FWorker& W)
        { return W.Task == B.Id && W.Job == B.JobId && (W.Kind == TEXT("construction") || W.Kind == TEXT("upgrade")) && W.ArrivalAt <= At + .000001; });
}

bool FBYMSimulation::FImpl::AssignMushroomWorker(FYard& Y, const FString& Id, const FVector2D& Position, double& OutArrivalAt)
{
    return AssignWorker(Y, TEXT("mushroom"), Id, TEXT("mushroom:") + Id, Position, OutArrivalAt);
}

bool FBYMSimulation::FImpl::IsMushroomWorkerArrived(const FYard& Y, const FString& Id, double At) const
{
    return Y.Workers.ContainsByPredicate([&](const FWorker& W) { return W.Kind == TEXT("mushroom") && W.Task == Id && W.ArrivalAt <= At + .000001; });
}

void FBYMSimulation::FImpl::ReleaseMushroomWorker(FYard& Y, const FString& Id, double At)
{
    ReleaseWorker(Y, TEXT("mushroom"), Id, At);
}

FObject FBYMSimulation::FImpl::WorkersJSON(const FYard& Y, bool bSave, bool bPrivate) const
{
    FObject O = Obj(); O->SetNumberField(TEXT("version"), 1);
    // Construction routes and idle positions can disclose invisible traps even
    // after their workers finish. Rivals receive no worker actors or task data.
    if (!bSave) O->SetNumberField(TEXT("toolsExpiresAt"),StoreBoostExpiry(Y,TEXT("BST")));
    if (!bSave && !bPrivate) { O->SetArrayField(TEXT("entries"), FArray()); return O; }
    FArray Entries; int32 BusyCount = 0, LegacyBusy = 0;
    for (const FWorker& W : Y.Workers)
    {
        const bool Active = !W.Kind.IsEmpty(); if (Active) { ++BusyCount; if (W.bLegacy) ++LegacyBusy; }
        const FVector2D Position = bSave ? W.Position : WorkerPosition(W, Now);
        FObject Item = Obj(); Item->SetStringField(TEXT("id"), W.Id); Item->SetBoolField(TEXT("legacy"), W.bLegacy);
        Item->SetStringField(TEXT("kind"), W.Kind); Item->SetStringField(TEXT("task"), W.Task);
        Item->SetNumberField(TEXT("x"), Position.X); Item->SetNumberField(TEXT("y"), Position.Y);
        Item->SetNumberField(TEXT("startedAt"), W.StartedAt); Item->SetNumberField(TEXT("arrivalAt"), W.ArrivalAt);
        if (bSave || bPrivate) Item->SetStringField(TEXT("job"), W.Job);
        FArray Route;
        for (const BYMWorkerMovement::FRoutePoint& Point : W.Route)
        {
            FObject P = Obj(); P->SetNumberField(TEXT("x"), Point.Position.X); P->SetNumberField(TEXT("y"), Point.Position.Y);
            P->SetNumberField(TEXT("at"), Point.AtSeconds); P->SetBoolField(TEXT("hop"), Point.bHop); Route.Add(MakeShared<FJsonValueObject>(P));
        }
        Item->SetArrayField(TEXT("route"), Route);
        if (!bSave)
        {
            const FBuilding* B = Active && W.Kind != TEXT("mushroom") ? FindBuilding(Y, W.Task) : nullptr;
            const FLevel* Level = B ? Stats(*B) : nullptr;
            FString State = Active ? (W.ArrivalAt > Now ? TEXT("walking") : TEXT("working")) : TEXT("idle");
            if (B && W.ArrivalAt <= Now && Level && B->HP < Level->HP) State = B->bRepairing ? TEXT("repairing") : TEXT("damaged");
            Item->SetStringField(TEXT("state"), State); Item->SetStringField(TEXT("building"), B ? B->Id : FString());
            const FVector2D Target = W.Route.IsEmpty() ? Position : W.Route.Last().Position;
            const FVector2D Facing = W.Route.IsEmpty() ? FVector2D(0, 1) : BYMWorkerMovement::SampleRoute(W.Route, FMath::Max(0.0, Now - W.StartedAt)).Facing;
            Item->SetNumberField(TEXT("targetX"), Target.X); Item->SetNumberField(TEXT("targetY"), Target.Y);
            Item->SetNumberField(TEXT("facingX"), Facing.X); Item->SetNumberField(TEXT("facingY"), Facing.Y);
            const FYard::FMushroom* Mushroom = W.Kind == TEXT("mushroom") ? Y.Mushrooms.FindByPredicate([&](const FYard::FMushroom& M) { return M.Id == W.Task; }) : nullptr;
            const double Remaining = B ? B->WorkRemaining : (Mushroom ? FMath::Max(0.0, Mushroom->PickFinishAt - Now) : 0);
            Item->SetNumberField(TEXT("remaining"), Remaining); Item->SetNumberField(TEXT("readyAt"), B ? WorkReadyAt(Y, *B) : (Mushroom ? Mushroom->PickFinishAt : 0));
        }
        Entries.Add(MakeShared<FJsonValueObject>(Item));
    }
    O->SetArrayField(TEXT("entries"), Entries);
    if (!bSave)
    {
        O->SetNumberField(TEXT("total"), WorkerCapacity(Y)); O->SetNumberField(TEXT("max"), 5);
        O->SetNumberField(TEXT("busy"), BusyCount); O->SetNumberField(TEXT("available"), AvailableWorkers(Y));
        O->SetNumberField(TEXT("legacyBusy"), LegacyBusy);
    }
    return O;
}

bool FBYMSimulation::FImpl::ReadWorkers(FYard& Y, const FObject& Source, FString& Error)
{
    auto Fail = [&Error](const TCHAR* Reason) { Error = FString(TEXT("World worker state is invalid: ")) + Reason + TEXT(". Original save has been preserved."); return false; };
    if (!Source->HasField(TEXT("workerState")))
    {
        if (Y.Mushrooms.ContainsByPredicate([](const FYard::FMushroom& M) { return M.bPicking; })) return Fail(TEXT("picked mushroom has no saved worker assignments"));
        MigrateWorkers(Y); return true;
    }
    const FObject State = Child(Source, TEXT("workerState")); int32 Version = 0; const FArray* Entries = nullptr;
    if (!State || !Integer(State, TEXT("version"), 1, 1, Version) || !State->TryGetArrayField(TEXT("entries"), Entries) || !Entries || Entries->Num() > 1005)
        return Fail(TEXT("missing or oversized worker assignments"));
    TSet<FString> Ids, Jobs;
    auto ValidPosition = [&](const FVector2D& P) { return FMath::IsFinite(P.X) && FMath::IsFinite(P.Y)
        && P.X >= YardMinX(Y) - 20 && P.Y >= YardMinY(Y) - 20 && P.X <= YardMinX(Y) + YardWidth(Y) + 20 && P.Y <= YardMinY(Y) + YardHeight(Y) + 20; };
    for (const TSharedPtr<FJsonValue>& Entry : *Entries)
    {
        if (!Entry.IsValid() || Entry->Type != EJson::Object) return Fail(TEXT("invalid worker record"));
        const FObject O = Entry->AsObject(); FWorker W;
        if (!O->TryGetStringField(TEXT("id"), W.Id) || !O->TryGetStringField(TEXT("kind"), W.Kind)
            || !O->TryGetStringField(TEXT("task"), W.Task) || !O->TryGetStringField(TEXT("job"), W.Job)) return Fail(TEXT("invalid worker identity field type"));
        W.Position = FVector2D(Number(O, TEXT("x"), 1e9), Number(O, TEXT("y"), 1e9));
        W.StartedAt = Number(O, TEXT("startedAt"), -1); W.ArrivalAt = Number(O, TEXT("arrivalAt"), -1);
        if (W.Id.IsEmpty() || W.Id.Len() > 100 || Ids.Contains(W.Id) || !O->TryGetBoolField(TEXT("legacy"), W.bLegacy)
            || !ValidPosition(W.Position) || W.StartedAt < 0 || W.ArrivalAt < W.StartedAt || W.ArrivalAt - W.StartedAt > 3600 || W.ArrivalAt > Now + 86400)
            return Fail(TEXT("invalid worker identity, position, or travel clock"));
        if (!W.bLegacy)
        {
            bool ValidId = false;
            for (int32 Index = 1; Index <= WorkerCapacity(Y); ++Index) if (W.Id == TEXT("worker_") + FString::FromInt(Index)) ValidId = true;
            if (!ValidId) return Fail(TEXT("worker exceeds purchased capacity"));
        }
        if (W.Kind.IsEmpty())
        {
            if (W.bLegacy || !W.Task.IsEmpty() || !W.Job.IsEmpty()) return Fail(TEXT("idle worker has a paid task"));
        }
        else
        {
            if (W.Job.IsEmpty() || W.Job.Len() > 100 || Jobs.Contains(W.Job)) return Fail(TEXT("duplicate or missing worker job"));
            if (W.Kind == TEXT("mushroom"))
            {
                if (W.bLegacy || W.Job != TEXT("mushroom:") + W.Task || !HasMushroomTask(Y, W.Task)) return Fail(TEXT("orphan mushroom worker"));
            }
            else
            {
                const FBuilding* B = FindBuilding(Y, W.Task);
                if (!B || !NeedsWorker(*B) || B->JobId != W.Job || W.Kind != (B->Level == 0 ? TEXT("construction") : TEXT("upgrade")))
                    return Fail(TEXT("worker does not match paid building work"));
                if (W.bLegacy && W.Id != TEXT("legacy_") + W.Job) return Fail(TEXT("invalid legacy worker identity"));
            }
            Jobs.Add(W.Job);
        }
        const FArray* Route = nullptr;
        if (!O->TryGetArrayField(TEXT("route"), Route) || !Route || Route->Num() > 2048) return Fail(TEXT("invalid worker route"));
        double Previous = -1;
        for (const TSharedPtr<FJsonValue>& Point : *Route)
        {
            if (!Point.IsValid() || Point->Type != EJson::Object) return Fail(TEXT("invalid worker waypoint"));
            const FObject P = Point->AsObject(); BYMWorkerMovement::FRoutePoint R;
            R.Position = FVector2D(Number(P, TEXT("x"), 1e9), Number(P, TEXT("y"), 1e9)); R.AtSeconds = Number(P, TEXT("at"), -1);
            if (!ValidPosition(R.Position) || !P->TryGetBoolField(TEXT("hop"), R.bHop) || R.AtSeconds < 0 || R.AtSeconds > 3600
                || (Previous < 0 ? R.AtSeconds != 0 : R.AtSeconds <= Previous)) return Fail(TEXT("invalid worker waypoint timing"));
            Previous = R.AtSeconds; W.Route.Add(R);
        }
        if ((!W.Route.IsEmpty() && ((W.Route[0].Position - W.Position).Size() > .0001 || FMath::Abs(W.Route.Last().AtSeconds - (W.ArrivalAt - W.StartedAt)) > .001))
            || (W.Route.IsEmpty() && W.ArrivalAt != W.StartedAt) || (W.Kind.IsEmpty() && !W.Route.IsEmpty())) return Fail(TEXT("inconsistent worker route or idle state"));
        if (!W.Kind.IsEmpty())
        {
            FVector2D Expected;
            if (W.Kind == TEXT("mushroom"))
            {
                const FYard::FMushroom* M = Y.Mushrooms.FindByPredicate([&](const FYard::FMushroom& Candidate) { return Candidate.Id == W.Task; });
                if (!M || FMath::Abs(M->PickFinishAt - (W.ArrivalAt + BYMStoreRules::PickSeconds)) > .001) return Fail(TEXT("mushroom work clock does not match worker arrival"));
                Expected = FVector2D(M->X + .75, M->Y + .75);
            }
            else Expected = BuildingWorkerPoint(*FindBuilding(Y, W.Task));
            const FVector2D Destination = W.Route.IsEmpty() ? W.Position : W.Route.Last().Position;
            if ((Destination - Expected).Size() > .0001) return Fail(TEXT("worker route does not reach its assigned task"));
        }
        Ids.Add(W.Id); Y.Workers.Add(MoveTemp(W));
    }
    for (int32 Index = 1; Index <= WorkerCapacity(Y); ++Index) if (!Ids.Contains(TEXT("worker_") + FString::FromInt(Index))) return Fail(TEXT("missing purchased worker"));
    for (const FBuilding& B : Y.Buildings) if (NeedsWorker(B) && !Jobs.Contains(B.JobId)) return Fail(TEXT("paid building work has no assigned worker"));
    for (const FYard::FMushroom& M : Y.Mushrooms) if (M.bPicking && !Jobs.Contains(TEXT("mushroom:") + M.Id)) return Fail(TEXT("picked mushroom has no assigned worker"));
    return true;
}

bool FBYMSimulation::FImpl::LoadCatalog(FString& Error)
{
    const TSharedPtr<IPlugin> Plugin = IPluginManager::Get().FindPlugin(TEXT("BackyardMMO"));
    FString Text; FObject Root;
    if (!Plugin.IsValid() || !FFileHelper::LoadFileToString(Text, *FPaths::Combine(Plugin->GetContentDir(), TEXT("Data/catalog.json"))) || !Decode(Text, Root))
    { Error = TEXT("The original game catalog is missing or invalid. Run Backyard Monsters NXT > Set Up Everything in the editor and rebuild the package."); return false; }
    for (const bool bInfernoDomain : {false, true})
    {
    for (const TSharedPtr<FJsonValue>& V : Array(Root, bInfernoDomain ? TEXT("infernoBuildings") : TEXT("buildings")))
    {
        const FObject O = V.IsValid() && V->Type == EJson::Object ? V->AsObject() : FObject();
        int32 Id = 0;
        if (!Integer(O, TEXT("id"), 1, 100000, Id)) continue;
        FBuildingDef D; D.bInfernoCost = bInfernoDomain; D.Id = Id; D.Name = Str(O, TEXT("name")); D.Type = Str(O, TEXT("type")); D.Texture = Str(O, TEXT("texture"));
        D.SourceSize = FMath::Clamp(Number(O, TEXT("sourceNominalSize"), Number(O, TEXT("size"), 20)), 1., 400.);
        D.Cells = FMath::Clamp(FMath::CeilToInt(Number(O, TEXT("size"), 20) / SourcePixelsPerCell), 1, 20);
        D.bBuildable = Flag(O, TEXT("buildable"), true);
        // Original BTOWER._targetFlyerMode / Targeting.getOldStyleTargets:
        // 0 = ground, 1 = ground and air, 2 = air.
        const int32 SourceTargetMode = Id == 115 ? 2 : ((Id == 20 || Id == 23 || Id == 118 || Id == 129 || Id == 130) ? 0 : 1);
        D.TargetFlyerMode = FMath::Clamp(static_cast<int32>(Number(O, TEXT("targetFlyerMode"), SourceTargetMode)), 0, 2);
        // BFOUNDATION.GridCost/GRID.Block: only the rectangle origin is in
        // projected screen coordinates. Width and height are ground pixels.
        // Artwork/UI size is deliberately NOT the combat collision footprint.
        for (const TSharedPtr<FJsonValue>& RV : Array(O, TEXT("collisionFootprints")))
        {
            if (!RV.IsValid() || RV->Type != EJson::Array) continue;
            const FArray& A = RV->AsArray(); if (A.Num() != 4) continue;
            bool bValid = true;
            for (const TSharedPtr<FJsonValue>& CoordinateValue : A)
            {
                if (!CoordinateValue.IsValid() || CoordinateValue->Type != EJson::Number
                    || !FMath::IsFinite(CoordinateValue->AsNumber())) bValid = false;
            }
            if (!bValid || A[2]->AsNumber() <= 0 || A[3]->AsNumber() <= 0) continue;
            FCombatRect R;
            R.Min = FVector2D(A[1]->AsNumber() + A[0]->AsNumber() * 0.5, A[1]->AsNumber() - A[0]->AsNumber() * 0.5) / SourcePixelsPerCell;
            R.Max = R.Min + FVector2D(A[2]->AsNumber(), A[3]->AsNumber()) / SourcePixelsPerCell;
            D.CombatRects.Add(R);
        }
        if (D.CombatRects.IsEmpty())
        { FCombatRect R; R.Max = FVector2D(D.Cells, D.Cells); D.CombatRects.Add(R); }
        for (const TSharedPtr<FJsonValue>& Q : Array(O, TEXT("quantityByTownHall")))
            if (Q.IsValid() && Q->Type == EJson::Number) D.Quantities.Add(FMath::Clamp(static_cast<int32>(Q->AsNumber()), 0, 1000));
        for (const TSharedPtr<FJsonValue>& LV : Array(O, TEXT("levels")))
        {
            const FObject LO = LV.IsValid() && LV->Type == EJson::Object ? LV->AsObject() : FObject(); if (!LO.IsValid()) continue;
            FLevel L; L.bInfernoCost = bInfernoDomain;
            for (int32 I = 0; I < 4; ++I) L.Cost[I] = static_cast<int64>(FMath::Clamp(Number(LO, Resources[I]), 0.0, ResourceLimit));
            L.Seconds = FMath::Clamp(Number(LO, TEXT("time"), 1), 1.0, 31536000.0);
            // XP uses authored time, including zero, independently of runtime
            // timer minimums and the host's construction speed setting.
            L.SourceSeconds = static_cast<int64>(FMath::Clamp(Number(LO, TEXT("time"), 1), 0.0, static_cast<double>(BYMExperience::MaximumPoints)));
            L.HP = FMath::Clamp(Number(LO, TEXT("hp"), 1), 1.0, ResourceLimit);
            L.Production = FMath::Clamp(Number(LO, TEXT("production")), 0.0, ResourceLimit);
            L.ProductionCycle = FMath::Clamp(Number(LO, TEXT("productionCycleSeconds"), 10), 0.1, 86400.0);
            L.Capacity = FMath::Clamp(Number(LO, TEXT("capacity")), 0.0, ResourceLimit);
            L.Damage = FMath::Clamp(Number(LO, TEXT("damage")), 0.0, ResourceLimit);
            L.ProjectileSpeed = FMath::Clamp(Number(LO, TEXT("projectileSpeed"), 10), .01, 10000.);
            L.Range = FMath::Clamp(Number(LO, TEXT("range")) / SourcePixelsPerCell, 0.0, 100.0);
            L.Splash = FMath::Clamp(Number(LO, TEXT("splash")) / SourcePixelsPerCell, 0.0, 20.0);
            L.AttackInterval = FMath::Clamp(Number(LO, TEXT("attackIntervalSeconds"), Number(LO, TEXT("attackRateFrames"), 36) * 2.0 / SourceSimulationHz), 0.1, 60.0);
            L.BurstShots = Id == 25 ? FMath::Clamp(static_cast<int32>(Number(LO, TEXT("burstShots"), Number(LO, TEXT("attackRateFrames"), 10))), 1, 1000) : 0;
            L.RepairSeconds = FMath::Clamp(Number(LO, TEXT("repairTime"), 30), 1.0, 31536000.0);
            L.Texture = Str(LO, TEXT("texture"), D.Texture);
            for (const TSharedPtr<FJsonValue>& RV : Array(LO, TEXT("requirements")))
            {
                if (!RV.IsValid() || RV->Type != EJson::Array) continue;
                const FArray& RA = RV->AsArray();
                if (RA.Num() == 3 && RA[0]->Type == EJson::Number && RA[1]->Type == EJson::Number && RA[2]->Type == EJson::Number)
                { FRequirement R; R.Type = static_cast<int32>(RA[0]->AsNumber()); R.Count = static_cast<int32>(RA[1]->AsNumber()); R.Level = static_cast<int32>(RA[2]->AsNumber()); if (R.Type > 0 && R.Count > 0 && R.Level > 0) L.Requirements.Add(R); }
            }
            D.Levels.Add(MoveTemp(L));
        }
        if (D.Levels.Num() > 0 && !D.Name.IsEmpty()) (bInfernoDomain ? InfernoBuildings : Buildings).Add(Id, MoveTemp(D));
    }
    }
    for (const TSharedPtr<FJsonValue>& V : Array(Root, TEXT("monsters")))
    {
        const FObject O = V.IsValid() && V->Type == EJson::Object ? V->AsObject() : FObject(); if (!O.IsValid()) continue;
        FMonsterDef D; D.Id = Str(O, TEXT("id")); D.Name = Str(O, TEXT("name")); D.Texture = Str(O, TEXT("texture"));
        const FObject Sprite = Child(O, TEXT("sprite"));
        D.SourceSpriteWidth = Number(Sprite, TEXT("originalFrameWidth"), Number(Sprite, TEXT("frameWidth"), 24.));
        D.SourceSpriteMiddle = FVector2D(Number(Sprite, TEXT("pivotX")), Number(Sprite, TEXT("pivotY")));
        D.HP = FMath::Clamp(Number(O, TEXT("hp"), 1), 1.0, 100000000.0); D.Damage = FMath::Clamp(Number(O, TEXT("damage"), 1), -10000000.0, 10000000.0);
        const double SimulationHz = FMath::Clamp(Number(O, TEXT("sourceSimulationHz"), SourceSimulationHz), 1.0, 240.0);
        D.Speed = FMath::Clamp(Number(O, TEXT("sourceMovePixelsPerSecond"), Number(O, TEXT("speed"), 1) * SimulationHz * 0.25) / SourcePixelsPerCell, 0.1, 30.0);
        D.Range = FMath::Clamp(Number(O, TEXT("range"), 16) / SourcePixelsPerCell, 0.6, 40.0);
        const double DelayFrames = Number(O, TEXT("attackDelayTicks"), Number(O, TEXT("attackDelayFrames"))); D.AttackInterval = FMath::Clamp(Number(O, TEXT("attackIntervalSeconds"), (DelayFrames > 0 ? DelayFrames : 60.0) / SimulationHz), 0.1, 60.0);
        D.Housing = FMath::Clamp(static_cast<int32>(Number(O, TEXT("housing"), 1)), 1, 10000);
        D.Goo = static_cast<int64>(FMath::Clamp(Number(O, TEXT("goo")), 0.0, ResourceLimit));
        D.Seconds = FMath::Clamp(Number(O, TEXT("time"), 1), 1.0, 86400.0);
        D.RequiredLevel = FMath::Clamp(static_cast<int32>(Number(O, TEXT("requiredLevel"), 1)), 1, 20);
        D.TargetGroup = static_cast<int32>(Number(O, TEXT("targetGroup"), 1)); D.bFlying = Flag(O, TEXT("flying"));
        D.bAntiHeal = Flag(O, TEXT("antiHeal"), D.Id == TEXT("C15") || D.Id == TEXT("C16"));
        D.SourceSpeed = Number(O, TEXT("speed"), 1); D.SourceRange = Number(O, TEXT("range"));
        D.bSourceBlocked = Flag(O, TEXT("sourceBlocked")); D.bSourceFake = Flag(O, TEXT("sourceFake"));
        const FObject Unlock = Child(O, TEXT("unlock"));
        D.UnlockPutty = static_cast<int64>(FMath::Clamp(Number(Unlock, TEXT("putty"), Number(O, TEXT("unlockResource"))), 0.0, ResourceLimit));
        D.UnlockSeconds = FMath::Clamp(Number(Unlock, TEXT("time"), Number(O, TEXT("unlockTime"), 1)), 1.0, 31536000.0);
        D.bInitiallyUnlocked = Flag(Unlock, TEXT("initiallyUnlocked"), D.Id == TEXT("C1"));
        for (const TSharedPtr<FJsonValue>& LV : Array(O, TEXT("levels")))
        {
            if (!LV.IsValid() || LV->Type != EJson::Object) { Error = TEXT("Invalid original monster level data."); return false; }
            const FObject LO = LV->AsObject(); FMonsterStats L;
            int32 Level = 0;
            if (!Integer(LO, TEXT("level"), 1, 20, Level) || Level != D.Levels.Num() + 1) { Error = TEXT("Original monster levels must be contiguous."); return false; }
            L.HP = FMath::Clamp(Number(LO, TEXT("hp"), D.HP), 1.0, 100000000.0);
            L.Damage = FMath::Clamp(Number(LO, TEXT("damage"), D.Damage), -10000000.0, 10000000.0);
            L.SourceSpeed = FMath::Clamp(Number(LO, TEXT("speed"), D.SourceSpeed), 0.0, 1000.0);
            L.SourceRange = FMath::Clamp(Number(LO, TEXT("range"), D.SourceRange), 0.0, 10000.0);
            L.Speed = FMath::Clamp(Number(LO, TEXT("sourceMovePixelsPerSecond"), L.SourceSpeed * SimulationHz * 0.25) / SourcePixelsPerCell, 0.1, 30.0);
            L.Range = FMath::Clamp(L.SourceRange / SourcePixelsPerCell, 0.6, 40.0);
            L.Housing = FMath::Clamp(static_cast<int32>(Number(LO, TEXT("housing"), D.Housing)), 1, 10000);
            L.Goo = static_cast<int64>(FMath::Clamp(Number(LO, TEXT("goo"), static_cast<double>(D.Goo)), 0.0, ResourceLimit));
            L.Seconds = FMath::Clamp(Number(LO, TEXT("time"), D.Seconds), 1.0, 86400.0);
            L.TargetGroup = static_cast<int32>(Number(LO, TEXT("targetGroup"), D.TargetGroup));
            const double Frames = Number(LO, TEXT("attackDelayTicks"), Number(LO, TEXT("attackDelayFrames"), DelayFrames));
            L.AttackInterval = FMath::Clamp(Number(LO, TEXT("attackIntervalSeconds"), (Frames > 0 ? Frames : 60.0) / SimulationHz), 0.1, 60.0);
            D.Levels.Add(L);
        }
        for (const TSharedPtr<FJsonValue>& RV : Array(O, TEXT("research")))
        {
            if (!RV.IsValid() || RV->Type != EJson::Object) { Error = TEXT("Invalid original monster research data."); return false; }
            const FObject RO = RV->AsObject(); FMonsterResearchDef R;
            if (!Integer(RO, TEXT("fromLevel"), 1, 20, R.FromLevel) || !Integer(RO, TEXT("toLevel"), 2, 20, R.ToLevel)
                || !Integer(RO, TEXT("requiredAcademyLevel"), 1, 20, R.AcademyLevel)
                || R.FromLevel != D.Research.Num() + 1 || R.ToLevel != R.FromLevel + 1)
            { Error = TEXT("Original monster research transitions are inconsistent."); return false; }
            R.Putty = static_cast<int64>(FMath::Clamp(Number(RO, TEXT("putty")), 0.0, ResourceLimit));
            R.Seconds = FMath::Clamp(Number(RO, TEXT("time"), 1), 1.0, 31536000.0); D.Research.Add(R);
        }
        if (D.Levels.IsEmpty() || D.Research.Num() != D.Levels.Num() - 1)
        { Error = TEXT("The monster progression catalog is incomplete. Use the complete updated source and content together."); return false; }
        if (!D.Id.IsEmpty()) { const FString MonsterId = D.Id; Monsters.Add(MonsterId, MoveTemp(D)); } // Availability is checked against the owning yard domain.
    }
    for (const int32 Required : {14, 1, 2, 3, 4, 6, 13, 15, 8, 5, 20, 26})
        if (!Buildings.Contains(Required)) { Error = FString::Printf(TEXT("Required original building %d is absent from the catalog."), Required); return false; }
    if (!Monsters.Contains(TEXT("C1"))) { Error = TEXT("Original Pokey (C1) definition is absent from the catalog."); return false; }
    return true;
}

FYard FBYMSimulation::FImpl::NewYard(const FString& Id, const FString& Name, bool bBot)
{
    FYard Y; Y.Id = Id; Y.Name = Name; Y.bBot = bBot; Y.LastEconomy = Now;
    for (const TPair<FString, FMonsterDef>& P : Monsters) if (P.Value.bInitiallyUnlocked && MonsterInYard(Y, P.Key)) Y.MonsterLevels.Add(P.Key, 1);
    Y.NextDecision = Now + (bBot ? static_cast<double>(GetTypeHash(Id) % 60) : 0);
    for (int32 I = 0; I < 4; ++I) Y.Resource[I] = FMath::Clamp<int64>(GetDefault<UBYMSettings>()->StartingResources, 0, static_cast<int64>(ResourceLimit));
    // An equal, immediately usable starting yard for humans and rivals; no bot resource grants afterwards.
    const TArray<int32> Starter = bBot ? TArray<int32>{14,15,5,6,13,8,1,2,3,4,20} : TArray<int32>{14,1,2,3,4,6,13,15,8,5,20};
    for (const int32 Type : Starter)
    {
        const FBuildingDef& D = Buildings.FindChecked(Type); int32 X = 0, PosY = 0;
        if (!FreeSpot(Y, D.Cells, X, PosY, Type)) continue;
        FBuilding B; B.Id = NewId(); B.Type = Type; B.X = X; B.Y = PosY; B.HP = D.Levels[0].HP;
        Y.Buildings.Add(MoveTemp(B));
    }
    Y.LayoutRevision = bBot ? 1 : 0;
    InitializeEconomy(Y, false); SyncWorkers(Y, Now);
    RefreshBaseValue(Y); RefreshMissions(Y);
    return Y;
}

FString FBYMSimulation::FImpl::HatcheryPauseReason(const FBuilding& B) const
{
    const FLevel* L = Stats(B);
    if (!L || B.Level == 0) return TEXT("construction");
    if (HasWork(B)) return TEXT("upgrading");
    if (B.HP < L->HP * 0.5 || B.HP <= 10) return B.bRepairing ? TEXT("repairing") : TEXT("damaged");
    return FString();
}

int32 FBYMSimulation::FImpl::QueuedMonsters(const FYard& Y) const
{
    int32 Count = 0; for (const FTraining& T : Y.Queue) Count += T.Count; return Count;
}

int32 FBYMSimulation::FImpl::HatcherySpace(const FYard& Y, const FBuilding& B, const FString& Type) const
{
    if (B.Type == 16) return ControlCenterSpace(Y, Type);
    const FLevel* L = Stats(B);
    // Original BUILDINGINFO opens Hatchery queue editing only when fully
    // repaired and finished. Already paid hatching uses the separate half-HP gate.
    if (B.Type != 13 || !L || B.Level == 0 || HasWork(B) || B.bRepairing || B.HP < L->HP) return 0;
    int32 Groups = 0, MatchingSpace = 0; bool bActive = false;
    for (const FTraining& T : Y.Queue) if (T.Building == B.Id)
    {
        if (T.bActive) bActive = true;
        else { ++Groups; if (T.Type == Type && !T.bLegacy && T.PriceScale == TrainingScale(Y)) MatchingSpace += FMath::Max(0, 20 - T.Count); }
    }
    const int32 Capacity = 1 + B.Level;
    // Grandfathered old paid queues may exceed the original number of groups.
    // They drain normally, but cannot be expanded until back within capacity.
    if (Groups > Capacity) return 0;
    return MatchingSpace + FMath::Max(0, Capacity - Groups) * 20 + (!bActive && Groups == 0 ? 1 : 0);
}

const FBuilding* FBYMSimulation::FImpl::SelectHatchery(const FYard& Y, const FMonsterDef& D, const FString& Requested) const
{
    if (const FBuilding* Center = ControlCenter(Y))
    {
        const FBuilding* RequestedBuilding = Requested.IsEmpty() ? Center : FindBuilding(Y, Requested);
        return RequestedBuilding && (RequestedBuilding->Type == 13 || RequestedBuilding->Id == Center->Id) ? Center : nullptr;
    }
    if (!Requested.IsEmpty())
    {
        const FBuilding* B = FindBuilding(Y, Requested); return B && B->Type == 13 ? B : nullptr;
    }
    const FBuilding* Best = nullptr; int32 BestCount = MAX_int32;
    for (const FBuilding& B : Y.Buildings) if (B.Type == 13 && HatcherySpace(Y, B, D.Id) > 0)
    {
        int32 Count = 0; for (const FTraining& T : Y.Queue) if (T.Building == B.Id) Count += T.Count;
        if (!Best || Count < BestCount) { Best = &B; BestCount = Count; }
    }
    return Best;
}

void FBYMSimulation::FImpl::AdvanceHatcheries(FYard& Y, double Elapsed)
{
    double Left = FMath::Max(0.0, Elapsed);
    int32 HatchedCount = 0;
    // Each iteration either consumes elapsed time or completes/promotes a paid
    // creature. No per-second offline loop, and no shared yard-wide incubator.
    const int32 Budget = QueuedMonsters(Y) * 2 + Y.Buildings.Num() + 2;
    for (int32 Iteration = 0; Iteration < Budget; ++Iteration)
    {
        bool bTransition = false;
        for (const FBuilding& B : Y.Buildings) if (B.Type == 13 && HatcheryPauseReason(B).IsEmpty())
        {
            int32 ActiveIndex = Y.Queue.IndexOfByPredicate([&B](const FTraining& T) { return T.Building == B.Id && T.bActive; });
            if (ActiveIndex != INDEX_NONE && Y.Queue[ActiveIndex].Remaining <= 0.000001)
            {
                const FTraining& Active = Y.Queue[ActiveIndex]; const FMonsterDef* D = Monsters.Find(Active.Type);
                if (D && UsedHousing(Y) + MonsterStats(Y, *D).Housing <= Housing(Y))
                {
                    Y.Army.FindOrAdd(Active.Type) += 1; ++HatchedCount; Y.Queue.RemoveAt(ActiveIndex);
                    ActiveIndex = INDEX_NONE; bTransition = true;
                }
            }
            if (ActiveIndex == INDEX_NONE)
            {
                int32 WaitingIndex = Y.Queue.IndexOfByPredicate([&B](const FTraining& T) { return T.Building == B.Id && !T.bActive; });
                const FBuilding* Center = ControlCenter(Y);
                if (WaitingIndex == INDEX_NONE && Center && Center->HP > 10 && !HasWork(*Center))
                    WaitingIndex = Y.Queue.IndexOfByPredicate([&](const FTraining& T) { return T.Building == Center->Id && !T.bActive; });
                if (WaitingIndex != INDEX_NONE)
                {
                    FTraining Active = Y.Queue[WaitingIndex]; const FMonsterDef* D = Monsters.Find(Active.Type);
                    if (!D) continue;
                    Active.Id = NewId(); Active.Building = B.Id; Active.Count = 1; Active.bActive = true;
                    Active.Remaining = Active.bLegacy ? Active.Remaining : FMath::Clamp(MonsterStats(Y, *D).Seconds * TrainingMultiplier() * Active.PriceScale, 1.0, 86400.0);
                    if (--Y.Queue[WaitingIndex].Count <= 0) Y.Queue.RemoveAt(WaitingIndex);
                    Y.Queue.Add(MoveTemp(Active)); bTransition = true;
                }
            }
        }
        if (bTransition) continue;
        if (Left <= 0.000001) break;
        double Step = Left; bool bAdvancing = false;
        for (const FTraining& T : Y.Queue) if (T.bActive && T.Remaining > 0.000001)
        {
            const FBuilding* B = FindBuilding(Y, T.Building);
            if (B && HatcheryPauseReason(*B).IsEmpty()) { Step = FMath::Min(Step, T.Remaining); bAdvancing = true; }
        }
        if (!bAdvancing) break; // All active outputs are held for housing or paused.
        for (FTraining& T : Y.Queue) if (T.bActive)
        {
            const FBuilding* B = FindBuilding(Y, T.Building);
            if (B && HatcheryPauseReason(*B).IsEmpty()) T.Remaining = FMath::Max(0.0, T.Remaining - Step);
        }
        Left = FMath::Max(0.0, Left - Step);
    }
    if (HatchedCount > 0) ReportActivity(Y, FString::Printf(TEXT("Hatched %d monster(s) into the ready army."), HatchedCount), TEXT("hatching batches"));
}

void FBYMSimulation::FImpl::DestroyHatcheryQueue(FYard& Y, const FString& BuildingId)
{
    int64 Value = 0;
    for (int32 Index = Y.Queue.Num() - 1; Index >= 0; --Index) if (Y.Queue[Index].Building == BuildingId)
    {
        const FMonsterDef* D = Monsters.Find(Y.Queue[Index].Type);
        if (D) Value += MonsterStats(Y, *D).Goo * Y.Queue[Index].PriceScale * Y.Queue[Index].Count;
        Y.Queue.RemoveAt(Index);
    }
    // BUILDING13.Destroyed: ceil(75% of the current researched Goo value).
    // BASE.Fund caps the returned amount at available storage, never lowers an
    // already over-cap wallet. Removing the entries makes the refund idempotent.
    const int64 Refund = (Value * 3 + 3) / 4;
    Y.Resource[3] += FMath::Min<int64>(Refund, FMath::Max<int64>(0, Storage(Y) - Y.Resource[3]));
}

void FBYMSimulation::FImpl::CompleteBuildingWork(FYard& Y, FBuilding& B, double At)
{
    if (!HasWork(B)) return;
    // One authoritative completion point, including migrated jobs.
    const FBuildingDef* BuildingDef = this->Definition(B);
    const int32 PriorLevel = B.Level;
    if (BuildingDef && BuildingDef->Levels.IsValidIndex(FMath::Max(1, PriorLevel) - 1))
    {
        const FLevel& RewardLevel = BuildingDef->Levels[FMath::Max(1, PriorLevel) - 1];
        const int64 Award = PriorLevel == 0
            ? BYMExperience::ConstructionReward(RewardLevel.SourceSeconds, SourceResourceCost(RewardLevel), B.Type == 14)
            : BYMExperience::UpgradeReward(RewardLevel.SourceSeconds, SourceResourceCost(RewardLevel));
        Y.EarnedExperience = BYMExperience::Add(Y.EarnedExperience, Award);
    }
    ReleaseWorker(Y, PriorLevel == 0 ? TEXT("construction") : TEXT("upgrade"), B.Id, At);
    B.Level = B.TargetLevel; B.WorkRemaining = 0.; B.JobId.Reset(); B.SpeedupRevision = 0; B.bRepairing = false;
    const FLevel* Completed = Stats(B); if (Completed) B.HP = Completed->HP;
    if (B.Type == 16 && PriorLevel == 0) ActivateControlCenter(Y);
    const FString BuildingName = BuildingDef ? BuildingDef->Name : TEXT("Building");
    ReportActivity(Y, FString::Printf(TEXT("%s completed: %s level %d."), PriorLevel == 0 ? TEXT("Construction") : TEXT("Upgrade"), *BuildingName, B.Level), TEXT("building completions"));
    Y.bMissionsDirty = true; RefreshMissions(Y); // Also covers direct zero-time and Shiny completion paths.
}

void FBYMSimulation::FImpl::Advance(FYard& Y, double Until)
{
    const double End = Until >= 0. ? FMath::Min(Now, Until) : Now;
    if (IsCarnageYard(Y.Id)) { Y.LastEconomy = End; return; }
    RefreshCarnage(Y);
    if (!FMath::IsFinite(End) || End < Y.LastEconomy) return;
    if (IsMapSite(Y.Id)) { AdvanceMapSite(Y, End); return; }
    if (!Y.bInferno) AdvanceMapResources(Y, End);
    double Cursor = FMath::Max(0.0, FMath::Max(Y.LastEconomy, End - 31536000.));
    const bool bRaided = UnderAttack(Y.Id);
    for (;;)
    {
        const int32 PriorMushrooms = Y.MushroomsPicked, PriorGolden = Y.GoldenMushroomsPicked;
        AdvanceChaos(Y, 0.);
        SyncWorkers(Y, Cursor); if (!Y.bInferno) { AdvanceEconomy(Y, Cursor); AdvanceJuicer(Y, Cursor); }
        if (Y.MushroomsPicked != PriorMushrooms || Y.GoldenMushroomsPicked != PriorGolden) Y.bMissionsDirty = true;
        for (FBuilding& B : Y.Buildings)
        {
            const FLevel* L = Stats(B); if (!L) continue;
            if (B.bRepairing)
            {
                const BYMEconomy::FRepairState State = RepairState(B, *L);
                const double ToHalf = BYMEconomy::SecondsToHealth(State, .5);
                if (B.Type == 13 && ToHalf > 0. && Cursor + ToHalf <= Cursor) B.HP = L->HP * .5;
                const double ToFull = BYMEconomy::RepairDuration(RepairState(B, *L));
                if (B.HP >= L->HP || Cursor + ToFull <= Cursor)
                { B.HP = L->HP; B.bRepairing = false; }
            }
            if (HasWork(B) && BuildingWorkerReady(Y, B, Cursor) && BYMBuildingLifecycle::CanWork(B.HP, L->HP, B.bRepairing)
                && (B.WorkRemaining <= 0. || Cursor + B.WorkRemaining <= Cursor))
            {
                CompleteBuildingWork(Y, B, Cursor);
            }
        }
        CompleteMonsterJobs(Y,Cursor);
        AdvanceLab(Y, Cursor);
        AdvanceHatcheries(Y, 0);
        if (Cursor >= End) break;
        double Boundary = EconomyNextBoundary(Y, Cursor, End);
        const double ChaosRemaining = ChaosNextCompletion(Y);
        if (ChaosRemaining > 0.) Boundary = FMath::Min(Boundary, Cursor + ChaosRemaining);
        for (const FYard::FJuicerJourney& Journey : Y.JuicerJourneys)
            if (Journey.ArrivalAt > Cursor) Boundary = FMath::Min(Boundary, Journey.ArrivalAt);
        for (const FWorker& W : Y.Workers) if (!W.Kind.IsEmpty() && W.ArrivalAt > Cursor)
            Boundary = FMath::Min(Boundary, W.ArrivalAt);
        for (const FBuilding& B : Y.Buildings)
        {
            const FLevel* L = Stats(B); if (!L) continue;
            if (B.bRepairing)
            {
                Boundary = FMath::Min(Boundary, Cursor + BYMEconomy::RepairDuration(RepairState(B, *L)));
                if (B.Type == 16 && B.HP <= 10.)
                {
                    const double ToWorking = BYMEconomy::SecondsToHealth(RepairState(B, *L), 11. / L->HP);
                    if (ToWorking > 0.) Boundary = FMath::Min(Boundary, Cursor + ToWorking);
                }
                if (B.Type == 13 && B.HP < L->HP * .5)
                {
                    const double ToWorking = BYMEconomy::SecondsToHealth(RepairState(B, *L), .5);
                    if (ToWorking > 0.) Boundary = FMath::Min(Boundary, Cursor + ToWorking);
                }
            }
            else if (HasWork(B) && BuildingWorkerReady(Y, B, Cursor) && BYMBuildingLifecycle::CanWork(B.HP, L->HP, false))
                Boundary = FMath::Min(Boundary, Cursor + B.WorkRemaining);
        }
        if (!Y.MonsterUnlock.Type.IsEmpty() && Y.MonsterUnlock.ReadyAt > Cursor) Boundary = FMath::Min(Boundary, Y.MonsterUnlock.ReadyAt);
        for (const FMonsterJob& Job : Y.MonsterResearch) if (Job.ReadyAt > Cursor) Boundary = FMath::Min(Boundary, Job.ReadyAt);
        if (!Y.LabResearch.Type.IsEmpty() && Y.LabResearch.ReadyAt > Cursor) Boundary = FMath::Min(Boundary, Y.LabResearch.ReadyAt);
        const double Elapsed = FMath::Max(0.0, Boundary - Cursor);
        // Every subsystem uses eligibility at the beginning of this phase.
        // Completing repair at its end cannot retroactively advance paid work.
        AdvanceChaos(Y, Elapsed);
        AdvanceHatcheries(Y, Elapsed * HatcheryRateAt(Y, Cursor));
        for (FBuilding& B : Y.Buildings)
        {
            const FLevel* L = Stats(B); if (!L) continue;
            BYMEconomy::FRepairState State = RepairState(B, *L);
            if (HasWork(B) && BuildingWorkerReady(Y, B, Cursor)) B.WorkRemaining = BYMBuildingLifecycle::AdvanceWork(B.WorkRemaining,
                Elapsed, B.HP, L->HP, B.bRepairing);
            if (B.Type >= 1 && B.Type <= 4)
            {
                BYMEconomy::FCollectorState Collector = CollectorState(B);
                BYMEconomy::FCollectorRules Rules = CollectorRules(*L);
                // POD doubles completed batches, not the production clock. The
                // expiry is a phase boundary; a completion at that boundary uses
                // the normal Flash online tick ordering, then the next phase is unboosted.
                Rules.Amount *= ProductionMultiplierAt(Y, Cursor);
                BYMEconomy::Advance(Collector, State, Rules, bRaided || HasWork(B), Elapsed);
                B.Stored = Collector.Stored; B.ProductionRemaining = Collector.Remaining;
            }
            else BYMEconomy::AdvanceRepair(State, Elapsed);
            B.HP = State.Health; B.bRepairing = State.bRepairing;
        }
        Cursor = Boundary;
    }
    AdvanceChampions(Y, End);
    Y.LastEconomy = FMath::Max(Y.LastEconomy, End);
    RefreshBaseValue(Y); RefreshMissions(Y);
    if (Y.bInferno) for (auto& Entry : Battles) if (Entry.Value.Defender == Y.Id)
        InitializeInfernoHousing(Entry.Value, Y);
}

FArray FBYMSimulation::FImpl::HatcheriesJSON(const FYard& Y, bool bSave) const
{
    FArray Result;
    for (const FBuilding& B : Y.Buildings) if (B.Type == 13)
    {
        FObject H = Obj(); H->SetStringField(TEXT("building"), B.Id);
        FObject Active = Obj(); FArray Waiting; int32 Count = 0;
        const FString Pause = HatcheryPauseReason(B);
        FString State = Pause.IsEmpty() ? TEXT("idle") : Pause;
        for (const FTraining& T : Y.Queue) if (T.Building == B.Id)
        {
            const FMonsterDef* D = Monsters.Find(T.Type); if (!D) continue;
            FObject Entry = Obj(); Entry->SetStringField(TEXT("id"), T.Id); Entry->SetStringField(TEXT("type"), T.Type);
            Entry->SetNumberField(TEXT("count"), T.Count); Entry->SetNumberField(TEXT("remaining"), T.Remaining);
            if (bSave) { Entry->SetBoolField(TEXT("legacy"), T.bLegacy); Entry->SetNumberField(TEXT("priceScale"), T.PriceScale); }
            else
            {
                const FMonsterStats& S = MonsterStats(Y, *D);
                Entry->SetNumberField(TEXT("refundGoo"), static_cast<double>(S.Goo * T.PriceScale));
                Entry->SetNumberField(TEXT("totalGooValue"), static_cast<double>(S.Goo * T.PriceScale * T.Count));
                const double WallRemaining = HatcheryWallSeconds(Y, T.Remaining, Now);
                Entry->SetNumberField(TEXT("wallRemaining"), WallRemaining);
                Entry->SetNumberField(TEXT("readyAt"), T.bActive && Pause.IsEmpty() && T.Remaining > 0 ? Now + WallRemaining : 0);
                Entry->SetNumberField(TEXT("duration"), T.bLegacy ? FMath::Max(T.Remaining, 1.0) : FMath::Clamp(S.Seconds * TrainingMultiplier() * T.PriceScale, 1.0, 86400.0));
            }
            if (T.bActive)
            {
                Active = Entry;
                if (Pause.IsEmpty()) State = T.Remaining <= 0.000001 ? TEXT("housing_full") : TEXT("hatching");
            }
            else Waiting.Add(MakeShared<FJsonValueObject>(Entry));
            Count += T.Count;
        }
        H->SetObjectField(TEXT("active"), Active); H->SetArrayField(TEXT("queue"), Waiting);
        if (!bSave)
        {
            H->SetNumberField(TEXT("level"), B.Level); H->SetNumberField(TEXT("queueCapacity"), 1 + B.Level);
            H->SetNumberField(TEXT("groupCapacity"), 20); H->SetNumberField(TEXT("queuedCount"), Count);
            H->SetStringField(TEXT("state"), State);
            FString Reason;
            if (State == TEXT("construction")) Reason = TEXT("Complete this Hatchery before hatching monsters.");
            else if (State == TEXT("upgrading")) Reason = TEXT("Hatching is paused until this Hatchery finishes upgrading.");
            else if (State == TEXT("repairing")) Reason = TEXT("Hatching resumes when repairs restore at least half health.");
            else if (State == TEXT("damaged")) Reason = TEXT("Repair this Hatchery to at least half health to resume hatching.");
            else if (State == TEXT("housing_full")) Reason = TEXT("This monster has hatched and is waiting for free housing.");
            H->SetStringField(TEXT("pauseReason"), Reason);
            FObject Options = Obj();
            for (const TPair<FString, FMonsterDef>& Pair : Monsters) if (IsOperationalMonster(Pair.Key))
            {
                FObject Choice = Obj(); const FString Error = TrainReason(Y, Pair.Value, B.Id);
                Choice->SetBoolField(TEXT("canTrain"), Error.IsEmpty()); Choice->SetStringField(TEXT("reason"), Error);
                Choice->SetNumberField(TEXT("maxTrainCount"), MaxTrainCount(Y, Pair.Value, B.Id)); Options->SetObjectField(Pair.Key, Choice);
            }
            H->SetObjectField(TEXT("trainOptions"), Options);
        }
        Result.Add(MakeShared<FJsonValueObject>(H));
    }
    return Result;
}

FObject FBYMSimulation::FImpl::YardJSON(const FYard& Y, bool bSave, bool bPrivate, bool bRevealTraps, bool bHomeSummary) const
{
    FObject O = Obj(); O->SetStringField(TEXT("id"), Y.Id); O->SetStringField(TEXT("name"), Y.Name); O->SetBoolField(TEXT("bot"), Y.bBot);
    O->SetBoolField(TEXT("inferno"), Y.bInferno); O->SetStringField(TEXT("ownerId"), Y.bInferno ? Y.OwnerId : Y.Id);
    if (!bSave) O->SetBoolField(TEXT("activeBot"), Y.bBot && ActiveBot(Y.bInferno ? Y.OwnerId : Y.Id));
    if (!bSave && Y.Id.StartsWith(TEXT("descent:"))) { const FYard* Owner = Yards.Find(Y.OwnerId); if (Owner) O->SetNumberField(TEXT("infernoStage"), Owner->InfernoDescentCompleted + 1); }
    if (!bSave)
    {
        const FYard* BoostOwner=&Y;
        if (const FMapCell* Cell=MapCellForYard(Y.Id)) if (Cell->Kind!=101) BoostOwner=Yards.Find(Cell->Owner);
        O->SetNumberField(TEXT("storeCombatMask"),BoostOwner?StoreCombatMask(*BoostOwner,Now):0);
        O->SetBoolField(TEXT("storeTowerBoost"),BoostOwner&&StoreBoostActive(*BoostOwner,BoostOwner->bInferno?TEXT("TODI"):TEXT("TOD"),Now));
    }
    if (!bSave) O->SetBoolField(TEXT("beginnerRival"), IsBeginnerRival(Y));
    if (bSave && Y.BeginnerVersion > 0) O->SetNumberField(TEXT("beginnerVersion"), Y.BeginnerVersion);
    O->SetNumberField(TEXT("rp"), static_cast<double>(Y.RP)); O->SetNumberField(TEXT("wins"), Y.Wins); O->SetNumberField(TEXT("losses"), Y.Losses);
    if (bSave)
    {
        O->SetNumberField(TEXT("earnedExperience"), static_cast<double>(Y.EarnedExperience));
        O->SetNumberField(TEXT("baseValue"), static_cast<double>(Y.BaseValue));
    }
    else O->SetObjectField(TEXT("experience"), ExperienceJSON(Y));
    O->SetNumberField(TEXT("shieldUntil"), Y.ShieldUntil); O->SetObjectField(TEXT("resources"), ResourceObject(Y.Resource));
    FRecycleViewLimits Limits;
    Limits.Storage = Storage(Y);
    Limits.Housing = Housing(Y);
    if (!bSave && !bHomeSummary && bPrivate)
        for (int32 Resource = 0; Resource < 4; ++Resource)
            Limits.Inferno[Resource] = InfernoCapacity(Y, Resource);
    O->SetNumberField(TEXT("storageCapacity"), static_cast<double>(Limits.Storage)); O->SetNumberField(TEXT("housingCapacity"), Limits.Housing);
    O->SetNumberField(TEXT("housingUsed"), UsedHousing(Y)); O->SetBoolField(TEXT("underAttack"), UnderAttack(Y.Id));
    if (!bSave && bPrivate)
    {
        int64 ReadyHousing = 0, QueuedHousing = 0;
        for (const TPair<FString, int32>& P : Y.Army) { const FMonsterDef* D = Monsters.Find(P.Key); if (D) ReadyHousing += static_cast<int64>(P.Value) * MonsterStats(Y, *D).Housing; }
        for (const FTraining& T : Y.Queue) { const FMonsterDef* D = Monsters.Find(T.Type); if (D) QueuedHousing += static_cast<int64>(T.Count) * MonsterStats(Y, *D).Housing; }
        O->SetNumberField(TEXT("housingReady"), static_cast<double>(ReadyHousing));
        O->SetNumberField(TEXT("housingQueued"), static_cast<double>(QueuedHousing));
    }
    if (!bSave)
    {
        O->SetNumberField(TEXT("townHallLevel"), AttainedLevel(Y, 14));
        O->SetBoolField(TEXT("constructionBusy"), bPrivate ? ConstructionBusy(Y) : Y.Buildings.ContainsByPredicate([&](const FBuilding& B) { return !BYMTrapRules::IsTrap(B.Type) && HasWork(B); }));
        FArray Residents;
        for (const BYMYardResidents::FResident& R : BYMYardResidents::SelectRoster(Y.Army, GetDefault<UBYMSettings>()->MaxVisibleYardMonsters))
        {
            FObject Resident = Obj(); Resident->SetStringField(TEXT("id"), R.Id); Resident->SetStringField(TEXT("type"), R.Type);
            Residents.Add(MakeShared<FJsonValueObject>(Resident));
        }
        O->SetArrayField(TEXT("residentRoster"), Residents);
        O->SetStringField(TEXT("residentYardId"), Y.Id);
    }
    if (bSave) { WriteEconomy(Y, O); O->SetObjectField(TEXT("workerState"), WorkersJSON(Y, true)); }
    else
    {
        O->SetNumberField(TEXT("minX"), YardMinX(Y)); O->SetNumberField(TEXT("minY"), YardMinY(Y));
        O->SetNumberField(TEXT("maxX"), YardMinX(Y) + YardWidth(Y)); O->SetNumberField(TEXT("maxY"), YardMinY(Y) + YardHeight(Y));
        O->SetNumberField(TEXT("width"), YardWidth(Y)); O->SetNumberField(TEXT("height"), YardHeight(Y));
        O->SetObjectField(TEXT("workers"), WorkersJSON(Y, false, bPrivate));
        O->SetObjectField(TEXT("economy"), EconomySnapshot(Y, false));
        if (bPrivate) O->SetObjectField(TEXT("shop"), EconomySnapshot(Y, true));
        if (bPrivate) O->SetNumberField(TEXT("shiny"), static_cast<double>(Y.Shiny));
    }
    WriteMonsterManagement(Y, O, bSave, bHomeSummary);
    if (bSave) WriteMissions(Y, O);
    if (!bSave && bPrivate) O->SetArrayField(TEXT("bunkers"), BunkersJSON(Y));
    // Emitting these rows also computes all refunds, worker hints, private
    // recycle quotes and upgrade checks. Never construct rows to throw away.
    FArray BA;
    if (!bHomeSummary) BA.Reserve(Y.Buildings.Num());
    if (!bHomeSummary) for (const FBuilding& B : Y.Buildings)
    {
        const FBuildingDef* D = this->Definition(B); const FLevel* L = Stats(B); if (!D || !L) continue;
        if (!bSave && !bPrivate && !bRevealTraps && D->Type == TEXT("trap")) continue;
        FObject BO = Obj();
        if (!bSave) BO->Values.Reserve(52);
        BO->SetStringField(TEXT("id"), B.Id); BO->SetNumberField(TEXT("type"), B.Type); BO->SetBoolField(TEXT("inferno"), B.bInferno); BO->SetBoolField(TEXT("sourceIsInferno"), B.bInferno); BO->SetStringField(TEXT("resourceDomain"), D->bInfernoCost ? TEXT("inferno") : TEXT("overworld"));
        BO->SetNumberField(TEXT("level"), B.Level); BO->SetNumberField(TEXT("targetLevel"), B.TargetLevel);
        BO->SetNumberField(TEXT("x"), B.X); BO->SetNumberField(TEXT("y"), B.Y); BO->SetNumberField(TEXT("hp"), B.HP);
        BO->SetNumberField(TEXT("readyAt"), B.bRepairing ? RepairReadyAt(B) : WorkReadyAt(Y, B));
        BO->SetNumberField(TEXT("stored"), B.Stored); BO->SetBoolField(TEXT("repairing"), B.bRepairing);
        BO->SetStringField(TEXT("jobId"), bSave || bPrivate ? B.JobId : FString());
        BO->SetNumberField(TEXT("workRemaining"), B.WorkRemaining);
        if (bSave || bPrivate) BO->SetNumberField(TEXT("speedupRevision"), B.SpeedupRevision);
        if (B.Type >= 1 && B.Type <= 4) BO->SetNumberField(TEXT("productionRemaining"), B.ProductionRemaining);
        if (bSave && B.Type == 22)
        {
            FObject Stock = Obj();
            if (B.HP > 0) for (const TPair<FString, int32>& Entry : B.Garrison) if (Entry.Value > 0) Stock->SetNumberField(Entry.Key, Entry.Value);
            BO->SetObjectField(TEXT("garrison"), Stock);
        }
        if (!bSave)
        {
            BO->SetNumberField(TEXT("size"), D->Cells); BO->SetNumberField(TEXT("maxHp"), L->HP);
            if (Traps.Contains(B.Type)) BO->SetObjectField(TEXT("trap"), PlacedTrapJSON(Y, B));
            if (B.Type == BYMRailgunRules::BuildingType)
            {
                BO->SetObjectField(TEXT("railgun"), RailgunJSON(FMath::Max(1, B.Level), B.HP));
                if (B.Level > 0 && B.Level < D->Levels.Num()) BO->SetObjectField(TEXT("nextRailgun"), RailgunJSON(B.Level + 1));
            }
            const FVector2D CatapultOffset = CatapultBuildingCenter(B) - FVector2D(B.X, B.Y);
            BO->SetNumberField(TEXT("catapultSize"), D->SourceSize); BO->SetNumberField(TEXT("catapultOffsetX"), CatapultOffset.X); BO->SetNumberField(TEXT("catapultOffsetY"), CatapultOffset.Y);
            BO->SetStringField(TEXT("jobKind"), HasWork(B) ? (B.Level == 0 ? TEXT("construction") : TEXT("upgrade")) : TEXT("none"));
            BO->SetNumberField(TEXT("workReadyAt"), WorkReadyAt(Y, B));
            BO->SetStringField(TEXT("workPausedReason"), HasWork(B) ? (B.bRepairing ? TEXT("repairing") : (B.HP < L->HP ? TEXT("damaged") : (BuildingWorkerReady(Y, B, Now) ? TEXT("") : TEXT("worker_walking")))) : TEXT(""));
            const FWorker* Worker = Y.Workers.FindByPredicate([&](const FWorker& W) { return W.Task == B.Id && W.Job == B.JobId && !W.Kind.IsEmpty(); });
            BO->SetStringField(TEXT("workerId"), Worker ? Worker->Id : FString());
            BO->SetNumberField(TEXT("workerArrivalAt"), Worker ? Worker->ArrivalAt : 0);
            BO->SetNumberField(TEXT("repairRemaining"), B.bRepairing ? BYMEconomy::RepairDuration(RepairState(B, *L)) : 0.);
            BO->SetNumberField(TEXT("repairReadyAt"), RepairReadyAt(B));
            const FString RepairError = bPrivate ? RepairReason(Y, B) : TEXT("Repair buildings in your own yard.");
            const FString CancelError = bPrivate ? CancelWorkReason(Y, B) : TEXT("Cancel work in your own yard.");
            const FString MoveError = bPrivate ? MoveReason(Y, B) : TEXT("Move buildings in your own yard.");
            BO->SetBoolField(TEXT("canRepair"), RepairError.IsEmpty()); BO->SetStringField(TEXT("repairReason"), RepairError);
            BO->SetBoolField(TEXT("canCancelConstruction"), CancelError.IsEmpty() && B.Level == 0);
            BO->SetBoolField(TEXT("canCancelUpgrade"), CancelError.IsEmpty() && B.Level > 0);
            BO->SetStringField(TEXT("cancelReason"), CancelError);
            BO->SetBoolField(TEXT("canMove"), MoveError.IsEmpty()); BO->SetStringField(TEXT("moveReason"), MoveError);
            int64 Refund[4] = {0, 0, 0, 0}; if (bPrivate) WorkRefund(Y, B, Refund);
            BO->SetObjectField(TEXT("cancelRefund"), ResourceObject(Refund));
            if (bPrivate) BO->SetObjectField(TEXT("recycle"), BuildingRecycleJSON(Y, B, Limits));
            bool bWorking = false;
            if (B.Type >= 1 && B.Type <= 4)
            {
                const BYMEconomy::FCollectorRules Rules = CollectorRules(*L);
                const BYMEconomy::FRepairState State = RepairState(B, *L);
                const bool bBlocked = HasWork(B) || UnderAttack(Y.Id);
                bWorking = BYMEconomy::CanProduce(CollectorState(B), Rules, State, bBlocked);
                FString ProductionState = TEXT("producing");
                if (B.Level == 0) ProductionState = TEXT("constructing");
                else if (HasWork(B)) ProductionState = TEXT("upgrading");
                else if (B.HP < L->HP * .5) ProductionState = TEXT("damaged");
                else if (B.Stored >= L->Capacity) ProductionState = TEXT("full");
                else if (!bWorking) ProductionState = TEXT("paused");
                BO->SetStringField(TEXT("productionState"), ProductionState);
                const int32 ProductionMultiplier = ProductionMultiplierAt(Y, Now);
                BO->SetNumberField(TEXT("productionBatch"), L->Production * ProductionMultiplier);
                BO->SetNumberField(TEXT("productionMultiplier"), ProductionMultiplier);
                BO->SetNumberField(TEXT("activityFrameStep"), ProductionMultiplier);
                BO->SetNumberField(TEXT("productionCycleSeconds"), BYMEconomy::CycleSeconds(Rules, State));
                BO->SetNumberField(TEXT("collectorCapacity"), L->Capacity);
                FString CollectReason;
                if (!bPrivate) CollectReason = TEXT("Collect resources from your own yard.");
                else if (Busy(Y.Id)) CollectReason = TEXT("Collect resources after the current battle.");
                else if (B.Level == 0) CollectReason = TEXT("This collector is still under construction.");
                else if (B.HP < L->HP) CollectReason = TEXT("Fully repair this collector before collecting.");
                else if (HasWork(B) || B.bRepairing) CollectReason = TEXT("Wait for this collector's upgrade to finish.");
                else if (B.Stored < 1.) CollectReason = TEXT("This collector has no resources ready.");
                else if (Y.Resource[B.Type - 1] >= Limits.Storage) CollectReason = TEXT("Your resource storage is full.");
                BO->SetBoolField(TEXT("canCollect"), CollectReason.IsEmpty());
                BO->SetStringField(TEXT("collectReason"), CollectReason);
            }
            else if (B.Type == 13 && HatcheryPauseReason(B).IsEmpty())
                bWorking = Y.Queue.ContainsByPredicate([&B](const FTraining& T) { return T.Building == B.Id && T.bActive && T.Remaining > .000001; });
            else if (B.Level > 0 && !HasWork(B))
            {
                if (B.Type == 8) bWorking = !Y.MonsterUnlock.Type.IsEmpty();
                if (B.Type == 133) bWorking = !Y.ChaosProduction.Type.IsEmpty() && ChaosJobRunning(Y, Y.ChaosProduction);
                if (B.Type == 134) bWorking = !Y.ChaosResearch.Type.IsEmpty() && ChaosJobRunning(Y, Y.ChaosResearch);
                if (B.Type == 116) bWorking = !Y.LabResearch.Type.IsEmpty() && Y.LabResearch.Building == B.Id;
                else if (B.Type == 26) bWorking = AcademyBusy(Y, B.Id);
            }
            // Only the coarse visible working pose is public, never private
            // monster identities, quantities or research queue contents.
            BO->SetBoolField(TEXT("working"), bWorking);

            const bool bNext = B.Level > 0 && D->Levels.IsValidIndex(B.Level);
            const FString Reason = UpgradeReason(Y, B);
            BO->SetBoolField(TEXT("upgradeAvailable"), bNext);
            BO->SetBoolField(TEXT("canUpgrade"), Reason.IsEmpty());
            BO->SetStringField(TEXT("upgradeReason"), Reason);
            BO->SetNumberField(TEXT("nextLevel"), bNext ? B.Level + 1 : B.Level);
            if (bNext)
            {
                BO->SetObjectField(TEXT("upgradeCosts"), ResourceObject(D->Levels[B.Level].Cost));
                BO->SetNumberField(TEXT("upgradeSeconds"), StoreBuildDuration(Y,D->Levels[B.Level].Seconds));
            }
        }
        BA.Add(MakeShared<FJsonValueObject>(BO));
    }
    if (!bHomeSummary) O->SetArrayField(TEXT("buildings"), BA);
    FObject Army = Obj();
    if (bPrivate || bSave) for (const TPair<FString, int32>& P : Y.Army) Army->SetNumberField(P.Key, P.Value);
    O->SetObjectField(TEXT("army"), Army);
    FArray Training;
    if (bPrivate || bSave)
    {
        O->SetArrayField(TEXT("hatcheries"), HatcheriesJSON(Y, bSave));
        // Backward-compatible, per-monster UI projection; schema 3 loads the
        // authoritative grouped Hatchery state above, never these estimates.
        for (const FBuilding& B : Y.Buildings) if (B.Type == 13)
        {
            const bool bRunning = HatcheryPauseReason(B).IsEmpty(); double Ready = Now;
            const FTraining* Active = Y.Queue.FindByPredicate([&B](const FTraining& T) { return T.Building == B.Id && T.bActive; });
            auto Append = [&](const FTraining& T, bool bCurrent)
            {
                const FMonsterDef* D = Monsters.Find(T.Type); if (!D) return;
                for (int32 Unit = 0; Unit < T.Count; ++Unit)
                {
                    const double Work = bCurrent || T.bLegacy ? T.Remaining : FMath::Clamp(MonsterStats(Y, *D).Seconds * TrainingMultiplier() * T.PriceScale, 1.0, 86400.0);
                    Ready += HatcheryWallSeconds(Y, Work, Ready);
                    FObject Entry = Obj(); Entry->SetStringField(TEXT("id"), T.Id); Entry->SetStringField(TEXT("building"), B.Id);
                    Entry->SetStringField(TEXT("type"), T.Type); Entry->SetNumberField(TEXT("count"), 1);
                    Entry->SetNumberField(TEXT("readyAt"), bRunning ? Ready : 0); Entry->SetBoolField(TEXT("active"), bCurrent);
                    Training.Add(MakeShared<FJsonValueObject>(Entry));
                }
            };
            if (Active) Append(*Active, true);
            for (const FTraining& T : Y.Queue) if (T.Building == B.Id && !T.bActive) Append(T, false);
        }
    }
    O->SetArrayField(TEXT("training"), Training);
    if (bPrivate || bSave)
    {
        FObject Levels = Obj();
        for (const TPair<FString, int32>& P : Y.MonsterLevels) Levels->SetNumberField(P.Key, P.Value);
        O->SetObjectField(TEXT("monsterLevels"), Levels);
        O->SetObjectField(TEXT("monsterUnlock"), MonsterJobJSON(Y.MonsterUnlock, false));
        FArray Research; for (const FMonsterJob& Job : Y.MonsterResearch) Research.Add(MakeShared<FJsonValueObject>(MonsterJobJSON(Job, true)));
        O->SetArrayField(TEXT("monsterResearch"), Research);
        FArray Logs; for (const FObject& L : Y.Log) Logs.Add(MakeShared<FJsonValueObject>(bSave ? L : CopySnapshotRecord(L))); O->SetArrayField(TEXT("log"), Logs);
    }
    if (bSave) { WriteLab(Y, O); WriteChampions(Y, O); WriteChaos(Y, O); if (!Y.bInferno) O->SetObjectField(TEXT("infernoProgress"), InfernoOwnerStateJSON(Y)); }
    else if (!bHomeSummary) { const FObject Resident = ChampionResident(Y); if (Resident) O->SetObjectField(TEXT("champion"), Resident); }
    
    if (bSave)
    { O->SetNumberField(TEXT("lastEconomy"), Y.LastEconomy); O->SetNumberField(TEXT("nextDecision"), Y.NextDecision); O->SetNumberField(TEXT("decisions"), Y.Decisions); O->SetNumberField(TEXT("layoutRevision"), Y.LayoutRevision); }
    return O;
}

FObject FBYMSimulation::FImpl::BattleJSON(const FBattle& B, bool bSave) const
{
    FObject O = Obj(); O->SetStringField(TEXT("id"), B.Id); O->SetStringField(TEXT("attacker"), B.Attacker); O->SetStringField(TEXT("defender"), B.Defender);
    O->SetStringField(TEXT("mapCellId"), B.MapCellId);
    O->SetBoolField(TEXT("sourceMapRoom3"), B.bSourceMapRoom3);
    if (bSave)
    {
        O->SetBoolField(TEXT("tribeHallAliveAtStart"), B.bTribeHallAliveAtStart);
        FArray Exhausted;for(const FString& Id:B.InfernoLootExhausted)Exhausted.Add(MakeShared<FJsonValueString>(Id));
        O->SetArrayField(TEXT("infernoLootExhausted"),Exhausted);
    }
    if (!bSave) WriteStoreCombatView(B, O, Now);
    O->SetNumberField(TEXT("shieldConsentUntil"),B.ShieldConsentUntil);
    O->SetNumberField(TEXT("startedAt"), B.StartedAt); O->SetNumberField(TEXT("endsAt"), B.EndsAt); O->SetNumberField(TEXT("deployed"), B.Deployed);
    O->SetNumberField(TEXT("initialBuildingHP"), B.InitialBuildingHP); O->SetNumberField(TEXT("initialBuildings"), B.InitialBuildings);
    if (!bSave)
    {
        const FYard* Attacker = FindYard(B.Attacker);
        const int64 Capacity = Attacker ? FlingerCapacity(*Attacker) : 0;
        const int64 Used = FlingerUsed(B);
        O->SetStringField(TEXT("phase"), (B.Deployed > 0 || B.CatapultUsed != 0 || !B.Chaos.Id.IsEmpty()) ? TEXT("attacking") : TEXT("deploying"));
        O->SetNumberField(TEXT("remainingSeconds"), FMath::Max(0.0, B.EndsAt - Now));
        O->SetBoolField(TEXT("canDeploy"), B.EndsAt > Now && HasDeployableReserves(B));
        O->SetNumberField(TEXT("flingerCapacity"), Capacity);
        O->SetNumberField(TEXT("flingerUsed"), Used);
        O->SetNumberField(TEXT("flingerRemaining"), FMath::Max<int64>(0, Capacity - Used));
        O->SetNumberField(TEXT("remainingTroopSlots"), FMath::Max(0, TroopLimit() - B.Deployed));
        O->SetNumberField(TEXT("deploymentBandCells"), 3);
        O->SetNumberField(TEXT("serverTime"), B.SimulatedAt);
        FArray Events; for (const FObject& Event : B.Events) Events.Add(MakeShared<FJsonValueObject>(CopySnapshotRecord(Event)));
        O->SetArrayField(TEXT("events"), Events);
        FArray Defenses; const FYard* Yard = FindYard(B.Defender);
        if (Yard) for (const FBuilding& Defense : Yard->Buildings)
        {
            const FLevel* L = Stats(Defense); if (BYMTrapRules::IsTrap(Defense.Type) || !L || L->Damage <= 0 || L->Range <= 0) continue;
            const FDefenseVisual* Visual = B.DefenseVisuals.Find(Defense.Id);
            FObject D = Obj(); D->SetStringField(TEXT("id"), Defense.Id);
            D->SetStringField(TEXT("state"), Defense.HP <= 0 ? TEXT("dead") : (Visual && B.SimulatedAt - Visual->LastAttackAt < FMath::Min(0.8, L->AttackInterval) ? TEXT("attacking") : TEXT("idle")));
            D->SetNumberField(TEXT("facingX"), Visual ? Visual->Facing.X : 0); D->SetNumberField(TEXT("facingY"), Visual ? Visual->Facing.Y : 1);
            D->SetNumberField(TEXT("lastAttackAt"), Visual ? Visual->LastAttackAt : 0);
            D->SetNumberField(TEXT("attackSequence"), Visual ? Visual->AttackSequence : 0);
            D->SetNumberField(TEXT("attackInterval"), L->AttackInterval); D->SetStringField(TEXT("target"), Visual ? Visual->Target : FString());
            if (Defense.Type == BYMRailgunRules::BuildingType)
            {
                const FRailgunState* Railgun = B.Railguns.Find(Defense.Id);
                D->SetNumberField(TEXT("railgunAimFrame"), Railgun ? Railgun->AimFrame : 0);
            }
            const FDefenseBurst* Burst = B.DefenseBursts.Find(Defense.Id);
            D->SetNumberField(TEXT("stateStartedAt"), Burst ? Burst->StartedAt : (Visual ? Visual->LastAttackAt : 0));
            D->SetNumberField(TEXT("burstShotsRemaining"), Burst ? Burst->ShotsRemaining : 0);
            D->SetNumberField(TEXT("coolingStartFrame"), Burst ? Burst->CoolingStartFrame : 32);
            if (Burst && Defense.HP > 0)
                D->SetStringField(TEXT("state"), Burst->Phase == TEXT("active") ? TEXT("attacking") : Burst->Phase);
            Defenses.Add(MakeShared<FJsonValueObject>(D));
        }
        O->SetArrayField(TEXT("defenses"), Defenses);
    }
    const FYard* Defender = FindYard(B.Defender); double RemainingHP = 0; int32 RemainingBuildings = 0;
    if (Defender) for (const FBuilding& BD : Defender->Buildings) if (IsCombatObjective(BD)) { RemainingHP += BD.HP; if (BD.HP > 0) ++RemainingBuildings; }
    O->SetNumberField(TEXT("destructionPercent"), !B.MapCellId.IsEmpty() && Defender ? MapDamagePercent(*Defender) : (B.InitialBuildings > 0 ? 100.0 * (B.InitialBuildings - RemainingBuildings) / B.InitialBuildings : 0));
    auto TroopObject = [&](const FTroop& T)
    {
        FObject TO = Obj();
        if (!bSave) TO->Values.Reserve(28);
        TO->SetStringField(TEXT("id"), T.Id); TO->SetStringField(TEXT("type"), T.Type);
        TO->SetNumberField(TEXT("level"), T.Level);
        TO->SetNumberField(TEXT("x"), T.Position.X); TO->SetNumberField(TEXT("y"), T.Position.Y); TO->SetNumberField(TEXT("hp"), T.HP);
        TO->SetStringField(TEXT("target"), T.Target); TO->SetStringField(TEXT("targetCreep"), T.TargetCreep);
        if (BYMHealingRules::IsHealer(T.Type))
        {
            TO->SetStringField(TEXT("healTarget"), T.HealTarget);
            if (bSave)
            {
                FObject Heal = Obj(); Heal->SetNumberField(TEXT("spawnX"), T.SpawnPosition.X); Heal->SetNumberField(TEXT("spawnY"), T.SpawnPosition.Y);
                Heal->SetNumberField(TEXT("frame"), T.HealFrame); Heal->SetNumberField(TEXT("giveUpSearches"), T.HealGiveUpSearches);
                Heal->SetNumberField(TEXT("cooldownTicks"), T.HealCooldownTicks);
                Heal->SetBoolField(TEXT("atTarget"), T.bHealAtTarget); Heal->SetBoolField(TEXT("attacking"), T.bHealAttacking);
                Heal->SetBoolField(TEXT("retreating"), T.bRetreating); Heal->SetBoolField(TEXT("retreated"), T.bRetreated);
                TO->SetObjectField(TEXT("healer"), Heal);
            }
        }
        if (!bSave)
        {
            const FMonsterDef* M = Monsters.Find(T.Type);
            if (M) { TO->SetNumberField(TEXT("maxHp"), UnitStats(T).HP); TO->SetNumberField(TEXT("attackInterval"), LabAttackInterval(T, UnitStats(T), B.SimulatedAt)); }
            TO->SetStringField(TEXT("state"), IsChampionTroop(T) ? T.State : (T.HP <= 0 ? TEXT("dead") : T.State));
            TO->SetNumberField(TEXT("targetX"), T.TargetPosition.X); TO->SetNumberField(TEXT("targetY"), T.TargetPosition.Y);
            TO->SetNumberField(TEXT("facingX"), T.Facing.X); TO->SetNumberField(TEXT("facingY"), T.Facing.Y);
            TO->SetNumberField(TEXT("lastAttackAt"), T.LastAttackAt); TO->SetNumberField(TEXT("attackSequence"), T.AttackSequence); TO->SetNumberField(TEXT("deployedAt"), T.DeployedAt);
        }
        else
        {
            TO->SetNumberField(TEXT("attackCooldown"), FMath::Max(0.0, T.AttackCooldown));
            // Healing projectiles aim at the source flyer altitude. Its phase
            // must not jump to wall-clock time when the host reloads a battle.
            if (!BYMHealingRules::IsHealer(T.Type)) TO->SetNumberField(TEXT("healingFrame"), T.HealFrame);
        }
        WriteChampionTroop(T, TO, bSave);
        WriteLabTroop(T, TO, bSave, B.SimulatedAt);
        WriteInfernoMonster(T, TO, bSave, B.SimulatedAt);
        if (!bSave) WriteCatapultTroop(T, TO, B.SimulatedAt);
        return TO;
    };
    FArray TA; TA.Reserve(B.Troops.Num()); for (const FTroop& T : B.Troops) TA.Add(MakeShared<FJsonValueObject>(TroopObject(T)));
    O->SetArrayField(TEXT("troops"), TA);
    WriteChampionCombat(B, O, bSave);
    WriteLabCombat(B, O, bSave);
    WriteCatapult(B, O, bSave);
    WriteChaosCombat(B, O, bSave);
    WriteInfernoTowerCombat(B, O, bSave);
    WriteInfernoBattle(B, O);
    if (bSave) { WriteInfernoMapBattle(B, O); WriteCarnageBattle(B, O); }
    else { O->SetNumberField(TEXT("infernoMapKind"), B.InfernoMapKind); O->SetStringField(TEXT("attackerYardId"), B.Attacker); O->SetStringField(TEXT("attackerOwnerId"), B.InfernoMapKind ? B.InfernoAttackerOwner : B.Attacker); O->SetStringField(TEXT("defenderOwnerId"), B.InfernoMapKind ? B.InfernoDefenderOwner : B.Defender); }
    WriteInfernoHousing(B, O, bSave);
    WriteTraps(B, O, bSave);
    if (bSave) WriteRailguns(B, O);
    if (bSave)
    {
        O->SetNumberField(TEXT("healingAccumulator"), B.HealingAccumulator);
        FArray Projectiles;
        for (const FHealProjectile& P : B.HealingProjectiles)
        {
            FObject Item = Obj(); Item->SetStringField(TEXT("source"), P.Source); Item->SetStringField(TEXT("target"), P.Target);
            Item->SetNumberField(TEXT("x"), P.ScreenPosition.X); Item->SetNumberField(TEXT("y"), P.ScreenPosition.Y);
            Item->SetNumberField(TEXT("vx"), P.ScreenVelocity.X); Item->SetNumberField(TEXT("vy"), P.ScreenVelocity.Y);
            Item->SetNumberField(TEXT("amount"), P.Amount); Item->SetNumberField(TEXT("frame"), P.Frame);
            Projectiles.Add(MakeShared<FJsonValueObject>(Item));
        }
        O->SetArrayField(TEXT("healingProjectiles"), Projectiles);
    }
    FArray DA;
    for (const FBunkerDefender& Unit : B.Defenders)
    {
        FObject Item = TroopObject(Unit); Item->SetStringField(TEXT("bunker"), Unit.Bunker); Item->SetBoolField(TEXT("infernoHousing"), Unit.bInfernoHousing);
        Item->SetBoolField(TEXT("returned"), Unit.bReturned); Item->SetBoolField(TEXT("deathHandled"), Unit.bDeathHandled);
        if (bSave) Item->SetNumberField(TEXT("retargetRemaining"), Unit.RetargetRemaining);
        if (!bSave && Unit.bReturned) Item->SetStringField(TEXT("state"), TEXT("returned"));
        DA.Add(MakeShared<FJsonValueObject>(Item));
    }
    O->SetArrayField(TEXT("defenders"), DA);
    FArray BunkerStates;
    for (const TPair<FString, FBunkerState>& Entry : B.Bunkers)
    {
        const FBunkerState& State = Entry.Value; FObject Item = Obj();
        Item->SetStringField(TEXT("id"), Entry.Key); Item->SetNumberField(TEXT("doorFrame"), State.DoorFrame);
        Item->SetNumberField(TEXT("releaseRemaining"), State.ReleaseRemaining); Item->SetStringField(TEXT("state"), State.State);
        Item->SetNumberField(TEXT("stateStartedAt"), State.StateStartedAt); Item->SetNumberField(TEXT("doorAt"), B.SimulatedAt);
        Item->SetBoolField(TEXT("doorOpening"), State.State == TEXT("opening"));
        if (bSave)
        {
            Item->SetNumberField(TEXT("targetRefreshRemaining"), State.TargetRefreshRemaining);
            FArray Targets; for (const FString& Id : State.Targets) Targets.Add(MakeShared<FJsonValueString>(Id));
            Item->SetArrayField(TEXT("targets"), Targets);
            if (!State.AirTargets.IsEmpty()) { FArray Air; for (const FString& Id : State.AirTargets) Air.Add(MakeShared<FJsonValueString>(Id)); Item->SetArrayField(TEXT("airTargets"), Air); }
        }
        BunkerStates.Add(MakeShared<FJsonValueObject>(Item));
    }
    O->SetArrayField(TEXT("bunkers"), BunkerStates);
    if (bSave)
    {
        FObject Cooldowns = Obj();
        for (const TPair<FString, double>& P : B.DefenseCooldown) Cooldowns->SetNumberField(P.Key, FMath::Max(0.0, P.Value));
        O->SetObjectField(TEXT("defenseCooldown"), Cooldowns);
        FObject Bursts = Obj();
        for (const TPair<FString, FDefenseBurst>& P : B.DefenseBursts)
        {
            const FDefenseBurst& Burst = P.Value; FObject State = Obj();
            State->SetStringField(TEXT("phase"), Burst.Phase); State->SetNumberField(TEXT("remaining"), FMath::Max(0.0, Burst.Remaining));
            State->SetNumberField(TEXT("phaseSeconds"), Burst.PhaseSeconds); State->SetNumberField(TEXT("shotsRemaining"), Burst.ShotsRemaining);
            State->SetNumberField(TEXT("coolingStartFrame"), Burst.CoolingStartFrame);
            Bursts->SetObjectField(P.Key, State);
        }
        O->SetObjectField(TEXT("defenseBursts"), Bursts);
        WriteMapCombat(B, O);
    }
    return O;
}

bool FBYMSimulation::FImpl::LoadSave(const FObject& Saved, FString& Error)
{
    auto Fail = [&Error](const TCHAR* Reason) { Error = FString(TEXT("World simulation save is invalid: ")) + Reason + TEXT(". Original save has been preserved."); return false; };
    int32 Schema = 0; if (!Integer(Saved, TEXT("schema"), 1, 5, Schema)) return Fail(TEXT("unsupported schema"));
    const FArray* YA = nullptr;
    if (!Saved->TryGetArrayField(TEXT("yards"), YA) || !YA || YA->Num() > 100000) return Fail(TEXT("yard list missing or oversized"));
    for (const TSharedPtr<FJsonValue>& V : *YA)
    {
        if (!V.IsValid() || V->Type != EJson::Object) return Fail(TEXT("yard entry is not an object"));
        FObject O = V->AsObject(); FYard Y;
        if (!ReadYard(O, Y, Schema, Error)) return false;
        if (Yards.Contains(Y.Id)) return Fail(TEXT("duplicate or malformed identity"));
        YardIds.Add(Y.Id); if (Y.bBot) BotIds.Add(Y.Id); { const FString YardId = Y.Id; Yards.Add(YardId, MoveTemp(Y)); }
    }
    if (!LoadMap(Saved, Error) || !ReadInfernoSave(Saved, Error) || !ReadInfernoMapSave(Saved, Error) || !ReadCarnageSave(Saved, Error) || !ValidateChaosAfterLoad(Error)) return false;
    const FArray* BattleArray = nullptr;
    if (!Saved->TryGetArrayField(TEXT("battles"), BattleArray) || !BattleArray || BattleArray->Num() > 100) return Fail(TEXT("battle list missing or oversized"));
    TSet<FString> Engaged;
    for (const TSharedPtr<FJsonValue>& V : *BattleArray)
    {
        if (!V.IsValid() || V->Type != EJson::Object) return Fail(TEXT("invalid battle entry"));
        const FObject O = V->AsObject(); FBattle B; B.Id = Str(O, TEXT("id")); B.Attacker = Str(O, TEXT("attacker")); B.Defender = Str(O, TEXT("defender"));
        B.MapCellId = Str(O, TEXT("mapCellId"));
        if (!ReadInfernoBattle(B, O, Error) || !ReadInfernoMapBattle(B, O, Error) || !ReadCarnageBattle(B, O, Error)) return false;
        if (O->HasField(TEXT("shieldConsentUntil")) && (!O->TryGetNumberField(TEXT("shieldConsentUntil"),B.ShieldConsentUntil) || !FMath::IsFinite(B.ShieldConsentUntil) || B.ShieldConsentUntil<0 || B.ShieldConsentUntil>Now+31536000.)) return Fail(TEXT("invalid attack protection consent"));
        if (!B.MapCellId.IsEmpty()) { const FMapCell* Cell = MapCells.Find(B.MapCellId); if (!Cell || Cell->YardId != B.Defender || Cell->Owner == B.Attacker || Cell->DestroyedUntil > Now) return Fail(TEXT("invalid map battle ownership")); }
        else if (IsMapSite(B.Defender)) return Fail(TEXT("territory battle is missing its map identity"));
        B.StartedAt = Number(O, TEXT("startedAt"), -1); B.EndsAt = Number(O, TEXT("endsAt"), -1); B.SimulatedAt = Now;
        B.InitialBuildingHP = Number(O, TEXT("initialBuildingHP"), -1); B.InitialBuildings = static_cast<int32>(Number(O, TEXT("initialBuildings")));
        if (B.Id.IsEmpty() || !(FindYard(B.Attacker) != nullptr) || !(FindYard(B.Defender) != nullptr) || B.Attacker == B.Defender || Engaged.Contains(B.Attacker) || Engaged.Contains(B.Defender) || B.StartedAt < 0 || B.EndsAt < B.StartedAt || B.EndsAt > Now + 3600.0 + (B.InfernoKind == 2 ? 3.0 : 0.0) || B.InitialBuildingHP <= 0 || B.InitialBuildings <= 0 || !Integer(O, TEXT("deployed"), 0, 500, B.Deployed)) return Fail(TEXT("invalid battle ownership or timestamps"));
        const FYard& BattleYard = (*FindYard(B.Defender));
        const FYard* ModeOwner=FindYard(B.Attacker);
        B.bSourceMapRoom3=!B.CarnageStage&&(!B.MapCellId.IsEmpty()||(ModeOwner&&MapParticipant(ModeOwner->OwnerId.IsEmpty()?ModeOwner->Id:ModeOwner->OwnerId)));
        if(O->HasField(TEXT("sourceMapRoom3"))&&(!O->TryGetBoolField(TEXT("sourceMapRoom3"),B.bSourceMapRoom3)||(!B.MapCellId.IsEmpty()&&!B.bSourceMapRoom3)))return Fail(TEXT("invalid saved source map mode"));
        if (O->HasField(TEXT("tribeHallAliveAtStart"))
            && !O->TryGetBoolField(TEXT("tribeHallAliveAtStart"), B.bTribeHallAliveAtStart))
            return Fail(TEXT("invalid tribe Town Hall evidence"));
        if (B.bTribeHallAliveAtStart)
        {
            const FMapCell* TribeCell = MapCells.Find(B.MapCellId);
            if (!TribeCell || TribeCell->Kind != 1 || TribeCell->TribeIndex < 0 || TribeCell->TribeIndex > 3
                || !BattleYard.Buildings.ContainsByPredicate([](const FBuilding& Hall) { return Hall.Type == 14; }))
                return Fail(TEXT("tribe Town Hall evidence belongs to an invalid camp"));
        }
        const FArray* TroopArray = nullptr;
        if (!O->TryGetArrayField(TEXT("troops"), TroopArray) || !TroopArray || TroopArray->Num() > 500) return Fail(TEXT("missing or oversized battle army"));
        // Dead troops remain in the battle record, so every committed deployment must have exactly one saved troop.
        if (TroopArray->Num() != B.Deployed) return Fail(TEXT("deployed count does not match the saved battle army"));
        TSet<FString> TroopIds;
        for (const TSharedPtr<FJsonValue>& TV : *TroopArray)
        {
            if (!TV.IsValid() || TV->Type != EJson::Object) return Fail(TEXT("invalid troop entry"));
            const FObject TO = TV->AsObject(); FTroop T; T.Id = Str(TO, TEXT("id")); T.Type = Str(TO, TEXT("type")); T.Target = Str(TO, TEXT("target")); T.TargetCreep = Str(TO, TEXT("targetCreep"));
            const FMonsterDef* D = Monsters.Find(T.Type); T.HP = Number(TO, TEXT("hp"), -1); T.Position = FVector2D(Number(TO, TEXT("x"), -1), Number(TO, TEXT("y"), -1));
            if (!D || (Schema >= 2 && !Integer(TO, TEXT("level"), 1, D->Levels.Num(), T.Level))) return Fail(TEXT("invalid deployed monster level"));
            if (!ReadChampionTroop(T, TO, Error)) return false;
            if (Schema == 1 && !IsChampionTroop(T)) (*FindYard(B.Attacker)).MonsterLevels.FindOrAdd(T.Type) = 1;
            if (T.Id.IsEmpty() || T.Id.Len() > 80 || TroopIds.Contains(T.Id) || T.HP < 0 || T.HP > UnitStats(T).HP
                || (!IsChampionTroop(T) && T.Level > OwnedMonsterLevel((*FindYard(B.Attacker)), T.Type))
                || T.Position.X < YardMinX(BattleYard) || T.Position.Y < YardMinY(BattleYard) || T.Position.X > YardMinX(BattleYard) + YardWidth(BattleYard) || T.Position.Y > YardMinY(BattleYard) + YardHeight(BattleYard)) return Fail(TEXT("invalid or duplicate troop state"));
            if (!T.Target.IsEmpty() && !FindBuilding((*FindYard(B.Defender)), T.Target)) return Fail(TEXT("invalid troop target"));
            // Optional schema-2 addition: older saves resume ready to attack.
            if (TO->HasField(TEXT("attackCooldown")))
            {
                T.AttackCooldown = Number(TO, TEXT("attackCooldown"), -1);
                if (T.AttackCooldown < 0 || T.AttackCooldown > 60) return Fail(TEXT("invalid troop attack cooldown"));
            }
            T.TargetPosition = T.Position;
            if (!IsChampionTroop(T)) T.SpawnPosition = T.Position;
            if (!BYMHealingRules::IsHealer(T.Type) && TO->HasField(TEXT("healingFrame"))
                && !Integer(TO, TEXT("healingFrame"), 0, 1000000, T.HealFrame)) return Fail(TEXT("invalid saved support animation phase"));
            TroopIds.Add(T.Id); B.Troops.Add(MoveTemp(T));
        }
        if (!ReadHealing(B, O, Error)) return false;
        const FYard& DefendingYard = (*FindYard(B.Defender));
        const FArray* DefenderArray = nullptr;
        if (Schema >= 5 || O->HasField(TEXT("defenders")))
        {
            if (!O->TryGetArrayField(TEXT("defenders"), DefenderArray) || !DefenderArray || DefenderArray->Num() > 1024)
                return Fail(TEXT("missing or oversized Bunker defenders"));
            for (const TSharedPtr<FJsonValue>& DefenderValue : *DefenderArray)
            {
                if (!DefenderValue.IsValid() || DefenderValue->Type != EJson::Object) return Fail(TEXT("invalid defensive monster"));
                const FObject UnitObject = DefenderValue->AsObject(); FBunkerDefender Unit;
                bool bInfernoHousing = false;
                if (UnitObject->HasField(TEXT("infernoHousing")) && !UnitObject->TryGetBoolField(TEXT("infernoHousing"), bInfernoHousing)) return Fail(TEXT("invalid defender realm"));
                if (bInfernoHousing) { if (!ReadInfernoHousingDefender(UnitObject, B, DefendingYard, TroopIds, Error)) return false; continue; }
                Unit.Id = Str(UnitObject, TEXT("id")); Unit.Type = Str(UnitObject, TEXT("type")); Unit.Bunker = Str(UnitObject, TEXT("bunker"));
                Unit.Target = Str(UnitObject, TEXT("target")); Unit.TargetCreep = Str(UnitObject, TEXT("targetCreep"));
                if (!Str(UnitObject,TEXT("championId")).IsEmpty())
                {
                    const FMonsterDef* Definition = Monsters.Find(Unit.Type);
                    if (!Definition || !Integer(UnitObject,TEXT("level"),1,6,Unit.Level) || !ReadChampionTroop(Unit,UnitObject,Error)) return Fail(TEXT("invalid defensive champion metadata"));
                    Unit.HP=Number(UnitObject,TEXT("hp"),-1); Unit.AttackCooldown=Number(UnitObject,TEXT("attackCooldown"),-1);
                    Unit.Position=FVector2D(Number(UnitObject,TEXT("x"),-1),Number(UnitObject,TEXT("y"),-1)); Unit.TargetPosition=Unit.Position;
                    if (!IsChampionTroop(Unit) || !Unit.bChampionDefending || !Unit.Bunker.IsEmpty() || Unit.Id.IsEmpty() || TroopIds.Contains(Unit.Id)
                        || Unit.HP<0 || Unit.HP>UnitStats(Unit).HP || Unit.AttackCooldown<0 || Unit.AttackCooldown>60
                        || Unit.Position.X<YardMinX(BattleYard) || Unit.Position.Y<YardMinY(BattleYard) || Unit.Position.X>YardMinX(BattleYard)+YardWidth(BattleYard) || Unit.Position.Y>YardMinY(BattleYard)+YardHeight(BattleYard)) return Fail(TEXT("invalid defensive champion state"));
                    if (!Unit.TargetCreep.IsEmpty() && !B.Troops.ContainsByPredicate([&](const FTroop& T) { return T.Id == Unit.TargetCreep && (UnitGroundTarget(T) || Unit.Type == TEXT("G3")); })) return Fail(TEXT("invalid champion defender target"));
                    TroopIds.Add(Unit.Id); B.Defenders.Add(MoveTemp(Unit)); continue;
                }
                const FBuilding* HomeBunker = FindBuilding(DefendingYard, Unit.Bunker); const FMonsterDef* Definition = Monsters.Find(Unit.Type);
                Unit.HP = Number(UnitObject, TEXT("hp"), -1); Unit.AttackCooldown = Number(UnitObject, TEXT("attackCooldown"), -1);
                Unit.RetargetRemaining = Number(UnitObject, TEXT("retargetRemaining"), Schema >= 5 ? -1 : 0);
                Unit.Position = FVector2D(Number(UnitObject, TEXT("x"), -1), Number(UnitObject, TEXT("y"), -1));
                if (!HomeBunker || HomeBunker->Type != 22 || HomeBunker->Level <= 0 || !Definition || !BYMBunkerRules::IsAllowedSpecies(Unit.Type)
                    || Unit.Id.IsEmpty() || Unit.Id.Len() > 80 || TroopIds.Contains(Unit.Id)
                    || !Integer(UnitObject, TEXT("level"), 1, Definition->Levels.Num(), Unit.Level)
                    || Unit.Level > OwnedMonsterLevel(DefendingYard, Unit.Type)
                    || !UnitObject->TryGetBoolField(TEXT("returned"), Unit.bReturned) || !UnitObject->TryGetBoolField(TEXT("deathHandled"), Unit.bDeathHandled)
                    || Unit.HP < 0 || Unit.HP > MonsterStats(*Definition, Unit.Level).HP || Unit.AttackCooldown < 0 || Unit.AttackCooldown > 60
                    || Unit.RetargetRemaining < 0 || Unit.RetargetRemaining > 150.0 / 40.0
                    || !Str(UnitObject, TEXT("targetCreep")).IsEmpty()
                    || Unit.Position.X < YardMinX(BattleYard) || Unit.Position.Y < YardMinY(BattleYard) || Unit.Position.X > YardMinX(BattleYard) + YardWidth(BattleYard) || Unit.Position.Y > YardMinY(BattleYard) + YardHeight(BattleYard)
                    || (Unit.bDeathHandled != (Unit.HP <= 0)) || (Unit.bReturned && (Unit.HP <= 0 || !Unit.Target.IsEmpty() || HomeBunker->HP <= 0))
                    || (!Unit.Target.IsEmpty() && !B.Troops.ContainsByPredicate([&](const FTroop& Attacker)
                        { const FMonsterDef* TargetDefinition = Monsters.Find(Attacker.Type); return Attacker.Id == Unit.Target && TargetDefinition && (UnitGroundTarget(Attacker) || (Number(Child(UnitObject, TEXT("lab")), TEXT("level")) > 0 && (Unit.Type == TEXT("C5") || Unit.Type == TEXT("C12")))); })))
                    return Fail(TEXT("invalid defensive monster ownership or state"));
                if (!ReadChampionTroop(Unit, UnitObject, Error)) return false;
                Unit.TargetPosition = Unit.Position; Unit.State = Unit.bReturned ? TEXT("returned") : (Unit.HP <= 0 ? TEXT("dead") : TEXT("idle"));
                TroopIds.Add(Unit.Id); B.Defenders.Add(MoveTemp(Unit));
            }
        }
        for (const FTroop& Attacker : B.Troops) if (!Attacker.TargetCreep.IsEmpty()
            && !B.Defenders.ContainsByPredicate([&](const FBunkerDefender& Unit) { return Unit.Id == Attacker.TargetCreep; })) return Fail(TEXT("invalid attacker defender target"));
        for (const FBuilding& HomeBunker : DefendingYard.Buildings) if (!HomeBunker.bInferno && HomeBunker.Type == 22 && HomeBunker.HP > 0)
        {
            TMap<FString, int32> Alive;
            for (const FBunkerDefender& Unit : B.Defenders) if (Unit.Bunker == HomeBunker.Id && Unit.HP > 0) ++Alive.FindOrAdd(Unit.Type);
            for (const TPair<FString, int32>& Entry : Alive) if (Entry.Value > HomeBunker.Garrison.FindRef(Entry.Key)) return Fail(TEXT("defenders exceed their owned Bunker stock"));
        }
        const FArray* StateArray = nullptr;
        if (Schema >= 5 || O->HasField(TEXT("bunkers")))
        {
            if (!O->TryGetArrayField(TEXT("bunkers"), StateArray) || !StateArray || StateArray->Num() > 1000) return Fail(TEXT("missing or oversized Bunker release states"));
            for (const TSharedPtr<FJsonValue>& StateValue : *StateArray)
            {
                if (!StateValue.IsValid() || StateValue->Type != EJson::Object) return Fail(TEXT("invalid Bunker release entry"));
                const FObject StateObject = StateValue->AsObject(); const FString BuildingId = Str(StateObject, TEXT("id"));
                const FBuilding* HomeBunker = FindBuilding(DefendingYard, BuildingId); FBunkerState State;
                State.DoorFrame = Number(StateObject, TEXT("doorFrame"), -1); State.ReleaseRemaining = Number(StateObject, TEXT("releaseRemaining"), -1);
                State.State = Str(StateObject, TEXT("state")); State.StateStartedAt = Number(StateObject, TEXT("stateStartedAt"), -1);
                State.TargetRefreshRemaining = Number(StateObject, TEXT("targetRefreshRemaining"), Schema >= 5 ? -1 : 0);
                if (!HomeBunker || HomeBunker->Type != 22 || B.Bunkers.Contains(BuildingId)
                    || State.DoorFrame < 0 || State.DoorFrame > BYMBunkerRules::DoorFrames
                    || State.ReleaseRemaining < 0 || State.ReleaseRemaining > BYMBunkerRules::ReleaseIntervalSeconds + .000001
                    || State.StateStartedAt < 0 || State.StateStartedAt > Now + 86400
                    || State.TargetRefreshRemaining < 0 || State.TargetRefreshRemaining > 60.0 / 40.0
                    || (State.State != TEXT("closed") && State.State != TEXT("opening") && State.State != TEXT("open") && State.State != TEXT("closing"))
                    || (State.State == TEXT("closed") && State.DoorFrame != 0) || (State.State == TEXT("open") && State.DoorFrame != BYMBunkerRules::DoorFrames))
                    return Fail(TEXT("invalid Bunker door or release countdown"));
                const FArray* CachedTargets = nullptr;
                if (Schema >= 5 || StateObject->HasField(TEXT("targets")))
                {
                    if (!StateObject->TryGetArrayField(TEXT("targets"), CachedTargets) || !CachedTargets || CachedTargets->Num() > 3)
                        return Fail(TEXT("invalid Bunker cached targets"));
                    for (const TSharedPtr<FJsonValue>& TargetValue : *CachedTargets)
                    {
                        if (!TargetValue.IsValid() || TargetValue->Type != EJson::String) return Fail(TEXT("invalid Bunker cached target"));
                        const FString TargetId = TargetValue->AsString();
                        if (TargetId.IsEmpty() || State.Targets.Contains(TargetId)
                            || !B.Troops.ContainsByPredicate([&](const FTroop& Attacker)
                                { const FMonsterDef* Definition = Monsters.Find(Attacker.Type); return Attacker.Id == TargetId && Definition && UnitGroundTarget(Attacker); }))
                            return Fail(TEXT("invalid Bunker cached target ownership"));
                        State.Targets.Add(TargetId);
                    }
                }
                if (StateObject->HasField(TEXT("airTargets")))
                {
                    const FArray* Air = nullptr; if (!StateObject->TryGetArrayField(TEXT("airTargets"), Air) || !Air || Air->Num() > 3) return Fail(TEXT("invalid Bunker air target cache"));
                    for (const auto& Value : *Air)
                    {
                        if (!Value || Value->Type != EJson::String) return Fail(TEXT("invalid Bunker air identity")); const FString TargetId = Value->AsString();
                        if (State.AirTargets.Contains(TargetId) || !B.Troops.ContainsByPredicate([&](const FTroop& T){ const FMonsterDef* D = Monsters.Find(T.Type); return T.Id == TargetId && D && UnitAirTarget(T); })) return Fail(TEXT("invalid Bunker air ownership"));
                        State.AirTargets.Add(TargetId);
                    }
                }
                B.Bunkers.Add(BuildingId, State);
            }
        }
        for (const FBunkerDefender& Unit : B.Defenders) if (!IsChampionTroop(Unit) && !Unit.bInfernoHousing && !B.Bunkers.Contains(Unit.Bunker)) return Fail(TEXT("defender has no Bunker release state"));
        const FObject Cooldowns = Child(O, TEXT("defenseCooldown"));
        if (!Cooldowns.IsValid() || Cooldowns->Values.Num() > 1000) return Fail(TEXT("missing or invalid defense cooldowns"));
        const FYard& Defender = (*FindYard(B.Defender));
        for (const TPair<FString, TSharedPtr<FJsonValue>>& P : Cooldowns->Values)
        {
            const double Value = Number(Cooldowns, *P.Key, -1);
            if (!FindBuilding(Defender, P.Key) || Value < 0 || Value > 60) return Fail(TEXT("invalid defense cooldown"));
            B.DefenseCooldown.Add(P.Key, Value);
        }
        if (O->HasField(TEXT("defenseBursts")))
        {
            const FObject Bursts = Child(O, TEXT("defenseBursts"));
            if (!Bursts.IsValid() || Bursts->Values.Num() > 1000) return Fail(TEXT("invalid defense burst table"));
            for (const TPair<FString, TSharedPtr<FJsonValue>>& P : Bursts->Values)
            {
                const FBuilding* Building = FindBuilding(Defender, P.Key);
                const FObject State = Child(Bursts, *P.Key); FDefenseBurst Burst;
                if (!Building || Building->Type != 25 || !State.IsValid()) return Fail(TEXT("invalid burst defense identity"));
                const FLevel* L = Stats(*Building);
                Burst.Phase = Str(State, TEXT("phase")); Burst.Remaining = Number(State, TEXT("remaining"), -1);
                Burst.PhaseSeconds = Number(State, TEXT("phaseSeconds"), -1);
                if ((Burst.Phase != TEXT("idle") && Burst.Phase != TEXT("charging") && Burst.Phase != TEXT("active") && Burst.Phase != TEXT("cooling"))
                    || Burst.Remaining < 0 || Burst.PhaseSeconds < 0 || Burst.PhaseSeconds > 5 || Burst.Remaining > Burst.PhaseSeconds
                    || !L || !Integer(State, TEXT("shotsRemaining"), 0, L->BurstShots, Burst.ShotsRemaining)
                    || !Integer(State, TEXT("coolingStartFrame"), 32, 40, Burst.CoolingStartFrame)
                    || (Burst.Phase == TEXT("active") && Burst.ShotsRemaining == 0)) return Fail(TEXT("invalid defense burst state"));
                const bool bRest = Burst.Phase == TEXT("idle") || Burst.Phase == TEXT("active");
                const double ExpectedDuration = Burst.Phase == TEXT("charging") ? 32.0 / 40.0 : (55 - Burst.CoolingStartFrame) * 2.0 / 40.0;
                if ((bRest && (Burst.PhaseSeconds != 0 || Burst.Remaining != 0))
                    || (!bRest && FMath::Abs(Burst.PhaseSeconds - ExpectedDuration) > 0.000001)
                    || (Burst.Phase == TEXT("idle") && Burst.ShotsRemaining != 0)
                    || (Burst.Phase == TEXT("charging") && Burst.ShotsRemaining != L->BurstShots)
                    || !B.DefenseCooldown.Contains(P.Key)
                    || B.DefenseCooldown.FindRef(P.Key) > (Burst.Phase == TEXT("active") ? L->AttackInterval + 0.000001 : 0.000001))
                    return Fail(TEXT("inconsistent defense burst phase"));
                Burst.StartedAt = Now - FMath::Max(0.0, Burst.PhaseSeconds - Burst.Remaining);
                B.DefenseBursts.Add(P.Key, Burst);
            }
        }
        if (!ReadMapCombat(B, O, Error) || !ReadLabCombat(B, O, Error) || !ReadInfernoMonsters(B, O, Error) || !ReadCatapult(B, O, Error) || !ReadTraps(B, O, Error) || !ReadRailguns(B, O, Error) || !ReadChampionCombat(B, O, Error) || !ReadChaosCombat(B, O, Error) || !ReadInfernoTowerCombat(B, O, Error)) return false;
        if (!ReadInfernoHousing(B, O, Error) || !ValidateInfernoBattle(B, Error) || !ValidateInfernoMapBattle(B, Error)) return false;
        Engaged.Add(B.Attacker); Engaged.Add(B.Defender); const FString AttackerId = B.Attacker; Battles.Add(AttackerId, MoveTemp(B));
    }
    if (!ValidateInfernoSaveAssociations(Error) || !ValidateInfernoMapAssociations(Error) || !ValidateCarnageAssociations(Error) || !ValidateMissionGiftStock(Error)) return false;
    BotIds.Sort(); YardIds.Sort(); return true;
}

namespace BYMSim
{
    bool IsOperationalBuilding(int32 Type)
    {
        switch (Type)
        {
            case 1: case 2: case 3: case 4: case 5: case 6: case 8: case 9: case 10: case 11: case 12: case 13: case 14: case 15: case 16:
            case 17: case 18: case 20: case 21: case 22: case 23: case 24: case 25: case 26: case 51: case 114: case 116: case 117: case 118: case 119: case 127: case 128: case 129: case 130: case 132: case 133: case 134: return true;
            default: return false;
        }
    }
    bool IsOperationalMonster(const FString& Type)
    {
        if (Type.StartsWith(TEXT("IC"))) { const FString Digits = Type.Mid(2); return Digits.Len() == 1 && Digits.IsNumeric() && FCString::Atoi(*Digits) >= 1 && FCString::Atoi(*Digits) <= 8; }
        if (!Type.StartsWith(TEXT("C")) || Type.Len() > 3) return false;
        const FString Digits = Type.Mid(1); if (!Digits.IsNumeric()) return false;
        const int32 N = FCString::Atoi(*Digits);
        // Healers share the allied support path; event availability is checked per owner.
        return N >= 1 && N <= 19;
    }
}

bool FBYMSimulation::FImpl::HasDeployableReserves(const FBattle& B) const
{
    const FYard* Attacker = FindYard(B.Attacker);
    if (!Attacker || B.Deployed >= TroopLimit()) return false;
    if (const FChampion* C = ActiveChampion(*Attacker)) if (ChampionReason(*Attacker,C,TEXT("championDeploy")).IsEmpty()) return true;
    const int64 Remaining = FlingerCapacity(*Attacker) - FlingerUsed(B);
    for (const TPair<FString, int32>& Entry : Attacker->Army)
    {
        const FMonsterDef* M = Monsters.Find(Entry.Key);
        if (Entry.Value > 0 && M && IsOperationalMonster(Entry.Key) && MonsterStats(*Attacker, *M).Housing <= Remaining) return true;
    }
    return false;
}

FString FBYMSimulation::FImpl::MissingRequirements(const FYard& Y, const FLevel& L) const
{
    for (const FRequirement& R : L.Requirements)
    {
        if (R.Type == 999) { if (UnderHallLevel(Y) >= R.Level && R.Count <= 1) continue; return FString::Printf(TEXT("Requires Inferno Under Hall level %d."), R.Level); }
        if (CountOf(Y, R.Type, R.Level) >= R.Count) continue;
        const FBuildingDef* Required = BuildingDefinitions(Y).Find(R.Type);
        const FString Name = Required ? Required->Name : FString::Printf(TEXT("building %d"), R.Type);
        return FString::Printf(TEXT("Requires %d completed %s at level %d."), R.Count, *Name, R.Level);
    }
    return FString();
}

FString FBYMSimulation::FImpl::MissingResources(const FYard& Y, const FLevel& L) const
{
    TArray<FString> Missing;
    const TCHAR* InfernoNames[] = {TEXT("Bones"), TEXT("Coal"), TEXT("Sulfur"), TEXT("Magma")};
    for (int32 I = 0; I < 4; ++I)
    {
        const int64 Balance = L.bInfernoCost ? InfernoBalance(Y, I) : Y.Resource[I];
        if (Balance < L.Cost[I]) Missing.Add(FString::Printf(TEXT("%lld %s"), static_cast<long long>(L.Cost[I] - Balance), L.bInfernoCost ? InfernoNames[I] : Resources[I]));
    }
    return Missing.IsEmpty() ? FString() : TEXT("Need ") + FString::Join(Missing, TEXT(", ")) + TEXT(" more.");
}

FString FBYMSimulation::FImpl::BuildReason(const FYard& Y, const FBuildingDef& D) const
{
    if (!D.bBuildable || !IsOperationalBuilding(D.Id) || D.Id == 127 || (!Y.bInferno && (D.Id == 128 || D.Id == 129 || D.Id == 130 || D.Id == 132)) || (Y.bInferno && (D.Id == 133 || D.Id == 134))) return TEXT("This building is not available in this yard.");
    if (Busy(Y.Id)) return TEXT("Finish the current invasion or defense before constructing buildings.");
    if (D.Levels[0].SourceSeconds > 0 && ConstructionBusy(Y)) return TEXT("All workers are busy. Wait for a task to finish or hire a worker in the General Store.");
    if (Y.Buildings.Num() >= FMath::Clamp(GetDefault<UBYMSettings>()->MaxBuildingsPerYard, 1, 1000))
        return TEXT("This yard has reached the configured building limit.");
    const int32 Owned = CountOf(Y, D.Id), Allowed = QuantityLimit(Y, D);
    if (Owned >= Allowed)
    {
        const int32 Next = NextQuantityLevel(Y, D);
        return Next > 0 ? FString::Printf(TEXT("Town Hall level %d allows more %s (%d / %d built)."), Next, *D.Name, Owned, Allowed)
            : FString::Printf(TEXT("Maximum quantity reached for %s (%d / %d built)."), *D.Name, Owned, Allowed);
    }
    const FLevel& L = D.Levels[0];
    const FString Requirements = MissingRequirements(Y, L);
    return Requirements.IsEmpty() ? MissingResources(Y, L) : Requirements;
}

FString FBYMSimulation::FImpl::UpgradeReason(const FYard& Y, const FBuilding& B) const
{
    const FBuildingDef* D = this->Definition(B);
    const FLevel* L = Stats(B);
    if (!D || !L) return TEXT("Building data is unavailable.");
    if (B.Type == 127) return TEXT("The Inferno Cavern progresses through its emergence battles.");
    if (B.Level == 0 || HasWork(B) || B.bRepairing) return TEXT("Finish this building\'s construction, upgrade or repair first.");
    if (!D->Levels.IsValidIndex(B.Level)) return TEXT("This building is at its maximum level.");
    if (Busy(Y.Id)) return TEXT("Finish the current invasion or defense before upgrading.");
    const FString ChaosBusy = ChaosBuildingBusyReason(Y, B); if (!ChaosBusy.IsEmpty()) return ChaosBusy;
    if (B.Type == 116 && !Y.LabResearch.Type.IsEmpty() && Y.LabResearch.Building == B.Id) return TEXT("Finish or cancel Lab research before upgrading it.");
    if (B.Type == 8 && !Y.MonsterUnlock.Type.IsEmpty()) return TEXT("Finish or cancel the Locker unlock before upgrading it.");
    if (B.Type == 26 && AcademyBusy(Y, B.Id)) return TEXT("Finish or cancel this Academy's monster research before upgrading it.");
    if (B.HP < L->HP) return TEXT("Repair the building before upgrading it.");
    if (ConstructionBusy(Y)) return TEXT("All workers are busy. Wait for a task to finish or hire a worker in the General Store.");
    const FLevel& Next = D->Levels[B.Level];
    const FString Requirements = MissingRequirements(Y, Next);
    return Requirements.IsEmpty() ? MissingResources(Y, Next) : Requirements;
}

double FBYMSimulation::FImpl::WorkReadyAt(const FYard& Y, const FBuilding& B) const
{
    const FLevel* L = Stats(B);
    if (!L || !HasWork(B) || !BYMBuildingLifecycle::CanWork(B.HP, L->HP, B.bRepairing)) return 0.;
    double Arrival = Now;
    if (NeedsWorker(B))
    {
        const FWorker* W = Y.Workers.FindByPredicate([&](const FWorker& Entry) { return Entry.Task == B.Id && Entry.Job == B.JobId; });
        if (!W) return 0.; Arrival = FMath::Max(Now, W->ArrivalAt);
    }
    return Arrival + B.WorkRemaining;
}

double FBYMSimulation::FImpl::RepairReadyAt(const FBuilding& B) const
{
    const FLevel* L = Stats(B);
    return L && B.bRepairing ? Now + BYMEconomy::RepairDuration(RepairState(B, *L)) : 0.;
}

FString FBYMSimulation::FImpl::RepairReason(const FYard& Y, const FBuilding& B) const
{
    const FLevel* L = Stats(B);
    if (!L) return TEXT("Building data is unavailable.");
    if (Busy(Y.Id)) return TEXT("Repair buildings after the current battle.");
    if (B.HP >= L->HP) return TEXT("This building is already fully repaired.");
    if (B.bRepairing) return TEXT("Repair is already in progress.");
    return FString();
}

FString FBYMSimulation::FImpl::CancelWorkReason(const FYard& Y, const FBuilding& B) const
{
    const FLevel* L = Stats(B);
    if (!L || !HasWork(B)) return TEXT("This building has no construction or upgrade to cancel.");
    if (Busy(Y.Id)) return TEXT("Cancel building work after the current battle.");
    if (B.HP < L->HP || B.bRepairing) return TEXT("Fully repair this building before cancelling its work.");
    if (B.Level == 0 && B.Type == 14) return TEXT("The Town Hall cannot be removed.");
    // A migrated legacy queue can belong to unfinished construction. Preserve
    // its paid entries rather than orphaning them when removing the Hatchery.
    if (B.Level == 0 && Y.Queue.ContainsByPredicate([&B](const FTraining& Entry) { return Entry.Building == B.Id; }))
        return TEXT("Cancel this Hatchery's training queue before removing its construction.");
    return FString();
}

const FBuilding* FBYMSimulation::FImpl::PlannerBuilding(const FYard& Y) const
{
    // BUILDINGINFO exposes the original planner only on a completed, healthy
    // building 10. Return the available one deterministically even in older
    // saves containing more than the source quantity cap.
    const FBuilding* Result = nullptr;
    for (const FBuilding& B : Y.Buildings) if (B.Type == 10)
    {
        const FLevel* L = Stats(B);
        if (B.Level > 0 && !HasWork(B) && !B.bRepairing && L && B.HP >= L->HP
            && (!Result || B.Id < Result->Id)) Result = &B;
    }
    return Result;
}

FString FBYMSimulation::FImpl::PlannerReason(const FYard& Y) const
{
    if (IsMapSite(Y.Id)) return TEXT("Use the Yard Planner in your own home yard.");
    if (Busy(Y.Id)) return TEXT("Use the Yard Planner after the current battle finishes.");
    if (PlannerBuilding(Y)) return FString();
    if (Y.Buildings.ContainsByPredicate([](const FBuilding& B) { return B.Type == 10; }))
        return TEXT("Finish construction and fully repair your Yard Planner first.");
    return TEXT("Build a Yard Planner after reaching Town Hall level 3.");
}

FString FBYMSimulation::FImpl::MoveReason(const FYard& Y, const FBuilding& B) const
{
    const FLevel* L = Stats(B);
    if (!L) return TEXT("Building data is unavailable.");
    if (Busy(Y.Id)) return TEXT("Move buildings after the current battle.");
    if (B.Type == 9 && Y.JuicerJourneys.ContainsByPredicate([&](const FYard::FJuicerJourney& J) { return J.Building == B.Id; }))
        return TEXT("Wait for the reserved monsters to reach this Juicer before moving it.");
    if (HasWork(B)) return TEXT("Finish construction or upgrading before moving this building.");
    if (B.HP < L->HP || B.bRepairing) return TEXT("Fully repair this building before moving it.");
    return FString();
}

void FBYMSimulation::FImpl::WorkRefund(const FYard& Y, const FBuilding& B, int64 (&Refund)[4]) const
{
    for (int32 Resource = 0; Resource < 4; ++Resource) Refund[Resource] = 0;
    const FBuildingDef* D = this->Definition(B);
    if (!D || !HasWork(B) || !D->Levels.IsValidIndex(B.Level)) return;
    // BFOUNDATION.RecycleCost (level zero) / UpgradeCost: full source cost,
    // with BASE.Fund's storage cap. This is not completed-building recycling.
    const int64 Capacity = Storage(Y);
    for (int32 Resource = 0; Resource < 4; ++Resource)
        Refund[Resource] = FMath::Min<int64>(D->Levels[B.Level].Cost[Resource], FMath::Max<int64>(0, (D->Levels[B.Level].bInfernoCost ? InfernoCapacity(Y, Resource) : Capacity) - (D->Levels[B.Level].bInfernoCost ? InfernoBalance(Y, Resource) : Y.Resource[Resource])));
}

FObject FBYMSimulation::FImpl::BuildOptions(const FYard& Y) const
{
    FObject Options = Obj();
    for (const TPair<int32, FBuildingDef>& Entry : BuildingDefinitions(Y))
    {
        const FBuildingDef& D = Entry.Value;
        if (!D.bBuildable || !IsOperationalBuilding(D.Id) || D.Id == 127 || (!Y.bInferno && (D.Id == 128 || D.Id == 129 || D.Id == 130 || D.Id == 132)) || (Y.bInferno && (D.Id == 133 || D.Id == 134))) continue;
        FObject Option = Obj();
        const int32 Owned = CountOf(Y, D.Id), Allowed = QuantityLimit(Y, D);
        const FString Reason = BuildReason(Y, D);
        Option->SetNumberField(TEXT("owned"), Owned); Option->SetNumberField(TEXT("limit"), Allowed);
        Option->SetNumberField(TEXT("available"), FMath::Max(0, Allowed - Owned));
        Option->SetBoolField(TEXT("canBuild"), Reason.IsEmpty()); Option->SetStringField(TEXT("reason"), Reason);
        Option->SetObjectField(TEXT("costs"), ResourceObject(D.Levels[0].Cost));
        Option->SetStringField(TEXT("resourceDomain"), D.bInfernoCost ? TEXT("inferno") : TEXT("overworld"));
        Option->SetNumberField(TEXT("time"), StoreBuildDuration(Y,D.Levels[0].Seconds));
        Option->SetBoolField(TEXT("requirementsMet"), RequirementsMet(Y, D.Levels[0]));
        Option->SetBoolField(TEXT("affordable"), CanAfford(Y, D.Levels[0]));
        Option->SetNumberField(TEXT("nextTownHallLevel"), NextQuantityLevel(Y, D));
        if (Traps.Contains(D.Id)) Option->SetObjectField(TEXT("trap"), TrapJSON(D.Id, TEXT("unplaced")));
        if (D.Id == BYMRailgunRules::BuildingType) Option->SetObjectField(TEXT("railgun"), RailgunJSON(1));
        Options->SetObjectField(FString::FromInt(D.Id), Option);
    }
    return Options;
}

FString FBYMSimulation::FImpl::UnlockReason(const FYard& Y, const FMonsterDef& D) const
{
    if (!MonsterInYard(Y, D.Id) || !IsOperationalMonster(D.Id) || (D.bSourceBlocked && !(D.Id == TEXT("C16") && CarnageVorgAvailable(Y))) || D.bSourceFake) return Y.bInferno ? TEXT("This monster is not available from the Strongbox.") : TEXT("This monster is not available from the original Locker.");
    if (MonsterLevel(Y, D.Id) > 0) return TEXT("This monster is already unlocked.");
    if (Busy(Y.Id)) return TEXT("Finish the current invasion or defense before unlocking monsters.");
    if (!Y.MonsterUnlock.Type.IsEmpty()) return Y.bInferno ? TEXT("The Strongbox is already unlocking a monster.") : TEXT("The Monster Locker is already unlocking a monster.");
    // CREATURELOCKER.Show/Start also have a registered front-page path. Their
    // completed-level and unlock gates do not require full health or idle work.
    if (AttainedLevel(Y, 8) < D.RequiredLevel) return FString::Printf(TEXT("Requires a completed %s at level %d."), Y.bInferno ? TEXT("Strongbox") : TEXT("Monster Locker"), D.RequiredLevel);
    if (Y.Resource[2] < D.UnlockPutty) return FString::Printf(TEXT("Need %lld more %s."), static_cast<long long>(D.UnlockPutty - Y.Resource[2]), Y.bInferno ? TEXT("Sulfur") : TEXT("Putty"));
    return FString();
}

FString FBYMSimulation::FImpl::ResearchReason(const FYard& Y, const FMonsterDef& D) const
{
    if (!MonsterInYard(Y, D.Id) || !IsOperationalMonster(D.Id) || (D.bSourceBlocked && !(D.Id == TEXT("C16") && CarnageVorgAvailable(Y))) || D.bSourceFake) return Y.bInferno ? TEXT("This monster is not available from the Infernal Academy.") : TEXT("This monster is not available from the original Academy.");
    const int32 Level = MonsterLevel(Y, D.Id);
    if (Level < 1) return Y.bInferno ? TEXT("Unlock this monster in the Strongbox first.") : TEXT("Unlock this monster in the Monster Locker first.");
    if (!D.Research.IsValidIndex(Level - 1)) return TEXT("This monster has reached its maximum research level.");
    if (Busy(Y.Id)) return TEXT("Finish the current invasion or defense before starting research.");
    if (Y.MonsterResearch.ContainsByPredicate([&D](const FMonsterJob& Job) { return Job.Type == D.Id; })) return TEXT("This monster is already being researched.");
    const FMonsterResearchDef& R = D.Research[Level - 1];
    if (!ResearchAcademy(Y, R.AcademyLevel)) return FString::Printf(TEXT("Requires a free, completed %s at level %d."), Y.bInferno ? TEXT("Infernal Academy") : TEXT("Monster Academy"), R.AcademyLevel);
    if (Y.Resource[2] < R.Putty) return FString::Printf(TEXT("Need %lld more %s."), static_cast<long long>(R.Putty - Y.Resource[2]), Y.bInferno ? TEXT("Sulfur") : TEXT("Putty"));
    return FString();
}

int32 FBYMSimulation::FImpl::MaxTrainCount(const FYard& Y, const FMonsterDef& D, const FString& Building) const
{
    if (!MonsterInYard(Y, D.Id) || !IsOperationalMonster(D.Id) || D.bSourceFake || MonsterLevel(Y, D.Id) < 1 || Busy(Y.Id)) return 0;
    const FBuilding* B = SelectHatchery(Y, D, Building); if (!B) return 0;
    const FMonsterStats& S = MonsterStats(Y, D);
    const int64 GooLimit = S.Goo > 0 ? Y.Resource[3] / (S.Goo * TrainingScale(Y)) : 100;
    return static_cast<int32>(FMath::Max<int64>(0, FMath::Min<int64>(100, FMath::Min<int64>(GooLimit, HatcherySpace(Y, *B, D.Id)))));
}

FString FBYMSimulation::FImpl::TrainReason(const FYard& Y, const FMonsterDef& D, const FString& Building) const
{
    if (!MonsterInYard(Y, D.Id) || !IsOperationalMonster(D.Id) || D.bSourceFake) return TEXT("This monster cannot be hatched here.");
    if (MonsterLevel(Y, D.Id) < 1) return Y.bInferno ? TEXT("Unlock this monster in the Strongbox first.") : TEXT("Unlock this monster in the Monster Locker first.");
    if (Busy(Y.Id)) return Y.bInferno ? TEXT("Finish the current invasion or defense before editing Incubator queues.") : TEXT("Finish the current invasion or defense before editing Hatchery queues.");
    const FBuilding* B = SelectHatchery(Y, D, Building);
    if (!B) return Building.IsEmpty() ? (Y.bInferno ? TEXT("No completed, healthy Incubator has queue space.") : TEXT("No completed, healthy Hatchery has queue space.")) : (Y.bInferno ? TEXT("That Incubator does not belong to your yard.") : TEXT("That Hatchery does not belong to your yard."));
    if (B->Type == 16)
    {
        const FString Reason = ControlCenterReason(Y); if (!Reason.IsEmpty()) return Reason;
        if (ControlCenterSpace(Y, D.Id) < 1) return TEXT("The Control Center has seven full queue groups.");
        if (Y.Resource[3] < MonsterStats(Y, D).Goo * TrainingScale(Y)) return Y.bInferno ? TEXT("Not enough Magma.") : TEXT("Not enough Goo.");
        return FString();
    }
    const FString Pause = HatcheryPauseReason(*B);
    if (Pause == TEXT("construction")) return Y.bInferno ? TEXT("Complete this Incubator first.") : TEXT("Complete this Hatchery first.");
    if (Pause == TEXT("upgrading")) return Y.bInferno ? TEXT("Wait for this Incubator upgrade to finish.") : TEXT("Wait for this Hatchery upgrade to finish.");
    const FLevel* L = Stats(*B);
    if (!L || B->HP < L->HP || B->bRepairing) return Y.bInferno ? TEXT("Fully repair this Incubator before adding new monsters to its queue.") : TEXT("Fully repair this Hatchery before adding new monsters to its queue.");
    if (HatcherySpace(Y, *B, D.Id) < 1) return Y.bInferno ? TEXT("This Incubator queue is full.") : TEXT("This Hatchery queue is full.");
    if (Y.Resource[3] < MonsterStats(Y, D).Goo * TrainingScale(Y)) return Y.bInferno ? TEXT("Not enough Magma.") : TEXT("Not enough Goo.");
    return FString();
}

FObject FBYMSimulation::FImpl::MonsterStatsJSON(const FMonsterDef& D, int32 Level, int32 PriceScale) const
{
    const FMonsterStats& S = MonsterStats(D, Level); FObject O = Obj();
    O->SetNumberField(TEXT("level"), FMath::Clamp(Level, 1, D.Levels.Num()));
    O->SetNumberField(TEXT("hp"), S.HP); O->SetNumberField(TEXT("damage"), S.Damage);
    O->SetNumberField(TEXT("speed"), S.SourceSpeed); O->SetNumberField(TEXT("range"), S.SourceRange);
    O->SetNumberField(TEXT("housing"), S.Housing); O->SetNumberField(TEXT("goo"), static_cast<double>(S.Goo * PriceScale));
    O->SetNumberField(TEXT("time"), FMath::Clamp(S.Seconds * TrainingMultiplier() * PriceScale, 1.0, 86400.0));
    O->SetNumberField(TEXT("targetGroup"), S.TargetGroup); return O;
}

FObject FBYMSimulation::FImpl::MonsterOptions(const FYard& Y) const
{
    FObject Options = Obj();
    for (const TPair<FString, FMonsterDef>& Entry : Monsters)
    {
        const FMonsterDef& D = Entry.Value; if (!MonsterInYard(Y, D.Id) || !IsOperationalMonster(D.Id)) continue;
        FObject O = Obj(); const int32 Level = MonsterLevel(Y, D.Id);
        O->SetBoolField(TEXT("sourceBlocked"), D.bSourceBlocked && !(D.Id == TEXT("C16") && CarnageVorgAvailable(Y))); O->SetBoolField(TEXT("sourceFake"), D.bSourceFake);
        const FString UnlockError = UnlockReason(Y, D), ResearchError = ResearchReason(Y, D), TrainError = TrainReason(Y, D);
        O->SetBoolField(TEXT("unlocked"), Level > 0); O->SetNumberField(TEXT("level"), Level);
        O->SetNumberField(TEXT("maxLevel"), D.Levels.Num()); O->SetNumberField(TEXT("available"), Y.Army.FindRef(D.Id));
        O->SetBoolField(TEXT("canUnlock"), UnlockError.IsEmpty()); O->SetStringField(TEXT("unlockReason"), UnlockError);
        O->SetNumberField(TEXT("unlockCost"), static_cast<double>(D.UnlockPutty));
        O->SetNumberField(TEXT("unlockSeconds"), FMath::Clamp(D.UnlockSeconds * ProgressionMultiplier(), 1.0, 31536000.0));
        O->SetNumberField(TEXT("unlockReadyAt"), Y.MonsterUnlock.Type == D.Id ? Y.MonsterUnlock.ReadyAt : 0);
        O->SetNumberField(TEXT("requiredLockerLevel"), D.RequiredLevel);
        O->SetBoolField(TEXT("canResearch"), ResearchError.IsEmpty()); O->SetStringField(TEXT("researchReason"), ResearchError);
        const FMonsterResearchDef* R = D.Research.IsValidIndex(Level - 1) ? &D.Research[Level - 1] : nullptr;
        O->SetNumberField(TEXT("researchCost"), R ? static_cast<double>(R->Putty) : 0);
        O->SetNumberField(TEXT("researchSeconds"), R ? FMath::Clamp(R->Seconds * ProgressionMultiplier(), 1.0, 31536000.0) : 0);
        O->SetNumberField(TEXT("requiredAcademyLevel"), R ? R->AcademyLevel : 0);
        const FMonsterJob* Job = Y.MonsterResearch.FindByPredicate([&D](const FMonsterJob& J) { return J.Type == D.Id; });
        O->SetNumberField(TEXT("researchReadyAt"), Job ? Job->ReadyAt : 0);
        const FBuilding* Academy = R ? ResearchAcademy(Y, R->AcademyLevel) : nullptr;
        O->SetStringField(TEXT("researchBuilding"), Job ? Job->Building : (Academy ? Academy->Id : FString()));
        O->SetBoolField(TEXT("canTrain"), TrainError.IsEmpty()); O->SetStringField(TEXT("trainReason"), TrainError);
        O->SetNumberField(TEXT("maxTrainCount"), MaxTrainCount(Y, D));
        FObject CurrentStats = MonsterStatsJSON(D, FMath::Max(1, Level));
        CurrentStats->SetNumberField(TEXT("goo"), static_cast<double>(MonsterStats(Y, D).Goo * TrainingScale(Y)));
        CurrentStats->SetNumberField(TEXT("time"), FMath::Clamp(MonsterStats(Y, D).Seconds * TrainingMultiplier() * TrainingScale(Y), 1., 86400.));
        O->SetObjectField(TEXT("currentStats"), CurrentStats);
        O->SetObjectField(TEXT("nextStats"), R ? MonsterStatsJSON(D, R->ToLevel, TrainingScale(Y)) : Obj());
        Options->SetObjectField(D.Id, O);
    }
    return Options;
}

int32 FBYMSimulation::FImpl::BunkerUsed(const FYard& Y, const FBuilding& Building) const
{
    int64 Used = 0;
    for (const TPair<FString, int32>& Entry : Building.Garrison)
    {
        const FMonsterDef* Monster = Monsters.Find(Entry.Key);
        if (Monster) Used += static_cast<int64>(FMath::Max(0, Entry.Value)) * MonsterStats(Y, *Monster).Housing;
    }
    return static_cast<int32>(FMath::Min<int64>(Used, MAX_int32));
}

FString FBYMSimulation::FImpl::BunkerManageReason(const FYard& Y, const FBuilding& Building) const
{
    if (Building.Type != 22) return TEXT("Choose a Monster Bunker in your own yard.");
    if (Busy(Y.Id)) return TEXT("Manage your Bunker after the battle finishes.");
    if (Building.Level <= 0) return TEXT("Finish constructing this Monster Bunker first.");
    if (HasWork(Building)) return TEXT("Finish upgrading this Monster Bunker first.");
    const FLevel* Level = Stats(Building);
    if (!Level || Building.bRepairing || Building.HP < Level->HP) return TEXT("Fully repair this Monster Bunker first.");
    return FString();
}

FArray FBYMSimulation::FImpl::BunkersJSON(const FYard& Y) const
{
    FArray Result;
    TArray<FString> Types; Monsters.GetKeys(Types); Types.Sort();
    for (const FBuilding& Building : Y.Buildings) if (Building.Type == 22)
    {
        FObject Item = Obj(), Garrison = Obj();
        const int32 Capacity = BYMBunkerRules::Capacity(Building.Level), Used = BunkerUsed(Y, Building);
        const FString Reason = BunkerManageReason(Y, Building);
        Item->SetStringField(TEXT("building"), Building.Id); Item->SetNumberField(TEXT("capacity"), Capacity);
        Item->SetNumberField(TEXT("used"), Used); Item->SetNumberField(TEXT("range"), BYMBunkerRules::TriggerRangePixels(Building.Level));
        Item->SetBoolField(TEXT("canManage"), Reason.IsEmpty()); Item->SetStringField(TEXT("reason"), Reason);
        for (const TPair<FString, int32>& Entry : Building.Garrison) if (Entry.Value > 0) Garrison->SetNumberField(Entry.Key, Entry.Value);
        Item->SetObjectField(TEXT("monsters"), Garrison);
        FArray Options;
        for (const FString& Type : Types) if (BYMBunkerRules::IsAllowedSpecies(Type))
        {
            const FMonsterDef& Definition = Monsters.FindChecked(Type); const FMonsterStats& StatsForType = MonsterStats(Y, Definition);
            const int32 Ready = Y.Army.FindRef(Type), Stored = Building.Garrison.FindRef(Type);
            int32 Maximum = FMath::Min(Ready, FMath::Max(0, Capacity - Used) / StatsForType.Housing);
            while (Maximum > 0 && BYMBunkerRules::TransferCost(StatsForType.Goo, Maximum) > Y.Resource[2]) --Maximum;
            FString TransferReason = Reason;
            if (TransferReason.IsEmpty() && OwnedMonsterLevel(Y, Type) <= 0) TransferReason = TEXT("Unlock this monster first.");
            if (TransferReason.IsEmpty() && Ready <= 0) TransferReason = TEXT("Train this monster in your Hatchery first.");
            if (TransferReason.IsEmpty() && Capacity - Used < StatsForType.Housing) TransferReason = TEXT("This Bunker does not have enough space.");
            if (TransferReason.IsEmpty() && Maximum <= 0) TransferReason = TEXT("Not enough Putty for this transfer.");
            FString DismissReason = Reason;
            if (DismissReason.IsEmpty() && Stored <= 0) DismissReason = TEXT("This monster is not in this Bunker.");
            FObject Option = Obj(); Option->SetStringField(TEXT("type"), Type);
            Option->SetNumberField(TEXT("ready"), Ready); Option->SetNumberField(TEXT("stored"), Stored);
            Option->SetNumberField(TEXT("housing"), StatsForType.Housing); Option->SetNumberField(TEXT("sourceGoo"), static_cast<double>(StatsForType.Goo));
            Option->SetNumberField(TEXT("maxTransfer"), TransferReason.IsEmpty() ? Maximum : 0);
            Option->SetBoolField(TEXT("canTransfer"), TransferReason.IsEmpty()); Option->SetStringField(TEXT("transferReason"), TransferReason);
            Option->SetBoolField(TEXT("canDismiss"), DismissReason.IsEmpty()); Option->SetStringField(TEXT("dismissReason"), DismissReason);
            const FBuilding* Machine = Juicer(Y);
            const FString JuiceError = DismissReason.IsEmpty() ? JuicerReason(Y) : DismissReason;
            Option->SetBoolField(TEXT("canJuice"), JuiceError.IsEmpty()); Option->SetStringField(TEXT("juiceReason"), JuiceError);
            Option->SetNumberField(TEXT("maxJuiceCount"), JuiceError.IsEmpty() ? FMath::Min(Stored, 1000 - Y.JuicerJourneys.Num()) : 0);
            Option->SetNumberField(TEXT("gooPerMonster"), Machine ? static_cast<double>((StatsForType.Goo * (40 + 20 * FMath::Clamp(Machine->Level, 1, 3)) + 99) / 100) : 0);
            Options.Add(MakeShared<FJsonValueObject>(Option));
        }
        Item->SetArrayField(TEXT("options"), Options); Result.Add(MakeShared<FJsonValueObject>(Item));
    }
    return Result;
}

#include "BYMSimulationAdminActivity.inl"

FString FBYMSimulation::FImpl::ExecuteInternal(const FString& Id, const FString& Op, const FObject& P)
{
    FYard* Y = FindYard(Id); if (!Y) return Reply(false, TEXT("This session has no server-owned yard."));
    if (IsMapSite(Id) || IsCarnageYard(Id) || (Y->bInferno && Y->OwnerId.IsEmpty())) return Reply(false, TEXT("Use an authenticated owned yard."));
    const FString BeginnerReason = BeginnerCommandReason(*Y, Op, P);
    if (!BeginnerReason.IsEmpty()) return Reply(false, BeginnerReason);
    Advance(*Y);
    if (const FBattle* Active = Battles.Find(Id)) if (Active->CarnageStage && !CarnageBattleActive(*Active))
    { const bool Contested = Active->Deployed > 0 || Active->CatapultUsed != 0 || !Active->Chaos.Id.IsEmpty(); EndBattle(Id, false, TEXT("The host-calendar event has ended."), Contested); return Reply(false, TEXT("Creature Carnage has ended on the host calendar. Return home.")); }
    FString EventReply; if (ExecuteCarnage(*Y, Op, P, EventReply)) return EventReply;
    FString InfernoReply; if (ExecuteInfernoMap(*Y, Op, P, InfernoReply) || ExecuteInferno(*Y, Op, P, InfernoReply)) return InfernoReply;
    if (Op == TEXT("chaosDeploy")) return ExecuteChaosDeploy(*Y, P);
    if (Op.StartsWith(TEXT("chaos"))) return ExecuteChaos(*Y, Op, P);
    if (Op.StartsWith(TEXT("champion"))) return ExecuteChampion(*Y, Op, P);
    if (Op == TEXT("recycleTrap")) return ExecuteRecycleTrap(*Y, P);
    if (Op == TEXT("recycleBuilding")) return ExecuteRecycleBuilding(*Y, P);
    if (Op == TEXT("labStart") || Op == TEXT("labInstant") || Op == TEXT("labFinish") || Op == TEXT("labCancel")) return ExecuteLab(*Y, Op, P);
    if (Op == TEXT("catapultArm") || Op == TEXT("catapultFire") || Op == TEXT("catapultCancel")) return ExecuteCatapult(*Y, Op, P);
    if (Op.StartsWith(TEXT("map"))) return ExecuteMap(*Y, Op, P);
    if (Op == TEXT("inspect") && IsMapSite(Str(P, TEXT("target")))) return Reply(false, TEXT("Select territory through the World Map."));
    if (Op == TEXT("inspect")) return (Yards.Contains(Str(P, TEXT("target"))) || (Str(P, TEXT("target")) == InfernoYardId(Id) && InfernoUnlocked(*Y))) ? Reply(true, TEXT("Yard found.")) : Reply(false, TEXT("That yard does not exist."));
    if (Op == TEXT("retreat"))
    {
        if (!Battles.Contains(Id)) return Reply(false, TEXT("You are not invading a yard."));
        const bool bContested = Battles.FindChecked(Id).Deployed > 0 || Battles.FindChecked(Id).CatapultUsed != 0 || !Battles.FindChecked(Id).Chaos.Id.IsEmpty();
        EndBattle(Id, false, bContested ? TEXT("Attacker retreated") : TEXT("Scouting cancelled"), bContested);
        FObject Response = Obj(); Response->SetBoolField(TEXT("ok"), true); Response->SetStringField(TEXT("message"), TEXT("Returned home. Deployed monsters are consumed by the battle."));
        Response->SetStringField(TEXT("viewYardId"), Y->bInferno ? Y->Id : FString()); return Encode(Response);
    }
    if (Op == TEXT("invade"))
    {
        const FString Target = Str(P, TEXT("target")); FYard* D = Yards.Find(Target);
        if (!D || Target == Id) return Reply(false, TEXT("Choose another player or rival yard."));
        if (IsMapSite(Target) || MapParticipant(Y->Id) || MapParticipant(D->Id) || MapGate(*Y).IsEmpty() || MapGate(*D).IsEmpty()) return Reply(false, TEXT("Use the World Map attack confirmation for this territory and its distance cost."));
        if (Busy(Id) || Busy(InfernoYardId(Id)) || Busy(Target) || Busy(InfernoYardId(Target))) return Reply(false, TEXT("One of these players already has a yard in battle."));
        if (D->ShieldUntil > Now) return Reply(false, TEXT("This yard is protected by a defense shield."));
        if (Battles.Num() >= BattleLimit()) return Reply(false, TEXT("All battle slots are busy. Try again shortly."));
        if ((ArmyCount(*Y) < 1 && AttainedLevel(*Y, 51) < 1 && (!ActiveChampion(*Y) || ActiveChampion(*Y)->HP <= 0)) || LevelOf(*Y, 5) < 1) return Reply(false, TEXT("Train an army and repair or complete your Flinger before invading."));
        Advance(*D);
        const FBuilding* Town = D->Buildings.FindByPredicate([](const FBuilding& B) { return B.Type == 14; });
        if (!Town || Town->HP <= 0) return Reply(false, TEXT("This yard is rebuilding its destroyed Town Hall."));
        double ShieldConsent=0.; if (!ReadShieldConsent(*Y,P,ShieldConsent)) return Reply(false,TEXT("Protection has changed. Confirm the current shield before invading."));
        FBattle B; B.ShieldConsentUntil=ShieldConsent; B.Id = NewId(); B.Attacker = Id; B.Defender = Target; B.StartedAt = Now; B.SimulatedAt = Now; B.EndsAt = Now + BattleSeconds(); B.InitialBuildingHP = 0; B.CatapultLevel = FMath::Clamp(AttainedLevel(*Y, 51), 0, 4);
        for (const FBuilding& Building : D->Buildings) if (Building.HP > 0 && IsCombatObjective(Building)) { B.InitialBuildingHP += Building.HP; ++B.InitialBuildings; }
        InitializeChampionDefense(B, *D);
        Battles.Add(Id, MoveTemp(B));
        ReportBattleStart(Battles.FindChecked(Id));
        return Reply(true, TEXT("Invasion ready. Select monsters and deploy on the marked outer edge before the battle timer ends."));
    }
    if (Op == TEXT("deploy"))
    {
        FBattle* B = Battles.Find(Id); if (!B) return Reply(false, TEXT("Start an invasion first."));
        FYard* D = FindYard(B->Defender); if (!D) return Reply(false, TEXT("Defending yard is unavailable."));
        const FString Type = Str(P, TEXT("type")); const FMonsterDef* M = Monsters.Find(Type); int32 Count = 0, X = 0, PosY = 0;
        if (!M || !IsOperationalMonster(Type) || !Integer(P, TEXT("count"), 1, 100, Count) || !Integer(P, TEXT("x"), YardMinX(*D), YardMinX(*D) + YardWidth(*D) - 1, X) || !Integer(P, TEXT("y"), YardMinY(*D), YardMinY(*D) + YardHeight(*D) - 1, PosY)) return Reply(false, TEXT("Invalid deployment type, count, or coordinates."));
        const FMonsterStats& S = MonsterStats(*Y, *M);
        if (B->EndsAt <= Now) return Reply(false, TEXT("The invasion timer has ended. Return home or choose another rival."));
        if (X >= YardMinX(*D) + 3 && PosY >= YardMinY(*D) + 3 && X < YardMinX(*D) + YardWidth(*D) - 3 && PosY < YardMinY(*D) + YardHeight(*D) - 3) return Reply(false, TEXT("Deploy within the outer three cells of the yard."));
        if (Y->Army.FindRef(Type) < Count || B->Deployed + Count > TroopLimit()) return Reply(false, TEXT("Not enough monsters, or this battle has reached its troop limit."));
        const int64 Capacity = FlingerCapacity(*Y), Used = FlingerUsed(*B);
        if (Used + static_cast<int64>(Count) * S.Housing > Capacity) return Reply(false, TEXT("Upgrade your Flinger for a larger invasion force."));
        for (const FBuilding& F : D->Buildings) if (F.HP > 0)
            for (int32 I = 0; I < Count; ++I)
                if (InsideCombat(F, FVector2D(X + 0.25 + (I % 3) * 0.2, PosY + 0.25 + ((I / 3) % 3) * 0.2))) return Reply(false, TEXT("The deployment cell is blocked by a building."));
        const FString ConsentError=ShieldConsentReason(*Y,*B,P); if (!ConsentError.IsEmpty()) return Reply(false,ConsentError);
        Y->Army.FindChecked(Type) -= Count; BreakAttackProtection(*Y,*B);
        for (int32 I = 0; I < Count; ++I)
        {
            FTroop T; T.Id = NewId(); T.Type = Type; T.Level = FMath::Max(1, MonsterLevel(*Y, Type)); T.HP = S.HP;
            T.Position = FVector2D(X + 0.25 + (I % 3) * 0.2, PosY + 0.25 + ((I / 3) % 3) * 0.2);
            T.SpawnPosition = T.Position; T.HealFrame = static_cast<int32>(GetTypeHash(T.Id) % 1000);
            InitializeLabTroop(T, Y->MonsterPowers.FindRef(Type)); B->bHasLabCombat |= T.LabLevel > 0;
            T.TargetPosition = T.Position; T.DeployedAt = B->SimulatedAt; B->Troops.Add(MoveTemp(T));
        }
        B->Deployed += Count;
        return Reply(true, TEXT("Monsters deployed. The host is resolving movement, defenses, and damage."));
    }
    if (HandlesEconomyCommand(Op)) return ExecuteEconomy(*Y, Op, P);
    if (Busy(Id)) return Reply(false, TEXT("Your yard is in a battle. Building, training, collecting, and repairs resume when it finishes."));
    if (Op == TEXT("missionClaim")) return ClaimMission(*Y, P);
    if (Op == TEXT("hccFinish") || Op == TEXT("juice") || Op == TEXT("bunkerJuice"))
        return ExecuteMonsterManagement(*Y, Op, P);
    if (Op == TEXT("bunkerTransfer") || Op == TEXT("bunkerDismiss"))
    {
        FBuilding* Bunker = FindBuilding(*Y, Str(P, TEXT("building")));
        if (!Bunker || Bunker->Type != 22) return Reply(false, TEXT("Choose a Monster Bunker in your own yard."));
        const FString Reason = BunkerManageReason(*Y, *Bunker); if (!Reason.IsEmpty()) return Reply(false, Reason);
        if (Op == TEXT("bunkerDismiss"))
        {
            if (Juicer(*Y)) return Reply(false, TEXT("This yard has a Monster Juicer. Review its conversion offer before removing Bunker monsters."));
            const FString Type = Str(P, TEXT("type")); int32 Count = 0, Expected = 0;
            if (!BYMBunkerRules::IsAllowedSpecies(Type) || !Integer(P, TEXT("count"), 1, 100000, Count)
                || !Integer(P, TEXT("expectedStored"), 1, 100000, Expected) || Bunker->Garrison.FindRef(Type) != Expected || Count > Expected)
                return Reply(false, TEXT("That Bunker roster changed. Refresh it before removing monsters."));
            Bunker->Garrison.FindChecked(Type) -= Count;
            if (Bunker->Garrison.FindRef(Type) == 0) Bunker->Garrison.Remove(Type);
            return Reply(true, TEXT("Monsters removed from the Bunker. No resources or army units are returned."));
        }
        TMap<FString, int32> Selection;
        if (P->HasField(TEXT("selection")))
        {
            const FObject Requested = Child(P, TEXT("selection"));
            if (!Requested || Requested->Values.Num() < 1 || Requested->Values.Num() > 14 || P->HasField(TEXT("type")) || P->HasField(TEXT("count")))
                return Reply(false, TEXT("Choose a valid group of monsters to transfer."));
            for (const TPair<FString, TSharedPtr<FJsonValue>>& Entry : Requested->Values)
            {
                int32 Count = 0;
                if (!BYMBunkerRules::IsAllowedSpecies(Entry.Key) || !Integer(Requested, *Entry.Key, 1, 100000, Count))
                    return Reply(false, TEXT("This monster or transfer quantity is not allowed in an ordinary Bunker."));
                Selection.Add(Entry.Key, Count);
            }
        }
        else
        {
            const FString Type = Str(P, TEXT("type")); int32 Count = 0;
            if (!BYMBunkerRules::IsAllowedSpecies(Type) || !Integer(P, TEXT("count"), 1, 100000, Count))
                return Reply(false, TEXT("Choose a supported monster and a valid transfer quantity."));
            Selection.Add(Type, Count);
        }
        int64 Space = 0, Putty = 0;
        for (const TPair<FString, int32>& Entry : Selection)
        {
            const FMonsterDef* Definition = Monsters.Find(Entry.Key);
            if (!Definition || OwnedMonsterLevel(*Y, Entry.Key) <= 0 || Y->Army.FindRef(Entry.Key) < Entry.Value)
                return Reply(false, TEXT("The selected ready monsters are no longer available."));
            const FMonsterStats& S = MonsterStats(*Y, *Definition);
            Space += static_cast<int64>(S.Housing) * Entry.Value;
            Putty += BYMBunkerRules::TransferCost(S.Goo, Entry.Value);
        }
        if (Space + BunkerUsed(*Y, *Bunker) > BYMBunkerRules::Capacity(Bunker->Level)) return Reply(false, TEXT("The selected monsters exceed this Bunker's remaining space."));
        if (Putty > Y->Resource[2]) return Reply(false, TEXT("Not enough Putty for the selected transfer."));
        // Validate the complete mixed selection before changing any wallet or
        // roster. Each species rounds its original transfer fee once.
        Y->Resource[2] -= Putty;
        for (const TPair<FString, int32>& Entry : Selection)
        { Y->Army.FindChecked(Entry.Key) -= Entry.Value; Bunker->Garrison.FindOrAdd(Entry.Key) += Entry.Value; }
        return Reply(true, TEXT("Monsters transferred from Housing into the Bunker."));
    }
    if (Op == TEXT("unlock") || Op == TEXT("research"))
    {
        const FString Type = Str(P, TEXT("type")); const FMonsterDef* D = Monsters.Find(Type);
        if (!D) return Reply(false, TEXT("Choose a valid monster."));
        const bool bResearch = Op == TEXT("research");
        const FString Reason = bResearch ? ResearchReason(*Y, *D) : UnlockReason(*Y, *D);
        if (!Reason.IsEmpty()) return Reply(false, Reason);
        FMonsterJob Job; Job.Type = Type; Job.StartedAt = Now; Job.JobId=NewId();
        if (bResearch)
        {
            const FMonsterResearchDef& R = D->Research[MonsterLevel(*Y, Type) - 1];
            const FBuilding* Academy = ResearchAcademy(*Y, R.AcademyLevel);
            if (!Academy) return Reply(false, TEXT("The selected Monster Academy is no longer available."));
            Job.Building = Academy->Id; Job.FromLevel = R.FromLevel; Job.ToLevel = R.ToLevel;
            Job.PuttyPaid = R.Putty; Job.ReadyAt = Now + FMath::Clamp(R.Seconds * ProgressionMultiplier(), 1.0, 31536000.0);
            Y->Resource[2] -= Job.PuttyPaid; Y->MonsterResearch.Add(MoveTemp(Job));
            return Reply(true, TEXT("Monster research started in the Academy."));
        }
        const FBuilding* Locker=Y->Buildings.FindByPredicate([&](const FBuilding& B){return B.Type==8 && B.Level>=D->RequiredLevel;});
        if (!Locker) return Reply(false,TEXT("The selected Monster Locker is no longer available."));
        Job.Building=Locker->Id;
        Job.PuttyPaid = D->UnlockPutty; Job.ReadyAt = Now + FMath::Clamp(D->UnlockSeconds * ProgressionMultiplier(), 1.0, 31536000.0);
        Y->Resource[2] -= Job.PuttyPaid; Y->MonsterUnlock = MoveTemp(Job);
        return Reply(true, TEXT("Monster unlocking started in the Locker."));
    }
    if (Op == TEXT("cancelUnlock") || Op == TEXT("cancelResearch"))
    {
        const FString Type = Str(P, TEXT("type")); int64 Paid = 0;
        if (Op == TEXT("cancelUnlock"))
        {
            if (Type.IsEmpty() || Y->MonsterUnlock.Type != Type) return Reply(false, TEXT("That monster is not being unlocked."));
            Paid = Y->MonsterUnlock.PuttyPaid; Y->MonsterUnlock = FMonsterJob();
        }
        else
        {
            const int32 Index = Y->MonsterResearch.IndexOfByPredicate([&Type](const FMonsterJob& Job) { return Job.Type == Type; });
            if (Index == INDEX_NONE) return Reply(false, TEXT("That monster is not being researched."));
            Paid = Y->MonsterResearch[Index].PuttyPaid; Y->MonsterResearch.RemoveAt(Index);
        }
        // CREATURELOCKER.Cancel / ACADEMY.CancelMonsterUpgrade refund Putty
        // through BASE.Fund, which only fills available storage and never lowers
        // a wallet already above capacity (for example after losing a silo).
        const int64 Refund = FMath::Min<int64>(Paid, FMath::Max<int64>(0, Storage(*Y) - Y->Resource[2]));
        Y->Resource[2] += Refund;
        return Reply(true, FString::Printf(TEXT("Cancelled. Returned %lld Putty within available storage."), static_cast<long long>(Refund)));
    }
    if (Op == TEXT("collect"))
    {
        const FString Requested = Str(P, TEXT("building"));
        if (P->HasField(TEXT("building")))
        {
            const FBuilding* Selected = FindBuilding(*Y, Requested);
            if (!Selected || Selected->Type < 1 || Selected->Type > 4 || Selected->Level == 0)
                return Reply(false, TEXT("Choose a completed resource collector in your own yard."));
            const FLevel* SelectedStats = Stats(*Selected);
            if (!SelectedStats || Selected->HP < SelectedStats->HP)
                return Reply(false, TEXT("Fully repair this collector before collecting."));
            if (HasWork(*Selected) || Selected->bRepairing) return Reply(false, TEXT("Wait for this collector's upgrade to finish."));
        }
        const int64 Capacity = Storage(*Y); int64 Total = 0;
        for (FBuilding& B : Y->Buildings) if (B.Type >= 1 && B.Type <= 4 && B.Level > 0 && (Requested.IsEmpty() || Requested == B.Id))
        {
            const FLevel* L = Stats(B); if (!L) continue;
            // BUILDINGINFO and the original Bank All path require full health
            // and no construction/upgrade. Bank itself only does the transfer.
            if (B.HP < L->HP || HasWork(B) || B.bRepairing) continue;
            BYMEconomy::FCollectorState Collector = CollectorState(B);
            RecordMissionBank(*Y, FMath::Min(B.Stored, L->Capacity));
            const int64 Accepted = BYMEconomy::Bank(Collector, CollectorRules(*L), RepairState(B, *L), Y->Resource[B.Type - 1], Capacity);
            Total += Accepted;
            if (!IsBeginnerRival(*Y)) Y->EarnedExperience = BYMExperience::Add(Y->EarnedExperience, BYMExperience::CollectorReward(Accepted));
            B.Stored = Collector.Stored; B.ProductionRemaining = Collector.Remaining;
        }
        RefreshMissions(*Y);
        return Reply(true, FString::Printf(TEXT("Collected %lld resources."), static_cast<long long>(Total)));
    }
    if (Op == TEXT("train"))
    {
        const FString Type = Str(P, TEXT("type")), Requested = Str(P, TEXT("building"));
        const FMonsterDef* M = Monsters.Find(Type); int32 Count = 0;
        if (!M || !IsOperationalMonster(Type) || !Integer(P, TEXT("count"), 1, 100, Count)) return Reply(false, TEXT("Choose a supported monster and a count from 1 to 100."));
        const FString Reason = TrainReason(*Y, *M, Requested); if (!Reason.IsEmpty()) return Reply(false, Reason);
        const FBuilding* Hatchery = SelectHatchery(*Y, *M, Requested);
        if (!Hatchery || Count > MaxTrainCount(*Y, *M, Hatchery->Id)) return Reply(false, TEXT("This quantity exceeds available Goo or the selected Hatchery's queue space."));
        const FString BuildingId = Hatchery->Id;
        Y->Resource[3] -= MonsterStats(*Y, *M).Goo * TrainingScale(*Y) * Count;
        for (int32 Unit = 0; Unit < Count; ++Unit)
        {
            FTraining* Group = nullptr;
            if (Hatchery->Type == 16)
            {
                // Original HCC merges only the final waiting group, preserving FIFO.
                for (int32 Index = Y->Queue.Num() - 1; Index >= 0; --Index) if (Y->Queue[Index].Building == BuildingId && !Y->Queue[Index].bActive)
                {
                    FTraining& Last = Y->Queue[Index];
                    if (Last.Type == Type && Last.Count < 20 && Last.PriceScale == TrainingScale(*Y)) Group = &Last;
                    break;
                }
            }
            else Group = Y->Queue.FindByPredicate([&](const FTraining& T) { return T.Building == BuildingId && !T.bActive && !T.bLegacy && T.Type == Type && T.Count < 20 && T.PriceScale == TrainingScale(*Y); });
            if (Group) ++Group->Count;
            else { FTraining Added; Added.Id = NewId(); Added.Building = BuildingId; Added.Type = Type; Added.Count = 1; Added.PriceScale = TrainingScale(*Y); Y->Queue.Add(MoveTemp(Added)); }
            AdvanceHatcheries(*Y, 0);
        }
        return Reply(true, TEXT("Monsters queued in the selected Hatchery. Finished monsters wait there if housing is full."));
    }
    if (Op == TEXT("cancelTraining"))
    {
        const FString BuildingId = Str(P, TEXT("building")), EntryId = Str(P, TEXT("entry")); int32 Expected = 0;
        const FBuilding* Hatchery = FindBuilding(*Y, BuildingId);
        if (!Hatchery || (Hatchery->Type != 13 && Hatchery->Type != 16) || !Integer(P, TEXT("expectedCount"), 1, 20, Expected)) return Reply(false, TEXT("Choose a current Hatchery queue entry."));
        const int32 Index = Y->Queue.IndexOfByPredicate([&](const FTraining& T) { return T.Building == BuildingId && T.Id == EntryId && T.Count == Expected; });
        if (Index == INDEX_NONE) return Reply(false, TEXT("That queue entry has changed. Refresh the Hatchery and try again."));
        const FMonsterDef* M = Monsters.Find(Y->Queue[Index].Type); if (!M) return Reply(false, TEXT("This monster definition is unavailable."));
        const int64 Refund = FMath::Min<int64>(MonsterStats(*Y, *M).Goo * Y->Queue[Index].PriceScale, FMath::Max<int64>(0, Storage(*Y) - Y->Resource[3]));
        if (--Y->Queue[Index].Count <= 0) Y->Queue.RemoveAt(Index);
        Y->Resource[3] += Refund;
        AdvanceHatcheries(*Y, 0);
        return Reply(true, FString::Printf(TEXT("Cancelled one monster. Returned %lld Goo within available storage."), static_cast<long long>(Refund)));
    }
    if (Op == TEXT("cancelConstruction") || Op == TEXT("cancelUpgrade"))
    {
        FBuilding* B = FindBuilding(*Y, Str(P, TEXT("building")));
        if (!B) return Reply(false, TEXT("Building does not belong to your yard."));
        const FString Expected = Str(P, TEXT("job"));
        if (!HasWork(*B) || Expected.IsEmpty() || Expected != B->JobId
            || (Op == TEXT("cancelConstruction")) != (B->Level == 0))
            return Reply(false, TEXT("That building job has changed. Refresh the building and try again."));
        const FString Reason = CancelWorkReason(*Y, *B); if (!Reason.IsEmpty()) return Reply(false, Reason);
        int64 Refund[4]; WorkRefund(*Y, *B, Refund);
        ReleaseWorker(*Y, B->Level == 0 ? TEXT("construction") : TEXT("upgrade"), B->Id, Now);
        for (int32 Resource = 0; Resource < 4; ++Resource) { if (this->Definition(*B)->Levels[B->Level].bInfernoCost) AddInfernoResource(*Y, Resource, Refund[Resource]); else Y->Resource[Resource] += Refund[Resource]; }
        if (B->Level == 0)
        {
            const FString BuildingId = B->Id;
            Y->Buildings.RemoveAll([&BuildingId](const FBuilding& Entry) { return Entry.Id == BuildingId; });
        }
        else { B->TargetLevel = B->Level; B->WorkRemaining = 0.; B->JobId.Reset(); B->SpeedupRevision = 0; }
        return Reply(true, TEXT("Building work cancelled. Resources returned within available storage."));
    }
    if (Op == TEXT("build"))
    {
        int32 Type = 0, X = 0, PosY = 0;
        if (!Integer(P, TEXT("type"), 1, 100000, Type) || !Integer(P, TEXT("x"), YardMinX(*Y), YardMinX(*Y) + YardWidth(*Y), X) || !Integer(P, TEXT("y"), YardMinY(*Y), YardMinY(*Y) + YardHeight(*Y), PosY)) return Reply(false, TEXT("Invalid building type or grid coordinates."));
        const FBuildingDef* D = BuildingDefinitions(*Y).Find(Type);
        if (!D || !D->bBuildable || !IsOperationalBuilding(Type)) return Reply(false, TEXT("This original building system has not yet been ported and is unavailable."));
        const FString Reason = BuildReason(*Y, *D);
        if (!Reason.IsEmpty()) return Reply(false, Reason);
        const FLevel& L = D->Levels[0];
        if (!FitsDefinition(*Y, X, PosY, *D)) return Reply(false, TEXT("The footprint overlaps another building or the yard boundary."));
        FBuilding B; B.Id = NewId(); B.bInferno = Y->bInferno; B.Type = Type; B.Level = 0; B.TargetLevel = 1; B.X = X; B.Y = PosY; B.HP = L.HP; B.JobId = NewId();
        B.WorkRemaining = L.SourceSeconds <= 0 ? 0 : StoreBuildDuration(*Y,L.Seconds);
        const FString AddedId = B.Id; Y->Buildings.Add(MoveTemp(B)); FBuilding& Added = Y->Buildings.Last(); double Arrival = Now;
        if (NeedsWorker(Added) && !AssignWorker(*Y, TEXT("construction"), Added.Id, Added.JobId, BuildingWorkerPoint(Added), Arrival))
        { Y->Buildings.RemoveAll([&](const FBuilding& Entry) { return Entry.Id == AddedId; }); return Reply(false, TEXT("No worker is available for this construction.")); }
        Pay(*Y, L); if (!NeedsWorker(Added)) CompleteBuildingWork(*Y, Added, Now);
        return Reply(true, TEXT("Construction started."));
    }
    if (Op == TEXT("upgrade") || Op == TEXT("move") || Op == TEXT("plannerMove") || Op == TEXT("repair"))
    {
        FBuilding* B = FindBuilding(*Y, Str(P, TEXT("building"))); if (!B) return Reply(false, TEXT("Building does not belong to your yard."));
        const FBuildingDef* D = this->Definition(*B); const FLevel* L = Stats(*B);
        if (!D || !L) return Reply(false, TEXT("Building data is unavailable."));
        if (Op == TEXT("move") || Op == TEXT("plannerMove"))
        {
            if (Op == TEXT("plannerMove"))
            {
                const FString PlannerError = PlannerReason(*Y);
                if (!PlannerError.IsEmpty()) return Reply(false, PlannerError);
                if (D->Type == TEXT("mushroom") || D->Type == TEXT("immovable"))
                    return Reply(false, TEXT("This object cannot be moved in the Yard Planner."));
                // A drag is a conditional position edit, never a replacement
                // client layout. Another accepted move invalidates old previews.
                int32 ExpectedX = 0, ExpectedY = 0;
                if (!Integer(P, TEXT("expectedX"), YardMinX(*Y), YardMinX(*Y) + YardWidth(*Y), ExpectedX)
                    || !Integer(P, TEXT("expectedY"), YardMinY(*Y), YardMinY(*Y) + YardHeight(*Y), ExpectedY)
                    || B->X != ExpectedX || B->Y != ExpectedY)
                    return Reply(false, TEXT("This building has moved. Select it again from the updated yard plan."));
            }
            const FString Reason = MoveReason(*Y, *B); if (!Reason.IsEmpty()) return Reply(false, Reason);
            int32 X = 0, PosY = 0;
            if (!Integer(P, TEXT("x"), YardMinX(*Y), YardMinX(*Y) + YardWidth(*Y), X) || !Integer(P, TEXT("y"), YardMinY(*Y), YardMinY(*Y) + YardHeight(*Y), PosY) || !FitsDefinition(*Y, X, PosY, *D, B->Id)) return Reply(false, TEXT("The new footprint overlaps another building or the yard boundary."));
            B->X = X; B->Y = PosY; return Reply(true, TEXT("Building moved."));
        }
        if (Op == TEXT("repair"))
        {
            const FString Reason = RepairReason(*Y, *B); if (!Reason.IsEmpty()) return Reply(false, Reason);
            B->bRepairing = true;
            return Reply(true, TEXT("Repair started."));
        }
        const FString Reason = UpgradeReason(*Y, *B);
        if (!Reason.IsEmpty()) return Reply(false, Reason);
        const FLevel& Next = D->Levels[B->Level];
        B->TargetLevel = B->Level + 1; B->JobId = NewId(); B->SpeedupRevision = 0; B->WorkRemaining = StoreBuildDuration(*Y,Next.Seconds);
        double Arrival = Now;
        if (!AssignWorker(*Y, TEXT("upgrade"), B->Id, B->JobId, BuildingWorkerPoint(*B), Arrival))
        { B->TargetLevel = B->Level; B->JobId.Reset(); B->WorkRemaining = 0; return Reply(false, TEXT("No worker is available for this upgrade.")); }
        Pay(*Y, Next); return Reply(true, TEXT("Upgrade started."));
    }
    return Reply(false, TEXT("Unknown game command."));
}

FBYMSimulation::FImpl::FRouteGrid& FBYMSimulation::FImpl::PrepareRouteGrid(
    const FYard& Yard, bool bChase, bool bJumps, const FString& Ignore)
{
    FRouteGrid& Grid = RouteGrids[(bChase ? 2 : 0) + (bJumps ? 1 : 0)];
    if (Grid.bReady && Grid.Ignore == Ignore && Grid.Live.Num() == Yard.Buildings.Num())
    {
        bool bSame = true;
        for (int32 I = 0; I < Grid.Live.Num(); ++I)
            if ((Yard.Buildings[I].HP > 0) != (Grid.Live[I] != 0)) { bSame = false; break; }
        if (bSame) return Grid;
    }
    const int32 Width = YardWidth(Yard), Height = YardHeight(Yard), MinX = YardMinX(Yard), MinY = YardMinY(Yard);
    Grid.bReady = true;
    Grid.Ignore = Ignore;
    Grid.Live.SetNumUninitialized(Yard.Buildings.Num());
    Grid.BlockedBy.Init(INDEX_NONE, Width * Height);
    Grid.Edges.Init(0, Width * Height);
    Grid.Routes.Reset();
    Grid.StoredPoints = 0;
    static const int32 DX[4] = {1, -1, 0, 0}, DY[4] = {0, 0, 1, -1};
    // Chase paths retain the original bunker exclusion and trap-edge rules.
    // Structure attacks use the combat footprint, never the construction size.
    for (int32 I = 0; I < Yard.Buildings.Num(); ++I)
    {
        const FBuilding& Building = Yard.Buildings[I];
        Grid.Live[I] = Building.HP > 0 ? 1 : 0;
        if (!Grid.Live[I] || (bChase && Building.Id == Ignore)) continue;
        const FBuildingDef* D = this->Definition(Building);
        if (!D || D->Type == TEXT("decoration") || (!bChase && D->Type == TEXT("trap")) || (bJumps && D->Type == TEXT("wall"))) continue;
        for (const FCombatRect& Rect : D->CombatRects)
        {
            const FVector2D Low = FVector2D(Building.X, Building.Y) + Rect.Min;
            const FVector2D High = FVector2D(Building.X, Building.Y) + Rect.Max;
            for (int32 Y = FMath::Max(MinY, FMath::FloorToInt(Low.Y) - 1); Y < FMath::Min(MinY + Height, FMath::CeilToInt(High.Y) + 1); ++Y)
                for (int32 X = FMath::Max(MinX, FMath::FloorToInt(Low.X) - 1); X < FMath::Min(MinX + Width, FMath::CeilToInt(High.X) + 1); ++X)
                {
                    const FVector2D Point(X + .5, Y + .5);
                    const int32 Cell = (Y - MinY) * Width + X - MinX;
                    if (InsideCombat(Building, Point)) Grid.BlockedBy[Cell] = I;
                    for (int32 Direction = 0; Direction < 4; ++Direction)
                        if (SegmentHitsRect(Point, Point + FVector2D(DX[Direction], DY[Direction]), Low, High))
                            Grid.Edges[Cell] |= static_cast<uint8>(1 << Direction);
                }
        }
    }
    return Grid;
}

void FBYMSimulation::FImpl::BuildPath(FTroop& T, const FYard& Defender, const FBuilding& Target, double Range)
{
    T.Path.Reset(); T.PathIndex = 0; T.RepathAt = Now + 1.0;
    const int32 Width = YardWidth(Defender), Height = YardHeight(Defender), MinX = YardMinX(Defender), MinY = YardMinY(Defender), Count = Width * Height;
    FRouteGrid& Grid = PrepareRouteGrid(Defender, false, BYMInfernoMonsterRules::IsJumper(T.Type), FString());
    const TArray<int32>& BlockedBy = Grid.BlockedBy;
    const TArray<uint8>& BlockedEdges = Grid.Edges;
    static const int32 DX[4] = {1, -1, 0, 0}, DY[4] = {0, 0, 1, -1};
    const int32 StartX = FMath::Clamp(FMath::FloorToInt(T.Position.X), MinX, MinX + Width - 1);
    const int32 StartY = FMath::Clamp(FMath::FloorToInt(T.Position.Y), MinY, MinY + Height - 1);
    const int32 Start = (StartY - MinY) * Width + StartX - MinX;
    // Only the grid portion is shared. Each off-centre deployment retains its
    // own first-segment collision test and its own movement budget.
    auto ApplyRoute = [&](const FCohortRoute& Route)
    {
        if (!Route.bFound) return;
        if (!Route.Substitute.IsEmpty()) T.Target = Route.Substitute;
        const FVector2D Center(StartX + .5, StartY + .5);
        if ((Center - T.Position).Size() > .0001 && ClearTroopSegment(Defender, T, T.Position, Center))
            T.Path.Add(FIntPoint(StartX, StartY));
        for (int32 I = Route.Reverse.Num() - 1; I >= 0; --I) T.Path.Add(Route.Reverse[I]);
    };
    for (const FCohortRoute& Route : Grid.Routes)
        if (Route.Start == Start && Route.Range == Range && Route.TargetId == Target.Id && Route.Species == T.Type)
        { ApplyRoute(Route); return; }

    // Reverse projection bounds each ground axis by 1.5 times the screen
    // distance. Reject distant cells before projecting all four contact edges.
    const double Margin = FMath::Max(2.5, Range + .0001) * 1.5 + .001;
    FVector2D Low(Target.X, Target.Y), High = Low;
    if (const FBuildingDef* D = this->Definition(Target))
        for (const FCombatRect& Rect : D->CombatRects)
        {
            Low.X = FMath::Min(Low.X, Target.X + Rect.Min.X);
            Low.Y = FMath::Min(Low.Y, Target.Y + Rect.Min.Y);
            High.X = FMath::Max(High.X, Target.X + Rect.Max.X);
            High.Y = FMath::Max(High.Y, Target.Y + Rect.Max.Y);
        }
    TArray<int32>& Parents = RouteParents; Parents.Init(-1, Count); Parents[Start] = Start;
    TArray<int32>& Queue = RouteQueue; Queue.Reset(); Queue.Reserve(Count); Queue.Add(Start);
    int32 Found = -1, OuterCell = -1, OuterBuilding = -1;
    for (int32 Index = 0; Index < Queue.Num(); ++Index)
    {
        const int32 Current = Queue[Index], X = Current % Width + MinX, Y = Current / Width + MinY;
        const FVector2D Point(X + 0.5, Y + 0.5);
        if (BlockedBy[Current] == -1 && Point.X >= Low.X - Margin && Point.X <= High.X + Margin
            && Point.Y >= Low.Y - Margin && Point.Y <= High.Y + Margin && (T.Type==TEXT("IC5")?ProjectedLength(FVector2D(Target.X,Target.Y)-Point)*20.<50.:(T.Type==TEXT("IC7")?ProjectedLength(FVector2D(Target.X,Target.Y)-Point)<=Range&&ClearTroopSegment(Defender,T,Point,FVector2D(Target.X,Target.Y),Target.Id):CombatDistance(Target,Point)<=Range+.0001&&ClearTroopSegment(Defender,T,Point,CombatPoint(Target,Point),Target.Id)))) { Found = Current; break; }
        for (int32 Direction = 0; Direction < 4; ++Direction)
        {
            const int32 NX = X + DX[Direction], NY = Y + DY[Direction]; if (NX < MinX || NY < MinY || NX >= MinX + Width || NY >= MinY + Height) continue;
            const int32 Next = (NY - MinY) * Width + NX - MinX;
            if (BlockedBy[Next] != -1)
            {
                // Record a reachable wall/outer building while searching. Only
                // use it if the preferred objective is actually unreachable.
                const FBuilding& Obstacle = Defender.Buildings[BlockedBy[Next]];
                if (OuterCell == -1 && IsCombatObjective(Obstacle) && Obstacle.Id != Target.Id && CanAttack(Defender, Obstacle, Point, Range))
                { OuterCell = Current; OuterBuilding = BlockedBy[Next]; }
                continue;
            }
            if (Parents[Next] != -1 || (BlockedEdges[Current] & (1 << Direction)) != 0) continue;
            Parents[Next] = Current; Queue.Add(Next);
        }
    }
    FCohortRoute Result;
    Result.Start = Start; Result.Range = Range; Result.Species = T.Type; Result.TargetId = Target.Id;
    if (Found == -1 && OuterCell != -1) { Found = OuterCell; Result.Substitute = Defender.Buildings[OuterBuilding].Id; }
    Result.bFound = Found != -1;
    if (Result.bFound)
        for (int32 P = Found; P != Start; P = Parents[P]) Result.Reverse.Add(FIntPoint(P % Width + MinX, P / Width + MinY));
    ApplyRoute(Result);
    if (Grid.Routes.Num() < 32 && Grid.StoredPoints + Result.Reverse.Num() <= 8192)
    { Grid.StoredPoints += Result.Reverse.Num(); Grid.Routes.Add(MoveTemp(Result)); }
}

void FBYMSimulation::FImpl::BuildUnitPath(FTroop& Unit, const FYard& Yard, const FVector2D& Destination, double Range, const FString& Ignore)
{
    Unit.Path.Reset(); Unit.PathIndex = 0; Unit.RepathAt = Now + .5;
    const int32 Width = YardWidth(Yard), Height = YardHeight(Yard), MinX = YardMinX(Yard), MinY = YardMinY(Yard), Count = Width * Height;
    const FRouteGrid& Grid = PrepareRouteGrid(Yard, true, BYMInfernoMonsterRules::IsJumper(Unit.Type), Ignore);
    const TArray<int32>& Blocked = Grid.BlockedBy;
    const TArray<uint8>& Edges = Grid.Edges;
    static const int32 DX[4] = {1, -1, 0, 0}, DY[4] = {0, 0, 1, -1};
    const int32 Start = (FMath::Clamp(FMath::FloorToInt(Unit.Position.Y), MinY, MinY + Height - 1) - MinY) * Width + FMath::Clamp(FMath::FloorToInt(Unit.Position.X), MinX, MinX + Width - 1) - MinX;
    TArray<int32>& Parents = RouteParents; Parents.Init(-1, Count); Parents[Start] = Start;
    TArray<int32>& Queue = RouteQueue; Queue.Reset(); Queue.Reserve(Count); Queue.Add(Start); int32 Found = -1;
    for (int32 Index = 0; Index < Queue.Num(); ++Index)
    {
        const int32 Current = Queue[Index], CellX = Current % Width + MinX, CellY = Current / Width + MinY;
        const FVector2D Point(CellX + .5, CellY + .5);
        if (Blocked[Current] == INDEX_NONE && ProjectedLength(Destination - Point) <= Range && ClearTroopSegment(Yard, Unit, Point, Destination, Ignore)) { Found = Current; break; }
        for (int32 Direction = 0; Direction < 4; ++Direction)
        {
            const int32 NX = CellX + DX[Direction], NY = CellY + DY[Direction];
            if (NX < MinX || NY < MinY || NX >= MinX + Width || NY >= MinY + Height || (Edges[Current] & (1 << Direction))) continue;
            const int32 Next = (NY - MinY) * Width + NX - MinX;
            if (Blocked[Next] != INDEX_NONE || Parents[Next] != -1) continue;
            Parents[Next] = Current; Queue.Add(Next);
        }
    }
    if (Found == -1) return;
    TArray<FIntPoint> Reverse;
    for (int32 Cursor = Found; Cursor != Start; Cursor = Parents[Cursor]) Reverse.Add(FIntPoint(Cursor % Width + MinX, Cursor / Width + MinY));
    const FVector2D Center(Start % Width + MinX + .5, Start / Width + MinY + .5);
    if ((Center - Unit.Position).Size() > .0001 && ClearTroopSegment(Yard, Unit, Unit.Position, Center, Ignore)) Unit.Path.Add(FIntPoint(Start % Width + MinX, Start / Width + MinY));
    for (int32 Index = Reverse.Num() - 1; Index >= 0; --Index) Unit.Path.Add(Reverse[Index]);
}

bool FBYMSimulation::FImpl::MoveToUnit(FTroop& Unit, const FYard& Yard, const FVector2D& Destination, double Range, double Speed, double Step, const FString& Ignore, double At)
{
    const FVector2D Before = Unit.Position; const FVector2D Delta = Destination - Unit.Position;
    const double Length = ProjectedLength(Delta);
    if (Length <= Range && ClearTroopSegment(Yard, Unit, Unit.Position, Destination, Ignore)) return true;
    const FMonsterDef* Definition = Monsters.Find(Unit.Type);
    double Budget = Speed * CatapultSpeed(Unit, At) * MovementMultiplier() * InfernoMoveMultiplier(Unit) * Step;
    if ((Definition && (UnitFlying(Unit)||Unit.Type==TEXT("IC5")||BYMInfernoMonsterRules::IsBurrower(Unit.Type))) || ClearTroopSegment(Yard, Unit, Unit.Position, Destination, Ignore))
    {
        if (Length > .0001) Unit.Position += Delta / Length * FMath::Min(Budget, FMath::Max(0.0, Length - Range * .95));
    }
    else
    {
        // A failed route has an empty path. Respect its retry clock so an
        // enclosed target cannot force one full grid search per defender/tick.
        if (Unit.RepathAt <= Now || (!Unit.Path.IsEmpty() && Unit.PathIndex >= Unit.Path.Num()))
            BuildUnitPath(Unit, Yard, Destination, Range, Ignore);
        while (Budget > 0 && Unit.PathIndex < Unit.Path.Num())
        {
            const FIntPoint Cell = Unit.Path[Unit.PathIndex]; const FVector2D Next(Cell.X + .5, Cell.Y + .5);
            InfernoJumpAtWaypoint(Unit,Yard,Next);
            if (!ClearTroopSegment(Yard, Unit, Unit.Position, Next, Ignore)) { Unit.Path.Reset(); Unit.PathIndex = 0; break; }
            const FVector2D Segment = Next - Unit.Position; const double Distance = ProjectedLength(Segment);
            if (Distance <= Budget) { Unit.Position = Next; Budget -= Distance; ++Unit.PathIndex; }
            else { Unit.Position += Segment / Distance * Budget; Budget = 0; }
            if (ProjectedLength(Destination - Unit.Position) <= Range && ClearTroopSegment(Yard, Unit, Unit.Position, Destination, Ignore)) break;
        }
    }
    const FVector2D Movement = Unit.Position - Before;
    if (Movement.Size() > .0001) { Unit.State = TEXT("moving"); Unit.Facing = Movement.GetSafeNormal(); }
    Unit.TargetPosition = Destination;
    return ProjectedLength(Destination - Unit.Position) <= Range && ClearTroopSegment(Yard, Unit, Unit.Position, Destination, Ignore);
}

void FBYMSimulation::FImpl::RemoveBunkerDefender(FBattle& B, FYard& Yard, FBunkerDefender& Unit)
{
    if (Unit.bInfernoHousing) { RemoveInfernoHousingDefender(B, Yard, Unit); return; }
    if (IsChampionTroop(Unit)) { ChampionRetreat(Unit, B); return; }
    if (Unit.bDeathHandled || Unit.HP > 0 || Unit.bReturned) return;
    if (Unit.Type == TEXT("C5") && Unit.LabLevel > 0 && Unit.AirburstAt > 0) { LabAirburst(B, Yard, Unit, true); return; }
    Unit.bDeathHandled = true; Unit.State = TEXT("dead"); Unit.Target.Reset(); Unit.Path.Reset();
    FBuilding* HomeBunker = FindBuilding(Yard, Unit.Bunker);
    FBuilding EventBuilding; if (HomeBunker) EventBuilding = *HomeBunker;
    if (HomeBunker)
    {
        const int32 Remaining = FMath::Max(0, HomeBunker->Garrison.FindRef(Unit.Type) - 1);
        if (Remaining > 0) HomeBunker->Garrison.Add(Unit.Type, Remaining); else HomeBunker->Garrison.Remove(Unit.Type);
    }
    CombatEvent(B, TEXT("troopDied"), Unit.Id, Unit.Id, Unit.Position, Unit.Position, Unit.Type, EventBuilding, false, 0);
    // Defensive Eye-Ra explodes once on death as well as on its suicide strike.
    // Mark the death first so the blast cannot replay after a save/reload.
    if (Unit.Type == TEXT("C5") && !Unit.bAirburstResolved)
    {
        const FMonsterDef* Definition = Monsters.Find(Unit.Type); if (!Definition) return;
        const double BaseDamage = FMath::Max(0.0, MonsterStats(*Definition, Unit.Level).Damage) * DamageMultiplier() * StoreMonsterDamage(Unit, B.SimulatedAt);
        double TotalDamage = 0;
        for (FTroop& Victim : B.Troops) if (Victim.HP > 0 && !Victim.bRetreated)
        {
            const FMonsterDef* VictimDefinition = Monsters.Find(Victim.Type); if (!VictimDefinition || UnitFlying(Victim)) continue;
            const double Damage = FMath::Min(Victim.HP, CatapultDamage(Victim, BYMBunkerRules::DefensiveEyeRaDamage(BaseDamage, SourceGroundDistancePixels(Victim.Position, Unit.Position)), B.SimulatedAt));
            if (Damage <= 0) continue;
            Victim.HP = FMath::Max(0.0, Victim.HP - Damage); TotalDamage += Damage;
            CombatEvent(B, TEXT("explosionHit"), Unit.Id, Victim.Id, Unit.Position, Victim.Position, Unit.Type, EventBuilding, false, Damage);
            if (Victim.HP == 0) { Victim.State = TEXT("dead"); CombatEvent(B, TEXT("troopDied"), Unit.Id, Victim.Id, Unit.Position, Victim.Position, Victim.Type, EventBuilding, false, Damage); }
        }
        CombatEvent(B, TEXT("monsterExplode"), Unit.Id, Unit.Id, Unit.Position, Unit.Position, Unit.Type, EventBuilding, false, TotalDamage);
    }
}

void FBYMSimulation::FImpl::DestroyBattleBuilding(FBattle& B, FYard& Yard, FBuilding& Victim, const FTroop& Source, double AppliedDamage)
{
        CombatEvent(B, TEXT("buildingDestroyed"), Source.Id, Victim.Id, Source.Position, CombatCenter(Victim), Source.Type, Victim, false, AppliedDamage);
        if (Victim.Type == 13 || Victim.Type == 16) DestroyHatcheryQueue(Yard, Victim.Id);
        if (Victim.Type == 22)
        {
            // Source Destroyed discards undispatched stock; Export omits all
            // stock while destroyed. Outside defenders may finish this fight,
            // but can never return into a destroyed Bunker or recreate stock.
            Victim.Garrison.Empty();
            for (FTroop& Attacker : B.Troops)
                if (B.Defenders.ContainsByPredicate([&](const FBunkerDefender& Unit) { return Unit.Bunker == Victim.Id && Unit.bReturned && Unit.Id == Attacker.TargetCreep; }))
                    Attacker.TargetCreep.Reset();
            auto Referenced = [&](const FString& Id)
            {
                for (const FTroop& Unit : B.Troops) if (Unit.VenomStacks > 0 && Unit.VenomSource == Id) return true;
                for (const FBunkerDefender& Unit : B.Defenders) if (Unit.VenomStacks > 0 && Unit.VenomSource == Id) return true;
                return B.LabProjectiles.ContainsByPredicate([&](const FLabProjectile& P) { return P.Source == Id || (!P.bBuilding && P.Target == Id); });
            };
            B.Defenders.RemoveAll([&](const FBunkerDefender& Unit) { return Unit.Bunker == Victim.Id && Unit.bReturned && !Referenced(Unit.Id); });
            // A returning Fang/projectile owner may still own a live effect.
            // Retain its immutable identity as a dead tombstone, without a new
            // on-death blast for a creature already inside the destroyed Bunker.
            for (FBunkerDefender& Unit : B.Defenders) if (Unit.Bunker == Victim.Id && Unit.bReturned)
            { Unit.HP = 0; Unit.bReturned = false; Unit.bDeathHandled = true; Unit.bLabDeathHandled = true; Unit.State = TEXT("dead"); Unit.Target.Reset(); Unit.TargetCreep.Reset(); Unit.Path.Reset(); Unit.bCloaked = false; Unit.CloakRevealAt = 0; Unit.BlinkPoints = 0; Unit.AirburstAt = 0; Unit.VenomStacks = 0; }
            FBunkerState& BunkerState = B.Bunkers.FindOrAdd(Victim.Id);
            BunkerState.DoorFrame = 0; BunkerState.State = TEXT("closed"); BunkerState.StateStartedAt = B.SimulatedAt; BunkerState.Targets.Reset(); BunkerState.AirTargets.Reset(); BunkerState.TargetRefreshRemaining = 0;
        }
        Victim.Stored = 0; Victim.ProductionRemaining = 0;
        // BFOUNDATION.modifyHealth cancels repair before Destroyed applies the
        // upgrade setback. Construction remains level zero with its paid work.
        Victim.bRepairing = false;
        if (HasWork(Victim) && Victim.Level > 0)
        {
            const FBuildingDef* BuildingDef = this->Definition(Victim);
            if (BuildingDef && BuildingDef->Levels.IsValidIndex(Victim.Level))
                Victim.WorkRemaining = BYMBuildingLifecycle::AfterDestruction(Victim.WorkRemaining,
                    FMath::Clamp(BuildingDef->Levels[Victim.Level].Seconds * ConstructionMultiplier(), 1.0, 31536000.0));
        }
}

void FBYMSimulation::FImpl::ExplodeAttacker(FBattle& B, FYard& Yard, FTroop& Attacker, const FString& PrimaryDefender)
{
    const FMonsterDef* Definition = Monsters.Find(Attacker.Type); if (!Definition || Attacker.HP <= 0) return;
    const double BaseDamage = FMath::Max(0.0, MonsterStats(*Definition, Attacker.Level).Damage) * DamageMultiplier() * StoreMonsterDamage(Attacker, B.SimulatedAt) * MapAttackBonus(B);
    FBuilding EventBuilding;
    if (const FBuilding* Target = FindBuilding(Yard, Attacker.Target)) EventBuilding = *Target;
    const double RemainingHealth = Attacker.HP; Attacker.HP = 0; Attacker.State = TEXT("dead");
    double TotalDamage = 0;
    // CreepBase.explode always strikes nearby buildings, even when its primary
    // target is a defending creep. All lethal paths share lifecycle side effects.
    for (FBuilding& Victim : Yard.Buildings) if (Victim.HP > 0 && !ChaosBuildingImmune(B, Victim.Id))
    {
        const FBuildingDef* BuildingDefinition = this->Definition(Victim);
        if (!BuildingDefinition || Victim.Type == 139 || BuildingDefinition->Type == TEXT("decoration") || BuildingDefinition->Type == TEXT("enemy") || BuildingDefinition->Type == TEXT("cage")) continue;
        const double Damage = FMath::Min(Victim.HP, BYMCombatRules::EyeRaBuildingDamage(BaseDamage * (MapAttackBonus(B) > 0 ? MapBuildingDamageMultiplier(B) / MapAttackBonus(B) : 1.) * (Victim.Fortification > 0 ? 1. - (Victim.Fortification * 10. + 10.) * .01 : 1.), Attacker.Position, FVector2D(Victim.X, Victim.Y)));
        if (Damage <= 0) continue;
        Victim.HP = FMath::Max(0.0, Victim.HP - Damage); TotalDamage += Damage;
        CarnageLootBuilding(B, Yard, Victim, Victim.HP + Damage, InfernoLootMultiplier(Attacker));
        CombatEvent(B, TEXT("explosionHit"), Attacker.Id, Victim.Id, Attacker.Position, CombatCenter(Victim), Attacker.Type, Victim, false, Damage);
        if (Victim.HP == 0) DestroyBattleBuilding(B, Yard, Victim, Attacker, Damage);
    }
    for (FBunkerDefender& Victim : B.Defenders) if (Victim.HP > 0 && !Victim.bReturned && !Victim.bRetreated)
    {
        const double Distance=ProjectedLength(Victim.Position-Attacker.Position)*SourcePixelsPerCell;
        // CreepBase.explode has a separate 60-ISO-pixel guardian branch,
        // including flying champions; ordinary Bunker defenders use 90 pixels.
        const double Raw=IsChampionTroop(Victim) ? (Distance<60. ? std::trunc(BaseDamage*(3600.-Distance*Distance)/3600.) : 0.)
            : BYMBunkerRules::OffensiveEyeRaDamageToDefender(BaseDamage,Distance,Victim.Id==PrimaryDefender);
        const double Damage=FMath::Min(Victim.HP,CatapultDamage(Victim,Raw,B.SimulatedAt));
        if (Damage <= 0) continue;
        Victim.HP = FMath::Max(0.0, Victim.HP - Damage); TotalDamage += Damage;
        CombatEvent(B, TEXT("explosionHit"), Attacker.Id, Victim.Id, Attacker.Position, Victim.Position, Attacker.Type, EventBuilding, false, Damage);
        if (Victim.HP == 0) RemoveBunkerDefender(B, Yard, Victim);
    }
    Attacker.Target.Reset(); Attacker.TargetCreep.Reset(); Attacker.Path.Reset();
    CombatEvent(B, TEXT("monsterExplode"), Attacker.Id, EventBuilding.Id, Attacker.Position, Attacker.Position, Attacker.Type, EventBuilding, false, TotalDamage);
    CombatEvent(B, TEXT("troopDied"), Attacker.Id, Attacker.Id, Attacker.Position, Attacker.Position, Attacker.Type, EventBuilding, false, RemainingHealth);
}

bool FBYMSimulation::FImpl::FightDefender(FBattle& B, FYard& Yard, FTroop& Attacker, double Step)
{
    const FMonsterDef* Definition = Monsters.Find(Attacker.Type); if (!Definition || Attacker.HP <= 0) return false;
    const FMonsterStats& S = MonsterStats(*Definition, Attacker.Level);
    FBunkerDefender* Target = B.Defenders.FindByPredicate([&](const FBunkerDefender& Unit) { return Unit.Id == Attacker.TargetCreep && LabTargetable(Unit, true) && !Unit.bReturned && (UnitGroundTarget(Unit) || Attacker.Type == TEXT("C14") || LabCanAttackFlying(Attacker)); });
    if (!Target && (Attacker.InfernoTargetGroup>0?Attacker.InfernoTargetGroup:S.TargetGroup) == 6 && (Attacker.Type!=TEXT("IC5")||Attacker.Target.IsEmpty()||Attacker.InfernoSearchTicks>=150))
    {
        Attacker.InfernoSearchTicks=0;
        double Closest = TNumericLimits<double>::Max();
        for (FBunkerDefender& Candidate : B.Defenders) if (LabTargetable(Candidate, Attacker.Type==TEXT("IC5")) && !Candidate.bReturned && (UnitGroundTarget(Candidate) || Attacker.Type == TEXT("C14") || LabCanAttackFlying(Attacker)))
        {
            const double Distance = (Candidate.Position - Attacker.Position).Size();
            if (Distance < Closest) { Closest = Distance; Target = &Candidate; }
        }
        if (Target) Attacker.TargetCreep = Target->Id;
    }
    if (!Target) { Attacker.TargetCreep.Reset(); return false; }
    Attacker.Target.Reset(); const double Range = LabCanAttackFlying(Attacker) && Attacker.Type == TEXT("C12") ? LabAttackRange(Attacker, S) : (S.SourceRange > 0 ? S.Range : BYMBunkerRules::DefensiveMeleeRangePixels / SourcePixelsPerCell);
    const bool InRange = MoveToUnit(Attacker, Yard, Target->Position, Range, S.Speed, Step, FString(), B.SimulatedAt);
    if (!InRange)
    {
        if (Attacker.State != TEXT("moving") && Attacker.Path.IsEmpty()) { Attacker.TargetCreep.Reset(); return false; }
        return true;
    }
    Attacker.State = TEXT("attacking"); const FVector2D Aim = Target->Position - Attacker.Position;
    if (Aim.Size() > .0001) Attacker.Facing = Aim.GetSafeNormal();
    if (Attacker.AttackCooldown > 0) Attacker.AttackCooldown -= Step;
    if (Attacker.AttackCooldown > 0) return true;
    Attacker.AttackCooldown += LabAttackInterval(Attacker, S, B.SimulatedAt); Attacker.LastAttackAt = B.SimulatedAt; ++Attacker.AttackSequence;
    FBuilding EventBuilding; if (const FBuilding* HomeBunker = FindBuilding(Yard, Target->Bunker)) EventBuilding = *HomeBunker;
    if (Attacker.Type == TEXT("C5"))
    {
        const FString Primary = Target->Id; if (!LabStartAirburst(B, Attacker, Primary)) ExplodeAttacker(B, Yard, Attacker, Primary); return true;
    }
    if (LabLaunchAttack(B, Yard, Attacker, false, Target->Id, false)) return true;
    const FString TargetId = Target->Id;
    const double Strike = FMath::Max(0.0, S.Damage) * DamageMultiplier() * StoreMonsterDamage(Attacker, B.SimulatedAt) * MapAttackBonus(B) * (S.TargetGroup == 6 && S.SourceRange <= 0 ? 3.0 : 1.0);
    const double Damage = FMath::Min(Target->HP, CatapultDamage(*Target, Strike, B.SimulatedAt));
    Target->HP = FMath::Max(0.0, Target->HP - Damage);
    CombatEvent(B, TEXT("monsterAttack"), Attacker.Id, Target->Id, Attacker.Position, Target->Position, Attacker.Type, EventBuilding, S.SourceRange > 0, Damage);
    if (Target->HP == 0) { RemoveBunkerDefender(B, Yard, *Target); Attacker.TargetCreep.Reset(); }
    LabAfterAttack(B, Yard, Attacker, false, TargetId, false, Strike);
    return true;
}

void FBYMSimulation::FImpl::TickBunkers(FBattle& B, FYard& Yard, double Step)
{
    // Ordinary pre-Map-Room-3 stock persists as counts, not per-monster health.
    // Returned records are reused: sortie cycles never grow a battle save.
    for (FBuilding& HomeBunker : Yard.Buildings) if (!HomeBunker.bInferno && HomeBunker.Type == 22)
    {
        if (ChaosLureBunker(B, Yard, HomeBunker, Step)) continue;
        FBunkerState& State = B.Bunkers.FindOrAdd(HomeBunker.Id);
        State.ReleaseRemaining -= Step; bool bRelease = false;
        if (State.ReleaseRemaining <= .000001) { State.ReleaseRemaining += BYMBunkerRules::ReleaseIntervalSeconds; bRelease = true; }
        TArray<FTroop*> Threats, AirThreats;
        const bool AirReady = (HomeBunker.Garrison.FindRef(TEXT("C12")) > 0 && DefensiveLabLevel(B, TEXT("C12")) > 0) || (HomeBunker.Garrison.FindRef(TEXT("C5")) > 0 && DefensiveLabLevel(B, TEXT("C5")) > 0);
        State.TargetRefreshRemaining = FMath::Max(0.0, State.TargetRefreshRemaining - Step);
        if (HomeBunker.Level > 0 && HomeBunker.HP > 0 && !HasWork(HomeBunker))
        {
            bool bInvalidTarget = State.Targets.IsEmpty() && State.AirTargets.IsEmpty();
            for (const FString& Id : State.Targets)
            {
                FTroop* Target = B.Troops.FindByPredicate([&](const FTroop& Attacker) { return Attacker.Id == Id && LabTargetable(Attacker, true); });
                if (Target) Threats.Add(Target); else bInvalidTarget = true;
            }
            for (const FString& Id : State.AirTargets)
            {
                FTroop* Target = B.Troops.FindByPredicate([&](const FTroop& Attacker) { return Attacker.Id == Id && LabTargetable(Attacker, true); });
                if (Target && AirReady) AirThreats.Add(Target); else bInvalidTarget = true;
            }
            // BUILDING22 refreshes empty/invalid targets every 10 display frames,
            // and refreshes its nearest-three cache every 60 at 40Hz. Persist
            // these clocks rather than picking a new nearest target every tick.
            if (bInvalidTarget)
            {
                Threats.Reset(); AirThreats.Reset(); State.Targets.Reset(); State.AirTargets.Reset();
                State.TargetRefreshRemaining = FMath::Min(State.TargetRefreshRemaining, BYMBunkerRules::RetargetIntervalSeconds);
            }
            if (State.TargetRefreshRemaining <= .000001)
            {
                Threats.Reset(); AirThreats.Reset(); const double Range = BYMBunkerRules::TriggerRangePixels(HomeBunker.Level);
                const FVector2D Origin = CombatCenter(HomeBunker);
                for (FTroop& Attacker : B.Troops) if (Attacker.HP > 0)
                {
                    const FMonsterDef* Definition = Monsters.Find(Attacker.Type);
                    if (Definition && LabTargetable(Attacker) && SourceGroundDistancePixels(Attacker.Position, Origin) < Range)
                    { if (UnitGroundTarget(Attacker)) Threats.Add(&Attacker); if (AirReady && UnitAirTarget(Attacker)) AirThreats.Add(&Attacker); }
                }
                Threats.Sort([&](const FTroop& A, const FTroop& C) { return SourceGroundDistancePixels(A.Position, Origin) < SourceGroundDistancePixels(C.Position, Origin); });
                if (Threats.Num() > 3) Threats.SetNum(3);
                AirThreats.Sort([&](const FTroop& A, const FTroop& C) { return SourceGroundDistancePixels(A.Position, Origin) < SourceGroundDistancePixels(C.Position, Origin); });
                if (AirThreats.Num() > 3) AirThreats.SetNum(3);
                State.AirTargets.Reset(); for (const FTroop* Target : AirThreats) State.AirTargets.Add(Target->Id);
                State.Targets.Reset(); for (const FTroop* Target : Threats) State.Targets.Add(Target->Id);
                State.TargetRefreshRemaining = Threats.IsEmpty() && AirThreats.IsEmpty() ? BYMBunkerRules::RetargetIntervalSeconds : 60.0 / 40.0;
            }
        }
        else { State.Targets.Reset(); State.AirTargets.Reset(); State.TargetRefreshRemaining = 0; }
        int32 Dispatched = 0;
        for (const FBunkerDefender& Unit : B.Defenders) if (Unit.Bunker == HomeBunker.Id && Unit.HP > 0 && !Unit.bReturned) ++Dispatched;
        const bool bOpen = HomeBunker.HP > 0 && BunkerUsed(Yard, HomeBunker) > 0 && (!Threats.IsEmpty() || !AirThreats.IsEmpty() || Dispatched > 0);
        const FString Before = State.State;
        const double PreviousFrame = State.DoorFrame;
        State.DoorFrame = FMath::Clamp(State.DoorFrame + (bOpen ? Step : -Step) * BYMBunkerRules::DoorFrameRate, 0.0, static_cast<double>(BYMBunkerRules::DoorFrames));
        State.State = bOpen ? (State.DoorFrame >= BYMBunkerRules::DoorFrames ? TEXT("open") : TEXT("opening")) : (State.DoorFrame <= 0 ? TEXT("closed") : TEXT("closing"));
        if (State.State != Before) State.StateStartedAt = B.SimulatedAt;
        if ((bOpen && PreviousFrame == 0) || (!bOpen && PreviousFrame == BYMBunkerRules::DoorFrames))
            CombatEvent(B, TEXT("bunkerDoor"), HomeBunker.Id, HomeBunker.Id, CombatCenter(HomeBunker), CombatCenter(HomeBunker), FString(), HomeBunker, false, 0);
        if (!bRelease || !bOpen || (Threats.IsEmpty() && AirThreats.IsEmpty()) || State.DoorFrame < BYMBunkerRules::DoorFrames) continue;
        TArray<FString> Species; HomeBunker.Garrison.GetKeys(Species); Species.Sort();
        if (!AirThreats.IsEmpty()) Species.Sort([](const FString& A, const FString& C)
        { auto Priority=[](const FString& Type){ return Type==TEXT("C12")?0:(Type==TEXT("C5")?1:2); }; return Priority(A)==Priority(C)?A<C:Priority(A)<Priority(C); });
        for (const FString& Type : Species)
        {
            const bool UsesAir = DefensiveLabLevel(B, Type) > 0 && (Type == TEXT("C12") || Type == TEXT("C5")) && !AirThreats.IsEmpty();
            const TArray<FTroop*>& Targets = UsesAir ? AirThreats : Threats; if (Targets.IsEmpty()) continue;
            int32 Active = 0;
            for (const FBunkerDefender& Unit : B.Defenders) if (Unit.Bunker == HomeBunker.Id && Unit.Type == Type && Unit.HP > 0 && !Unit.bReturned) ++Active;
            if (HomeBunker.Garrison.FindRef(Type) <= Active) continue;
            const FMonsterDef* Definition = Monsters.Find(Type); if (!Definition) continue;
            FBunkerDefender* Unit = B.Defenders.FindByPredicate([&](const FBunkerDefender& Candidate) { return Candidate.Bunker == HomeBunker.Id && Candidate.Type == Type && Candidate.HP > 0 && Candidate.bReturned; });
            if (!Unit)
            {
                if (B.Defenders.Num() >= 1024) break;
                FBunkerDefender Added; Added.Id = NewId(); Added.Bunker = HomeBunker.Id; Added.Type = Type; B.Defenders.Add(MoveTemp(Added)); Unit = &B.Defenders.Last();
            }
            // The original Dictionary iteration/random target order is not a
            // stable network contract. Cycle the nearest three deterministically.
            FTroop* Target = Targets[(GetTypeHash(Unit->Id) + static_cast<uint32>(Unit->AttackSequence)) % Targets.Num()];
            Unit->Level = FMath::Max(1, MonsterLevel(Yard, Type)); Unit->HP = MonsterStats(*Definition, Unit->Level).HP;
            InitializeLabTroop(*Unit, DefensiveLabLevel(B, Type), true); RefreshStoreCombatTroop(*Unit, B, true); B.bHasLabCombat |= Unit->LabLevel > 0;
            Unit->bReturned = false; Unit->bDeathHandled = false; Unit->State = TEXT("moving"); Unit->Target = Target->Id;
            Unit->AttackCooldown = 0; Unit->RetargetRemaining = 150.0 / 40.0; Unit->Path.Reset(); Unit->PathIndex = 0; Unit->RepathAt = 0;
            Unit->Position = BunkerDoorPoint(HomeBunker, Target->Position); Unit->TargetPosition = Target->Position;
            Unit->Facing = (Target->Position - Unit->Position).GetSafeNormal(); Unit->DeployedAt = B.SimulatedAt;
            break;
        }
    }
    for (FBunkerDefender& Unit : B.Defenders)
    {
        if (IsChampionTroop(Unit) || Unit.bInfernoHousing) continue;
        if (Unit.HP <= 0) { RemoveBunkerDefender(B, Yard, Unit); continue; }
        if (Unit.bReturned || Unit.BlinkPoints > 0 || Unit.AirburstAt > 0) continue;
        if (ChaosLureDefender(B, Yard, Unit, Step)) continue;
        Unit.State = TEXT("idle"); const FMonsterDef* Definition = Monsters.Find(Unit.Type); if (!Definition) continue;
        const FMonsterStats& S = MonsterStats(*Definition, Unit.Level);
        FBuilding* HomeBunker = FindBuilding(Yard, Unit.Bunker);
        FTroop* Target = B.Troops.FindByPredicate([&](const FTroop& Attacker) { return Attacker.Id == Unit.Target && LabTargetable(Attacker, true); });
        const double Range = Unit.Type == TEXT("C12") && Unit.LabLevel > 0 ? LabAttackRange(Unit, S) : (S.SourceRange > 0 ? S.Range : BYMBunkerRules::DefensiveMeleeRangePixels / SourcePixelsPerCell);
        const bool bHoldingTarget = Target && ProjectedLength(Target->Position - Unit.Position) <= Range
            && ClearSegment(Yard, Unit.Position, Target->Position, Unit.Bunker);
        Unit.RetargetRemaining = FMath::Max(0.0, Unit.RetargetRemaining - Step);
        const bool bRefresh = Unit.RetargetRemaining <= .000001;
        if (bRefresh) Unit.RetargetRemaining = 150.0 / 40.0;
        // CreepBase.tickBDefend retains a live opponent during contact. Moving
        // defenders search locally every 150 display frames; death/return can
        // reacquire immediately. A current living target may be pursued beyond
        // the Bunker's acquisition range if no closer local target is found.
        if (!Target || (bRefresh && !bHoldingTarget))
        {
            FTroop* Nearest = nullptr; double Closest = Unit.bCloaked ? 1. : BYMBunkerRules::DefenseSearchRangePixels;
            for (FTroop& Attacker : B.Troops) if (Attacker.HP > 0)
            {
                const FMonsterDef* AttackerDefinition = Monsters.Find(Attacker.Type); if (!AttackerDefinition || (!UnitGroundTarget(Attacker) && !LabCanAttackFlying(Unit)) || !LabTargetable(Attacker)) continue;
                const double Distance = SourceGroundDistancePixels(Attacker.Position, Unit.Position); if (Distance < Closest) { Closest = Distance; Nearest = &Attacker; }
            }
            if (Nearest) Target = Nearest;
        }
        if (!Target && HomeBunker && HomeBunker->HP > 0 && !HasWork(*HomeBunker))
        {
            if (const FBunkerState* State = B.Bunkers.Find(HomeBunker->Id))
            {
                TArray<FString> Cached = State->Targets;
                if (LabCanAttackFlying(Unit)) { Cached = State->AirTargets; for (const FString& GroundId : State->Targets) Cached.Add(GroundId); }
                for (const FString& TargetId : Cached)
                {
                    FTroop* Candidate = B.Troops.FindByPredicate([&](const FTroop& Attacker) { return Attacker.Id == TargetId && LabTargetable(Attacker, true); });
                    if (Candidate) { Target = Candidate; break; }
                }
            }
        }
        if (!Target)
        {
            Unit.Target.Reset();
            if (HomeBunker && HomeBunker->HP > 0)
            {
                if (MoveToUnit(Unit, Yard, BunkerDoorPoint(*HomeBunker, Unit.Position), .5, S.Speed * BYMBunkerRules::DefenderSpeedMultiplier, Step, Unit.Bunker, B.SimulatedAt))
                { Unit.bReturned = true; Unit.State = TEXT("returned"); Unit.Path.Reset(); Unit.bCloaked = false; Unit.CloakRevealAt = 0; Unit.BlinkPoints = 0; }
            }
            continue;
        }
        if (Unit.Target != Target->Id) { Unit.Target = Target->Id; Unit.Path.Reset(); Unit.RepathAt = 0; }
        if (!MoveToUnit(Unit, Yard, Target->Position, Range, S.Speed * BYMBunkerRules::DefenderSpeedMultiplier, Step, Unit.Bunker, B.SimulatedAt)) continue;
        Unit.State = TEXT("attacking"); const FVector2D Aim = Target->Position - Unit.Position;
        if (Aim.Size() > .0001) Unit.Facing = Aim.GetSafeNormal();
        if (Target->Type != TEXT("C5") && !BYMHealingRules::IsHealer(Target->Type) && Unit.Type != TEXT("C5") && Target->TargetCreep.IsEmpty()) { Target->TargetCreep = Unit.Id; Target->Path.Reset(); Target->RepathAt = 0; }
        if (Unit.AttackCooldown > 0) Unit.AttackCooldown -= Step;
        if (Unit.AttackCooldown > 0) continue;
        Unit.AttackCooldown += LabAttackInterval(Unit, S, B.SimulatedAt); Unit.LastAttackAt = B.SimulatedAt; ++Unit.AttackSequence;
        if (Unit.Type == TEXT("C5")) { if (!LabStartAirburst(B, Unit, Target->Id)) { Unit.HP = 0; RemoveBunkerDefender(B, Yard, Unit); } continue; }
        if (LabLaunchAttack(B, Yard, Unit, true, Target->Id, false)) continue;
        const FString HitTarget = Target->Id;
        FBuilding EventBuilding; if (HomeBunker) EventBuilding = *HomeBunker;
        const double Strike = FMath::Max(0.0, S.Damage) * DamageMultiplier() * StoreMonsterDamage(Unit, B.SimulatedAt) * (S.TargetGroup == 6 && S.SourceRange <= 0 ? 3.0 : 1.0);
        const double Damage = FMath::Min(Target->HP, CatapultDamage(*Target, Strike, B.SimulatedAt));
        Target->HP = FMath::Max(0.0, Target->HP - Damage);
        CombatEvent(B, TEXT("monsterAttack"), Unit.Id, Target->Id, Unit.Position, Target->Position, Unit.Type, EventBuilding, S.SourceRange > 0, Damage);
        if (Target->HP <= 0) { Target->State = TEXT("dead"); CombatEvent(B, TEXT("troopDied"), Unit.Id, Target->Id, Unit.Position, Target->Position, Target->Type, EventBuilding, false, Damage); Unit.Target.Reset(); }
        LabAfterAttack(B, Yard, Unit, true, HitTarget, false, Strike);
        int32 Aggro = 0;
        for (FTroop& Attacker : B.Troops) if (Attacker.HP > 0 && Attacker.Type != TEXT("C5") && !BYMHealingRules::IsHealer(Attacker.Type) && !Attacker.bCloaked && Attacker.BlinkPoints <= 0 && Aggro < 5)
        {
            const FMonsterDef* AttackerDefinition = Monsters.Find(Attacker.Type);
            if (AttackerDefinition && UnitGroundTarget(Attacker) && SourceGroundDistancePixels(Attacker.Position, Unit.Position) < BYMBunkerRules::RetaliationRangePixels)
            { Attacker.TargetCreep = Unit.Id; Attacker.Path.Reset(); Attacker.RepathAt = 0; ++Aggro; }
        }
    }
}

#include "BYMSimulationHealing.inl"
#include "BYMSimulationStoreCombat.inl"
#include "BYMSimulationLabCombat.inl"
#include "BYMSimulationInfernoMonsterCombat.inl"
#include "BYMSimulationInfernoMonsterPersistence.inl"
#include "BYMSimulationCatapult.inl"
#include "BYMSimulationCatapultPersistence.inl"
#include "BYMSimulationChampionCombat.inl"
#include "BYMSimulationChaosCombat.inl"
#include "BYMSimulationChaosCombatPersistence.inl"
#include "BYMSimulationInfernoTowerCombat.inl"
#include "BYMSimulationInfernoTowerPersistence.inl"

void FBYMSimulation::FImpl::TickBattle(FBattle& B, double Step)
{
    FYard* Defender = FindYard(B.Defender); if (!Defender) return;
    // Keep capacity, but never reuse another battle's routes or positions.
    for (FRouteGrid& Grid : RouteGrids) Grid.bReady = false;
    B.SimulatedAt = FMath::Max(B.SimulatedAt + Step, Now - CombatAccumulator + Step);
    if (B.InfernoKind == 2 && B.SimulatedAt < B.StartedAt) return;
    // Accrue to this damage timestamp before changing production eligibility.
    Advance(*Defender, B.SimulatedAt);
    B.Events.RemoveAll([&B](const FObject& Event) { return Number(Event, TEXT("at")) < B.SimulatedAt - 3.0; });
    RefreshStoreCombat(B);
    InitializeInfernoHousing(B, *Defender);
    TickChaos(B, *Defender, Step);
    TickCatapult(B, *Defender);
    TickInfernoHousing(B, *Defender, Step);
    TickBunkers(B, *Defender, Step);
    TickChampionCombat(B, *Defender, Step);
    ProcessLabDeaths(B, *Defender);
    for (FTroop& T : B.Troops)
    {
        if (IsChampionTroop(T)) continue;
        if (T.HP <= 0) { T.State = TEXT("dead"); continue; }
        if (T.BlinkPoints > 0) { T.State = TEXT("moving"); continue; }
        if (T.AirburstAt > 0) { T.State = TEXT("attacking"); continue; }
        T.State = TEXT("idle");
        const FMonsterDef* M = Monsters.Find(T.Type); if (!M) continue;
        const FMonsterStats& S = MonsterStats(*M, T.Level);
        const int32 TargetGroup=T.InfernoTargetGroup>0?T.InfernoTargetGroup:S.TargetGroup;
        if (BYMHealingRules::IsHealer(T.Type)) continue; // Never acquire an enemy or retaliate with negative damage.
        if (FightDefender(B, *Defender, T, Step)) { ProcessLabDeaths(B, *Defender); continue; }
        FBuilding* Target = FindBuilding(*Defender, T.Target);
        if (!Target || Target->HP <= 0 || ChaosBuildingImmune(B, Target->Id) || (TargetGroup==3&&B.InfernoLootExhausted.Contains(Target->Id)))
        {
            double Best = TNumericLimits<double>::Max(); int32 BestTier = 2; Target = nullptr;
            for (FBuilding& Candidate : Defender->Buildings) if (Candidate.HP > 0 && !ChaosBuildingImmune(B, Candidate.Id))
            {
                const FBuildingDef* BD = this->Definition(Candidate);
                if (!BD || Candidate.Type == 139 || BD->Type == TEXT("decoration") || BD->Type == TEXT("immovable")
                    || BD->Type == TEXT("enemy") || BD->Type == TEXT("trap") || BD->Type == TEXT("cage")) continue;
                // MonsterBase.findTarget searches the complete preferred set
                // first. A nearby nonpreferred building must not outweigh a
                // distant preferred target through a distance multiplier.
                const bool Lootable = ((Candidate.Type >= 1 && Candidate.Type <= 4) || Candidate.Type == 6 || Candidate.Type == 14)&&!B.InfernoLootExhausted.Contains(Candidate.Id);
                const bool PreferredDefense = BD->Type == TEXT("tower") && ((Candidate.Type != 22 && Candidate.Type !=128) || (Candidate.Type==22&&BunkerUsed(*Defender, Candidate) > 0) || (Candidate.Type==128&&ArmyCount(*Defender)>0));
                const int32 Tier = TargetGroup == 6 && ((Candidate.Type == 22 && BunkerUsed(*Defender, Candidate) > 0)||(Candidate.bInferno&&Candidate.Type==128&&!Defender->Army.IsEmpty())) ? 0
                    : (TargetGroup == 6 ? (BD->Type == TEXT("wall") ? -1 : 1) : BYMCombatRules::TargetTier(TargetGroup, BD->Type == TEXT("wall"), Lootable, PreferredDefense));
                if (Tier < 0 || Tier > BestTier) continue;
                const double HalfHeight = BD->CombatRects.IsEmpty() ? .5 : (BD->CombatRects[0].Max.Y - BD->CombatRects[0].Min.Y) * .5;
                const double Score = BYMCombatRules::TargetDistance(T.Position, FVector2D(Candidate.X, Candidate.Y), HalfHeight);
                if (Tier < BestTier || Score < Best) { BestTier = Tier; Best = Score; Target = &Candidate; }
            }
            if(BYMInfernoMonsterRules::IsInfernoMonster(T.Type))T.InfernoTargetGroup=BestTier>0&&TargetGroup!=4?1:TargetGroup;
            T.Target = Target ? Target->Id : FString(); T.Path.Reset(); T.RepathAt = 0;
        }
        if (!Target) continue;
        const FVector2D Before = T.Position;
        const double Range = LabAttackRange(T, S);
        if (!CanTroopAttack(*Defender, *Target, T, Range))
        {
            if (UnitFlying(T)||T.Type==TEXT("IC5")||BYMInfernoMonsterRules::IsBurrower(T.Type))
            {
                const FVector2D Destination = InfernoApproachPoint(T,*Defender,*Target);
                const FVector2D Delta = Destination - T.Position;
                const double Length = ProjectedLength(Delta);
                if (Length > 0.0001)
                {
                    // Ground structures can obstruct a ranged shot, but cannot
                    // strand a flyer at nominal range. Continue over the
                    // obstruction until the target is visible.
                    const double Remaining = (BYMInfernoMonsterRules::IsBurrower(T.Type)||T.Type==TEXT("IC5"))?Length:(ClearTroopSegment(*Defender, T, T.Position, Destination, Target->Id) ? FMath::Max(0.0, Length - Range + 0.0001) : Length);
                    T.Position += Delta / Length * FMath::Min(S.Speed * CatapultSpeed(T, B.SimulatedAt) * MovementMultiplier() * Step, Remaining);
                }
            }
            else
            {
                // Empty failed routes wait for BuildPath's retry clock. A
                // consumed successful path can still be refreshed immediately.
                if (T.RepathAt <= Now || (!T.Path.IsEmpty() && T.PathIndex >= T.Path.Num()))
                    BuildPath(T, *Defender, *Target, Range);
                Target = FindBuilding(*Defender, T.Target); if (!Target) continue;
                double Budget = S.Speed * CatapultSpeed(T, B.SimulatedAt) * MovementMultiplier() * InfernoMoveMultiplier(T) * Step;
                while (Budget > 0 && T.PathIndex < T.Path.Num())
                {
                    const FIntPoint Cell = T.Path[T.PathIndex]; const FVector2D Destination(Cell.X + 0.5, Cell.Y + 0.5);
                    InfernoJumpAtWaypoint(T,*Defender,Destination);
                    const FVector2D Delta = Destination - T.Position; const double Length = ProjectedLength(Delta);
                    if (!ClearTroopSegment(*Defender, T, T.Position, Destination)) { T.Path.Reset(); T.PathIndex = 0; break; }
                    if (Length <= Budget) { T.Position = Destination; Budget -= Length; ++T.PathIndex; }
                    else { T.Position += Delta / Length * Budget; Budget = 0; }
                    if (CanTroopAttack(*Defender, *Target, T, Range)) break;
                }
            }
        }
        const FVector2D Movement = T.Position - Before;
        if (Movement.Size() > 0.0001) { T.State = TEXT("moving"); T.Facing = Movement.GetSafeNormal(); }
        T.TargetPosition = CombatPoint(*Target, T.Position);
        if (!ChaosBuildingImmune(B, Target->Id) && CanTroopAttack(*Defender, *Target, T, Range))
        {
            T.State = TEXT("attacking");
            const FVector2D Aim = CombatCenter(*Target) - T.Position;
            if (Aim.Size() > 0.0001) T.Facing = Aim.GetSafeNormal();
            // Source CreepBase.tickBAttack advances the cooldown only while at
            // the target. Preserve fractional debt instead of rounding every
            // strike to a fresh host tick (or damaging continuously).
            if (T.AttackCooldown > 0) T.AttackCooldown -= Step;
            if (T.AttackCooldown <= 0)
            {
                T.AttackCooldown += LabAttackInterval(T, S, B.SimulatedAt); T.LastAttackAt = B.SimulatedAt; ++T.AttackSequence;
                if (T.Type == TEXT("C5"))
                { if (!LabStartAirburst(B, T, Target->Id)) ExplodeAttacker(B, *Defender, T); ProcessLabDeaths(B, *Defender); continue; }
                if (LabLaunchAttack(B, *Defender, T, false, Target->Id, true)) continue;
                const FString HitTarget = Target->Id;
                const FBuildingDef* BD = this->Definition(*Target);
                const double PreferredDamage = BD && ((TargetGroup == 2 && BD->Type == TEXT("wall")) || (TargetGroup == 4 && BD->Type == TEXT("tower"))) ? 2.0 : 1.0;
                const double Strike = FMath::Max(0.0, S.Damage) * DamageMultiplier() * StoreMonsterDamage(T, B.SimulatedAt) * MapBuildingDamageMultiplier(B) * (Target->Fortification > 0 ? 1. - (Target->Fortification * 10. + 10.) * .01 : 1.) * PreferredDamage;
                const double PreviousHP=Target->HP;const double Damage = FMath::Min(Target->HP, Strike);
                Target->HP = FMath::Max(0.0, Target->HP - Damage);
                InfernoMapLootBuilding(B,*Defender,*Target,PreviousHP,InfernoLootMultiplier(T));
                CombatEvent(B, TEXT("monsterAttack"), T.Id, Target->Id, T.Position, T.TargetPosition, T.Type, *Target, S.SourceRange > 0, Damage);
                if (Target->HP == 0)
                {
                    DestroyBattleBuilding(B, *Defender, *Target, T, Damage);
                    T.Target.Reset(); T.Path.Reset();
                }
                InfernoAfterAttack(B,*Defender,T,false,HitTarget,true,Damage);
                LabAfterAttack(B, *Defender, T, false, HitTarget, true, Strike);
                ProcessLabDeaths(B, *Defender);
            }
        }
    }
    TickInfernoMonsters(B, *Defender, Step);
    TickHealing(B, *Defender, Step);
    TickLabCombat(B, *Defender, Step);
    // Defenses select targets and resolve every strike on the host. Visual
    // events cannot submit damage, create a projectile hit or decide victory.
    for (FBuilding& Defense : Defender->Buildings)
    {
        // BTOWER.canAttack blocks construction/upgrades, not ongoing repairs.
        if (TickMapStronghold(B, *Defender, Defense, Step)) continue;
        if (TickInfernoTower(B, *Defender, Defense, Step)) continue;
        if (TickRailgun(B, *Defender, Defense, Step)) continue;
        if (ChaosVacuumTower(B, *Defender, Defense, Step)) continue;
        const FLevel* L = Stats(Defense); if (BYMTrapRules::IsTrap(Defense.Type) || !L || Defense.HP <= 0 || Defense.Level == 0 || HasWork(Defense) || L->Damage <= 0 || L->Range <= 0) continue;
        double& Cooldown = B.DefenseCooldown.FindOrAdd(Defense.Id);
        FTroop* Target = nullptr; double Closest = L->Range;
        const FVector2D Origin = CombatCenter(Defense);
        const FBuildingDef* BuildingDef = this->Definition(Defense);
        const int32 TargetMode = BuildingDef ? BuildingDef->TargetFlyerMode : 1;
        auto CanTarget = [&](const FTroop& T)
        {
            const FMonsterDef* Monster = Monsters.Find(T.Type);
            return Monster && LabTargetable(T) && (TargetMode == 1 || (TargetMode == 2 ? UnitAirTarget(T) : UnitGroundTarget(T)));
        };
        for (FTroop& T : B.Troops) if (T.HP > 0 && CanTarget(T))
        {
            // Tower Targeting.getCreepsInRange converts FromISO before testing
            // its radius; unlike creep locomotion, this is a ground-space metric.
            const double Dist = (T.Position - Origin).Size(); if (Dist <= Closest) { Closest = Dist; Target = &T; }
        }
        FDefenseBurst* Burst = nullptr;
        auto BeginCooling = [&]()
        {
            if (!Burst) return;
            const int32 Fired = L->BurstShots - Burst->ShotsRemaining;
            Burst->CoolingStartFrame = 32 + ((Fired * 4) % 9);
            Burst->Phase = TEXT("cooling"); Burst->PhaseSeconds = (55 - Burst->CoolingStartFrame) * 2.0 / 40.0;
            Burst->Remaining = Burst->PhaseSeconds; Burst->StartedAt = B.SimulatedAt; Cooldown = 0;
        };
        if (Defense.Type == 25)
        {
            // BUILDING25 has a charge, finite pulse train and a cooling
            // animation. Its 4/40-second pulse interval is not an endless DPS
            // interval; keep these phases authoritative and saveable.
            Burst = &B.DefenseBursts.FindOrAdd(Defense.Id);
            if (Burst->Phase == TEXT("idle"))
            {
                if (Target)
                {
                    Burst->Phase = TEXT("charging"); Burst->PhaseSeconds = 32.0 / 40.0;
                    Burst->Remaining = Burst->PhaseSeconds; Burst->StartedAt = B.SimulatedAt;
                    Burst->ShotsRemaining = L->BurstShots; Cooldown = 0;
                    FDefenseVisual& Visual = B.DefenseVisuals.FindOrAdd(Defense.Id);
                    Visual.Target = Target->Id; Visual.Facing = (Target->Position - Origin).GetSafeNormal();
                }
                continue;
            }
            if (Burst->Phase == TEXT("charging") || Burst->Phase == TEXT("cooling"))
            {
                Burst->Remaining = FMath::Max(0.0, Burst->Remaining - Step);
                if (Burst->Remaining > 0.000001) continue;
                Burst->PhaseSeconds = 0; Burst->Remaining = 0; Burst->StartedAt = B.SimulatedAt;
                if (Burst->Phase == TEXT("cooling")) { Burst->Phase = TEXT("idle"); Burst->ShotsRemaining = 0; }
                else { Burst->Phase = TEXT("active"); Cooldown = L->AttackInterval; }
                continue;
            }
            if (!Target) { BeginCooling(); continue; }
        }
        if (Cooldown > 0) Cooldown -= Step;
        if (Cooldown > 0) continue;
        if (Target)
        {
            if (ChaosJarShot(B, Defense, Target->Id, Target->Position))
            { Cooldown += L->AttackInterval; if (Burst && --Burst->ShotsRemaining <= 0) BeginCooling(); continue; }
            const FVector2D Impact = Target->Position;
            // Source Fire methods truncate the per-shot amount after their
            // health multiplier; a damaged tower does not keep full firepower.
            const double ShotDamage = BYMCombatRules::TowerShotDamage(L->Damage * StoreTowerDamage(B, Defense.Type, B.SimulatedAt), Defense.HP, L->HP, DamageMultiplier() * MapTowerBonus(B));
            FDefenseVisual& Visual = B.DefenseVisuals.FindOrAdd(Defense.Id);
            Visual.Target = Target->Id; Visual.Facing = (Impact - Origin).GetSafeNormal(); Visual.LastAttackAt = B.SimulatedAt; ++Visual.AttackSequence;
            CombatEvent(B, TEXT("defenseAttack"), Defense.Id, Target->Id, Origin, Impact, Target->Type, Defense, true, FMath::Min(Target->HP, CatapultDamage(*Target, ShotDamage, B.SimulatedAt)));
            for (FTroop& T : B.Troops) if (T.HP > 0 && CanTarget(T) && (&T == Target || (L->Splash > 0 && (T.Position - Impact).Size() <= L->Splash)))
            {
                const double Damage = FMath::Min(T.HP, CatapultDamage(T, ShotDamage, B.SimulatedAt));
                T.HP = FMath::Max(0.0, T.HP - Damage);
                if (T.HP == 0)
                { T.State = TEXT("dead"); CombatEvent(B, TEXT("troopDied"), Defense.Id, T.Id, Origin, T.Position, T.Type, Defense, true, Damage); }
            }
            Cooldown += L->AttackInterval;
            if (Burst && --Burst->ShotsRemaining <= 0) BeginCooling();
        }
        else Cooldown = 0;
    }
    TickInfernoTowerProjectiles(B, *Defender, Step);
    TickTraps(B, *Defender, Step);
    TickInfernoMonsters(B, *Defender, 0.);
    ProcessLabDeaths(B, *Defender);
    SettleChampionHealth(B);
}

void FBYMSimulation::FImpl::EndBattle(const FString& AttackerId, bool bAttackerWon, const FString& Reason, bool bContested)
{
    FBattle* B = Battles.Find(AttackerId); if (!B) return;
    SettleChampionHealth(*B);
    FYard* Attacker = FindYard(B->Attacker); FYard* Defender = FindYard(B->Defender);
    // Settle repair/hatching through the actual end time while UnderAttack
    // still blocks collector production. This also covers expiry and scouting
    // cancellation without a final combat step; never discard elapsed work.
    const bool bDecoyWasUnexploded = B->Chaos.Type == TEXT("decoy") && !B->Chaos.bExploded;
    if (Defender)
    {
        Advance(*Defender);
        EndChaos(*B, *Defender, true);
        CleanupInfernoHousingResidents(*B, *Defender);
        SettleChampionHealth(*B);
    }
    if (bContested && Defender && bDecoyWasUnexploded && B->Chaos.bExploded && B->InfernoKind == 0 && B->MapCellId.IsEmpty())
    {
        int32 Alive = 0; bool bHallDestroyed = false;
        for (const FBuilding& Building : Defender->Buildings) if (IsCombatObjective(Building))
        { if (Building.HP > 0) ++Alive; if (Building.Type == 14 && Building.HP <= 0) bHallDestroyed = true; }
        bAttackerWon = bAttackerWon || bHallDestroyed || (!B->CarnageStage && B->InitialBuildings > 0 && (B->InitialBuildings - Alive) * 2 >= B->InitialBuildings);
    }
    const bool bInfernoHandled = Attacker && Defender && (FinishCarnageBattle(*B, *Attacker, *Defender, bContested, Reason) || FinishInfernoMapBattle(*B, *Attacker, *Defender, bContested, bAttackerWon, Reason) || FinishInfernoBattle(*B, *Attacker, *Defender, bContested));
    const FMapCell* BattleCell = MapCells.Find(B->MapCellId);
    const bool bMapSite = BattleCell && BattleCell->Kind != 101;
    if (BattleCell && Defender && bContested) bAttackerWon = MapDamagePercent(*Defender) >= 90.;
    FYard* DefendingOwner = bMapSite && BattleCell ? Yards.Find(BattleCell->Owner) : Defender;
    if (!bInfernoHandled && Attacker && Defender && bContested)
    {
        const UBYMSettings* Settings = GetDefault<UBYMSettings>();
        Defender->ShieldUntil = bMapSite ? 0. : Now + FMath::Clamp(static_cast<double>(Settings->ShieldSeconds), 0.0, 31536000.0);
        FYard& Winner = bAttackerWon ? *Attacker : (DefendingOwner ? *DefendingOwner : *Defender); FYard& Loser = bAttackerWon ? (DefendingOwner ? *DefendingOwner : *Defender) : *Attacker;
        if (!bMapSite || DefendingOwner)
        {
        Winner.RP = FMath::Min<int64>(static_cast<int64>(ResourceLimit), Winner.RP + FMath::Clamp(Settings->RPWin, 0, 1000000));
        const int64 Minimum = Settings->bClampRPAtZero ? 0 : -static_cast<int64>(ResourceLimit);
        Loser.RP = FMath::Max<int64>(Minimum, Loser.RP - FMath::Clamp(Settings->RPLoss, 0, 1000000));
        Winner.Wins = FMath::Min(Winner.Wins + 1, 100000000); Loser.Losses = FMath::Min(Loser.Losses + 1, 100000000);
        }
        FYard* LootOwner = DefendingOwner ? DefendingOwner : Defender;
        int64 Loot[4] = {0, 0, 0, 0};
        if (bAttackerWon)
        {
            const int64 Cap = Storage(*Attacker);
            for (int32 I = 0; I < 4; ++I)
            {
                Loot[I] = FMath::Min<int64>(static_cast<int64>(LootOwner->Resource[I] * FMath::Clamp(static_cast<double>(Settings->InvasionLootFraction), 0.0, 1.0)), FMath::Max<int64>(0, Cap - Attacker->Resource[I]));
                LootOwner->Resource[I] -= Loot[I]; Attacker->Resource[I] += Loot[I];
                if (!IsBeginnerRival(*Attacker)) Attacker->EarnedExperience = BYMExperience::Add(Attacker->EarnedExperience, BYMExperience::LootReward(Loot[I]));
            }
        }
        for (int32 I = 0; I < 4; ++I) Loot[I] += B->Chaos.Loot[I]; // Already credited during the Vacuum siphon.
        for (FYard* Y : {Attacker, LootOwner})
        {
            FObject L = Obj(); L->SetStringField(TEXT("battle"), B->Id); L->SetStringField(TEXT("opponent"), Y == Attacker ? Defender->Name : Attacker->Name);
            L->SetStringField(TEXT("role"), Y == Attacker ? TEXT("attacker") : TEXT("defender"));
            L->SetBoolField(TEXT("won"), Y == &Winner); L->SetBoolField(TEXT("contested"), true);
            L->SetStringField(TEXT("reason"), Reason); L->SetNumberField(TEXT("at"), Now);
            L->SetObjectField(TEXT("loot"), ResourceObject(Loot)); Y->Log.Insert(L, 0); if (Y->Log.Num() > 20) Y->Log.SetNum(20);
        }
    }
    else if (!bInfernoHandled && Attacker)
    {
        // Scouting expiry/cancellation has a visible outcome, but never awards RP,
        // removes reserves, or shields a defender who was not actually attacked.
        FObject L = Obj(); L->SetStringField(TEXT("battle"), B->Id);
        L->SetStringField(TEXT("opponent"), Defender ? Defender->Name : TEXT("Unavailable yard"));
        L->SetStringField(TEXT("role"), TEXT("attacker")); L->SetBoolField(TEXT("won"), false);
        L->SetBoolField(TEXT("contested"), false); L->SetStringField(TEXT("reason"), Reason); L->SetNumberField(TEXT("at"), Now);
        const int64 Loot[4] = {0, 0, 0, 0}; L->SetObjectField(TEXT("loot"), ResourceObject(Loot));
        Attacker->Log.Insert(L, 0); if (Attacker->Log.Num() > 20) Attacker->Log.SetNum(20);
    }
    if (Attacker && !B->InfernoMapKind)
    {
        const FString Opponent = Defender ? Defender->Name : TEXT("Unavailable yard");
        const FString Outcome = !bContested ? TEXT("Invasion ended without combat") : bAttackerWon ? TEXT("Invasion won") : TEXT("Invasion lost");
        ReportActivity(*Attacker, Outcome + TEXT(" against ") + Opponent + TEXT(". ") + Reason, TEXT("invasions ended"), DefendingOwner);
        if (BattleCell && bContested && bAttackerWon && BattleCell->Kind >= 102 && BattleCell->Kind <= 104)
            ReportActivity(*Attacker, TEXT("Captured territory: ") + Opponent + TEXT(" (cell ") + BattleCell->Id + TEXT(")."), TEXT("territories captured"), DefendingOwner);
    }
    FinishMapBattle(*B, bAttackerWon, bContested);
    if (Attacker && !Attacker->Log.IsEmpty() && BattleCell)
    {
        FObject L = Attacker->Log[0]; L->SetStringField(TEXT("mapCellId"), B->MapCellId);
        L->SetNumberField(TEXT("territoryKind"), BattleCell->Kind); L->SetStringField(TEXT("territoryName"), Defender ? Defender->Name : FString());
        L->SetBoolField(TEXT("captured"), bContested && bAttackerWon && BattleCell->Kind >= 102 && BattleCell->Kind <= 104);
    }
    // The terminal strike and death/destruction events must survive removal
    // of battle authority long enough for the next client snapshot to see them.
    PruneCompletedBattles();
    FObject Presentation = BattleJSON(*B, false); Presentation->RemoveField(TEXT("shieldConsentUntil"));
    Presentation->SetStringField(TEXT("phase"), TEXT("completed")); Presentation->SetBoolField(TEXT("canDeploy"), false);
    Presentation->SetNumberField(TEXT("remainingSeconds"), 0); Presentation->SetNumberField(TEXT("finishedAt"), Now);
    CompletedBattles.Add(B->Defender, Presentation);
    const FBattle FinishedBattle = *B;
    Battles.Remove(AttackerId);
    CleanupInfernoBattle(FinishedBattle);
    if (FinishedBattle.InfernoMapKind == 1)
        if (const FYard* Owner = Yards.Find(FinishedBattle.InfernoAttackerOwner)) if (Owner->bBot) InfernoWildYards.Remove(FinishedBattle.Defender);
}

#include "BYMSimulationRivalTurns.inl"

void FBYMSimulation::FImpl::BotAction(FYard& Y)
{
    if (IsBeginnerRival(Y)) { BeginnerBotAction(Y); return; }
    // A retiring advanced army may finish its already active invasion. Other
    // pending conversions wait, including owners of contested map territories.
    if (PendingBeginnerRivals.Contains(Y.Id) && !Battles.Contains(Y.Id)) return;
    if (Battles.Contains(InfernoYardId(Y.Id))) { BotInfernoDeploy(Y); return; }
    if (UnderAttack(InfernoYardId(Y.Id))) return;
    Advance(Y);
    auto Command = [&](const TCHAR* Operation, const FObject& Params) { FObject Response; Decode(Execute(Y.Id, Operation, Params), Response); return Flag(Response, TEXT("ok")); };
    auto DeployArmy = [&]()
    {
        FBattle* Battle = Battles.Find(Y.Id); if (!Battle) return;
        const FYard* TargetYard = FindYard(Battle->Defender); if (!TargetYard) return;
        int64 Capacity = 0;
        for (const FBuilding& F : Y.Buildings) if (F.Type == 5 && F.HP > 0 && !HasWork(F) && !F.bRepairing) { const FLevel* S = Stats(F); if (S) Capacity = FMath::Max(Capacity, static_cast<int64>(S->Capacity)); }
        int64 Used = FlingerUsed(*Battle);
        TArray<FString> Types; Y.Army.GetKeys(Types);
        Types.Sort([](const FString& A, const FString& B) { const bool AH = BYMHealingRules::IsHealer(A), BH = BYMHealingRules::IsHealer(B); return AH != BH ? !AH : A < B; });
        for (const FString& Type : Types)
        {
            const FMonsterDef* M = Monsters.Find(Type); if (!M || !IsOperationalMonster(Type)) continue;
            const FMonsterStats& S = MonsterStats(Y, *M);
            int32 Count = FMath::Min3(FMath::Min(100, TroopLimit() - Battle->Deployed), Y.Army.FindRef(Type), static_cast<int32>(FMath::Max<int64>(0, Capacity - Used) / S.Housing));
            if (BYMHealingRules::IsHealer(Type)) Count = FMath::Min(Count, FMath::Min(2, Battle->Deployed / 8));
            else if (Y.Army.FindRef(TEXT("C15")) > 0 || Y.Army.FindRef(TEXT("C16")) > 0)
            {
                const FMonsterDef* Healer = Monsters.Find(Y.Army.FindRef(TEXT("C16")) > 0 ? TEXT("C16") : TEXT("C15"));
                if (Healer && Capacity >= 8 * S.Housing + MonsterStats(Y, *Healer).Housing)
                    Count = FMath::Min(Count, static_cast<int32>(FMath::Max<int64>(0, Capacity - Used - MonsterStats(Y, *Healer).Housing) / S.Housing));
            }
            if (Count < 1) continue;
            if (DeployRivalGroup(Y, *TargetYard, Type, Count)) Used += static_cast<int64>(Count) * S.Housing;
        }
    };
    if (FBattle* B = Battles.Find(Y.Id))
    {
        if (B->Deployed == 0) DeployArmy();
        BotChampionDeploy(Y);
        BotCatapult(Y, *B);
        BotChaosDeploy(Y, *B);
        return;
    }
    if (UnderAttack(Y.Id)) return;
    MigrateBotLayout(Y);
    ++Y.Decisions;
    BotStoreBoosts(Y);
    if (Y.Decisions % 7 == 0 && ClaimBotMission(Y)) return;
    if (RivalBattleAvailable() && BotCarnageAction(Y)) { DeployArmy(); BotChampionDeploy(Y); return; }
    if (BotInfernoAction(Y)) { DeployArmy(); BotChampionDeploy(Y); return; }
    if (ChaosBotDecision(Y)) return;
    if (BotMapAction(Y)) { DeployArmy(); BotChampionDeploy(Y); return; }
    if (Y.Decisions % 9 == 0 && BotLayoutMove(Y)) return;
    // Collection uses the same capped server command as players, never an AI income bonus.
    Command(TEXT("collect"), Obj());
    for (const FBuilding& B : Y.Buildings)
    {
        const FLevel* L = Stats(B); if (L && B.HP < L->HP && !B.bRepairing)
        { FObject P = Obj(); P->SetStringField(TEXT("building"), B.Id); if (Command(TEXT("repair"), P)) return; }
    }
    if (BotChampionAction(Y)) return;
    if (BotRailgunAction(Y)) return;
    if (BotTrapAction(Y)) return;
    if (LabBotDecision(Y)) return;
    // Use the same confirmed FIX command, after ordinary free repairs have
    // started. A bounded policy retains the rival's existing Shiny reserve.
    if (Y.Decisions % 47 == 0)
    {
        const FInstantRepairQuote Quote = InstantRepairQuote(Y);
        if (Quote.Reason.IsEmpty() && Quote.Price <= 50 && (Quote.Price == 0 || Y.Shiny - Quote.Price >= 250))
        {
            FObject P = Obj(); P->SetStringField(TEXT("code"), TEXT("FIX")); P->SetNumberField(TEXT("revision"), Y.StorePurchaseRevision);
            P->SetNumberField(TEXT("maxPrice"), Quote.Price); P->SetStringField(TEXT("repairKey"), Quote.Key);
            P->SetNumberField(TEXT("maxDamage"), Quote.MissingHealth); P->SetNumberField(TEXT("maxCount"), Quote.DamagedCount);
            if (Command(TEXT("shopBuy"), P)) return;
        }
    }
    // Rivals use the same priced, capacity-checked worker/shop commands. One
    // bounded action at a time preserves their construction and combat budget.
    if (Y.Decisions % 12 == 0 && StoreReason(Y).IsEmpty())
    {
        const bool Expand = Y.ExpansionLevel < 6 && Y.Decisions % 36 == 0;
        const bool Pack = Y.PackingLevel < 10 && Y.Decisions % 24 == 0;
        FObject P = Obj();
        if (Expand) { P->SetStringField(TEXT("code"), TEXT("ENL")); P->SetNumberField(TEXT("expectedLevel"), Y.ExpansionLevel); }
        else if (Pack) { P->SetStringField(TEXT("code"), TEXT("BIP")); P->SetNumberField(TEXT("expectedLevel"), Y.PackingLevel); }
        else if (Y.PurchasedWorkers < 4) { P->SetStringField(TEXT("code"), TEXT("BEW")); P->SetNumberField(TEXT("expectedLevel"), Y.PurchasedWorkers); }
        if (P->HasField(TEXT("code")) && Command(TEXT("shopBuy"), P)) return;
    }
    // NXT rival policy: a rare paid boost for a yard with four productive
    // collectors. Use the same host command and preserve a 250-Shiny reserve.
    if (Y.Decisions % 97 == 0 && Y.Shiny >= BYMStoreRules::ProductionOverdrivePrice + 250
        && ProductionOverdriveReason(Y).IsEmpty())
    {
        int32 Productive = 0;
        for (const FBuilding& Building : Y.Buildings) if (Building.Type >= 1 && Building.Type <= 4)
        {
            const FLevel* Level = Stats(Building);
            if (Level && Y.Resource[Building.Type - 1] < Storage(Y) / 2
                && BYMEconomy::CanProduce(CollectorState(Building), CollectorRules(*Level), RepairState(Building, *Level), HasWork(Building))) ++Productive;
        }
        if (Productive >= 4)
        {
            FObject Purchase = Obj(); Purchase->SetStringField(TEXT("code"), TEXT("POD"));
            Purchase->SetNumberField(TEXT("revision"), Y.StorePurchaseRevision); Purchase->SetNumberField(TEXT("maxPrice"), BYMStoreRules::ProductionOverdrivePrice);
            if (Command(TEXT("shopBuy"), Purchase)) return;
        }
    }
    if (Y.Decisions % 41 == 0 && Y.Shiny >= 280 && StoreReason(Y).IsEmpty())
    {
        FConsumableQuote Quote; bool bSelected = false;
        if (HatcheryRateAt(Y, Now) == 1)
            for (const FTraining& Training : Y.Queue) if (Training.bActive && Training.Remaining >= 300.)
            {
                const FBuilding* Hatchery = FindBuilding(Y, Training.Building);
                if (Hatchery && HatcheryPauseReason(*Hatchery).IsEmpty())
                { ConsumableQuote(Y, TEXT("HOD"), Quote); bSelected = Quote.Reason.IsEmpty(); if (bSelected) break; }
            }
        if (!bSelected) for (int32 Resource = 0; Resource < 4; ++Resource)
        {
            if (Y.Resource[Resource] >= Storage(Y) / 10) continue;
            FConsumableQuote Candidate; ConsumableQuote(Y, FString::Printf(TEXT("BR%d1"), Resource + 1), Candidate);
            if (Candidate.Reason.IsEmpty() && Candidate.Price <= 30 && Y.Shiny - Candidate.Price >= 250)
            { Quote = Candidate; bSelected = true; break; }
        }
        if (bSelected)
        {
            FObject P = Obj(); P->SetStringField(TEXT("code"), Quote.Code); P->SetNumberField(TEXT("revision"), Y.StorePurchaseRevision);
            P->SetNumberField(TEXT("maxPrice"), Quote.Price);
            if (Quote.Resource >= 0) { P->SetNumberField(TEXT("maxQuantity"), static_cast<double>(Quote.Quantity)); P->SetNumberField(TEXT("capacity"), static_cast<double>(Quote.Capacity)); }
            if (Command(TEXT("shopBuy"), P)) return;
        }
    }
    if (Y.Decisions % 10 == 0 && AvailableWorkers(Y) > 0)
    {
        for (const FYard::FMushroom& M : Y.Mushrooms) if (!M.bPicking)
        { FObject P = Obj(); P->SetStringField(TEXT("id"), M.Id); if (Command(TEXT("clearmushroom"), P)) return; }
    }
    int64 ReadyArmyHousing = 0;
    for (const TPair<FString, int32>& P : Y.Army) { const FMonsterDef* M = Monsters.Find(P.Key); if (M) ReadyArmyHousing += static_cast<int64>(P.Value) * MonsterStats(Y, *M).Housing; }
    if (Y.Decisions % 4 == 0)
    {
        for (const FBuilding& Bunker : Y.Buildings) if (Bunker.Type == 22 && BunkerManageReason(Y, Bunker).IsEmpty())
        {
            TArray<FString> Types; Y.Army.GetKeys(Types); Types.Sort();
            for (const FString& Type : Types) if (BYMBunkerRules::IsAllowedSpecies(Type) && Y.Army.FindRef(Type) > 1)
            {
                const FMonsterDef* Definition = Monsters.Find(Type); if (!Definition) continue;
                const int32 Space = BYMBunkerRules::Capacity(Bunker.Level) - BunkerUsed(Y, Bunker);
                const int32 Count = FMath::Min3(5, Y.Army.FindRef(Type) / 2, Space / MonsterStats(Y, *Definition).Housing);
                if (Count <= 0) continue;
                FObject Params = Obj(); Params->SetStringField(TEXT("building"), Bunker.Id); Params->SetStringField(TEXT("type"), Type); Params->SetNumberField(TEXT("count"), Count);
                if (Command(TEXT("bunkerTransfer"), Params)) return;
            }
        }
    }
    if (ReadyArmyHousing >= 100 && TryBackyardRaid(Y, false))
    {
        DeployArmy(); BotChampionDeploy(Y); return;
    }
    if ((Y.Decisions % 3) == 1)
    {
        // Rivals buy discovery and research through the same Putty, level and
        // per-Academy occupancy checks as human players. No free AI unlocks.
        TArray<FString> Types; Monsters.GetKeys(Types);
        Types.Sort([this](const FString& A, const FString& B)
        { const FMonsterDef& DA = Monsters.FindChecked(A); const FMonsterDef& DB = Monsters.FindChecked(B); return DA.UnlockPutty == DB.UnlockPutty ? A < B : DA.UnlockPutty < DB.UnlockPutty; });
        for (const FString& Type : Types)
        {
            const FMonsterDef& M = Monsters.FindChecked(Type);
            if (!ResearchReason(Y, M).IsEmpty()) continue;
            FObject P = Obj(); P->SetStringField(TEXT("type"), Type); if (Command(TEXT("research"), P)) return;
        }
        for (const FString& Type : Types)
        {
            const FMonsterDef& M = Monsters.FindChecked(Type);
            if (!UnlockReason(Y, M).IsEmpty()) continue;
            FObject P = Obj(); P->SetStringField(TEXT("type"), Type); if (Command(TEXT("unlock"), P)) return;
        }
    }
    // Retire a small surplus of starter creatures to make room for variety.
    // The same owned-roster reservation and arrival payout applies to rivals.
    if (Y.Decisions % 19 == 0 && Y.Army.FindRef(TEXT("C1")) >= 12 && Y.MonsterLevels.Num() > 1
        && UsedHousing(Y) >= Housing(Y) && Y.Resource[3] < Storage(Y) * 3 / 4 && JuicerReason(Y).IsEmpty())
    {
        const FBuilding* Machine = Juicer(Y); FObject P = Obj(), Selection = Obj(), Expected = Obj();
        Selection->SetNumberField(TEXT("C1"), 3); Expected->SetNumberField(TEXT("C1"), Y.Army.FindRef(TEXT("C1")));
        P->SetStringField(TEXT("building"), Machine->Id); P->SetNumberField(TEXT("expectedLevel"), Machine->Level);
        P->SetObjectField(TEXT("selection"), Selection); P->SetObjectField(TEXT("expected"), Expected);
        if (Command(TEXT("juice"), P)) return;
    }
    if (UsedHousing(Y) < Housing(Y) && QueuedMonsters(Y) < (ControlCenter(Y) ? 60 : 12))
    {
        TArray<FString> Types; Monsters.GetKeys(Types); Types.Sort();
        const int32 Offset = Types.Num() > 0 ? static_cast<int32>((GetTypeHash(Y.Id) + Y.Decisions) % Types.Num()) : 0;
        for (int32 I = 0; I < Types.Num(); ++I)
        {
            const FMonsterDef& M = Monsters.FindChecked(Types[(Offset + I) % Types.Num()]);
            int32 Count = FMath::Min(5, MaxTrainCount(Y, M));
            if (BYMHealingRules::IsHealer(M.Id))
            {
                int32 Fighters = 0, Healers = Y.Army.FindRef(TEXT("C15")) + Y.Army.FindRef(TEXT("C16"));
                for (const auto& Stock : Y.Army) if (!BYMHealingRules::IsHealer(Stock.Key)) Fighters += Stock.Value;
                for (const FTraining& Entry : Y.Queue) { if (BYMHealingRules::IsHealer(Entry.Type)) Healers += Entry.Count; else Fighters += Entry.Count; }
                Count = FMath::Min(Count, FMath::Max(0, FMath::Min(2, Fighters / 8) - Healers));
            }
            if (Count > 0) { FObject P = Obj(); P->SetStringField(TEXT("type"), M.Id); P->SetNumberField(TEXT("count"), Count); if (Command(TEXT("train"), P)) return; }
        }
    }
    // Upgrade production, storage, capacity and defenses. The same prerequisites and resource checks apply.
    const int32 Priorities[] = {14, 4, 1, 2, 3, 6, 15, 20, 13, 8, 26, 51, 5, 22, 12, 11, 9, 116, 134, 133};
    const int32 Offset = Y.Decisions % UE_ARRAY_COUNT(Priorities);
    for (int32 I = 0; I < UE_ARRAY_COUNT(Priorities); ++I)
    {
        const int32 Type = Priorities[(Offset + I) % UE_ARRAY_COUNT(Priorities)];
        for (const FBuilding& B : Y.Buildings) if (B.Type == Type && UpgradeReason(Y, B).IsEmpty())
        { FObject P = Obj(); P->SetStringField(TEXT("building"), B.Id); if (Command(TEXT("upgrade"), P)) return; }
    }
    // Map Room is an original prerequisite for Flinger level 2. Rivals must be
    // able to construct it through the same cost/quantity/requirement checks.
    for (const int32 Type : {12, 11, 26, 51, 13, 16, 9, 116, 20, 22, 21, 1, 2, 3, 4, 6, 15, 23, 25, 10, 134, 133})
    {
        const FBuildingDef* D = Buildings.Find(Type); int32 X = 0, PosY = 0;
        if (!D || !BuildReason(Y, *D).IsEmpty() || !FreeSpot(Y, D->Cells, X, PosY, Type)) continue;
        FObject P = Obj(); P->SetNumberField(TEXT("type"), Type); P->SetNumberField(TEXT("x"), X); P->SetNumberField(TEXT("y"), PosY);
        if (Command(TEXT("build"), P)) return;
    }
}

#include "BYMSimulationMonsterManagement.inl"
#include "BYMSimulationMissions.inl"
#include "BYMSimulationLabResearch.inl"
#include "BYMSimulationLabPersistence.inl"
#include "BYMSimulationTraps.inl"
#include "BYMSimulationBuildingRecycle.inl"
#include "BYMSimulationTrapsPersistence.inl"
#include "BYMSimulationRailgun.inl"
#include "BYMSimulationRailgunPersistence.inl"
#include "BYMSimulationChampions.inl"
#include "BYMSimulationChampionPresentation.inl"
#include "BYMSimulationChampionPersistence.inl"
#include "BYMSimulationChampionBots.inl"
#include "BYMSimulationAdminGrants.inl"
#include "BYMSimulationInferno.inl"
#include "BYMSimulationInfernoPersistence.inl"
#include "BYMSimulationInfernoHousing.inl"
#include "BYMSimulationChaosRules.inl"
#include "BYMSimulationChaosEconomy.inl"
#include "BYMSimulationChaosPersistence.inl"

FBYMSimulation::FBYMSimulation() : Impl(MakeUnique<FImpl>()) {}
FBYMSimulation::~FBYMSimulation() = default;

bool FBYMSimulation::Initialize(const TSharedPtr<FJsonObject>& Saved, FString& Error)
{
#if WITH_DEV_AUTOMATION_TESTS
    const FString MapRulesOverride = Impl->MapRulesOverrideForAutomation;
    const double HostClockOverride = Impl->HostClockOverrideForAutomation;
#endif
    Impl = MakeUnique<FImpl>(); Impl->Now = static_cast<double>(FDateTime::UtcNow().ToUnixTimestamp());
    Impl->EventWallNow = Impl->Now;
#if WITH_DEV_AUTOMATION_TESTS
    Impl->MapRulesOverrideForAutomation = MapRulesOverride;
    if (HostClockOverride >= 0) Impl->Now = Impl->EventWallNow = HostClockOverride;
#endif
    if (!Impl->LoadCatalog(Error) || !Impl->LoadEconomyRules(Error) || !Impl->LoadMapRules(Error) || !Impl->LoadMissionRules(Error) || !Impl->LoadLabRules(Error) || !Impl->LoadTrapRules(Error) || !Impl->LoadRailgunRules(Error) || !Impl->LoadChampionRules(Error) || !Impl->LoadInfernoRules(Error) || !Impl->LoadInfernoMapRules(Error) || !Impl->LoadChaosRules(Error) || !Impl->LoadCarnageRules(Error)) return false;
    if (Saved.IsValid() && !Impl->LoadSave(Saved, Error)) return false;
    const int32 DesiredBots = FMath::Clamp(GetDefault<UBYMSettings>()->RivalBotCount, 0, 10000);
    static const TCHAR* First[] = {TEXT("Bramble"), TEXT("Moss"), TEXT("Crag"), TEXT("Thorn"), TEXT("Boulder"), TEXT("Goo"), TEXT("Bog"), TEXT("Rubble"), TEXT("Feral"), TEXT("Ember"), TEXT("Hollow"), TEXT("Iron"), TEXT("Twilight"), TEXT("Mushroom"), TEXT("Grim"), TEXT("Wild")};
    static const TCHAR* Last[] = {TEXT("Fangs"), TEXT("Keepers"), TEXT("Raiders"), TEXT("Maws"), TEXT("Claws"), TEXT("Stompers"), TEXT("Horde"), TEXT("Sentinels"), TEXT("Burrow"), TEXT("Hive"), TEXT("Wardens"), TEXT("Howlers"), TEXT("Guard"), TEXT("Brawlers"), TEXT("Wanderers"), TEXT("Hunters")};
    int32 NextBot = 1;
    while (Impl->BotIds.Num() < DesiredBots)
    {
        if (Impl->YardIds.Num() >= 100000) { Error = TEXT("The world has reached the maximum of 100,000 combined player and rival yards."); return false; }
        const FString Id = FString::Printf(TEXT("bot-%06d"), NextBot); ++NextBot; if (Impl->Yards.Contains(Id)) continue;
        const int32 Index = NextBot - 2;
        const FString Name = FString::Printf(TEXT("%s %s %03d"), First[Index % UE_ARRAY_COUNT(First)], Last[(Index / UE_ARRAY_COUNT(First)) % UE_ARRAY_COUNT(Last)], Index + 1);
        FYard Y = Impl->NewYard(Id, Name, true);
        if (Y.Buildings.Num() != 11) { Error = TEXT("The configured yard is too small for the complete starter layout. Set Yard Cells to at least 40."); return false; }
        Impl->BotIds.Add(Id); Impl->YardIds.Add(Id); Impl->Yards.Add(Id, MoveTemp(Y));
    }
    Impl->BotIds.Sort(); Impl->YardIds.Sort();
    for (int32 Index = 0; Index < Impl->BotIds.Num(); ++Index)
        Impl->RivalIndex.Add(Impl->BotIds[Index], Index);
    Impl->RefreshBeginnerRivals(true);
    if (!Impl->EnsureMapPopulation(Impl->YardIds.Num(), Error)) return false;
    for (const FString& Owner : Impl->YardIds) if (!Impl->AddMapPlayer(Owner, Error)) return false;
    for (const FString& Bot : Impl->BotIds) if (FYard* Yard = Impl->Yards.Find(Bot)) Impl->MigrateBotLayout(*Yard);
    for (const FString& Owner : Impl->YardIds) if (FYard* Yard = Impl->Yards.Find(Owner)) Impl->RefreshCarnage(*Yard);
    Impl->RunRivals(0); // Build the initial queue outside gameplay frames.
    Impl->bInitialized = true; Error.Reset(); return true;
}

TSharedPtr<FJsonObject> FBYMSimulation::Serialize() const
{
    FObject O = Obj(); O->SetNumberField(TEXT("schema"), 5); FArray Yards, Battles;
    TArray<FString> Keys; Impl->Yards.GetKeys(Keys); Keys.Sort();
    for (const FString& K : Keys) if (!Impl->IsMapSite(K)) Yards.Add(MakeShared<FJsonValueObject>(Impl->YardJSON(Impl->Yards.FindChecked(K), true)));
    Keys.Reset(); Impl->Battles.GetKeys(Keys); Keys.Sort();
    for (const FString& K : Keys) Battles.Add(MakeShared<FJsonValueObject>(Impl->BattleJSON(Impl->Battles.FindChecked(K), true)));
    O->SetArrayField(TEXT("yards"), Yards); O->SetArrayField(TEXT("battles"), Battles); O->SetObjectField(TEXT("worldMap"), Impl->SaveMap()); O->SetObjectField(TEXT("inferno"), Impl->InfernoSaveJSON()); O->SetObjectField(TEXT("infernoMap"), Impl->InfernoMapSaveJSON()); O->SetObjectField(TEXT("events"), Impl->CarnageSaveJSON()); return O;
}

bool FBYMSimulation::AddPlayer(const FString& Id, const FString& DisplayName, FString& Error)
{
    if (!Impl->bInitialized || Id.IsEmpty() || Id.Len() > 80 || DisplayName.IsEmpty() || DisplayName.Len() > 64 || Impl->Yards.Contains(Id) || Impl->YardIds.Num() >= 100000)
    { Error = TEXT("Player yard identity is invalid or already exists."); return false; }
    FYard Y = Impl->NewYard(Id, DisplayName, false);
    if (Y.Buildings.Num() != 11) { Error = TEXT("The configured yard is too small for the starter layout."); return false; }
    Impl->YardIds.Add(Id); Impl->Yards.Add(Id, MoveTemp(Y));
    if (!Impl->AddMapPlayer(Id, Error)) { Impl->Yards.Remove(Id); Impl->YardIds.Remove(Id); return false; }
    Error.Reset(); return true;
}

void FBYMSimulation::RemovePlayer(const FString& Id)
{
    // Used only to roll back an uncommitted registration; disconnects must never remove game state.
    const FYard* Y = Impl->Yards.Find(Id);
    if (Y && !Y->bBot && !Impl->Busy(Id)) { Impl->RemoveMapPlayer(Id); Impl->OnlineRaidTargets.Remove(Id); Impl->NextRivalDefense.Remove(Id); Impl->Yards.Remove(Id); Impl->YardIds.Remove(Id); }
}

void FBYMSimulation::SetPlayerOnline(const FString& Id, bool bOnline)
{
    FYard* Owner = Impl->Yards.Find(Id);
    if (bOnline && Owner && !Impl->IsMapSite(Id))
    {
        if (!Owner->bBot && !Impl->OnlinePlayers.Contains(Id)) Impl->OnlineRaidTargets.Add(Id);
        Impl->OnlinePlayers.Add(Id);
        Impl->TouchInfernoNeighbourActivity(*Owner);
        Impl->RefreshCarnage(*Owner);
    }
    else
    {
        if (Owner && Impl->OnlinePlayers.Contains(Id)) Impl->TouchInfernoNeighbourActivity(*Owner);
        Impl->OnlinePlayers.Remove(Id);
        Impl->OnlineRaidTargets.Remove(Id);
    }
}

bool FBYMSimulation::HasYard(const FString& Id) const { return Impl->Yards.Contains(Id); }
bool FBYMSimulation::HasActiveBattles() const { return !Impl->Battles.IsEmpty(); }
int32 FBYMSimulation::GetActiveRivalCount() const
{ return Impl->bInitialized ? FMath::Min(Impl->BotIds.Num(), FMath::Clamp(GetDefault<UBYMSettings>()->RivalBotCount, 0, 10000)) : 0; }
int32 FBYMSimulation::GetActiveBattleCount() const { return Impl->bInitialized ? Impl->Battles.Num() : 0; }
void FBYMSimulation::DrainServerActivity(TArray<FBYMServerActivity>& Out)
{
    Impl->FlushBotActivity();
    Out = MoveTemp(Impl->ServerActivity);
    Impl->ServerActivity.Reset();
}

void FBYMSimulation::Tick(double NowSeconds, float DeltaSeconds, bool bDeferRivals)
{
    if (!Impl->bInitialized || !FMath::IsFinite(NowSeconds) || !FMath::IsFinite(DeltaSeconds) || DeltaSeconds < 0) return;
    // Host-clock rollback cannot rewind construction, shields, or training.
    Impl->Now = FMath::Max(Impl->Now, NowSeconds);
    // Events intentionally track the actual host calendar, even if an admin
    // corrects the OS clock backwards. Saved run identities prevent replay.
    Impl->EventWallNow = NowSeconds;
    Impl->RefreshBeginnerRivals(false);
    // Expiry must settle even on a zero-delta tick: the host calendar is not a frame timer.
    TArray<FString> EventBattleKeys; Impl->Battles.GetKeys(EventBattleKeys);
    for (const FString& Key : EventBattleKeys)
    {
        const FBattle* B = Impl->Battles.Find(Key); if (!B || !B->CarnageStage) continue;
        if (FYard* Owner = Impl->Yards.Find(Key)) Impl->RefreshCarnage(*Owner);
        if (!Impl->CarnageBattleActive(*B)) Impl->EndBattle(Key, false, TEXT("The host-calendar event has ended."), B->Deployed > 0 || B->CatapultUsed != 0 || !B->Chaos.Id.IsEmpty());
    }
    Impl->PruneCompletedBattles();
    Impl->CombatAccumulator = FMath::Min(Impl->CombatAccumulator + static_cast<double>(DeltaSeconds), 2.0);
    const double CombatStep = FMath::Clamp(static_cast<double>(GetDefault<UBYMSettings>()->CombatSimulationStepSeconds), 0.05, 0.1);
    while (Impl->CombatAccumulator + 0.000001 >= CombatStep)
    {
        TArray<FString> Keys; Impl->Battles.GetKeys(Keys);
        for (const FString& K : Keys)
        {
            FBattle* B = Impl->Battles.Find(K); if (!B) continue;
            // The original attack uses its displayed battle countdown, not a
            // separate hidden 30-second first-deployment deadline.
            if (B->EndsAt <= Impl->Now) { Impl->EndBattle(K, false, (B->Deployed > 0 || B->CatapultUsed != 0 || !B->Chaos.Id.IsEmpty()) ? TEXT("Defense held until the time limit") : TEXT("Invasion timer expired before deployment"), B->Deployed > 0 || B->CatapultUsed != 0 || !B->Chaos.Id.IsEmpty()); continue; }
            Impl->TickBattle(*B, CombatStep);
            const FYard* Defender = Impl->FindYard(B->Defender); if (!Defender) { Impl->EndBattle(K, false, TEXT("Defending yard unavailable"), false); continue; }
            bool bTownDestroyed = false; int32 AliveBuildings = 0, AliveTroops = 0;
            for (const FBuilding& BD : Defender->Buildings) if (Impl->IsCombatObjective(BD)) { if (BD.HP > 0) ++AliveBuildings; if (BD.Type == 14 && BD.HP <= 0) bTownDestroyed = true; }
            for (const FTroop& T : B->Troops) if (T.HP > 0 && !T.bRetreated) ++AliveTroops;
            const bool bHalfDestroyed = B->InitialBuildings > 0 && (B->InitialBuildings - AliveBuildings) * 2 >= B->InitialBuildings;
            const bool bMapVictory = !B->MapCellId.IsEmpty() && Impl->MapDamagePercent(*Defender) >= 90.;
            if ((B->Deployed > 0 || B->CatapultUsed != 0 || !B->Chaos.Id.IsEmpty()) && !Impl->CatapultPending(*B) && (bMapVictory || (B->MapCellId.IsEmpty() && (bTownDestroyed || (!B->CarnageStage && B->InfernoKind != 1 && B->InfernoMapKind != 1 && bHalfDestroyed))))) Impl->EndBattle(K, true, bMapVictory ? TEXT("World Map objective reached: at least 90% building damage") : (bTownDestroyed ? TEXT("Town Hall destroyed") : TEXT("Half the defending buildings destroyed")));
            // ATTACK.Tick also considers healthy reserves before ending an
            // attack. A defeated first wave must not discard a deployable army.
            else if ((B->Deployed > 0 || B->CatapultUsed != 0 || !B->Chaos.Id.IsEmpty()) && AliveTroops == 0 && B->LabProjectiles.IsEmpty() && B->ChampionProjectiles.IsEmpty() && !Impl->CatapultKeepsBattle(*B) && !Impl->ChaosKeepsBattle(*B) && !Impl->HasDeployableReserves(*B))
                Impl->EndBattle(K, false, TEXT("All invading monsters defeated and no deployable reserves remain"));
        }
        Impl->CombatAccumulator = FMath::Max(0.0, Impl->CombatAccumulator - CombatStep);
    }
    Impl->FinishPendingBeginnerMigrations();
    // Accrual is timestamp based. A bounded batch avoids a frame spike from 1,000 rival yards.
    const int32 AccrualBatch = FMath::Min(32, Impl->YardIds.Num());
    for (int32 I = 0; I < AccrualBatch; ++I)
    {
        if (Impl->EconomyCursor >= Impl->YardIds.Num()) Impl->EconomyCursor = 0;
        if (FYard* Y = Impl->Yards.Find(Impl->YardIds[Impl->EconomyCursor++]))
        { Impl->Advance(*Y); Impl->TickInferno(*Y); }
    }
    if (!bDeferRivals && DeltaSeconds > 0.f)
    {
        // A standalone simulation step may represent several host frames.
        // Cap catch-up at one second. A rival never replays missed decisions.
        const int32 Frames = FMath::Clamp(FMath::RoundToInt(FMath::Min(1.f, DeltaSeconds) * 60.f), 1, 60);
        Impl->RunRivals(Frames * FMath::Clamp(GetDefault<UBYMSettings>()->BotActionsPerTick, 1, 100));
    }
}

void FBYMSimulation::PumpRivals()
{
    if (Impl->bInitialized)
        Impl->RunRivals(FMath::Clamp(GetDefault<UBYMSettings>()->BotActionsPerTick, 1, 100));
}

FString FBYMSimulation::Execute(const FString& Id, const FString& Operation, const FString& Payload)
{
    if (!Impl->bInitialized) return Reply(false, TEXT("World simulation is not running."));
    if (Operation.Len() > 32 || Payload.Len() > FMath::Clamp(GetDefault<UBYMSettings>()->MaxCommandBytes, 256, 65536)) return Reply(false, TEXT("Command is too large."));
    FObject Params; if (!Decode(Payload.IsEmpty() ? TEXT("{}") : Payload, Params)) return Reply(false, TEXT("Command is not a JSON object."));
    return Impl->Execute(Id, Operation, Params);
}

FString FBYMSimulation::Snapshot(const FString& Id, const FString& ViewedYardId) const
{
    return Encode(SnapshotObject(Id, ViewedYardId));
}

TSharedPtr<FJsonObject> FBYMSimulation::SnapshotObject(const FString& Id, const FString& ViewedYardId) const
{
    const auto Failure = [](const FString& Message)
    {
        FObject Result = Obj();
        Result->SetBoolField(TEXT("ok"), false);
        Result->SetStringField(TEXT("error"), Message);
        return Result;
    };
    const FYard* Home = Impl->Yards.Find(Id); if (!Home) return Failure(TEXT("No authenticated yard."));
    FString View = ViewedYardId.IsEmpty() ? Id : ViewedYardId;
    // During an invasion every click must refer to the same defending yard that
    // deployment will affect; an inspect/home request cannot change that target.
    if (const FBattle* B = Impl->Battles.Find(Id)) View = B->Defender;
    else if (const FBattle* InfernoBattle = Impl->Battles.Find(Impl->InfernoYardId(Id))) View = InfernoBattle->Defender;
    const FMapCell* ViewedCell = Impl->MapCellForYard(View);
    if (ViewedCell && ViewedCell->Kind != 101)
    {
        if (!Impl->Yards.Contains(View) && !Impl->MapGate(*Home).IsEmpty()) return Failure(Impl->MapGate(*Home));
        FString Error; const FString CellId = ViewedCell->Id;
        if (!Impl->EnsureMapSite(CellId, Error)) return Failure(Error);
        // Lazy territory yards are not in the regular economy batch. Settle
        // their saved repairs when viewed, except during a raid: TickBattle
        // must own accrual to its damage timestamp rather than wall time.
        if (!Impl->Busy(View))
            if (FYard* Site = Impl->Yards.Find(View)) Impl->Advance(*Site);
        // A reconstructed lazy site can reallocate the yard map. Never retain a
        // previous home pointer or silently swap the viewed rival for own army.
        Home = Impl->Yards.Find(Id); if (!Home) return Failure(TEXT("No authenticated yard."));
    }
    const FBattle* ArmyBattle = Impl->Battles.Find(Impl->InfernoYardId(Id));
    const bool bMapView = View.StartsWith(TEXT("inferno:")) || View.StartsWith(TEXT("infernowild:"));
    if (bMapView && View != Impl->InfernoYardId(Id) && !(ArmyBattle && ArmyBattle->Defender == View))
    {
        const FString Reason = Impl->InfernoMapScoutReason(*Home, View);
        if (!Reason.IsEmpty()) View = Id;
        else if (View.StartsWith(TEXT("infernowild:")))
        { FString Error; if (!Impl->EnsureInfernoWild(*Home, View, Error)) return Failure(Error); }
    }
    if (View.StartsWith(TEXT("infernowild:"))) Impl->TouchInfernoWildPreview(View);
    FString EventViewError; if (!Impl->ResolveCarnageView(*Home, View, EventViewError)) return Failure(EventViewError);
    const FYard* Yard = Impl->FindYard(View); if (!Yard) Yard = Home;
    if (Yard->bInferno && Yard->OwnerId != Id && !bMapView) Yard = Home;
    const bool bInfernoArmy = ArmyBattle || (Yard->bInferno && (Yard->Id.StartsWith(TEXT("inferno:")) || Yard->Id.StartsWith(TEXT("infernowild:"))));
    const FYard* OwnYard = bInfernoArmy ? Impl->OwnedInferno(*Home) : Home;
    if (!OwnYard) OwnYard = Home;
    FYard OwnedView;
    if (Yard->Id == OwnYard->Id && Yard->bInferno) { OwnedView = *Yard; OwnedView.Shiny = Home->Shiny; Yard = &OwnedView; OwnYard = Yard; }
    FObject O = Obj(); O->SetBoolField(TEXT("ok"), true); O->SetStringField(TEXT("selfId"), Id);
    O->SetStringField(TEXT("ownYardId"), OwnYard->Id); O->SetStringField(TEXT("armyYardId"), OwnYard->Id);
    O->SetObjectField(TEXT("inferno"), Impl->InfernoStatusJSON(*Home));
    O->SetObjectField(TEXT("events"), Impl->CarnageEventsJSON(*Home));
    O->SetStringField(TEXT("runtimeVersion"), BYMBuildInfo::Version());
    O->SetNumberField(TEXT("now"), Impl->Now); O->SetNumberField(TEXT("yardCells"), FMath::Max(Impl->YardWidth(*Yard), Impl->YardHeight(*Yard))); O->SetNumberField(TEXT("baseYardCells"), Impl->Cells());
    FObject Rules = Obj(); Rules->SetNumberField(TEXT("yardCells"), FMath::Max(Impl->YardWidth(*Yard), Impl->YardHeight(*Yard))); Rules->SetNumberField(TEXT("baseYardCells"), Impl->Cells()); Rules->SetNumberField(TEXT("cellSize"), FMath::Clamp(static_cast<double>(GetDefault<UBYMSettings>()->CellSize), 20.0, 1000.0));
    Rules->SetNumberField(TEXT("constructionTimeMultiplier"), ConstructionMultiplier()); Rules->SetNumberField(TEXT("trainingTimeMultiplier"), TrainingMultiplier());
    Rules->SetNumberField(TEXT("monsterProgressionTimeMultiplier"), ProgressionMultiplier());
    Rules->SetNumberField(TEXT("resourceProductionMultiplier"), ProductionMultiplier()); Rules->SetNumberField(TEXT("combatDamageMultiplier"), DamageMultiplier());
    Rules->SetNumberField(TEXT("battleSnapshotIntervalSeconds"), FMath::Clamp(static_cast<double>(GetDefault<UBYMSettings>()->BattleSnapshotIntervalSeconds), 0.1, 1.0));
    Rules->SetNumberField(TEXT("maximumBattleSeconds"), BattleSeconds()); Rules->SetNumberField(TEXT("maximumTroopsPerBattle"), TroopLimit());
    Rules->SetBoolField(TEXT("mapRoomParticipant"), Impl->MapParticipant(Id));
    Rules->SetBoolField(TEXT("mapRoomAvailable"), Impl->MapGate(*Home).IsEmpty());
    O->SetObjectField(TEXT("rules"), Rules);
    FObject Summary = Impl->YardJSON(*OwnYard, false, true, false, true);
    if (OwnYard->bInferno)
    {
        const FObject Economy = Child(Summary, TEXT("economy")); if (Economy) Economy->SetNumberField(TEXT("shiny"), static_cast<double>(Home->Shiny));
        Summary->SetNumberField(TEXT("rp"), static_cast<double>(Home->RP)); Summary->SetNumberField(TEXT("wins"), Home->Wins); Summary->SetNumberField(TEXT("losses"), Home->Losses);
    }
    Summary->SetObjectField(TEXT("missions"), Impl->MissionsJSON(*OwnYard));
    Summary->SetObjectField(TEXT("lab"), Impl->LabJSON(*Home));
    Summary->SetObjectField(TEXT("chaos"), Impl->ChaosJSON(*Home));
    O->SetObjectField(TEXT("champions"), Impl->ChampionsJSON(*Home, Yard->Id == Id && !Impl->Busy(Id)));
    // Derived private access metadata is never persisted or copied to a
    // rival's public yard. Positions continue to use the existing host save.
    FObject Planner = Obj(); const FString PlannerError = Impl->PlannerReason(*OwnYard);
    const FBuilding* PlannerStructure = Impl->PlannerBuilding(*OwnYard);
    Planner->SetBoolField(TEXT("available"), PlannerError.IsEmpty());
    Planner->SetStringField(TEXT("reason"), PlannerError);
    Planner->SetStringField(TEXT("building"), PlannerStructure ? PlannerStructure->Id : FString());
    if (Home->ExpansionLevel < 6)
    {
        // Use the same source-pixel rounding and centered origin as the
        // authoritative expansion purchase, not a client-side estimate.
        const int32 BaseWidth = FMath::CeilToInt(Impl->Cells() * 1.25);
        const int32 NextWidth = BYMStoreRules::ExpandedCells(BaseWidth, Home->ExpansionLevel + 1);
        const int32 NextHeight = BYMStoreRules::ExpandedCells(Impl->Cells(), Home->ExpansionLevel + 1);
        FObject NextBounds = Obj();
        NextBounds->SetNumberField(TEXT("minX"), std::floor((BaseWidth - NextWidth) * .5));
        NextBounds->SetNumberField(TEXT("minY"), std::floor((Impl->Cells() - NextHeight) * .5));
        NextBounds->SetNumberField(TEXT("width"), NextWidth);
        NextBounds->SetNumberField(TEXT("height"), NextHeight);
        Planner->SetObjectField(TEXT("nextBounds"), NextBounds);
    }
    Summary->SetObjectField(TEXT("planner"), Planner);
    O->SetObjectField(TEXT("home"), Summary);
    const FMapCell* TrapVisibilityCell = Impl->MapCellForYard(Yard->Id);
    FObject ViewObject = Impl->YardJSON(*Yard, false, Yard->Id == OwnYard->Id, TrapVisibilityCell && TrapVisibilityCell->Owner == Id);
    if (const FMapCell* Cell = TrapVisibilityCell)
    {
        ViewObject->SetObjectField(TEXT("mapCell"), Impl->MapCellJSON(*Home, *Cell, true));
        ViewObject->SetStringField(TEXT("mapRelationship"), Cell->Owner == Id ? TEXT("self") : TEXT("enemy"));
        if (Cell->Kind != 101)
        {
            const bool bManage = Cell->Owner == Id && !Impl->Busy(Id) && !Impl->Busy(Yard->Id);
            // Public projections can omit traps, so their array indices do
            // not necessarily match the live yard. Index once per snapshot.
            TMap<FString, const FBuilding*> ById;
            ById.Reserve(Yard->Buildings.Num());
            for (const FBuilding& Building : Yard->Buildings) ById.Add(Building.Id, &Building);
            for (const auto& Value : Array(ViewObject, TEXT("buildings")))
            {
                FObject Building = Value->AsObject();
                const FBuilding* B = ById.FindRef(Str(Building, TEXT("id"))); if (!B) continue;
                const FLevel* L = Impl->Stats(*B);
                const bool bMove = bManage && B->HP > 0 && !B->bRepairing && B->Type != 138 && B->Type != 139 && B->Type != 140;
                Building->SetBoolField(TEXT("canMove"), bMove); Building->SetStringField(TEXT("moveReason"), bMove ? TEXT("") : TEXT("Move a living non-core building in your own idle territory."));
                Building->SetBoolField(TEXT("canRepair"), bManage && L && B->HP < L->HP && !B->bRepairing);
                Building->SetBoolField(TEXT("canUpgrade"), false); Building->SetBoolField(TEXT("upgradeAvailable"), false);
                Building->SetStringField(TEXT("upgradeReason"), TEXT("World Map territories retain their original fixed building levels."));
            }
        }
    }
    O->SetObjectField(TEXT("yard"), ViewObject);
    O->SetObjectField(TEXT("buildOptions"), Impl->BuildOptions(*OwnYard));
    O->SetObjectField(TEXT("monsterOptions"), Impl->MonsterOptions(*OwnYard));
    if (!Home->Log.IsEmpty()) O->SetObjectField(TEXT("lastBattle"), CopySnapshotRecord(Home->Log[0]));
    for (const TPair<FString, FBattle>& P : Impl->Battles)
    {
        const FMapCell* Cell = Impl->MapCells.Find(P.Value.MapCellId);
        const bool bDefender = P.Value.Defender == Id || P.Value.Defender == Impl->InfernoYardId(Id) || (Cell && Cell->Owner == Id && Yard->Id == P.Value.Defender);
        const bool bAttacker = P.Value.Attacker == Id || P.Value.Attacker == Impl->InfernoYardId(Id);
        if ((bAttacker || bDefender) && (Yard->Id == P.Value.Defender || Yard->Id == OwnYard->Id))
        {
            FObject BattleView = Impl->BattleJSON(P.Value, false);
            BattleView->SetBoolField(TEXT("isAttacker"), bAttacker);
            if (bAttacker) { BattleView->SetObjectField(TEXT("catapult"), Impl->CatapultJSON(P.Value)); BattleView->SetObjectField(TEXT("chaosLaunch"), Impl->ChaosLaunchJSON(P.Value)); }
            if (!bAttacker)
            {
                BattleView->SetBoolField(TEXT("canDeploy"), false);
                for (const TCHAR* Key : {TEXT("flingerCapacity"), TEXT("flingerUsed"), TEXT("flingerRemaining"), TEXT("remainingTroopSlots"), TEXT("shieldConsentUntil")}) BattleView->RemoveField(Key);
            }
            ViewObject->SetArrayField(TEXT("residentRoster"), FArray());
            O->SetObjectField(TEXT("battle"), BattleView); break;
        }
    }
    const FObject* Completed = Impl->CompletedBattles.Find(Yard->Id);
    if (Completed && Number(*Completed, TEXT("finishedAt")) + 3.0 >= Impl->Now)
        O->SetObjectField(TEXT("completedBattle"), CopySnapshotRecord(*Completed));
    FArray Buildable, Trainable; TArray<int32> BuildingKeys; Impl->BuildingDefinitions(*OwnYard).GetKeys(BuildingKeys); BuildingKeys.Sort();
    for (const int32 Key : BuildingKeys) if (IsOperationalBuilding(Key) && Impl->BuildingDefinitions(*OwnYard).FindChecked(Key).bBuildable && Key != 127 && (OwnYard->bInferno ? (Key != 133 && Key != 134) : (Key != 128 && Key != 129 && Key != 130 && Key != 132))) Buildable.Add(MakeShared<FJsonValueNumber>(Key));
    TArray<FString> MonsterKeys; Impl->Monsters.GetKeys(MonsterKeys); MonsterKeys.Sort();
    for (const FString& Key : MonsterKeys) if (Impl->MonsterInYard(*OwnYard, Key) && IsOperationalMonster(Key)) Trainable.Add(MakeShared<FJsonValueString>(Key));
    O->SetArrayField(TEXT("buildableTypes"), Buildable); O->SetArrayField(TEXT("trainableTypes"), Trainable);
    O->SetStringField(TEXT("battleObjective"), Impl->IsCarnageYard(Yard->Id) ? TEXT("Creature Carnage: destroy the Town Hall before this host-calendar run ends. Damage remains for 24 hours; earned loot is retained. No RP is awarded.") : Yard->Id.StartsWith(TEXT("infernowild:")) ? TEXT("Destroy Moloch's Under Hall. Loot and camp damage are retained between attempts; defeated camps rebuild after one hour.") : Yard->bInferno && Yard->Id.StartsWith(TEXT("inferno:")) ? TEXT("Destroy the Under Hall or at least half the defending buildings. Inferno invasions use your Inferno army and resources.") : Yard->Id.StartsWith(TEXT("descent:")) ? TEXT("Destroy Moloch's Under Hall to open the next depth. Camp damage is retained between attempts.") : Impl->MapParticipant(Id) ? TEXT("Deal at least 90% non-wall building damage before the timer ends. Resource outposts, strongholds and fortifications are captured; main backyards remain owned.") : TEXT("Destroy the Town Hall or at least half the defending buildings before the timer ends."));
    return O;
}

FString FBYMSimulation::Ladder(int32 Page, bool bBeginnerOnly) const
{
    TArray<const FYard*> Ranked; Ranked.Reserve(Impl->Yards.Num());
    for (const TPair<FString, FYard>& P : Impl->Yards) if (!Impl->IsMapSite(P.Key)) Ranked.Add(&P.Value);
    Ranked.Sort([](const FYard& A, const FYard& B)
    {
        if (A.RP != B.RP) return A.RP > B.RP;
        if (A.Wins != B.Wins) return A.Wins > B.Wins;
        const int32 NameOrder = A.Name.Compare(B.Name, ESearchCase::IgnoreCase);
        return NameOrder != 0 ? NameOrder < 0 : A.Id < B.Id;
    });
    TArray<int32> VisibleRanks;
    int32 ActiveBeginnerCount = 0;
    for (int32 Index = 0; Index < Ranked.Num(); ++Index)
    {
        const bool bBeginner = Impl->IsBeginnerRival(*Ranked[Index]);
        if (bBeginner) ++ActiveBeginnerCount;
        if (!bBeginnerOnly || bBeginner) VisibleRanks.Add(Index);
    }
    const int32 TotalPages = FMath::Max(1, FMath::DivideAndRoundUp(VisibleRanks.Num(), 50));
    Page = FMath::Clamp(Page, 0, TotalPages - 1); FArray Entries;
    for (int32 Row = Page * 50; Row < FMath::Min((Page + 1) * 50, VisibleRanks.Num()); ++Row)
    {
        const int32 I = VisibleRanks[Row];
        const FYard& Y = *Ranked[I]; FObject E = Obj(); E->SetStringField(TEXT("id"), Y.Id); E->SetStringField(TEXT("name"), Y.Name);
        E->SetNumberField(TEXT("rp"), static_cast<double>(Y.RP)); E->SetNumberField(TEXT("rank"), I + 1); E->SetBoolField(TEXT("bot"), Y.bBot); E->SetBoolField(TEXT("activeBot"), Y.bBot && Impl->ActiveBot(Y.Id));
        E->SetBoolField(TEXT("beginnerRival"), Impl->IsBeginnerRival(Y)); E->SetNumberField(TEXT("townHall"), Impl->AttainedLevel(Y, 14));
        const BYMExperience::FProgress Experience = BYMExperience::Progress(Y.EarnedExperience, Y.BaseValue);
        E->SetNumberField(TEXT("level"), Experience.Level); E->SetNumberField(TEXT("experiencePoints"), static_cast<double>(Experience.Points));
        E->SetNumberField(TEXT("shieldUntil"), Y.ShieldUntil); E->SetNumberField(TEXT("wins"), Y.Wins); E->SetNumberField(TEXT("losses"), Y.Losses);
        Entries.Add(MakeShared<FJsonValueObject>(E));
    }
    FObject O = Obj(); O->SetBoolField(TEXT("ok"), true); O->SetNumberField(TEXT("page"), Page); O->SetNumberField(TEXT("total"), VisibleRanks.Num());
    O->SetBoolField(TEXT("beginnerOnly"), bBeginnerOnly); O->SetNumberField(TEXT("activeBeginnerCount"), ActiveBeginnerCount);
    O->SetNumberField(TEXT("pendingBeginnerCount"), Impl->PendingBeginnerRivals.Num());
    const int32 ConfiguredBots = FMath::Clamp(GetDefault<UBYMSettings>()->RivalBotCount, 0, 10000);
    const int32 BeginnerPercent = FMath::Clamp(GetDefault<UBYMSettings>()->BeginnerRivalPercent, 0, 100);
    O->SetNumberField(TEXT("configuredBeginnerCount"), (ConfiguredBots * BeginnerPercent + 99) / 100);
    O->SetNumberField(TEXT("totalPages"), TotalPages); O->SetArrayField(TEXT("entries"), Entries); return Encode(O);
}

#include "BYMSimulationMap.inl"
#include "BYMSimulationMapPersistence.inl"
#include "BYMSimulationMapCombat.inl"
#include "BYMSimulationBotLayouts.inl"
#include "BYMSimulationBeginner.inl"

#include "BYMSimulationInfernoMap.inl"
#include "BYMSimulationInfernoMapLoot.inl"
#include "BYMSimulationInfernoMapPersistence.inl"

#include "BYMSimulationInfernoNeighbours.inl"
#include "BYMSimulationEvents.inl"
#include "BYMSimulationEventsPersistence.inl"
#include "BYMSimulationEventsLoot.inl"

#if WITH_DEV_AUTOMATION_TESTS
bool FBYMSimulation::SetHostClockForAutomation(double UnixNow)
{
    if (Impl->bInitialized || !FMath::IsFinite(UnixNow) || UnixNow < 0 || UnixNow > 4102444799.) return false;
    Impl->HostClockOverrideForAutomation = UnixNow;
    return true;
}
int32 FBYMSimulation::GetCachedInfernoWildCountForAutomation() const { return Impl->InfernoWildYards.Num(); }
bool FBYMSimulation::HasCachedInfernoWildForAutomation(const FString& Id) const { return Impl->InfernoWildYards.Contains(Id); }
#endif
