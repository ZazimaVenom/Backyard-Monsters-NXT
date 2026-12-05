#pragma once
#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "BYMNetworkStream.h"
#include "BYMPlayerController.generated.h"

class ABYMBoard;
class FJsonObject;

UCLASS()
class BACKYARDMMO_API ABYMPlayerController : public APlayerController
{
    GENERATED_BODY()
public:
    ABYMPlayerController();
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
    virtual void Tick(float DeltaSeconds) override;
    void SubmitCredentials(const FString& Username, const FString& Password, bool bCreate);
    bool SendCommand(const FString& Op, const FString& Payload);
    // Local consent is bound to a host shield expiry and action context. It is
    // never authority: the host repeats this check before any hostile effects.
    bool ProtectionConfirmationCurrent() const;
    bool ConfirmProtectionAction();
    void CancelProtectionAction();
    FString PendingProtectionOperation;
    double PendingProtectionUntil = 0;
    void RequestLadder(int32 Page = 0, bool bBeginnerOnly = false);
    void RequestWorldMap(int32 CenterX, int32 CenterY, int32 Radius = 15, const FString& SelectedCell = TEXT(""), int32 OwnedPage = 0);
    bool FindTribeTarget(int32 TribeIndex);
    void ViewYard(const FString& Id);
    void ReturnHome();
    bool ReturnHomeFromBattleResult();
    void LeaveServer();
    /** Request normal engine shutdown after checking the host's enabled exit save. */
    bool ExitGame();
    void HandleBoardClick(int32 X, int32 Y, const FString& BuildingId = TEXT(""));
    bool SelectChampionForDeployment(const FString& ChampionId);
    bool IsChampionDeploymentSelected() const;
    void ClearChampionDeploymentSelection();
    // Original traps stay selected for repeated paid placement. The host owns
    // availability; temporary worker use keeps the cursor, quota/funds stop it.
    bool RefreshTrapPlacement();
    // Ammunition selection is only armed after both the reliable command result
    // and a fresh private host arm arrive. Terrain clicks retain sub-cell precision.
    bool ArmCatapult(const FString& Item);
    void CancelPlacement();
    void HandleCatapultTargetClick(const FVector2D& GridPoint);
    bool IsCatapultTargeting() const;
    bool HasCatapultSelection() const { return bCatapultAwaitingArm || !SelectedCatapultArm.IsEmpty(); }
    bool CanTargetCatapult(const FVector2D& GridPoint) const;
    double CatapultTargetRadius() const { return SelectedCatapultRadius; }
    FString CatapultTargetStatus() const;
    bool SelectChaosWeapon(const FString& Type);
    bool IsChaosDeploymentSelected() const;
    bool CanTargetChaos(const FVector2D& GridPoint) const;
    void HandleChaosTargetClick(const FVector2D& GridPoint);
    double ChaosTargetRadius() const;
    FString ChaosTargetStatus() const;
    void ClearChaosSelection();
    bool IsMenuWorld() const;
    bool IsHost() const;
    /** Local listen-host administration only. These are deliberately not RPCs. */
    bool CanUseHostAdmin() const;
    FString GetHostAdminSnapshot();
    FString ExecuteHostAdminCommand(const FString& Command);
    FString GetServerConnectionKey() const { return ConnectionKey; }
    /** Called only by authority after a moderation command has committed. */
    void AdminDisconnect(const FString& Reason);
    bool IsCommandPending() const { return !PendingOperation.IsEmpty(); }
    void ReleaseServerSession();
    UFUNCTION(Exec) void BYMNetStats();
    /** Toggle an opt-in, bounded sample of local controller frame intervals. */
    UFUNCTION(Exec) void BYMFrameStats();
    FString GetAuthenticatedId() const { return AuthenticatedId; }
#if WITH_DEV_AUTOMATION_TESTS
    // Exercise the actual catalog loader/enrichment without receiving a network frame.
    FString SnapshotJsonForAutomation() const;
    FString EnrichSnapshotForAutomation(const FString& Json) { return EnrichSnapshotLocally(Json); }
    void ApplySnapshotForAutomation(const FString& Json) { bSkipBoardForAutomation=true; ApplySnapshotJson(Json); bSkipBoardForAutomation=false; }
    void PermitNextCommandForAutomation() { LastLocalCommandAt=0; }
    void FlushCatapultForAutomation() { FlushCatapultCancellation(); }
    TFunction<void(const FString&,const FString&)> CommandDispatchForAutomation;
    TFunction<void(int32,bool)> LadderDispatchForAutomation;
    TFunction<void(const FString&)> ViewYardDispatchForAutomation;
    void ApplyLadderForAutomation(const FString& Json) { ApplyLadderJson(Json); }
#endif

    // Published once per revision. Consumers only read the shared local presentation tree.
    TSharedPtr<FJsonObject> GetSnapshotObject() const { return CatapultSnapshotCache; }
    FString LastLadder;
    FString LastWorldMap;
    // Shared with the local Slate HUD, avoiding a second full viewport parse.
    TSharedPtr<FJsonObject> WorldMapResponse;
    FString LastInfernoMap;
    int32 InfernoMapRevision=0;
    // A normal periodic map refresh cannot erase a newly found quest target
    // before the HUD consumes its one-shot navigation result.
    FString LastTribeTargetMap;
    int32 TribeTargetRevision = 0;
    FString StatusMessage;
    FString SelectedBuilding;
    FString SelectedMonsterType = TEXT("C1");
    FString PlacementMode;
    FString PendingOperation;
    FString LastCommandOperation;
    bool bLastCommandSucceeded = false;
    int32 CommandRevision = 0;
    int32 SelectedBuildingType = 1;
    int32 SelectedMonsterCount = 1;
    int32 SnapshotRevision = 0;
    int32 LadderRevision = 0;
    int32 WorldMapRevision = 0;
    bool bAuthenticated = false;
    bool bConnecting = false;
    bool bPointerOverGameUI = false; // Local Slate panel hit regions; never replicated.
    bool bWorldMapOpen = false; // Local map input owns pan/zoom while its window is open.
    bool bHostAdminOpen = false; // Local modal input only; never replicated.
    bool bChampionNameOpen = false; // Local text-entry modal; never replicated.

    UFUNCTION(Server, Reliable) void ServerAuthenticate(const FString& Username, const FString& Password, bool bCreate);
    UFUNCTION(Server, Reliable) void ServerCommand(const FString& Operation, const FString& Payload);
    UFUNCTION(Server, Reliable) void ServerViewYard(const FString& YardId);
    UFUNCTION(Server, Reliable) void ServerLadder(int32 Page, bool bBeginnerOnly);
    UFUNCTION(Server, Reliable) void ServerWorldMap(int32 CenterX, int32 CenterY, int32 Radius, const FString& SelectedCell, int32 OwnedPage);
    UFUNCTION(Client, Reliable) void ClientAuthentication(bool bSuccess, const FString& Message);
    UFUNCTION(Client, Reliable) void ClientStateChunk(uint8 StreamId, int32 Sequence, int32 BaseSequence,
        int32 Index, int32 Count, int32 RawBytes, bool bCompressed, bool bDelta, const TArray<uint8>& Bytes);
    UFUNCTION(Server, Reliable) void ServerStateAck(uint8 StreamId, int32 Sequence, bool bAccepted);
    UFUNCTION(Server, Reliable) void ServerStateChunkAck(uint8 StreamId, int32 Sequence, int32 Index);
    UFUNCTION(Client, Reliable) void ClientStatus(const FString& Message);
    UFUNCTION(Client, Reliable) void ClientCommandResult(const FString& Operation, bool bSuccess, const FString& Message);
private:
    FString PendingProtectionPayload, PendingProtectionSelf, PendingProtectionYard, PendingProtectionBattle;
    FString SelectedChampionId, SelectedChampionBattle;
    void ReconcileChampionDeploymentSelection();
    TSharedPtr<FJsonObject> LocalChampionRules, LocalChampionArt;
    TSharedPtr<FJsonObject> LocalChaosRules, LocalChaosArt;
    TSharedPtr<FJsonObject> LocalInfernoArt;
    TSharedPtr<FJsonObject> LocalCarnageArt;
    TSharedPtr<FJsonObject> SelectedChaosQuote;
    bool ChaosSelectionCurrent() const;
    void ReconcileChaosSelection();
    FString SelectedCatapultBattle, SelectedCatapultItem, SelectedCatapultArm, PreviousCatapultArm;
    FString QueuedCatapultCancelBattle, QueuedCatapultCancelArm, QueuedCatapultReturnBattle;
    TSharedPtr<FJsonObject> CatapultSnapshotCache;
    FString CatapultArmHistoryBattle;
    TSet<FString> RetiredCatapultArms;
    double SelectedCatapultPrice=0, SelectedCatapultRadius=0, SelectedCatapultReadyAt=0;
    double CatapultSnapshotTime=0, CatapultSnapshotClock=0;
    bool bCatapultAwaitingArm=false, bCatapultArmAccepted=false, bCatapultSelectionCancelled=false;
    void ReconcileCatapultSelection();
    void ClearCatapultSelection();
    void FlushCatapultCancellation();
#if WITH_DEV_AUTOMATION_TESTS
    bool bSkipBoardForAutomation=false;
#endif
    FString ConnectionKey;
    FString AuthenticatedId; // Server-only; never replicated and never supplied by a remote client.
    FString ViewedYardId;
    bool bAuthenticationInFlight = false;
    double ConnectedAt = 0;
    double NextSnapshotAt = 0;
    bool bMeasuringFrames = false;
    double FrameSampleClock = 0;
    double PeakPeriodicRefreshMs = 0;
    TArray<double> FrameIntervalsMs;
    double RateWindowAt = 0;
    int32 WindowCalls = 0;
    int32 RateViolations = 0;
    double LastLocalCommandAt = 0;
    double LastLocalMapRequestAt = -1;
    double LastServerMapRequestAt = -1;
    bool bMapRequestQueued = false;
    int32 QueuedMapX = -1, QueuedMapY = -1, QueuedMapRadius = 15, QueuedOwnedPage = 0;
    FString QueuedMapSelected;
    FString LastSentMapKey;
    bool bServerMapRequestQueued = false;
    int32 ServerMapX = -1, ServerMapY = -1, ServerMapRadius = 15, ServerOwnedPage = 0;
    FString ServerMapSelected;
    TWeakObjectPtr<ABYMBoard> Board;
    TSharedPtr<FJsonObject> LocalCatalog;
    TMap<int32,TSharedPtr<FJsonObject>> LocalSurfaceDefinitions, LocalInfernoDefinitions;
    TMap<int32,TSharedPtr<FJsonObject>> LocalSurfaceCards, LocalInfernoCards;
    double LocalCardTimeMultiplier = -1.0;
    TMap<FString, TSharedPtr<FJsonObject>> LocalMissionDefinitions;
    TMap<FString, TSharedPtr<FJsonObject>> LocalMissionArt;
    TSharedPtr<FJsonObject> LocalMissionUI;
    TSharedPtr<FJsonObject> LocalMissionPresentation;
    TSharedPtr<FJsonObject> LocalPlannerUI;
    TSharedPtr<FJsonObject> LocalPlannerPresentation;
    TMap<int32, FString> LocalPlannerIcons;
    TMap<FString, TSharedPtr<FJsonObject>> LocalStoreProducts;
    TMap<FString, TSharedPtr<FJsonObject>> LocalLabDefinitions;
    TMap<FString, TSharedPtr<FJsonObject>> LocalLabArt;
    TSharedPtr<FJsonObject> LocalLabUI;
    TSharedPtr<FJsonObject> LocalLabPresentation;
    TMap<FString, TSharedPtr<FJsonObject>> LocalCatapultDefinitions;
    TSharedPtr<FJsonObject> LocalCatapultUI, LocalCatapultPresentation;
    bool bCatapultCatalogWarningShown=false;
    bool bLabCatalogWarningShown = false;
    bool bMissionCatalogWarningShown = false;
    bool bPlannerCatalogWarningShown = false;
    bool bStoreCatalogWarningShown = false;
    bool bCatalogLoadAttempted = false;
    BYMNetworkStream::FSender NetworkSenders[3];
    BYMNetworkStream::FReceiver NetworkReceivers[3];
    double NetworkFrameStartedAt[3] = {0, 0, 0};
    int32 NetworkTrackedSequence[3] = {0, 0, 0};
    int32 NextNetworkStream = 0;
    FString LastQueuedSnapshotIdentity;
    bool bNetworkFailed = false;
    double NetworkStatsStartedAt = 0;
    uint64 NetworkOfferedJsonBytes = 0;
    uint64 NetworkReceivedBytes = 0;
    uint64 NetworkReceivedFrames = 0;
    void ResetNetworkState();
    void QueueNetworkPayload(uint8 StreamId, const FString& Json, bool bMustDeliver);
    void FlushNetworkPayloads();
    void ApplyNetworkPayload(uint8 StreamId, const FString& Json);
    void ApplySnapshotObject(const TSharedPtr<FJsonObject>& Snapshot);
    void EnrichSnapshotObject(const TSharedPtr<FJsonObject>& SnapshotObject);
    void ApplySnapshotJson(const FString& Json);
    void ApplyLadderJson(const FString& Json);
    void ApplyWorldMapJson(const FString& Json);
    void FailNetworkStream(const FString& Reason);
    FString EnrichSnapshotLocally(const FString& Json);
    void FlushPendingMapRequest();
    void FlushServerMapRequest();
    bool AllowServerCall(int32 PayloadLength, bool bRequiresAccount);
    void RefreshSnapshot(bool bMustDeliver = false);
    void DisconnectAbusiveClient(const FString& Reason);
};
