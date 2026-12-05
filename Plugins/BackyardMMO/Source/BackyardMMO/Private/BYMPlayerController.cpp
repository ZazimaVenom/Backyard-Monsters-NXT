#include "BYMPlayerController.h"
#include "BYMBoard.h"
#include "BYMCatapultRules.h"
#include "BYMChaosCombatRules.h"
#include "BYMGameInstance.h"
#include "BYMGameMode.h"
#include "BYMServerSubsystem.h"
#include "BYMSettings.h"
#include "BYMWorldMapViewRules.h"
#include "Containers/StringConv.h"
#include "Dom/JsonObject.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/GameSession.h"
#include "HAL/PlatformTime.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Misc/PackageName.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Interfaces/IPluginManager.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

DEFINE_LOG_CATEGORY_STATIC(LogBYMNetwork, Log, All);

namespace
{
    TSharedPtr<FJsonObject> ReadJson(const FString& Json)
    {
        TSharedPtr<FJsonObject> Result;
        FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Json), Result);
        return Result;
    }
    FString WriteJson(const TSharedRef<FJsonObject>& Value)
    {
        FString Json;
        FJsonSerializer::Serialize(Value, TJsonWriterFactory<>::Create(&Json));
        return Json;
    }
    FString StringField(const TSharedPtr<FJsonObject>& Obj, const TCHAR* Field)
    {
        FString Value;
        if (Obj) { Obj->TryGetStringField(Field, Value); }
        return Value;
    }
    TSharedPtr<FJsonObject> ObjectField(const TSharedPtr<FJsonObject>& Obj, const TCHAR* Field)
    {
        const TSharedPtr<FJsonObject>* Value = nullptr;
        return Obj && Obj->TryGetObjectField(Field, Value) && Value ? *Value : nullptr;
    }
    double CatapultNumber(const TSharedPtr<FJsonObject>& Obj,const TCHAR* Field,double Default=0)
    { double Value=Default;if(Obj)Obj->TryGetNumberField(Field,Value);return Value; }
    bool CatapultFlag(const TSharedPtr<FJsonObject>& Obj,const TCHAR* Field)
    { bool Value=false;return Obj&&Obj->TryGetBoolField(Field,Value)&&Value; }
    TSharedPtr<FJsonObject> CatapultOffer(const TSharedPtr<FJsonObject>& State,const FString& Item)
    {
        const TArray<TSharedPtr<FJsonValue>>* Rows=nullptr;
        if(State&&State->TryGetArrayField(TEXT("offers"),Rows)&&Rows)
            for(const auto& Row:*Rows)if(Row&&Row->Type==EJson::Object&&StringField(Row->AsObject(),TEXT("id"))==Item)return Row->AsObject();
        return nullptr;
    }
    void Wipe(FString& Value)
    {
        if (!Value.IsEmpty()) { FMemory::Memzero(Value.GetCharArray().GetData(), Value.GetCharArray().Num() * sizeof(TCHAR)); }
        Value.Empty();
    }
}

ABYMPlayerController::ABYMPlayerController()
{
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.TickInterval = 0.05f;
    bShowMouseCursor = true;
    bEnableClickEvents = true;
    bEnableMouseOverEvents = true;
}

bool ABYMPlayerController::IsMenuWorld() const
{
    return UGameplayStatics::GetCurrentLevelName(this, true).Equals(
        FPackageName::GetShortName(GetDefault<UBYMSettings>()->MainMenuMap), ESearchCase::IgnoreCase);
}

bool ABYMPlayerController::IsHost() const
{
    return !IsMenuWorld() && GetNetMode() != NM_Client;
}

bool ABYMPlayerController::CanUseHostAdmin() const
{
    // IsHost alone also matches remote controllers on the server. A real local
    // player and its current authenticated host session are both required.
    if (!HasAuthority() || !IsLocalController() || !GetLocalPlayer() || IsMenuWorld()
        || !GetGameInstance() || AuthenticatedId.IsEmpty()) { return false; }
    const UBYMServerSubsystem* Server = GetGameInstance()->GetSubsystem<UBYMServerSubsystem>();
    return Server && Server->CanUseHostAdmin(this);
}

FString ABYMPlayerController::GetHostAdminSnapshot()
{
    if (!CanUseHostAdmin()) { return TEXT("{\"ok\":false,\"error\":\"Server administration is available only to the signed-in local host.\"}"); }
    return GetGameInstance()->GetSubsystem<UBYMServerSubsystem>()->GetHostAdminSnapshot(this);
}

FString ABYMPlayerController::ExecuteHostAdminCommand(const FString& Command)
{
    if (!CanUseHostAdmin()) { return TEXT("{\"ok\":false,\"error\":\"Server administration is available only to the signed-in local host.\"}"); }
    if (Command.Len() > 512) { return TEXT("{\"ok\":false,\"error\":\"Admin commands are limited to 512 characters.\"}"); }
    const FString Result = GetGameInstance()->GetSubsystem<UBYMServerSubsystem>()->ExecuteHostAdmin(this, Command);
    const TSharedPtr<FJsonObject> Response = ReadJson(Result);
    bool bOk = false;
    if (Response && Response->TryGetBoolField(TEXT("ok"), bOk) && bOk
        && StringField(Response, TEXT("action")) == TEXT("shutdown"))
    {
        // The backend emits this action only after a successful durable save.
        // Keep normal Unreal menu travel and host teardown, never force exit.
        bHostAdminOpen = false;
        LeaveServer();
    }
    return Result;
}

void ABYMPlayerController::AdminDisconnect(const FString& Reason)
{
    if (!HasAuthority() || IsLocalController()) { return; }
    // Revoke ownership immediately even if transport teardown is delayed.
    ReleaseServerSession();
    ResetNetworkState();
    bAuthenticated = false;
    bAuthenticationInFlight = false;
    ClientAuthentication(false, Reason.Left(300));
    DisconnectAbusiveClient(Reason.Left(300));
}

void ABYMPlayerController::BeginPlay()
{
    Super::BeginPlay();
    ResetNetworkState();
    ConnectedAt = FPlatformTime::Seconds();
    RateWindowAt = ConnectedAt;
    if (HasAuthority()) { ConnectionKey = FGuid::NewGuid().ToString(EGuidFormats::Digits); }
    if (!IsLocalController()) { return; }
    // Local input and camera updates must run at the render cadence. Remote
    // controllers keep their 50 ms service interval and network chunk budget.
    SetActorTickInterval(0.f);
    SetInputMode(FInputModeGameAndUI().SetHideCursorDuringCapture(false).SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock));
    bShowMouseCursor = true;
    UBYMGameInstance* GI = Cast<UBYMGameInstance>(GetGameInstance());
    if (GI) { GI->ApplyGraphicsDefaults(); }
    if (IsMenuWorld())
    {
        StatusMessage = GI ? GI->LastConnectionError : TEXT("");
        return;
    }
    StatusMessage = TEXT("Connected. Sign in to enter your yard.");
    if (GI)
    {
        FString Username, Password;
        bool bCreate = false;
        if (GI->ConsumeCredentials(Username, Password, bCreate))
        {
            SubmitCredentials(Username, Password, bCreate);
            Wipe(Password);
        }
    }
}

void ABYMPlayerController::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    CancelProtectionAction();
    bHostAdminOpen = false;
    bChampionNameOpen = false;
    ClearChampionDeploymentSelection();
    ClearChaosSelection();
    ReleaseServerSession();
    ResetNetworkState();
    Super::EndPlay(EndPlayReason);
}

void ABYMPlayerController::ReleaseServerSession()
{
    if (!HasAuthority() || ConnectionKey.IsEmpty()) { return; }
    if (UBYMServerSubsystem* Server = GetGameInstance()->GetSubsystem<UBYMServerSubsystem>())
    {
        Server->Disconnect(ConnectionKey, AuthenticatedId);
    }
    AuthenticatedId.Empty();
    ConnectionKey.Empty();
}

void ABYMPlayerController::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if (bMeasuringFrames)
    {
        const double Current = FPlatformTime::Seconds();
        if (FrameSampleClock > 0.0 && Current > FrameSampleClock)
            FrameIntervalsMs.Add((Current - FrameSampleClock) * 1000.0);
        FrameSampleClock = Current;
        if (FrameIntervalsMs.Num() >= 3600) BYMFrameStats();
    }
    if (IsLocalController()) { FlushPendingMapRequest(); FlushCatapultCancellation(); }
    if (IsMenuWorld() || !HasAuthority()) { return; }
    const double Now = FPlatformTime::Seconds();
    if (AuthenticatedId.IsEmpty())
    {
        if (!IsLocalController() && Now - ConnectedAt > 180.0)
        {
            DisconnectAbusiveClient(TEXT("Sign-in timed out. Rejoin when you are ready."));
        }
        return;
    }
    if (Now >= NextSnapshotAt)
    {
        RefreshSnapshot();
        if (bMeasuringFrames)
            PeakPeriodicRefreshMs = FMath::Max(PeakPeriodicRefreshMs, (FPlatformTime::Seconds() - Now) * 1000.0);
    }
    FlushServerMapRequest();
    FlushNetworkPayloads();
}

void ABYMPlayerController::BYMFrameStats()
{
    if (!IsLocalController()) return;
    if (!bMeasuringFrames)
    {
        FrameIntervalsMs.Reset(3600);
        FrameSampleClock = 0.0;
        PeakPeriodicRefreshMs = 0.0;
        bMeasuringFrames = true;
        StatusMessage = TEXT("Frame capture started. Run BYMFrameStats again to finish.");
    }
    else
    {
        bMeasuringFrames = false;
        const int32 Count = FrameIntervalsMs.Num();
        if (Count == 0) StatusMessage = TEXT("Frame capture stopped before a full interval.");
        else
        {
            FrameIntervalsMs.Sort();
            int32 LongFrames = 0;
            double Total = 0.0;
            for (double Ms : FrameIntervalsMs)
            {
                Total += Ms;
                if (Ms > 33.333333) ++LongFrames;
            }
            StatusMessage = FString::Printf(TEXT("%d game ticks, %.1f FPS avg, p95 %.2f ms, p99 %.2f ms, worst %.2f ms, %d over 33.33 ms"),
                Count, Count * 1000.0 / Total, FrameIntervalsMs[(Count * 95 - 1) / 100],
                FrameIntervalsMs[(Count * 99 - 1) / 100], FrameIntervalsMs.Last(), LongFrames);
            if (HasAuthority())
                StatusMessage += FString::Printf(TEXT(", peak host refresh %.2f ms"), PeakPeriodicRefreshMs);
        }
        FrameIntervalsMs.Reset();
    }
    UE_LOG(LogBYMNetwork, Display, TEXT("BYMFrameStats | %s"), *StatusMessage);
}

void ABYMPlayerController::DisconnectAbusiveClient(const FString& Reason)
{
    if (!HasAuthority()) { return; }
    if (AGameModeBase* Mode = GetWorld()->GetAuthGameMode())
    {
        if (Mode->GameSession && !IsLocalController())
        {
            Mode->GameSession->KickPlayer(this, FText::FromString(Reason));
        }
    }
}

bool ABYMPlayerController::AllowServerCall(int32 PayloadLength, bool bRequiresAccount)
{
    if (!HasAuthority() || IsMenuWorld() || !GetGameInstance()) { return false; }
    UBYMServerSubsystem* Server = GetGameInstance()->GetSubsystem<UBYMServerSubsystem>();
    if (!Server || !Server->IsAuthorityRunning())
    {
        const ABYMGameMode* Mode = Cast<ABYMGameMode>(GetWorld()->GetAuthGameMode());
        ClientStatus(Mode && !Mode->StartupError.IsEmpty() ? Mode->StartupError : TEXT("The host is not ready."));
        return false;
    }
    const double Now = FPlatformTime::Seconds();
    if (Now - RateWindowAt >= 1.0) { RateWindowAt = Now; WindowCalls = 0; }
    if (++WindowCalls > FMath::Clamp(GetDefault<UBYMSettings>()->MaxCommandsPerSecond, 2, 60))
    {
        ClientStatus(TEXT("Too many actions at once. Wait a moment before trying again."));
        if (++RateViolations >= 30) { DisconnectAbusiveClient(TEXT("Too many requests.")); }
        return false;
    }
    if (PayloadLength < 0 || PayloadLength > FMath::Clamp(GetDefault<UBYMSettings>()->MaxCommandBytes, 512, 65536))
    {
        DisconnectAbusiveClient(TEXT("Request exceeds the server limit."));
        return false;
    }
    if (bRequiresAccount && AuthenticatedId.IsEmpty())
    {
        ClientStatus(TEXT("Sign in before performing that action."));
        return false;
    }
    return true;
}

void ABYMPlayerController::SubmitCredentials(const FString& Username, const FString& Password, bool bCreate)
{
    if (IsMenuWorld() || !IsLocalController() || bAuthenticated || bConnecting) { return; }
    const FString CleanName = Username.TrimStartAndEnd();
    if (CleanName.Len() < 3 || CleanName.Len() > 24 || Password.Len() < 10 || Password.Len() > 72)
    {
        StatusMessage = TEXT("Use a username of 3–24 characters and a password of 10–72 characters.");
        return;
    }
    bConnecting = true;
    StatusMessage = bCreate ? TEXT("Creating your account on the host…") : TEXT("Signing in to the host…");
    FString RequestPassword = Password;
    ServerAuthenticate(CleanName, RequestPassword, bCreate);
    Wipe(RequestPassword);
}

void ABYMPlayerController::ServerAuthenticate_Implementation(const FString& Username, const FString& Password, bool bCreate)
{
    const int64 RequestLength = static_cast<int64>(Username.Len()) + Password.Len();
    if (!AllowServerCall(static_cast<int32>(FMath::Min<int64>(RequestLength, MAX_int32)), false)
        || !AuthenticatedId.IsEmpty() || bAuthenticationInFlight) { return; }
    if (Username.Len() < 3 || Username.Len() > 24 || Password.Len() < 10 || Password.Len() > 72)
    {
        ClientAuthentication(false, TEXT("Use a username of 3–24 characters and a password of 10–72 characters."));
        return;
    }
    UBYMServerSubsystem* Server = GetGameInstance()->GetSubsystem<UBYMServerSubsystem>();
    bAuthenticationInFlight = true;
    const TWeakObjectPtr<ABYMPlayerController> WeakThis(this);
    const FString ExpectedConnection = ConnectionKey;
    Server->AuthenticateAsync(ConnectionKey, Username, Password, bCreate,
        [WeakThis, ExpectedConnection](bool bSuccess, const FString& AccountId, const FString& Error)
        {
            if (!WeakThis.IsValid() || WeakThis->ConnectionKey != ExpectedConnection) { return; }
            ABYMPlayerController* Self = WeakThis.Get();
            Self->bAuthenticationInFlight = false;
            if (!bSuccess) { Self->ClientAuthentication(false, Error); return; }
            Self->ResetNetworkState();
            Self->AuthenticatedId = AccountId;
            Self->ViewedYardId.Empty();
            Self->ClientAuthentication(true, TEXT("Welcome to your yard."));
            Self->RefreshSnapshot(true);
        }, HasAuthority() && IsLocalController() && GetLocalPlayer() != nullptr);
}

void ABYMPlayerController::ClientAuthentication_Implementation(bool bSuccess, const FString& Message)
{
    LastInfernoMap.Empty();++InfernoMapRevision;
    bAuthenticated = bSuccess;
    bConnecting = false;
    StatusMessage = Message.Left(500);
    if (bSuccess)
    {
        for (auto& Receiver : NetworkReceivers) { Receiver.Reset(); }
        RequestLadder(0);
        if (FSlateApplication::IsInitialized()) { FSlateApplication::Get().SetAllUserFocusToGameViewport(); }
    }
}

bool ABYMPlayerController::ProtectionConfirmationCurrent() const
{
    if(!bAuthenticated||PendingProtectionOperation.IsEmpty()||IsCommandPending())return false;
    const auto Snapshot=GetSnapshotObject();
    const double Now=CatapultSnapshotTime+FMath::Max(0.,FPlatformTime::Seconds()-CatapultSnapshotClock);
    const double Until=CatapultNumber(ObjectField(Snapshot,PendingProtectionOperation==TEXT("infernoMapInvade")?TEXT("inferno"):TEXT("home")),TEXT("shieldUntil"));
    return StringField(Snapshot,TEXT("selfId"))==PendingProtectionSelf
        &&StringField(ObjectField(Snapshot,TEXT("yard")),TEXT("id"))==PendingProtectionYard
        &&StringField(ObjectField(Snapshot,TEXT("battle")),TEXT("id"))==PendingProtectionBattle
        &&(Until==PendingProtectionUntil||Until<=Now);
}

void ABYMPlayerController::CancelProtectionAction()
{
    PendingProtectionOperation.Empty();PendingProtectionPayload.Empty();PendingProtectionSelf.Empty();
    PendingProtectionYard.Empty();PendingProtectionBattle.Empty();PendingProtectionUntil=0;
}

bool ABYMPlayerController::ConfirmProtectionAction()
{
    if(!ProtectionConfirmationCurrent())
    {StatusMessage=TEXT("Your protection or selected battle changed. Close this warning and choose the action again.");return false;}
    const FString Operation=PendingProtectionOperation;
    const auto Request=ReadJson(PendingProtectionPayload);
    if(!Request){CancelProtectionAction();return false;}
    Request->SetNumberField(TEXT("acceptedShieldUntil"),PendingProtectionUntil);
    // Clear before calling SendCommand: listen-host dispatch can finish inline.
    CancelProtectionAction();
    return SendCommand(Operation,WriteJson(Request.ToSharedRef()));
}

bool ABYMPlayerController::SendCommand(const FString& Op, const FString& Payload)
{
    if (!bAuthenticated || Op.Len() > 32 || Payload.Len() > 16384) { return false; }
    if (IsCommandPending())
    {
        StatusMessage = TEXT("Waiting for the host to confirm the previous action…");
        return false;
    }
    if(!PendingProtectionOperation.IsEmpty())
    {StatusMessage=TEXT("Confirm or cancel the protection warning first.");return false;}
    const bool Hostile=Op==TEXT("invade")||Op==TEXT("mapInvade")||Op==TEXT("infernoInvade")||Op==TEXT("infernoMapInvade")||Op==TEXT("eventInvade")||Op==TEXT("deploy")
        ||Op==TEXT("championDeploy")||Op==TEXT("catapultFire")||Op==TEXT("chaosDeploy");
    if(Hostile)
    {
        const auto Snapshot=GetSnapshotObject(),Battle=ObjectField(Snapshot,TEXT("battle"));
        const auto Request=ReadJson(Payload);
        const double Until=CatapultNumber(ObjectField(Snapshot,Op==TEXT("infernoMapInvade")?TEXT("inferno"):TEXT("home")),TEXT("shieldUntil"));
        const double ServerNow=CatapultSnapshotTime+FMath::Max(0.,FPlatformTime::Seconds()-CatapultSnapshotClock);
        const bool Entry=Op==TEXT("invade")||Op==TEXT("mapInvade")||Op==TEXT("infernoInvade")||Op==TEXT("infernoMapInvade")||Op==TEXT("eventInvade");
        if(Request&&Until>ServerNow&&CatapultNumber(Request,TEXT("acceptedShieldUntil"))!=Until
            &&(Entry||CatapultNumber(Battle,TEXT("shieldConsentUntil"))!=Until))
        {
            PendingProtectionOperation=Op;PendingProtectionPayload=Payload;PendingProtectionUntil=Until;
            PendingProtectionSelf=StringField(Snapshot,TEXT("selfId"));
            PendingProtectionYard=StringField(ObjectField(Snapshot,TEXT("yard")),TEXT("id"));
            PendingProtectionBattle=StringField(Battle,TEXT("id"));
            StatusMessage=TEXT("Review your remaining damage protection before attacking.");
            return true;
        }
    }
    const double Now = FPlatformTime::Seconds();
    if (Now - LastLocalCommandAt < 0.10)
    {
        StatusMessage = TEXT("Wait a moment before repeating that action.");
        return false;
    }
    LastLocalCommandAt = Now;
    // Set before invoking the RPC: on a listen host the result may arrive inline.
    PendingOperation = Op;
    FString RoutedPayload=Payload;
    static const TSet<FString> YardOperations{TEXT("build"),TEXT("upgrade"),TEXT("move"),TEXT("collect"),TEXT("repair"),TEXT("repairAll"),
        TEXT("cancelConstruction"),TEXT("cancelUpgrade"),TEXT("train"),TEXT("unlock"),TEXT("research"),TEXT("cancelTraining"),TEXT("cancelUnlock"),TEXT("cancelResearch"),
        TEXT("hccFinish"),TEXT("shopBuy"),TEXT("shopSpeedup"),TEXT("bunkerTransfer"),TEXT("bunkerDismiss"),TEXT("bunkerJuice"),TEXT("juice"),TEXT("recycleTrap"),TEXT("recycleBuilding")};
    if(YardOperations.Contains(Op))
    {
        const auto Current=GetSnapshotObject(),Yard=ObjectField(Current,TEXT("yard"));
        if(CatapultFlag(Yard,TEXT("inferno"))&&StringField(Yard,TEXT("ownerId"))==StringField(Current,TEXT("selfId"))
            &&StringField(Yard,TEXT("id"))==StringField(Current,TEXT("ownYardId")))
        {
            const auto Request=ReadJson(Payload);
            if(Request){Request->SetStringField(TEXT("yard"),StringField(Yard,TEXT("id")));RoutedPayload=WriteJson(Request.ToSharedRef());}
        }
    }
    if(Op==TEXT("deploy")||Op==TEXT("retreat"))
    {
        const auto Current=GetSnapshotObject(),Battle=ObjectField(Current,TEXT("battle"));
        const FString Army=StringField(Current,TEXT("armyYardId"));
        if(!Army.IsEmpty()&&Army==StringField(Current,TEXT("ownYardId"))&&Army==StringField(Battle,TEXT("attackerYardId"))
            &&StringField(Battle,TEXT("attackerOwnerId"))==StringField(Current,TEXT("selfId"))&&CatapultFlag(Battle,TEXT("isAttacker")))
        {
            const auto Request=ReadJson(RoutedPayload);
            if(Request){Request->SetStringField(TEXT("yard"),Army);RoutedPayload=WriteJson(Request.ToSharedRef());}
        }
    }
#if WITH_DEV_AUTOMATION_TESTS
    if(CommandDispatchForAutomation){CommandDispatchForAutomation(Op,RoutedPayload);return true;}
#endif
    ServerCommand(Op, RoutedPayload);
    return true;
}

void ABYMPlayerController::ServerCommand_Implementation(const FString& Operation, const FString& Payload)
{
    if (!AllowServerCall(Operation.Len() + Payload.Len(), true))
    {
        ClientCommandResult(Operation, false, TEXT(""));
        return;
    }
    static const TSet<FString> Allowed{TEXT("recycleTrap"),TEXT("recycleBuilding"),TEXT("build"),TEXT("upgrade"),TEXT("move"),TEXT("collect"),TEXT("train"),
        TEXT("invade"),TEXT("deploy"),TEXT("retreat"),TEXT("repair"),TEXT("repairAll"),TEXT("inspect"),
        TEXT("unlock"),TEXT("research"),TEXT("cancelUnlock"),TEXT("cancelResearch"),TEXT("cancelTraining"),
        TEXT("cancelConstruction"),TEXT("cancelUpgrade"),TEXT("bunkerTransfer"),TEXT("bunkerDismiss"),
        TEXT("labStart"),TEXT("labInstant"),TEXT("labCancel"),TEXT("labFinish"),
        TEXT("catapultArm"),TEXT("catapultFire"),TEXT("catapultCancel"),
        TEXT("chaosResearch"),TEXT("chaosResearchInstant"),TEXT("chaosResearchMissing"),
        TEXT("chaosProduce"),TEXT("chaosProduceInstant"),TEXT("chaosProduceMissing"),TEXT("chaosCancel"),TEXT("chaosFinish"),TEXT("chaosDeploy"),
        TEXT("infernoEmerge"),TEXT("infernoScout"),TEXT("infernoInvade"),TEXT("infernoEnter"),TEXT("infernoReturn"),
        TEXT("infernoMap"),TEXT("infernoMapScout"),TEXT("infernoMapInvade"),
        TEXT("eventInfo"),TEXT("eventScout"),TEXT("eventInvade"),
        TEXT("championRaise"),TEXT("championFeed"),TEXT("championEvolve"),TEXT("championHeal"),TEXT("championRename"),
        TEXT("championFreeze"),TEXT("championThaw"),TEXT("championRelease"),TEXT("championDeploy"),TEXT("championRetreat"),
        TEXT("hccFinish"),TEXT("juice"),TEXT("bunkerJuice"),TEXT("missionClaim"),TEXT("plannerMove"),
        TEXT("shopBuy"),TEXT("shopSpeedup"),TEXT("decorate"),TEXT("clearmushroom"),
        TEXT("mapFindTribe"),TEXT("mapInspect"),TEXT("mapInvade"),TEXT("mapBookmark"),TEXT("mapRepair"),TEXT("mapMove"),TEXT("mapAbandon"),TEXT("mapRelocate")};
    if (!Allowed.Contains(Operation)) { ClientCommandResult(Operation, false, TEXT("Unknown action.")); return; }
    const FString Result = GetGameInstance()->GetSubsystem<UBYMServerSubsystem>()->Execute(AuthenticatedId, Operation, Payload);
    const TSharedPtr<FJsonObject> Obj = ReadJson(Result);
    bool bOk = false;
    if (Obj) { Obj->TryGetBoolField(TEXT("ok"), bOk); }
    FString Message = StringField(Obj, bOk ? TEXT("message") : TEXT("error"));
    if (Message.IsEmpty()) { Message = bOk ? TEXT("Action accepted.") : TEXT("The server rejected that action."); }
    if (bOk && Operation == TEXT("invade"))
    {
        const TSharedPtr<FJsonObject> Request = ReadJson(Payload);
        ViewedYardId = StringField(Request, TEXT("target"));
    }
    if (bOk && Operation == TEXT("retreat")) { ViewedYardId=StringField(Obj,TEXT("viewYardId")); }
    if (bOk && (Operation == TEXT("mapInspect") || Operation == TEXT("mapInvade")))
    {
        // The host resolves the selected map cell. Never trust a requested yard
        // identifier to choose a territory's actual defender or viewed base.
        const FString AuthorizedYard = StringField(Obj, TEXT("viewYardId"));
        if (!AuthorizedYard.IsEmpty()) { ViewedYardId = AuthorizedYard; }
    }
    if (bOk && Operation == TEXT("mapRelocate")) { ViewedYardId.Empty(); }
    if(bOk&&(Operation==TEXT("infernoEmerge")||Operation==TEXT("infernoScout")||Operation==TEXT("infernoInvade")||Operation==TEXT("infernoEnter")||Operation==TEXT("infernoReturn")||Operation==TEXT("infernoMapScout")||Operation==TEXT("infernoMapInvade")||Operation==TEXT("eventScout")||Operation==TEXT("eventInvade")))
    {
        const FString AuthorizedYard=StringField(Obj,TEXT("viewYardId"));
        if(!AuthorizedYard.IsEmpty())ViewedYardId=AuthorizedYard;
    }
    if (bOk && (Operation == TEXT("mapFindTribe")||Operation==TEXT("infernoMap")))
    {
        bServerMapRequestQueued=false;
        QueueNetworkPayload(1,Result,true);
    }
    ClientCommandResult(Operation, bOk, Message);
    RefreshSnapshot(true);
}

void ABYMPlayerController::ClientCommandResult_Implementation(const FString& Operation, bool bSuccess, const FString& Message)
{
    PendingOperation.Empty();
    LastCommandOperation = Operation;
    bLastCommandSucceeded = bSuccess;
    ++CommandRevision;
    if (!Message.IsEmpty()) { StatusMessage = Message.Left(500); }
    if(Operation==TEXT("catapultArm"))
    {
        if(bSuccess){bCatapultArmAccepted=true;ReconcileCatapultSelection();}
        else ClearCatapultSelection();
    }
    if(Operation==TEXT("catapultFire")&&bSuccess)ClearCatapultSelection();
    if(Operation==TEXT("championDeploy")&&bSuccess)ClearChampionDeploymentSelection();
    if(Operation==TEXT("chaosDeploy")&&bSuccess)ClearChaosSelection();
    if(bSuccess&&(Operation==TEXT("invade")||Operation==TEXT("retreat")||Operation==TEXT("mapInspect")||Operation==TEXT("mapInvade")))ClearCatapultSelection();
    // Keep failed placement tools active so the player can choose another cell.
    // A move must never appear complete before the host has accepted it.
    const bool bRepeatTrap=Operation==TEXT("build")&&PlacementMode==TEXT("build")&&(SelectedBuildingType==24||SelectedBuildingType==117);
    if (bSuccess && !bRepeatTrap && (Operation == TEXT("build") || Operation == TEXT("decorate") || Operation == TEXT("move") || Operation == TEXT("mapMove") || Operation == TEXT("retreat")))
    {
        PlacementMode.Empty();
    }
    if(bSuccess&&bRepeatTrap)RefreshTrapPlacement();
    if (bSuccess && (Operation == TEXT("invade") || Operation == TEXT("retreat") || Operation == TEXT("mapInspect") || Operation == TEXT("mapInvade")))
    {
        ClearChampionDeploymentSelection();
        SelectedBuilding.Empty();
        PlacementMode.Empty();
    }
    if (bSuccess && Operation != TEXT("infernoMap") && FSlateApplication::IsInitialized())
    {
        FSlateApplication::Get().SetAllUserFocusToGameViewport();
    }
}

void ABYMPlayerController::RefreshSnapshot(bool bMustDeliver)
{
    if (!HasAuthority() || AuthenticatedId.IsEmpty() || bNetworkFailed) { return; }
    if (UBYMServerSubsystem* Server = GetGameInstance()->GetSubsystem<UBYMServerSubsystem>())
    {
        const TSharedPtr<FJsonObject> Snapshot = Server->GetSnapshotObject(AuthenticatedId, ViewedYardId);
        const TSharedPtr<FJsonObject> Battle = ObjectField(Snapshot, TEXT("battle"));
        const TSharedPtr<FJsonObject> Yard = ObjectField(Snapshot, TEXT("yard"));
        const bool bViewingBattle = Battle && Yard
            && StringField(Battle, TEXT("defender")) == StringField(Yard, TEXT("id"));
        const double Interval = bViewingBattle
            ? FMath::Clamp(static_cast<double>(GetDefault<UBYMSettings>()->BattleSnapshotIntervalSeconds), 0.1, 1.0)
            : FMath::Clamp(static_cast<double>(GetDefault<UBYMSettings>()->YardSnapshotIntervalSeconds), 0.5, 10.0);
        NextSnapshotAt = FPlatformTime::Seconds() + Interval;
        const FString Identity = StringField(Yard, TEXT("id")) + TEXT("|")
            + StringField(Battle, TEXT("id")) + TEXT("|")
            + StringField(ObjectField(Snapshot, TEXT("completedBattle")), TEXT("id"));
        // Preserve start/end and viewed-yard transitions under backpressure.
        // Ordinary timer updates may coalesce; command results remain reliable.
        const bool bTransition = Identity != LastQueuedSnapshotIdentity;
        LastQueuedSnapshotIdentity = Identity;
        // The listen host never encodes local presentation assets. Only a
        // remote client receives the original bounded, condensed wire data.
        if (IsLocalController()) ApplySnapshotObject(Snapshot);
        else QueueNetworkPayload(0, UBYMServerSubsystem::EncodeSnapshot(Snapshot), bMustDeliver || bTransition);
    }
}

void ABYMPlayerController::ApplySnapshotJson(const FString& Json)
{
    if (Json.Len() > 1000000) { return; }
    ApplySnapshotObject(ReadJson(Json));
}

void ABYMPlayerController::ApplySnapshotObject(const TSharedPtr<FJsonObject>& Snapshot)
{
    if (!Snapshot) return;
    const FString PreviousYard = StringField(ObjectField(GetSnapshotObject(), TEXT("yard")), TEXT("id"));
    EnrichSnapshotObject(Snapshot);
    // Publish before reconciling selection. Every consumer sees this same revision.
    CatapultSnapshotCache=Snapshot;
    const FString CurrentYard = StringField(ObjectField(Snapshot, TEXT("yard")), TEXT("id"));
    if (!PreviousYard.IsEmpty() && PreviousYard != CurrentYard)
    {
        ClearChampionDeploymentSelection();
        PlacementMode.Empty();
        SelectedBuilding.Empty();
    }
    const TSharedPtr<FJsonObject> Battle = ObjectField(Snapshot, TEXT("battle"));
    // An authoritative transition retires the queued action. In particular a
    // finished battle must show its normal result, not reopen a stale warning.
    if(!PendingProtectionOperation.IsEmpty()&&(StringField(Snapshot,TEXT("selfId"))!=PendingProtectionSelf
        ||CurrentYard!=PendingProtectionYard||StringField(Battle,TEXT("id"))!=PendingProtectionBattle))CancelProtectionAction();
    ReconcileChampionDeploymentSelection();
    if (PlacementMode == TEXT("deploy") && (!Battle || (StringField(Battle, TEXT("attacker")) != StringField(Snapshot, TEXT("selfId"))
        &&!(CatapultFlag(Battle,TEXT("isAttacker"))&&StringField(Battle,TEXT("attackerOwnerId"))==StringField(Snapshot,TEXT("selfId"))))))
    {
        // A finished or expired invasion cannot leave a stale deployment cursor.
        PlacementMode.Empty();
    }
    const FString CurrentBattleId=StringField(Battle,TEXT("id"));
    if(CurrentBattleId!=CatapultArmHistoryBattle){CatapultArmHistoryBattle=CurrentBattleId;RetiredCatapultArms.Reset();}
    ReconcileChaosSelection();
    CatapultSnapshotTime=CatapultNumber(Snapshot,TEXT("now"));CatapultSnapshotClock=FPlatformTime::Seconds();
    ReconcileCatapultSelection();
    RefreshTrapPlacement();
    ++SnapshotRevision;
#if WITH_DEV_AUTOMATION_TESTS
    if(bSkipBoardForAutomation)return;
#endif
    if (!Board.IsValid())
    {
        for (TActorIterator<ABYMBoard> It(GetWorld()); It; ++It) { Board = *It; break; }
        if (!Board.IsValid()) { Board = GetWorld()->SpawnActor<ABYMBoard>(); }
    }
    if (Board.IsValid())
    {
        Board->ApplySnapshot(Snapshot);
        if (!Board->GetPresentationError().IsEmpty())
            StatusMessage = Board->GetPresentationError().Left(500);
    }
}

void ABYMPlayerController::RequestLadder(int32 Page, bool bBeginnerOnly)
{
    if (!bAuthenticated) { return; }
    Page=FMath::Clamp(Page,0,100000);
#if WITH_DEV_AUTOMATION_TESTS
    if(LadderDispatchForAutomation){LadderDispatchForAutomation(Page,bBeginnerOnly);return;}
#endif
    ServerLadder(Page,bBeginnerOnly);
}

void ABYMPlayerController::ServerLadder_Implementation(int32 Page, bool bBeginnerOnly)
{
    if (!AllowServerCall(0, true)) { return; }
    QueueNetworkPayload(2, GetGameInstance()->GetSubsystem<UBYMServerSubsystem>()->GetLadder(AuthenticatedId, FMath::Clamp(Page, 0, 100000), bBeginnerOnly), false);
}

void ABYMPlayerController::ApplyLadderJson(const FString& Json)
{
    if (Json.Len() > 100000) { return; }
    LastLadder = Json;
    ++LadderRevision;
}

void ABYMPlayerController::RequestWorldMap(int32 CenterX, int32 CenterY, int32 Radius, const FString& SelectedCell, int32 OwnedPage)
{
    if (!bAuthenticated || SelectedCell.Len() > 128) { return; }
    // Retain the newest drag/selection request across the throttle interval.
    // In particular, the last mouse-up must not leave the prior viewport stuck.
    QueuedMapX=BYMWorldMapViewRules::TransportCoordinate(CenterX);QueuedMapY=BYMWorldMapViewRules::TransportCoordinate(CenterY);
    QueuedMapRadius=FMath::Clamp(Radius,4,15);QueuedMapSelected=SelectedCell;QueuedOwnedPage=FMath::Clamp(OwnedPage,0,5000);bMapRequestQueued=true;
    FlushPendingMapRequest();
}

bool ABYMPlayerController::FindTribeTarget(int32 TribeIndex)
{
    if(TribeIndex<0||TribeIndex>3)return false;
    const TSharedRef<FJsonObject> Request=MakeShared<FJsonObject>();
    Request->SetNumberField(TEXT("tribeIndex"),TribeIndex);
    if(!SendCommand(TEXT("mapFindTribe"),WriteJson(Request)))return false;
    bMapRequestQueued=false;
    return true;
}

void ABYMPlayerController::FlushPendingMapRequest()
{
    if (!bAuthenticated || !bMapRequestQueued) { return; }
    const double Now = FPlatformTime::Seconds();
    if (Now - LastLocalMapRequestAt < .30) { return; }
    const FString Key=FString::Printf(TEXT("%d,%d,%d,%d:"),QueuedMapX,QueuedMapY,QueuedMapRadius,QueuedOwnedPage)+QueuedMapSelected;
    // Mouse-up and selection can queue the same view in one gesture. Coalesce
    // those duplicates while still permitting the periodic authoritative refresh.
    if(Key==LastSentMapKey&&Now-LastLocalMapRequestAt<1.){bMapRequestQueued=false;return;}
    LastSentMapKey=Key;LastLocalMapRequestAt = Now;
    bMapRequestQueued=false;
    // -1,-1 requests the authenticated player's own main-yard coordinates.
    ServerWorldMap(QueuedMapX,QueuedMapY,QueuedMapRadius,QueuedMapSelected,QueuedOwnedPage);
}

void ABYMPlayerController::ServerWorldMap_Implementation(int32 CenterX, int32 CenterY, int32 Radius, const FString& SelectedCell, int32 OwnedPage)
{
    if (!AllowServerCall(SelectedCell.Len(),true) || SelectedCell.Len() > 128) { return; }
    ServerMapX=BYMWorldMapViewRules::TransportCoordinate(CenterX);ServerMapY=BYMWorldMapViewRules::TransportCoordinate(CenterY);
    ServerMapRadius=FMath::Clamp(Radius,4,15);ServerMapSelected=SelectedCell;ServerOwnedPage=FMath::Clamp(OwnedPage,0,5000);bServerMapRequestQueued=true;
    FlushServerMapRequest();
}

void ABYMPlayerController::FlushServerMapRequest()
{
    if (!HasAuthority() || AuthenticatedId.IsEmpty() || !bServerMapRequestQueued || !GetGameInstance()) { return; }
    const double Now = FPlatformTime::Seconds();
    if (Now - LastServerMapRequestAt < .25) { return; }
    // A remote client can acknowledge only one map chunk at a time. Keep
    // just the latest request until that stream is free instead of building
    // intermediate frames which will be superseded before transmission.
    if (!IsLocalController() && (NetworkSenders[1].HasInFlight() || NetworkSenders[1].GetQueuedFrames() > 0)) { return; }
    LastServerMapRequestAt = Now;
    bServerMapRequestQueued=false;
    const TSharedRef<FJsonObject> Request = MakeShared<FJsonObject>();
    Request->SetNumberField(TEXT("x"),ServerMapX);
    Request->SetNumberField(TEXT("y"),ServerMapY);
    Request->SetNumberField(TEXT("radius"),ServerMapRadius);
    Request->SetStringField(TEXT("selected"),ServerMapSelected);
    Request->SetNumberField(TEXT("ownedPage"),ServerOwnedPage);
    Request->SetBoolField(TEXT("compactViewport"), true);
    const FString Json = GetGameInstance()->GetSubsystem<UBYMServerSubsystem>()->Execute(AuthenticatedId,TEXT("mapView"),WriteJson(Request));
    QueueNetworkPayload(1, Json, false);
}

void ABYMPlayerController::ApplyWorldMapJson(const FString& Json)
{
    if (Json.Len() > 1000000) { return; }
    const TSharedPtr<FJsonObject> Response = ReadJson(Json);
    if (!Response) { return; }
    bool bOk = false;
    if (Response->TryGetBoolField(TEXT("ok"),bOk) && !bOk)
    {
        const FString Error = StringField(Response,TEXT("error"));
        if (!Error.IsEmpty()) { StatusMessage = Error.Left(500); }
    }
    if(ObjectField(Response,TEXT("infernoMap")))
    {LastInfernoMap=Json;++InfernoMapRevision;return;}
    LastWorldMap = Json;
    WorldMapResponse = Response;
    ++WorldMapRevision;
    const auto Search=ObjectField(ObjectField(Response,TEXT("map")),TEXT("tribeSearch"));
    bool bFound=false;
    if(bOk&&Search&&Search->TryGetBoolField(TEXT("found"),bFound)&&bFound)
    {LastTribeTargetMap=Json;++TribeTargetRevision;}
}

void ABYMPlayerController::ViewYard(const FString& Id)
{
    if (bAuthenticated && Id.Len() <= 128)
    {
        CancelPlacement();
        SelectedBuilding.Empty();
#if WITH_DEV_AUTOMATION_TESTS
        if(ViewYardDispatchForAutomation){ViewYardDispatchForAutomation(Id);return;}
#endif
        ServerViewYard(Id);
    }
}

void ABYMPlayerController::ServerViewYard_Implementation(const FString& YardId)
{
    if (!AllowServerCall(YardId.Len(), true) || YardId.Len() > 128) { return; }
    UBYMServerSubsystem* Server = GetGameInstance()->GetSubsystem<UBYMServerSubsystem>();
    const TSharedPtr<FJsonObject> Snapshot = Server->GetSnapshotObject(AuthenticatedId, ViewedYardId);
    const TSharedPtr<FJsonObject> Battle = ObjectField(Snapshot, TEXT("battle"));
    if ((StringField(Battle, TEXT("attacker")) == AuthenticatedId
        ||(CatapultFlag(Battle,TEXT("isAttacker"))&&StringField(Battle,TEXT("attackerOwnerId"))==AuthenticatedId))
        && YardId != StringField(Battle, TEXT("defender")))
    {
        ClientStatus(TEXT("Finish or retreat from this invasion before visiting another yard."));
        RefreshSnapshot();
        return;
    }
    if (!YardId.IsEmpty())
    {
        TSharedRef<FJsonObject> Request = MakeShared<FJsonObject>();
        Request->SetStringField(TEXT("target"), YardId);
        const FString Result = GetGameInstance()->GetSubsystem<UBYMServerSubsystem>()->Execute(AuthenticatedId, TEXT("inspect"), WriteJson(Request));
        const TSharedPtr<FJsonObject> Response = ReadJson(Result);
        bool bOk = false;
        if (!Response || !Response->TryGetBoolField(TEXT("ok"), bOk) || !bOk)
        {
            ClientStatus(StringField(Response, TEXT("error")));
            return;
        }
    }
    ViewedYardId = YardId;
    RefreshSnapshot(true);
}

void ABYMPlayerController::ReturnHome()
{
    CancelProtectionAction();
    const bool bLeavingCatapult=HasCatapultSelection()||PendingOperation==TEXT("catapultArm")||PendingOperation==TEXT("catapultFire")||PendingOperation==TEXT("catapultCancel");
    ClearCatapultSelection();PlacementMode.Empty();
    QueuedCatapultCancelBattle.Empty();QueuedCatapultCancelArm.Empty();
    SelectedBuilding.Empty();
    const TSharedPtr<FJsonObject> Snapshot = GetSnapshotObject();
    if (const TSharedPtr<FJsonObject> Battle = ObjectField(Snapshot, TEXT("battle")))
    {
        if (StringField(Battle, TEXT("attacker")) == StringField(Snapshot, TEXT("selfId"))
            ||(CatapultFlag(Battle,TEXT("isAttacker"))&&StringField(Battle,TEXT("attackerOwnerId"))==StringField(Snapshot,TEXT("selfId"))))
        {
            // Retreat already destroys the arm. Sending cancel first would
            // consume the action slot and turn one Home click into two.
            if(bLeavingCatapult&&(IsCommandPending()||FPlatformTime::Seconds()-LastLocalCommandAt<.10))
            {QueuedCatapultReturnBattle=StringField(Battle,TEXT("id"));StatusMessage=TEXT("Returning to your yard after the host confirms the current action…");}
            else SendCommand(TEXT("retreat"), TEXT("{}"));
            return;
        }
    }
    ViewYard(TEXT(""));
}

bool ABYMPlayerController::ReturnHomeFromBattleResult()
{
    const auto Result=ObjectField(GetSnapshotObject(),TEXT("lastBattle"));
    if(CatapultFlag(Result,TEXT("inferno")))
    {
        // Resolve the owned secondary yard on the host; do not derive a client
        // target ID or let an old Inferno result change ordinary Home behaviour.
        CancelProtectionAction();
        return SendCommand(TEXT("infernoEnter"),TEXT("{}"));
    }
    ReturnHome();return true;
}

void ABYMPlayerController::LeaveServer()
{
    CancelProtectionAction();
    bHostAdminOpen = false;
    bChampionNameOpen = false;
    ClearChampionDeploymentSelection();
    ClearChaosSelection();
    ClearCatapultSelection();
    if (UBYMGameInstance* GI = Cast<UBYMGameInstance>(GetGameInstance())) { GI->ReturnToMenu(); }
}

bool ABYMPlayerController::ExitGame()
{
    // Exit is a local action, never a client request to stop somebody else's host.
    if (!IsLocalController()) { return false; }
    if (IsHost() && GetDefault<UBYMSettings>()->bSaveOnShutdown)
    {
        UGameInstance* GI = GetGameInstance();
        UBYMServerSubsystem* Server = GI ? GI->GetSubsystem<UBYMServerSubsystem>() : nullptr;
        FString Error;
        if (Server && Server->IsAuthorityRunning() && !Server->SaveNow(Error))
        {
            StatusMessage = TEXT("Unable to save the hosted world. The game is still running. ") + Error.Left(350);
            return false;
        }
    }
    // Let Unreal close PIE/Standalone/the packaged game normally. Its existing
    // GameInstance::Shutdown path stops authority and retains the world lock
    // until the final host flush; do not force-terminate the process here.
    UKismetSystemLibrary::QuitGame(this, this, EQuitPreference::Quit, false);
    return true;
}

void ABYMPlayerController::ClientStatus_Implementation(const FString& Message)
{
    StatusMessage = Message.Left(500);
    if (!bAuthenticated)
    {
        bConnecting = false;
    }
}

bool ABYMPlayerController::RefreshTrapPlacement()
{
    if(PlacementMode!=TEXT("build")||(SelectedBuildingType!=24&&SelectedBuildingType!=117))return true;
    const auto Snapshot=GetSnapshotObject(),Yard=ObjectField(Snapshot,TEXT("yard"));
    const auto Offer=ObjectField(ObjectField(Snapshot,TEXT("buildOptions")),*FString::FromInt(SelectedBuildingType));
    const auto Wallet=ObjectField(ObjectField(Snapshot,TEXT("home")),TEXT("resources")),Costs=ObjectField(Offer,TEXT("costs"));
    bool bCanBuild=false;double Owned=0,Limit=0;
    if(Offer){Offer->TryGetBoolField(TEXT("canBuild"),bCanBuild);Offer->TryGetNumberField(TEXT("owned"),Owned);Offer->TryGetNumberField(TEXT("limit"),Limit);}
    bool bKeep=Offer&&Costs&&Wallet&&StringField(Yard,TEXT("id"))==StringField(Snapshot,TEXT("selfId"))
        &&!ObjectField(Snapshot,TEXT("battle"))&&Owned<Limit;
    bool bAffordable=true;
    for(const TCHAR* Resource:{TEXT("twigs"),TEXT("pebbles"),TEXT("putty"),TEXT("goo")})
    {
        double Price=0,Balance=0;if(Costs)Costs->TryGetNumberField(Resource,Price);if(Wallet)Wallet->TryGetNumberField(Resource,Balance);
        bAffordable=bAffordable&&Balance>=Price;
    }
    bKeep=bKeep&&bAffordable;
    if(!bKeep)PlacementMode.Empty();
    if(!bKeep||!bCanBuild)
    {
        const FString Reason=StringField(Offer,TEXT("reason"));
        if(Offer&&Owned>=Limit)StatusMessage=TEXT("Trap quantity limit reached for your current Town Hall. Open Buildings to review its requirements.");
        else if(!bAffordable)StatusMessage=TEXT("Not enough resources for another trap. Open Buildings to review its cost.");
        else StatusMessage=Reason.IsEmpty()?FString(TEXT("Trap placement is no longer available. Open Buildings to choose another item.")):Reason;
        return false;
    }
    return true;
}

void ABYMPlayerController::HandleBoardClick(int32 X, int32 Y, const FString& BuildingId)
{
    if (!bAuthenticated || bHostAdminOpen || bChampionNameOpen || !PendingProtectionOperation.IsEmpty()) { return; }
    TSharedRef<FJsonObject> Request = MakeShared<FJsonObject>();
    Request->SetNumberField(TEXT("x"), X);
    Request->SetNumberField(TEXT("y"), Y);
    if (PlacementMode == TEXT("deployChampion"))
    {
        ReconcileChampionDeploymentSelection();
        if (!IsChampionDeploymentSelected()) { return; }
        const auto State = ObjectField(GetSnapshotObject(), TEXT("champions"));
        const auto Action = ObjectField(ObjectField(ObjectField(State, TEXT("active")), TEXT("actions")), TEXT("deploy"));
        const auto Quote = ObjectField(Action, TEXT("payload"));
        if (!Quote || !CatapultFlag(Action, TEXT("allowed"))) { return; }
        // Use the current host quote. Never invent a new champion identity or
        // turn a normal troop request into a champion deployment locally.
        Request->Values = Quote->Values;
        Request->SetNumberField(TEXT("x"), X); Request->SetNumberField(TEXT("y"), Y);
        SendCommand(TEXT("championDeploy"), WriteJson(Request));
    }
    else if (PlacementMode == TEXT("build") || PlacementMode == TEXT("decorate"))
    {
        if(!RefreshTrapPlacement())return;
        Request->SetNumberField(TEXT("type"), SelectedBuildingType);
        SendCommand(PlacementMode == TEXT("decorate") ? TEXT("decorate") : TEXT("build"), WriteJson(Request));
    }
    else if (PlacementMode == TEXT("deploy"))
    {
        Request->SetStringField(TEXT("type"), SelectedMonsterType);
        Request->SetNumberField(TEXT("count"), SelectedMonsterCount);
        SendCommand(TEXT("deploy"), WriteJson(Request));
    }
    else if (PlacementMode == TEXT("move") && !SelectedBuilding.IsEmpty())
    {
        Request->SetStringField(TEXT("building"), SelectedBuilding);
        const auto Cell = ObjectField(ObjectField(GetSnapshotObject(),TEXT("yard")),TEXT("mapCell"));
        double Kind=101.;bool bOwned=false;
        if(Cell){Cell->TryGetNumberField(TEXT("kind"),Kind);Cell->TryGetBoolField(TEXT("owned"),bOwned);}
        if(Cell&&bOwned&&Kind!=101.)
        {
            Request->SetStringField(TEXT("cell"),StringField(Cell,TEXT("id")));
            SendCommand(TEXT("mapMove"),WriteJson(Request));
        }
        else SendCommand(TEXT("move"), WriteJson(Request));
    }
    else if(PlacementMode==TEXT("catapult")||PlacementMode==TEXT("deployChaos"))
    {
        // Catapult input must use HandleCatapultTargetClick with fractional cells.
        return;
    }
    else
    {
        SelectedBuilding = BuildingId;
        StatusMessage = BuildingId.IsEmpty() ? TEXT("Select a building, or choose a construction or deployment tool.") : TEXT("Building selected. Upgrade, repair, or move it from the Yard panel.");
    }
}

bool ABYMPlayerController::SelectChampionForDeployment(const FString& ChampionId)
{
    const auto Snapshot = GetSnapshotObject(), Battle = ObjectField(Snapshot, TEXT("battle"));
    const auto State = ObjectField(Snapshot, TEXT("champions")), Active = ObjectField(State, TEXT("active"));
    const auto Action = ObjectField(ObjectField(Active, TEXT("actions")), TEXT("deploy"));
    if (!bAuthenticated || bHostAdminOpen || bChampionNameOpen || IsCommandPending() || ChampionId.IsEmpty()
        || ChampionId != StringField(Active, TEXT("id")) || !CatapultFlag(Action, TEXT("allowed"))
        || !Battle || StringField(Battle, TEXT("attacker")) != StringField(Snapshot, TEXT("selfId"))
        || StringField(ObjectField(Snapshot, TEXT("yard")), TEXT("id")) != StringField(Battle, TEXT("defender"))) return false;
    const FString BattleId = StringField(Battle, TEXT("id"));
    if (BattleId.IsEmpty() || !ObjectField(Action, TEXT("payload"))) return false;
    CancelPlacement();
    // Cancelling a pending Catapult arm can dispatch a host request. Let that
    // acknowledgement finish before beginning a different placement action.
    if (IsCommandPending() || HasCatapultSelection()) return false;
    SelectedChampionId = ChampionId; SelectedChampionBattle = BattleId;
    PlacementMode = TEXT("deployChampion"); SelectedBuilding.Empty();
    StatusMessage = TEXT("Choose a highlighted outer-yard deployment cell for your champion. Escape cancels.");
    return true;
}

bool ABYMPlayerController::IsChampionDeploymentSelected() const
{
    return PlacementMode == TEXT("deployChampion") && !SelectedChampionId.IsEmpty() && !SelectedChampionBattle.IsEmpty();
}

void ABYMPlayerController::ClearChampionDeploymentSelection()
{
    SelectedChampionId.Empty(); SelectedChampionBattle.Empty();
    if (PlacementMode == TEXT("deployChampion"))
    {
        PlacementMode.Empty();
        if (Board.IsValid()) Board->ClearHover();
    }
}

void ABYMPlayerController::ReconcileChampionDeploymentSelection()
{
    if (SelectedChampionId.IsEmpty()) return;
    const auto Snapshot = GetSnapshotObject(), Battle = ObjectField(Snapshot, TEXT("battle"));
    const auto Active = ObjectField(ObjectField(Snapshot, TEXT("champions")), TEXT("active"));
    const auto Action = ObjectField(ObjectField(Active, TEXT("actions")), TEXT("deploy"));
    if (!bAuthenticated || PlacementMode != TEXT("deployChampion") || !Battle
        || StringField(Battle, TEXT("id")) != SelectedChampionBattle
        || StringField(Battle, TEXT("attacker")) != StringField(Snapshot, TEXT("selfId"))
        || StringField(ObjectField(Snapshot, TEXT("yard")), TEXT("id")) != StringField(Battle, TEXT("defender"))
        || StringField(Active, TEXT("id")) != SelectedChampionId || !CatapultFlag(Action, TEXT("allowed")))
        ClearChampionDeploymentSelection();
}

bool ABYMPlayerController::ArmCatapult(const FString& Item)
{
    const auto Snapshot=GetSnapshotObject(),Battle=ObjectField(Snapshot,TEXT("battle"));
    const auto State=ObjectField(Battle,TEXT("catapult")),Offer=CatapultOffer(State,Item);
    if(!bAuthenticated||IsCommandPending()||!Battle||StringField(Battle,TEXT("attacker"))!=StringField(Snapshot,TEXT("selfId"))
        ||!CatapultFlag(Offer,TEXT("available"))||!BYMCatapultRules::Find(Item))return false;
    const FString BattleId=StringField(Battle,TEXT("id"));if(BattleId.IsEmpty())return false;
    ClearCatapultSelection();
    SelectedCatapultBattle=BattleId;SelectedCatapultItem=Item;SelectedCatapultPrice=CatapultNumber(Offer,TEXT("cost"));
    PreviousCatapultArm=StringField(ObjectField(State,TEXT("arm")),TEXT("id"));
    if(!PreviousCatapultArm.IsEmpty())RetiredCatapultArms.Add(PreviousCatapultArm);
    bCatapultAwaitingArm=true;bCatapultArmAccepted=false;bCatapultSelectionCancelled=false;
    const auto Request=MakeShared<FJsonObject>();Request->SetStringField(TEXT("battle"),BattleId);
    Request->SetStringField(TEXT("item"),Item);Request->SetNumberField(TEXT("price"),SelectedCatapultPrice);
    if(!SendCommand(TEXT("catapultArm"),WriteJson(Request))){ClearCatapultSelection();return false;}
    return true;
}

void ABYMPlayerController::ClearCatapultSelection()
{
    if(!SelectedCatapultArm.IsEmpty())RetiredCatapultArms.Add(SelectedCatapultArm);
    if(PlacementMode==TEXT("catapult"))PlacementMode.Empty();
    SelectedCatapultBattle.Empty();SelectedCatapultItem.Empty();SelectedCatapultArm.Empty();PreviousCatapultArm.Empty();
    SelectedCatapultPrice=SelectedCatapultRadius=SelectedCatapultReadyAt=0;
    bCatapultAwaitingArm=bCatapultArmAccepted=bCatapultSelectionCancelled=false;
    if(Board.IsValid())Board->ClearHover();
}

void ABYMPlayerController::CancelPlacement()
{
    if(!PendingProtectionOperation.IsEmpty()){CancelProtectionAction();return;}
    ClearChampionDeploymentSelection();
    ClearChaosSelection();
    PlacementMode.Empty();
    if(Board.IsValid())Board->ClearHover();
    if(bCatapultAwaitingArm)
    {
        // ESC while the arm is in flight must not resurrect the targeting tool.
        // Cancel the newly assigned identity when its authoritative snapshot arrives.
        bCatapultSelectionCancelled=true;
        return;
    }
    if(!SelectedCatapultArm.IsEmpty())
    {QueuedCatapultCancelBattle=SelectedCatapultBattle;QueuedCatapultCancelArm=SelectedCatapultArm;}
    ClearCatapultSelection();FlushCatapultCancellation();
}

void ABYMPlayerController::FlushCatapultCancellation()
{
    if(!QueuedCatapultReturnBattle.IsEmpty())
    {
        const auto CurrentBattle=ObjectField(CatapultSnapshotCache,TEXT("battle"));
        if(!bAuthenticated||StringField(CurrentBattle,TEXT("id"))!=QueuedCatapultReturnBattle){QueuedCatapultReturnBattle.Empty();return;}
        if(IsCommandPending()||FPlatformTime::Seconds()-LastLocalCommandAt<.10)return;
        const FString ReturnBattle=QueuedCatapultReturnBattle;QueuedCatapultReturnBattle.Empty();
        if(!SendCommand(TEXT("retreat"),TEXT("{}")))QueuedCatapultReturnBattle=ReturnBattle;
        return;
    }
    if(QueuedCatapultCancelArm.IsEmpty()||IsCommandPending())return;
    const auto Snapshot=GetSnapshotObject(),Battle=ObjectField(Snapshot,TEXT("battle"));
    if(!bAuthenticated||StringField(Battle,TEXT("id"))!=QueuedCatapultCancelBattle)
    {QueuedCatapultCancelBattle.Empty();QueuedCatapultCancelArm.Empty();return;}
    if(FPlatformTime::Seconds()-LastLocalCommandAt<.10)return;
    const auto Request=MakeShared<FJsonObject>();Request->SetStringField(TEXT("battle"),QueuedCatapultCancelBattle);
    Request->SetStringField(TEXT("armId"),QueuedCatapultCancelArm);
    // Clear before dispatch: a listen-server acknowledgement can arrive inline.
    const FString BattleId=QueuedCatapultCancelBattle,ArmId=QueuedCatapultCancelArm;
    QueuedCatapultCancelBattle.Empty();QueuedCatapultCancelArm.Empty();
    if(!SendCommand(TEXT("catapultCancel"),WriteJson(Request)))
    {QueuedCatapultCancelBattle=BattleId;QueuedCatapultCancelArm=ArmId;}
}

void ABYMPlayerController::ReconcileCatapultSelection()
{
    if(SelectedCatapultBattle.IsEmpty())return;
    const auto Snapshot=GetSnapshotObject(),Battle=ObjectField(Snapshot,TEXT("battle"));
    if(!bAuthenticated||!Battle||StringField(Battle,TEXT("id"))!=SelectedCatapultBattle
        ||StringField(Battle,TEXT("attacker"))!=StringField(Snapshot,TEXT("selfId"))
        ||StringField(ObjectField(Snapshot,TEXT("yard")),TEXT("id"))!=StringField(Battle,TEXT("defender")))
    {ClearCatapultSelection();return;}
    const auto State=ObjectField(Battle,TEXT("catapult")),Arm=ObjectField(State,TEXT("arm"));
    const FString ArmId=StringField(Arm,TEXT("id"));
    if(bCatapultAwaitingArm&&bCatapultArmAccepted&&!ArmId.IsEmpty()&&ArmId!=PreviousCatapultArm&&!RetiredCatapultArms.Contains(ArmId)
        &&StringField(Arm,TEXT("item"))==SelectedCatapultItem&&CatapultNumber(Arm,TEXT("price"))==SelectedCatapultPrice)
    {
        if(bCatapultSelectionCancelled)
        {
            RetiredCatapultArms.Add(ArmId);
            QueuedCatapultCancelBattle=SelectedCatapultBattle;QueuedCatapultCancelArm=ArmId;
            ClearCatapultSelection();FlushCatapultCancellation();return;
        }
        SelectedCatapultArm=ArmId;SelectedCatapultRadius=CatapultNumber(Arm,TEXT("radius"));
        SelectedCatapultReadyAt=CatapultNumber(Arm,TEXT("readyAt"));bCatapultAwaitingArm=false;
        PlacementMode=TEXT("catapult");SelectedBuilding.Empty();StatusMessage=CatapultTargetStatus();
    }
    else if(!SelectedCatapultArm.IsEmpty())
    {
        const auto Offer=CatapultOffer(State,SelectedCatapultItem);
        // Coalesced older snapshots may still have an empty arm. They cannot
        // replace our accepted identity; family consumption or another arm can.
        if(CatapultFlag(Offer,TEXT("used"))||(!ArmId.IsEmpty()&&ArmId!=SelectedCatapultArm))ClearCatapultSelection();
    }
}

bool ABYMPlayerController::IsCatapultTargeting() const
{
    return PlacementMode==TEXT("catapult")&&!SelectedCatapultArm.IsEmpty();
}

FString ABYMPlayerController::CatapultTargetStatus() const
{
    if(bCatapultAwaitingArm)return bCatapultSelectionCancelled?TEXT("Cancelling Catapult selection…"):TEXT("Waiting for the host to arm the Catapult…");
    if(!IsCatapultTargeting())return FString();
    if(CatapultSnapshotTime+FPlatformTime::Seconds()-CatapultSnapshotClock<SelectedCatapultReadyAt)
        return TEXT("Arming Catapult… Escape cancels without spending resources.");
    const auto Offer=CatapultOffer(ObjectField(ObjectField(GetSnapshotObject(),TEXT("battle")),TEXT("catapult")),SelectedCatapultItem);
    if(!CatapultFlag(Offer,TEXT("available")))return StringField(Offer,TEXT("reason"));
    return (SelectedCatapultItem.StartsWith(TEXT("pu"))?TEXT("Target your deployed monsters with the bright ellipse. "):TEXT("Target enemy buildings with the bright ellipse. "))
        +FString(TEXT("Click to fire; Escape cancels. Resources are spent only when fired."));
}

bool ABYMPlayerController::CanTargetCatapult(const FVector2D& GridPoint) const
{
    if(!IsCatapultTargeting()||IsCommandPending()||!FMath::IsFinite(GridPoint.X)||!FMath::IsFinite(GridPoint.Y)
        ||CatapultSnapshotTime+FPlatformTime::Seconds()-CatapultSnapshotClock<SelectedCatapultReadyAt)return false;
    const auto Snapshot=GetSnapshotObject(),Battle=ObjectField(Snapshot,TEXT("battle")),Yard=ObjectField(Snapshot,TEXT("yard"));
    const auto Offer=CatapultOffer(ObjectField(Battle,TEXT("catapult")),SelectedCatapultItem);
    if(StringField(Battle,TEXT("id"))!=SelectedCatapultBattle||StringField(Battle,TEXT("attacker"))!=StringField(Snapshot,TEXT("selfId"))
        ||!CatapultFlag(Offer,TEXT("available")))return false;
    const auto Bounds=Yard&&Yard->HasField(TEXT("minX"))?Yard:ObjectField(Yard,TEXT("economy"));
    const double MinX=CatapultNumber(Bounds,TEXT("minX")),MinY=CatapultNumber(Bounds,TEXT("minY"));
    if(GridPoint.X<MinX||GridPoint.Y<MinY||GridPoint.X>=MinX+CatapultNumber(Bounds,TEXT("width"))
        ||GridPoint.Y>=MinY+CatapultNumber(Bounds,TEXT("height")))return false;
    const auto* Ammo=BYMCatapultRules::Find(SelectedCatapultItem);if(!Ammo)return false;
    const TArray<TSharedPtr<FJsonValue>>* Rows=nullptr;
    if(Ammo->Resource==3)
    {
        if(Battle&&Battle->TryGetArrayField(TEXT("troops"),Rows)&&Rows)
            for(const auto& Row:*Rows)if(Row&&Row->Type==EJson::Object)
            {
                const auto Unit=Row->AsObject();
                if(CatapultNumber(Unit,TEXT("hp"))>0&&!CatapultFlag(Unit,TEXT("retreated"))&&StringField(Unit,TEXT("state"))!=TEXT("retreated")&&CatapultNumber(Unit,TEXT("catapultSize"))>0
                    &&BYMCatapultRules::BuildingAdmission(GridPoint,FVector2D(CatapultNumber(Unit,TEXT("x"))+CatapultNumber(Unit,TEXT("catapultOffsetX")),
                        CatapultNumber(Unit,TEXT("y"))+CatapultNumber(Unit,TEXT("catapultOffsetY"))),Ammo->Radius,CatapultNumber(Unit,TEXT("catapultSize"))))return true;
            }
    }
    else if(Yard&&Yard->TryGetArrayField(TEXT("buildings"),Rows)&&Rows)
        for(const auto& Row:*Rows)if(Row&&Row->Type==EJson::Object)
        {
            const auto Building=Row->AsObject();const double Size=CatapultNumber(Building,TEXT("catapultSize"));
            const FString Class=StringField(Building,TEXT("plannerClass"));
            if(Class==TEXT("trap")||Class==TEXT("decoration"))continue;
            if(CatapultNumber(Building,TEXT("hp"))>0&&Size>0&&BYMCatapultRules::BuildingAdmission(GridPoint,
                FVector2D(CatapultNumber(Building,TEXT("x"))+CatapultNumber(Building,TEXT("catapultOffsetX")),
                    CatapultNumber(Building,TEXT("y"))+CatapultNumber(Building,TEXT("catapultOffsetY"))),Ammo->Radius,Size))return true;
        }
    return false;
}

void ABYMPlayerController::HandleCatapultTargetClick(const FVector2D& GridPoint)
{
    if (bHostAdminOpen || bChampionNameOpen || !PendingProtectionOperation.IsEmpty()) { return; }
    if(!CanTargetCatapult(GridPoint))
    {StatusMessage=CatapultTargetStatus();if(IsCatapultTargeting())StatusMessage+=TEXT(" Choose a valid target inside this yard.");return;}
    const auto Request=MakeShared<FJsonObject>();Request->SetStringField(TEXT("battle"),SelectedCatapultBattle);
    Request->SetStringField(TEXT("item"),SelectedCatapultItem);Request->SetStringField(TEXT("armId"),SelectedCatapultArm);
    Request->SetNumberField(TEXT("price"),SelectedCatapultPrice);Request->SetNumberField(TEXT("x"),GridPoint.X);Request->SetNumberField(TEXT("y"),GridPoint.Y);
    SendCommand(TEXT("catapultFire"),WriteJson(Request));
}

#include "BYMPlayerControllerChaos.inl"

void ABYMPlayerController::ResetNetworkState()
{
    for (int32 Channel = 0; Channel < 3; ++Channel)
    {
        NetworkSenders[Channel].Reset();
        NetworkReceivers[Channel].Reset();
        NetworkFrameStartedAt[Channel] = 0;
        NetworkTrackedSequence[Channel] = 0;
    }
    NextNetworkStream = 0;
    LastQueuedSnapshotIdentity.Empty();
    bNetworkFailed = false;
    NetworkStatsStartedAt = FPlatformTime::Seconds();
    NetworkOfferedJsonBytes = NetworkReceivedBytes = NetworkReceivedFrames = 0;
}

void ABYMPlayerController::FailNetworkStream(const FString& Reason)
{
    if (bNetworkFailed) { return; }
    bNetworkFailed = true;
    UE_LOG(LogBYMNetwork, Warning, TEXT("State transfer stopped for %s: %s"), *AuthenticatedId.Left(8), *Reason);
    ClientStatus(TEXT("The connection could not keep the yard synchronized. Rejoin the host to refresh it."));
    DisconnectAbusiveClient(TEXT("State synchronization could not complete. Please rejoin."));
}

void ABYMPlayerController::QueueNetworkPayload(uint8 StreamId, const FString& Json, bool bMustDeliver)
{
    if (!HasAuthority() || AuthenticatedId.IsEmpty() || StreamId >= 3 || bNetworkFailed) { return; }
    if (Json.Len() > BYMNetworkSnapshot::MaxDecodedCharacters)
    {
        FailNetworkStream(TEXT("Response exceeds the bounded state size."));
        return;
    }
    // A listen host already owns the data. Do not compress or run a network
    // acknowledgement loop for its local player.
    if (IsLocalController()) { ApplyNetworkPayload(StreamId, Json); return; }
    FString Error;
    if (!NetworkSenders[StreamId].Queue(Json, false, bMustDeliver, Error))
    {
        FailNetworkStream(Error);
        return;
    }
    const FTCHARToUTF8 Utf8(*Json);
    NetworkOfferedJsonBytes += static_cast<uint64>(Utf8.Length());
    // Dispatch only from Tick, so several commands in one frame cannot evade
    // the shared chunk budget or recursively flush from an ACK callback.
}

void ABYMPlayerController::FlushNetworkPayloads()
{
    if (!HasAuthority() || IsLocalController() || AuthenticatedId.IsEmpty() || bNetworkFailed) { return; }
    const UBYMSettings* Settings = GetDefault<UBYMSettings>();
    const double Now = FPlatformTime::Seconds();
    for (int32 Channel = 0; Channel < 3; ++Channel)
    {
        FString Error;
        if (!NetworkSenders[Channel].Prepare(Settings->bUseNetworkDeltas, Settings->bCompressNetworkState, Error))
        {
            FailNetworkStream(Error);
            return;
        }
        const int32 Sequence = NetworkSenders[Channel].GetInFlightSequence();
        if (Sequence != NetworkTrackedSequence[Channel])
        {
            NetworkTrackedSequence[Channel] = Sequence;
            NetworkFrameStartedAt[Channel] = Sequence ? Now : 0;
        }
        if (Sequence && Now - NetworkFrameStartedAt[Channel] > FMath::Clamp(static_cast<double>(Settings->NetworkAckTimeoutSeconds), 10.0, 120.0))
        {
            FailNetworkStream(TEXT("Timed out waiting for a state acknowledgement."));
            return;
        }
    }
    const int32 Budget = FMath::Clamp(Settings->NetworkChunksPerTick, 1, 8);
    for (int32 Sent = 0; Sent < Budget; ++Sent)
    {
        bool bSent = false;
        for (int32 Offset = 0; Offset < 3; ++Offset)
        {
            const int32 Channel = (NextNetworkStream + Offset) % 3;
            BYMNetworkStream::FChunk Chunk;
            if (!NetworkSenders[Channel].TakeNextChunk(Chunk)) { continue; }
            NextNetworkStream = (Channel + 1) % 3;
            ClientStateChunk(static_cast<uint8>(Channel), Chunk.Sequence, Chunk.BaseSequence,
                Chunk.Index, Chunk.Count, Chunk.RawBytes, Chunk.bCompressed, Chunk.bDelta, Chunk.Bytes);
            bSent = true;
            break;
        }
        if (!bSent) { break; }
    }
}

void ABYMPlayerController::ServerStateAck_Implementation(uint8 StreamId, int32 Sequence, bool bAccepted)
{
    if (!HasAuthority() || IsMenuWorld() || AuthenticatedId.IsEmpty() || StreamId >= 3 || bNetworkFailed) { return; }
    // ACKs acknowledge only an exact sent frame and do not mutate gameplay.
    // They have their own bounded state gate instead of consuming the player's
    // command allowance during five-per-second combat updates.
    if (!NetworkSenders[StreamId].Acknowledge(Sequence, bAccepted)) { return; }
    NetworkTrackedSequence[StreamId] = 0;
    NetworkFrameStartedAt[StreamId] = 0;
    if (NetworkSenders[StreamId].GetConsecutiveRejects() >= 3)
        FailNetworkStream(TEXT("Repeated invalid state reconstruction."));
}

void ABYMPlayerController::ServerStateChunkAck_Implementation(uint8 StreamId, int32 Sequence, int32 Index)
{
    if (!HasAuthority() || IsMenuWorld() || AuthenticatedId.IsEmpty() || StreamId >= 3 || bNetworkFailed) { return; }
    // One unacknowledged chunk per channel bounds Unreal's reliable queue even
    // when a large full state is split over hundreds of chunks. This is progress
    // only: the raw baseline is committed by the final whole-frame ACK.
    if (NetworkSenders[StreamId].AcknowledgeChunk(Sequence, Index))
        NetworkFrameStartedAt[StreamId] = FPlatformTime::Seconds();
}

void ABYMPlayerController::ClientStateChunk_Implementation(uint8 StreamId, int32 Sequence, int32 BaseSequence,
    int32 Index, int32 Count, int32 RawBytes, bool bCompressed, bool bDelta, const TArray<uint8>& Bytes)
{
    if (!IsLocalController() || !bAuthenticated || StreamId >= 3) { return; }
    BYMNetworkStream::FChunk Chunk;
    Chunk.Sequence = Sequence; Chunk.BaseSequence = BaseSequence;
    Chunk.Index = Index; Chunk.Count = Count; Chunk.RawBytes = RawBytes;
    Chunk.bCompressed = bCompressed; Chunk.bDelta = bDelta; Chunk.Bytes = Bytes;
    NetworkReceivedBytes += static_cast<uint64>(Bytes.Num());
    FString Json, Error;
    const BYMNetworkStream::EReceiveResult Result = NetworkReceivers[StreamId].Accept(Chunk, Json, Error);
    if (Result == BYMNetworkStream::EReceiveResult::Complete)
    {
        ++NetworkReceivedFrames;
        ApplyNetworkPayload(StreamId, Json);
        ServerStateAck(StreamId, Sequence, true);
    }
    else if (Result == BYMNetworkStream::EReceiveResult::Rejected)
    {
        UE_LOG(LogBYMNetwork, Warning, TEXT("State frame rejected; requesting a full refresh: %s"), *Error);
        ServerStateAck(StreamId, Sequence, false);
    }
    else if (Result == BYMNetworkStream::EReceiveResult::Pending)
    {
        ServerStateChunkAck(StreamId, Sequence, Index);
    }
}

void ABYMPlayerController::ApplyNetworkPayload(uint8 StreamId, const FString& Json)
{
    if (StreamId == 0) { ApplySnapshotJson(Json); }
    else if (StreamId == 1) { ApplyWorldMapJson(Json); }
    else if (StreamId == 2) { ApplyLadderJson(Json); }
}

void ABYMPlayerController::BYMNetStats()
{
    if (!IsLocalController()) { return; }
    if (HasAuthority())
    {
        for (TActorIterator<ABYMPlayerController> It(GetWorld()); It; ++It)
        {
            ABYMPlayerController* Remote = *It;
            if (Remote->IsLocalController() || Remote->AuthenticatedId.IsEmpty()) { continue; }
            uint64 PayloadBytes = 0, Frames = 0, Coalesced = 0, Suppressed = 0;
            for (const auto& Sender : Remote->NetworkSenders)
            {
                PayloadBytes += Sender.GetPayloadBytesSent(); Frames += Sender.GetFramesSent();
                Coalesced += Sender.GetCoalescedUpdates(); Suppressed += Sender.GetSuppressedUpdates();
            }
            const double Seconds = FMath::Max(1.0, FPlatformTime::Seconds() - Remote->NetworkStatsStartedAt);
            UE_LOG(LogBYMNetwork, Display, TEXT("Client %s: offered JSON %.1f KiB, state payload %.1f KiB, average %.2f Kbit/s, frames %llu, coalesced %llu, unchanged %llu (excludes Unreal/UDP overhead)."),
                *Remote->AuthenticatedId.Left(8), static_cast<double>(Remote->NetworkOfferedJsonBytes) / 1024.0, static_cast<double>(PayloadBytes) / 1024.0,
                static_cast<double>(PayloadBytes) * 8.0 / Seconds / 1000.0, static_cast<unsigned long long>(Frames),
                static_cast<unsigned long long>(Coalesced), static_cast<unsigned long long>(Suppressed));
        }
        StatusMessage = TEXT("Network payload totals for remote players were written to the log. The local host uses no state RPC payload.");
    }
    else
    {
        const double Seconds = FMath::Max(1.0, FPlatformTime::Seconds() - NetworkStatsStartedAt);
        StatusMessage = FString::Printf(TEXT("Received state: %.1f KiB, average %.2f Kbit/s, %llu frames. Excludes Unreal/UDP overhead."),
            static_cast<double>(NetworkReceivedBytes) / 1024.0, static_cast<double>(NetworkReceivedBytes) * 8.0 / Seconds / 1000.0,
            static_cast<unsigned long long>(NetworkReceivedFrames));
        UE_LOG(LogBYMNetwork, Display, TEXT("%s"), *StatusMessage);
    }
}

#if WITH_DEV_AUTOMATION_TESTS
FString ABYMPlayerController::SnapshotJsonForAutomation() const
{
    const auto Current = GetSnapshotObject();
    return Current ? WriteJson(Current.ToSharedRef()) : FString();
}
#endif

FString ABYMPlayerController::EnrichSnapshotLocally(const FString& Json)
{
    const auto Parsed = ReadJson(Json);
    EnrichSnapshotObject(Parsed);
    return Parsed && LocalCatalog ? WriteJson(Parsed.ToSharedRef()) : Json;
}

void ABYMPlayerController::EnrichSnapshotObject(const TSharedPtr<FJsonObject>& SnapshotObject)
{
    if (!bCatalogLoadAttempted)
    {
        bCatalogLoadAttempted = true;
        const TSharedPtr<IPlugin> Plugin = IPluginManager::Get().FindPlugin(TEXT("BackyardMMO"));
        FString CatalogText;
        if (Plugin.IsValid() && FFileHelper::LoadFileToString(CatalogText, *FPaths::Combine(Plugin->GetContentDir(), TEXT("Data/catalog.json"))))
        {
            LocalCatalog = ReadJson(CatalogText);
        }
        // Mission prose/art is identical for every player. Load it locally once;
        // only owned progress and authoritative claim quotes travel in snapshots.
        if (Plugin.IsValid())
        {
            auto LoadMissionDefinitions = [&Plugin](const TCHAR* FileName, TMap<FString, TSharedPtr<FJsonObject>>& Destination,
                TSharedPtr<FJsonObject>& UI)
            {
                FString Text;
                if (!FFileHelper::LoadFileToString(Text, *FPaths::Combine(Plugin->GetContentDir(), FileName))) return;
                const TSharedPtr<FJsonObject> Root = ReadJson(Text);
                const TArray<TSharedPtr<FJsonValue>>* Rows = nullptr;
                if (!Root || !Root->TryGetArrayField(TEXT("missions"), Rows) || !Rows || Rows->Num() > 128) return;
                UI = ObjectField(Root, TEXT("ui"));
                for (const TSharedPtr<FJsonValue>& Value : *Rows)
                {
                    if (!Value.IsValid() || Value->Type != EJson::Object) continue;
                    const TSharedPtr<FJsonObject> Definition = Value->AsObject();
                    const FString Id = StringField(Definition, TEXT("id"));
                    if (!Id.IsEmpty()) Destination.Add(Id, Definition);
                }
            };
            LoadMissionDefinitions(TEXT("Data/missions-rules.json"), LocalMissionDefinitions, LocalMissionUI);
            LoadMissionDefinitions(TEXT("Data/mission-art.json"), LocalMissionArt, LocalMissionPresentation);
            // Both realms use the original shared quest frame and controls.
            // Only the owning realm's progress travels over the connection;
            // static Inferno prose/art joins the local identity lookup once.
            TSharedPtr<FJsonObject> InfernoMissionMetadata;
            LoadMissionDefinitions(TEXT("Data/inferno-missions-rules.json"), LocalMissionDefinitions, InfernoMissionMetadata);
            LoadMissionDefinitions(TEXT("Data/inferno-mission-art.json"), LocalMissionArt, InfernoMissionMetadata);
            LoadMissionDefinitions(TEXT("Data/chaos-missions-rules.json"), LocalMissionDefinitions, InfernoMissionMetadata);
            LoadMissionDefinitions(TEXT("Data/chaos-mission-art.json"), LocalMissionArt, InfernoMissionMetadata);
            auto LoadLabDefinitions = [&Plugin](const TCHAR* FileName, TMap<FString, TSharedPtr<FJsonObject>>& Destination,
                TSharedPtr<FJsonObject>& UI)
            {
                FString Text;
                if (!FFileHelper::LoadFileToString(Text, *FPaths::Combine(Plugin->GetContentDir(), FileName))) return;
                const TSharedPtr<FJsonObject> Root = ReadJson(Text);
                const TArray<TSharedPtr<FJsonValue>>* Rows = nullptr;
                if (!Root || !Root->TryGetArrayField(TEXT("powers"), Rows) || !Rows || Rows->Num() != 10) return;
                UI = ObjectField(Root, TEXT("ui"));
                for (const TSharedPtr<FJsonValue>& Value : *Rows)
                {
                    if (!Value.IsValid() || Value->Type != EJson::Object) continue;
                    const TSharedPtr<FJsonObject> Definition = Value->AsObject();
                    const FString Type = StringField(Definition, TEXT("type"));
                    if (!Type.IsEmpty()) Destination.Add(Type, Definition);
                }
            };
            LoadLabDefinitions(TEXT("Data/lab-rules.json"), LocalLabDefinitions, LocalLabUI);
            LoadLabDefinitions(TEXT("Data/lab-art.json"), LocalLabArt, LocalLabPresentation);
            FString ChampionDataText;
            if (FFileHelper::LoadFileToString(ChampionDataText, *FPaths::Combine(Plugin->GetContentDir(), TEXT("Data/champions-rules.json"))))
                LocalChampionRules = ReadJson(ChampionDataText);
            if (FFileHelper::LoadFileToString(ChampionDataText, *FPaths::Combine(Plugin->GetContentDir(), TEXT("Data/champions-art.json"))))
                LocalChampionArt = ReadJson(ChampionDataText);
            if(FFileHelper::LoadFileToString(ChampionDataText,*FPaths::Combine(Plugin->GetContentDir(),TEXT("Data/chaos-rules.json"))))
                LocalChaosRules=ReadJson(ChampionDataText);
            if(FFileHelper::LoadFileToString(ChampionDataText,*FPaths::Combine(Plugin->GetContentDir(),TEXT("Data/chaos-art.json"))))
                LocalChaosArt=ReadJson(ChampionDataText);
            if(FFileHelper::LoadFileToString(ChampionDataText,*FPaths::Combine(Plugin->GetContentDir(),TEXT("Data/inferno-art.json"))))
                LocalInfernoArt=ReadJson(ChampionDataText);
            if(FFileHelper::LoadFileToString(ChampionDataText,*FPaths::Combine(Plugin->GetContentDir(),TEXT("Data/creature-carnage-art.json"))))
                LocalCarnageArt=ReadJson(ChampionDataText);
            FString CatapultText;
            if(FFileHelper::LoadFileToString(CatapultText,*FPaths::Combine(Plugin->GetContentDir(),TEXT("Data/catapult-rules.json"))))
            {
                const auto Root=ReadJson(CatapultText);const TArray<TSharedPtr<FJsonValue>>* Rows=nullptr;
                LocalCatapultUI=ObjectField(Root,TEXT("ui"));
                if(Root&&Root->TryGetArrayField(TEXT("bombs"),Rows)&&Rows&&Rows->Num()==BYMCatapultRules::AmmoCount)
                    for(const auto& Row:*Rows)if(Row&&Row->Type==EJson::Object)
                    {const auto Item=Row->AsObject();const FString Id=StringField(Item,TEXT("id"));if(BYMCatapultRules::Find(Id))LocalCatapultDefinitions.Add(Id,Item);}
            }
            if(FFileHelper::LoadFileToString(CatapultText,*FPaths::Combine(Plugin->GetContentDir(),TEXT("Data/catapult-art.json"))))
                LocalCatapultPresentation=ObjectField(ReadJson(CatapultText),TEXT("ui"));
            FString StoreText;
            if (FFileHelper::LoadFileToString(StoreText, *FPaths::Combine(Plugin->GetContentDir(), TEXT("Data/store-rules.json"))))
            {
                const TSharedPtr<FJsonObject> StoreRoot = ReadJson(StoreText);
                const TArray<TSharedPtr<FJsonValue>>* Products = nullptr;
                if (StoreRoot && StoreRoot->TryGetArrayField(TEXT("products"), Products) && Products && Products->Num() <= 64)
                    for (const TSharedPtr<FJsonValue>& Value : *Products)
                    {
                        if (!Value.IsValid() || Value->Type != EJson::Object) continue;
                        const TSharedPtr<FJsonObject> Definition = Value->AsObject();
                        const FString Code = StringField(Definition, TEXT("code"));
                        if (!Code.IsEmpty()) LocalStoreProducts.Add(Code, Definition);
                    }
            }
            // Planner labels, glyphs and range metadata stay local. The host
            // sends only access rules and the normal authoritative yard state.
            FString PlannerText;
            if (FFileHelper::LoadFileToString(PlannerText, *FPaths::Combine(Plugin->GetContentDir(), TEXT("Data/planner-rules.json"))))
                LocalPlannerUI = ObjectField(ReadJson(PlannerText), TEXT("ui"));
            if (FFileHelper::LoadFileToString(PlannerText, *FPaths::Combine(Plugin->GetContentDir(), TEXT("Data/planner-art.json"))))
            {
                LocalPlannerPresentation = ObjectField(ReadJson(PlannerText), TEXT("ui"));
                const TArray<TSharedPtr<FJsonValue>>* Glyphs = nullptr;
                if (LocalPlannerPresentation && LocalPlannerPresentation->TryGetArrayField(TEXT("glyphs"), Glyphs) && Glyphs && Glyphs->Num() <= 256)
                    for (const TSharedPtr<FJsonValue>& Value : *Glyphs)
                    {
                        if (!Value.IsValid() || Value->Type != EJson::Object) continue;
                        const TSharedPtr<FJsonObject> Glyph = Value->AsObject();
                        double Frame = 0;
                        const FString Texture = StringField(Glyph, TEXT("texture"));
                        if (Glyph && Glyph->TryGetNumberField(TEXT("frame"), Frame) && FMath::IsFinite(Frame) && Frame >= 1 && Frame <= 256 && !Texture.IsEmpty())
                            LocalPlannerIcons.Add(static_cast<int32>(Frame), Texture);
                    }
            }
        }
    }
    if (!SnapshotObject || !LocalCatalog)
    {
        if (!LocalCatalog) { StatusMessage = TEXT("The packaged game catalog is missing. Run Setup All and package again."); }
        return;
    }
    auto Array = [](const TSharedPtr<FJsonObject>& Object, const TCHAR* Key) -> TArray<TSharedPtr<FJsonValue>>
    {
        const TArray<TSharedPtr<FJsonValue>>* Values = nullptr;
        return Object && Object->TryGetArrayField(Key, Values) && Values ? *Values : TArray<TSharedPtr<FJsonValue>>();
    };
    auto Number = [](const TSharedPtr<FJsonObject>& Object, const TCHAR* Key, double Default = 0.0) -> double
    {
        double Value = 0;
        return Object && Object->TryGetNumberField(Key, Value) ? Value : Default;
    };
    const TSharedPtr<FJsonObject>* RulesPointer = nullptr;
    SnapshotObject->TryGetObjectField(TEXT("rules"), RulesPointer);
    const TSharedPtr<FJsonObject> Rules = RulesPointer ? *RulesPointer : nullptr;
    const double ConstructionTimeMultiplier = Number(Rules, TEXT("constructionTimeMultiplier"), 1.0);
    const double TrainingTimeMultiplier = Number(Rules, TEXT("trainingTimeMultiplier"), 1.0);
    const auto ViewedYard=ObjectField(SnapshotObject,TEXT("yard"));
    const bool bInfernoView=CatapultFlag(ViewedYard,TEXT("inferno"));
    const bool bOwnInfernoContext=bInfernoView&&StringField(ViewedYard,TEXT("ownerId"))==StringField(SnapshotObject,TEXT("selfId"))
        &&StringField(ViewedYard,TEXT("id"))==StringField(SnapshotObject,TEXT("ownYardId"));
    // Index the packaged definitions once. Construction cards contain only
    // immutable local art, level-one data and the host's time multiplier.
    // The visible roster, ownership, upgrades and prices remain live per view.
    if (LocalSurfaceDefinitions.IsEmpty())
    {
        for (const auto& Value : Array(LocalCatalog,TEXT("buildings"))) if (Value && Value->Type==EJson::Object)
        {
            const auto Definition = Value->AsObject();
            LocalSurfaceDefinitions.Add(static_cast<int32>(Number(Definition,TEXT("id"))),Definition);
        }
        for (const auto& Value : Array(LocalCatalog,TEXT("infernoBuildings"))) if (Value && Value->Type==EJson::Object)
        {
            const auto Definition = Value->AsObject();
            LocalInfernoDefinitions.Add(static_cast<int32>(Number(Definition,TEXT("id"))),Definition);
        }
    }
    if (LocalCardTimeMultiplier != ConstructionTimeMultiplier)
    {
        LocalSurfaceCards.Reset();
        LocalInfernoCards.Reset();
        LocalCardTimeMultiplier = ConstructionTimeMultiplier;
    }
    const auto& Definitions = bOwnInfernoContext ? LocalInfernoDefinitions : LocalSurfaceDefinitions;
    auto& BuildingCards = bOwnInfernoContext ? LocalInfernoCards : LocalSurfaceCards;
    auto MakeCost = [&Number](const TSharedPtr<FJsonObject>& Level) -> TSharedRef<FJsonObject>
    {
        TSharedRef<FJsonObject> Cost = MakeShared<FJsonObject>();
        for (const TCHAR* Key : {TEXT("twigs"),TEXT("pebbles"),TEXT("putty"),TEXT("goo")}) { Cost->SetNumberField(Key,Number(Level,Key)); }
        return Cost;
    };
    TSharedRef<FJsonObject> PublicCatalog = MakeShared<FJsonObject>();
    TArray<TSharedPtr<FJsonValue>> PublicBuildings;
    // Decorations have a separate authoritative purchase/placement command.
    // Enrich only the decoration types actually offered by this host, alongside
    // ordinary buildable types, so their native shop cards retain original art.
    TArray<TSharedPtr<FJsonValue>> VisibleTypes = Array(SnapshotObject,TEXT("buildableTypes"));
    TSet<int32> VisibleTypeIds;
    for (const TSharedPtr<FJsonValue>& Value : VisibleTypes) if (Value.IsValid()) VisibleTypeIds.Add(static_cast<int32>(Value->AsNumber()));
    const TSharedPtr<FJsonObject> Shop = ObjectField(ObjectField(SnapshotObject,TEXT("home")),TEXT("shop"));
    for (const TSharedPtr<FJsonValue>& Value : Array(Shop,TEXT("decorations")))
    {
        if (!Value.IsValid() || Value->Type != EJson::Object) continue;
        const int32 Id = static_cast<int32>(Number(Value->AsObject(),TEXT("type")));
        if (!VisibleTypeIds.Contains(Id) && Definitions.Contains(Id))
        { VisibleTypes.Add(MakeShared<FJsonValueNumber>(Id)); VisibleTypeIds.Add(Id); }
    }
    for (const TSharedPtr<FJsonValue>& Value : VisibleTypes)
    {
        const int32 Id = static_cast<int32>(Value->AsNumber());
        if (const auto* Card = BuildingCards.Find(Id))
        {
            PublicBuildings.Add(MakeShared<FJsonValueObject>(*Card));
            continue;
        }
        const TSharedPtr<FJsonObject>* DefinitionPtr = Definitions.Find(Id);
        if (!DefinitionPtr) { continue; }
        const TSharedPtr<FJsonObject> Definition = *DefinitionPtr;
        const TArray<TSharedPtr<FJsonValue>> Levels = Array(Definition,TEXT("levels"));
        if (Levels.IsEmpty()) { continue; }
        const TSharedPtr<FJsonObject> Level = Levels[0]->AsObject();
        TSharedRef<FJsonObject> Public = MakeShared<FJsonObject>();
        Public->SetNumberField(TEXT("id"),Id);
        Public->SetStringField(TEXT("name"),StringField(Definition,TEXT("name")));
        Public->SetStringField(TEXT("type"),StringField(Definition,TEXT("type")));
        Public->SetNumberField(TEXT("group"),Number(Definition,TEXT("group")));
        Public->SetStringField(TEXT("description"),StringField(Definition,TEXT("description")));
        FString Texture = StringField(Level,TEXT("compositeTexture"));
        if (Texture.IsEmpty()) { Texture = StringField(Definition,TEXT("texture")); }
        Public->SetStringField(TEXT("texture"),Texture);
        FString Thumbnail = StringField(Definition,TEXT("thumbnailTexture"));
        if (Thumbnail.IsEmpty()) { Thumbnail = Texture; }
        Public->SetStringField(TEXT("thumbnailTexture"),Thumbnail);
        FString MenuTexture = StringField(Definition,TEXT("menuTexture"));
        if (MenuTexture.IsEmpty()) { MenuTexture = Thumbnail; }
        Public->SetStringField(TEXT("menuTexture"),MenuTexture);
        Public->SetNumberField(TEXT("size"),FMath::Max(1,FMath::CeilToInt(Number(Definition,TEXT("size"),20.0)/20.0)));
        Public->SetNumberField(TEXT("time"),FMath::Clamp(Number(Level,TEXT("time")) * ConstructionTimeMultiplier, 1.0, 31536000.0));
        Public->SetNumberField(TEXT("maxLevel"),Levels.Num());
        Public->SetNumberField(TEXT("hp"),Number(Level,TEXT("hp")));
        Public->SetObjectField(TEXT("cost"),MakeCost(Level));
        TArray<FString> Required;
        for (const TSharedPtr<FJsonValue>& RequirementValue : Array(Level,TEXT("requirements")))
        {
            const TArray<TSharedPtr<FJsonValue>>& Requirement = RequirementValue->AsArray();
            if (Requirement.Num() < 3) { continue; }
            const int32 RequiredId = static_cast<int32>(Requirement[0]->AsNumber());
            const TSharedPtr<FJsonObject>* RequiredDef = Definitions.Find(RequiredId);
            Required.Add(FString::Printf(TEXT("%d × %s L%d"),static_cast<int32>(Requirement[1]->AsNumber()),
                RequiredId==999?TEXT("UnderHall"):RequiredDef ? *StringField(*RequiredDef,TEXT("name")) : *FString::FromInt(RequiredId),static_cast<int32>(Requirement[2]->AsNumber())));
        }
        Public->SetStringField(TEXT("requirementsText"),FString::Join(Required,TEXT(", ")));
        BuildingCards.Add(Id,Public);
        PublicBuildings.Add(MakeShared<FJsonValueObject>(Public));
    }
    PublicCatalog->SetArrayField(TEXT("buildings"),PublicBuildings);
    TSet<FString> Trainable;
    for (const TSharedPtr<FJsonValue>& Value : Array(SnapshotObject,TEXT("trainableTypes"))) { Trainable.Add(Value->AsString()); }
    const TSharedPtr<FJsonObject>* MonsterOptionsPointer = nullptr;
    SnapshotObject->TryGetObjectField(TEXT("monsterOptions"), MonsterOptionsPointer);
    const TSharedPtr<FJsonObject> MonsterOptions = MonsterOptionsPointer ? *MonsterOptionsPointer : nullptr;
    TArray<TSharedPtr<FJsonValue>> PublicMonsters;
    for (const TSharedPtr<FJsonValue>& Value : Array(LocalCatalog,TEXT("monsters")))
    {
        const TSharedPtr<FJsonObject> Definition = Value->AsObject();
        const FString Id = StringField(Definition,TEXT("id"));
        // Locked monsters must remain visible in the Locker. The host defines
        // the supported roster and all action availability; local data adds art.
        const TSharedPtr<FJsonObject>* OptionPointer = nullptr;
        if (MonsterOptions) { MonsterOptions->TryGetObjectField(Id, OptionPointer); }
        const TSharedPtr<FJsonObject> Option = OptionPointer ? *OptionPointer : nullptr;
        if (!Option && !Trainable.Contains(Id)) { continue; }
        TSharedRef<FJsonObject> Public = MakeShared<FJsonObject>();
        Public->SetStringField(TEXT("id"),Id);
        Public->SetStringField(TEXT("name"),StringField(Definition,TEXT("name")));
        const TSharedPtr<FJsonObject>* Sprite = nullptr;
        FString Texture;
        if (Definition->TryGetObjectField(TEXT("sprite"),Sprite) && Sprite) { Texture = StringField(*Sprite,TEXT("idleTexture")); }
        if (Texture.IsEmpty()) { Texture = StringField(Definition,TEXT("texture")); }
        Public->SetStringField(TEXT("texture"),Texture);
        FString MenuTexture = StringField(Definition,TEXT("menuTexture"));
        if (MenuTexture.IsEmpty()) { MenuTexture = Texture; }
        Public->SetStringField(TEXT("menuTexture"),MenuTexture);
        Public->SetStringField(TEXT("portraitTexture"),StringField(Definition,TEXT("portraitTexture")));
        Public->SetStringField(TEXT("mediumTexture"),StringField(Definition,TEXT("mediumTexture")));
        Public->SetStringField(TEXT("description"),StringField(Definition,TEXT("descriptionPlain")));
        Public->SetNumberField(TEXT("sourcePage"),Number(Definition,TEXT("sourcePage"),1));
        Public->SetNumberField(TEXT("sourceOrder"),Number(Definition,TEXT("sourceOrder")));
        for (const TCHAR* Key : {TEXT("sourceBlocked"),TEXT("sourceFake")})
        {
            bool bValue = false;
            Definition->TryGetBoolField(Key, bValue);
            Public->SetBoolField(Key, bValue);
        }
        for (const TCHAR* Key : {TEXT("hp"),TEXT("damage"),TEXT("speed"),TEXT("range"),TEXT("housing"),TEXT("goo"),TEXT("time"),TEXT("requiredLevel")})
        {
            Public->SetNumberField(Key,Number(Definition,Key));
        }
        Public->SetNumberField(TEXT("time"), FMath::Clamp(Number(Definition,TEXT("time")) * TrainingTimeMultiplier, 1.0, 86400.0));
        const TSharedPtr<FJsonObject>* StatsPointer = nullptr;
        if (Option) { Option->TryGetObjectField(TEXT("currentStats"), StatsPointer); }
        if (StatsPointer && StatsPointer->IsValid())
        {
            // These are the owning host's researched level and effective hatch
            // duration. Do not fall back to level one or multiply the time twice.
            for (const TCHAR* Key : {TEXT("level"),TEXT("hp"),TEXT("damage"),TEXT("speed"),TEXT("range"),TEXT("housing"),TEXT("goo"),TEXT("time"),TEXT("targetGroup")})
                Public->SetNumberField(Key, Number(*StatsPointer, Key));
        }
        PublicMonsters.Add(MakeShared<FJsonValueObject>(Public));
    }
    PublicCatalog->SetArrayField(TEXT("monsters"),PublicMonsters);
    SnapshotObject->SetObjectField(TEXT("catalog"),PublicCatalog);
    const TSharedPtr<FJsonObject> Missions = ObjectField(ObjectField(SnapshotObject, TEXT("home")), TEXT("missions"));
    if (Missions)
    {
        bool bMissingMissionData = LocalMissionDefinitions.IsEmpty() || LocalMissionArt.IsEmpty() || !LocalMissionUI;
        if (LocalMissionUI) Missions->SetObjectField(TEXT("ui"), LocalMissionUI);
        if (LocalMissionPresentation) Missions->SetObjectField(TEXT("presentation"), LocalMissionPresentation);
        for (const TSharedPtr<FJsonValue>& Value : Array(Missions, TEXT("entries")))
        {
            if (!Value.IsValid() || Value->Type != EJson::Object) continue;
            const TSharedPtr<FJsonObject> Entry = Value->AsObject();
            const FString Id = StringField(Entry, TEXT("id"));
            const TSharedPtr<FJsonObject>* Definition = LocalMissionDefinitions.Find(Id);
            const TSharedPtr<FJsonObject>* Art = LocalMissionArt.Find(Id);
            if (!Definition || !Definition->IsValid() || !Art || !Art->IsValid())
            {
                bMissingMissionData = true;
                Entry->SetBoolField(TEXT("canClaim"), false);
                continue;
            }
            // Never replace host state, visibility, prices, reward fit, XP or its
            // consent token with locally supplied presentation metadata.
            for (const TCHAR* Key : {TEXT("name"), TEXT("description"), TEXT("hint")})
                Entry->SetStringField(Key, StringField(*Definition, Key));
            for (const TCHAR* Key : {TEXT("order"), TEXT("group"), TEXT("priority")})
                Entry->SetNumberField(Key, Number(*Definition, Key));
            if((*Definition)->HasField(TEXT("tribeIndex")))Entry->SetNumberField(TEXT("tribeIndex"),Number(*Definition,TEXT("tribeIndex")));
            const TSharedPtr<FJsonObject> Rewards = ObjectField(*Definition, TEXT("rewards"));
            if (Rewards) Entry->SetObjectField(TEXT("rewards"), Rewards);
            const TSharedPtr<FJsonObject> DisplayRules = ObjectField(*Definition, TEXT("rules"));
            if (DisplayRules) Entry->SetObjectField(TEXT("rules"), DisplayRules);
            for (const TCHAR* Key : {TEXT("iconTexture"), TEXT("imageTexture")})
                Entry->SetStringField(Key, StringField(*Art, Key));
        }
        if (bMissingMissionData)
        {
            Missions->SetBoolField(TEXT("available"), false);
            const FString Reason = TEXT("This game package is missing the mission text or artwork catalog. Use the complete matching game package.");
            Missions->SetStringField(TEXT("reason"), Reason);
            if (!bMissionCatalogWarningShown)
            {
                StatusMessage = Reason;
                bMissionCatalogWarningShown = true;
            }
        }
    }
    for (const TSharedPtr<FJsonValue>& Value : Array(Shop, TEXT("products")))
    {
        if (!Value.IsValid() || Value->Type != EJson::Object) continue;
        const TSharedPtr<FJsonObject> Product = Value->AsObject();
        const FString Kind = StringField(Product, TEXT("kind"));
        if (Kind != TEXT("resource") && Kind != TEXT("overdrive") && Kind != TEXT("production") && Kind != TEXT("repair")
            && Kind != TEXT("protection") && Kind != TEXT("combat") && Kind != TEXT("tools")) continue;
        const TSharedPtr<FJsonObject>* Definition = LocalStoreProducts.Find(StringField(Product, TEXT("code")));
        if (!Definition || !Definition->IsValid() || StringField(*Definition, TEXT("name")).IsEmpty()
            || StringField(*Definition, TEXT("texture")).IsEmpty())
        {
            const FString Reason = TEXT("This game package is missing original General Store product data. Use the complete matching game package.");
            Product->SetBoolField(TEXT("canBuy"), false);
            Product->SetStringField(TEXT("reason"), Reason);
            Product->SetStringField(TEXT("name"), StringField(Product, TEXT("code")));
            if (!bStoreCatalogWarningShown) { StatusMessage = Reason; bStoreCatalogWarningShown = true; }
            continue;
        }
        // Only presentation is local. Prices, purchase revisions, capacity,
        // quantities, XP, availability, multiplier and expiry remain host-owned.
        for (const TCHAR* Key : {TEXT("name"), TEXT("description"), TEXT("nameTemplate"), TEXT("descriptionTemplate"),
            TEXT("noRoomDescription"), TEXT("texture"), TEXT("category")})
            Product->SetStringField(Key, StringField(*Definition, Key));
        if(bOwnInfernoContext&&StringField(Product,TEXT("code"))==TEXT("BIP")&&!StringField(*Definition,TEXT("infernoDescription")).IsEmpty())
            Product->SetStringField(TEXT("description"),StringField(*Definition,TEXT("infernoDescription")));
        for (const TCHAR* Key : {TEXT("categoryIndex"), TEXT("order")})
            Product->SetNumberField(Key, Number(*Definition, Key));
    }
    const TSharedPtr<FJsonObject> Lab = ObjectField(ObjectField(SnapshotObject, TEXT("home")), TEXT("lab"));
    if (Lab)
    {
        bool bMissingLabData = LocalLabDefinitions.Num() != 10 || LocalLabArt.Num() != 10 || !LocalLabUI || !LocalLabPresentation;
        if (LocalLabUI) Lab->SetObjectField(TEXT("ui"), LocalLabUI);
        if (LocalLabPresentation) Lab->SetObjectField(TEXT("presentation"), LocalLabPresentation);
        for (const TSharedPtr<FJsonValue>& Value : Array(Lab, TEXT("powers")))
        {
            if (!Value.IsValid() || Value->Type != EJson::Object) continue;
            const TSharedPtr<FJsonObject> Power = Value->AsObject();
            const FString Type = StringField(Power, TEXT("type"));
            const TSharedPtr<FJsonObject>* Definition = LocalLabDefinitions.Find(Type);
            const TSharedPtr<FJsonObject>* Artwork = LocalLabArt.Find(Type);
            if (!Definition || !Definition->IsValid() || !Artwork || !Artwork->IsValid()
                || StringField(*Definition, TEXT("name")).IsEmpty() || StringField(*Artwork, TEXT("portrait")).IsEmpty())
            {
                bMissingLabData = true;
                Power->SetBoolField(TEXT("canStart"), false); Power->SetBoolField(TEXT("canInstant"), false);
                continue;
            }
            // The host owns research levels, requirements, costs, timers, job
            // identity and consent revision. Local files supply prose/art only.
            for (const TCHAR* Key : {TEXT("name"), TEXT("description"), TEXT("upgradeDescription"), TEXT("abilityLabel")})
                Power->SetStringField(Key, StringField(*Definition, Key));
            for (const TCHAR* Key : {TEXT("portrait"), TEXT("status"), TEXT("icon")})
                Power->SetStringField(Key, StringField(*Artwork, Key));
        }
        if (bMissingLabData)
        {
            const FString Reason = TEXT("This game package is missing original Monster Lab text or artwork. Use the complete matching game package.");
            Lab->SetBoolField(TEXT("canOpen"), false); Lab->SetStringField(TEXT("reason"), Reason);
            if (!bLabCatalogWarningShown) { StatusMessage = Reason; bLabCatalogWarningShown = true; }
        }
    }
    const auto Chaos=ObjectField(ObjectField(SnapshotObject,TEXT("home")),TEXT("chaos"));
    if(Chaos)
    {
        // No prices, stock, levels or job identities are loaded from local art.
        if(LocalChaosRules)Chaos->SetObjectField(TEXT("definitions"),ObjectField(LocalChaosRules,TEXT("weapons")));
        if(LocalChaosArt)Chaos->SetObjectField(TEXT("presentation"),LocalChaosArt);
        if(!LocalChaosRules||!LocalChaosArt)
        {
            Chaos->SetStringField(TEXT("assetError"),TEXT("Original Chaos weapon artwork or definitions are missing. Use the complete matching game package."));
            for(const TCHAR* Key:{TEXT("factory"),TEXT("lab")})if(const auto Building=ObjectField(Chaos,Key))Building->SetBoolField(TEXT("canOpen"),false);
        }
    }
    if(const auto Inferno=ObjectField(SnapshotObject,TEXT("inferno"));Inferno&&LocalInfernoArt)
    {const auto Presentation=MakeShared<FJsonObject>();Presentation->SetObjectField(TEXT("resources"),ObjectField(LocalInfernoArt,TEXT("resources")));Inferno->SetObjectField(TEXT("presentation"),Presentation);}
    const auto Catapult=ObjectField(ObjectField(SnapshotObject,TEXT("battle")),TEXT("catapult"));
    if(Catapult)
    {
        bool bMissing=LocalCatapultDefinitions.Num()!=BYMCatapultRules::AmmoCount||!LocalCatapultUI||!LocalCatapultPresentation;
        if(LocalCatapultUI)Catapult->SetObjectField(TEXT("ui"),LocalCatapultUI);
        if(LocalCatapultPresentation)Catapult->SetObjectField(TEXT("presentation"),LocalCatapultPresentation);
        for(const auto& Value:Array(Catapult,TEXT("offers")))
        {
            if(!Value||Value->Type!=EJson::Object)continue;
            const auto Offer=Value->AsObject();const auto* Definition=LocalCatapultDefinitions.Find(StringField(Offer,TEXT("id")));
            if(!Definition||!Definition->IsValid()||StringField(*Definition,TEXT("image")).IsEmpty())
            {bMissing=true;Offer->SetBoolField(TEXT("available"),false);Offer->SetStringField(TEXT("reason"),TEXT("Original Catapult ammunition data is missing from this package."));continue;}
            // Only original labels/art are local. Money, unlocks, family use,
            // radius, attack state and the one-second arm remain host authority.
            for(const TCHAR* Key:{TEXT("name"),TEXT("description"),TEXT("image")})Offer->SetStringField(Key,StringField(*Definition,Key));
        }
        if(bMissing&&!bCatapultCatalogWarningShown)
        {StatusMessage=TEXT("This game package is missing original Catapult text or artwork. Use the complete matching game package.");bCatapultCatalogWarningShown=true;}
    }
    if (const auto Events = ObjectField(SnapshotObject, TEXT("events")))
    {
        // Original logos and reward portraits are package content, not recurring
        // network payload. Event timing, eligibility and progress remain host data.
        if (LocalCarnageArt) Events->SetObjectField(TEXT("presentation"), LocalCarnageArt);
        else Events->SetStringField(TEXT("assetError"), TEXT("Original event artwork is missing. Use the complete matching game package."));
    }
    const auto Champions = ObjectField(SnapshotObject, TEXT("champions"));
    if (Champions)
    {
        // Artwork and immutable source definitions are loaded from this package;
        // HP, ownership, action availability and all quotes stay host-owned.
        if (LocalChampionRules) Champions->SetArrayField(TEXT("definitions"), Array(LocalChampionRules, TEXT("champions")));
        if (LocalChampionArt) Champions->SetObjectField(TEXT("presentation"), LocalChampionArt);
        if (!LocalChampionRules || !LocalChampionArt)
            Champions->SetStringField(TEXT("assetError"), TEXT("Original champion definitions or artwork are missing. Use the complete matching game package."));
    }
    const TSharedPtr<FJsonObject> Planner = ObjectField(ObjectField(SnapshotObject, TEXT("home")), TEXT("planner"));
    if (Planner)
    {
        if (LocalPlannerUI) Planner->SetObjectField(TEXT("ui"), LocalPlannerUI);
        if (LocalPlannerPresentation) Planner->SetObjectField(TEXT("presentation"), LocalPlannerPresentation);
        if (!LocalPlannerUI || !LocalPlannerPresentation || LocalPlannerIcons.IsEmpty())
        {
            Planner->SetBoolField(TEXT("available"), false);
            const FString Reason = TEXT("This game package is missing the Yard Planner artwork or labels. Use the complete matching game package.");
            Planner->SetStringField(TEXT("reason"), Reason);
            if (!bPlannerCatalogWarningShown) { StatusMessage = Reason; bPlannerCatalogWarningShown = true; }
        }
    }
    for (const TCHAR* YardKey : {TEXT("yard"),TEXT("home")})
    {
        const TSharedPtr<FJsonObject>* Yard = nullptr;
        if (!SnapshotObject->TryGetObjectField(YardKey,Yard) || !Yard) { continue; }
        for (const TSharedPtr<FJsonValue>& BuildingValue : Array(*Yard,TEXT("buildings")))
        {
            const TSharedPtr<FJsonObject> Building = BuildingValue->AsObject();
            if (!Building) { continue; }
            const bool bInfernoYard=FString(YardKey)==TEXT("yard")?bInfernoView:bOwnInfernoContext;
            const TSharedPtr<FJsonObject>* Definition = (bInfernoYard?LocalInfernoDefinitions:LocalSurfaceDefinitions).Find(static_cast<int32>(Number(Building,TEXT("type"))));
            if (!Definition) { continue; }
            const TArray<TSharedPtr<FJsonValue>> Levels = Array(*Definition,TEXT("levels"));
            const int32 CurrentLevel = FMath::Max(1,static_cast<int32>(Number(Building,TEXT("level"),1)));
            Building->SetStringField(TEXT("name"),StringField(*Definition,TEXT("name")));
            Building->SetStringField(TEXT("description"),StringField(*Definition,TEXT("description")));
            Building->SetNumberField(TEXT("maxLevel"),Levels.Num());
            const TSharedPtr<FJsonObject> Level = Levels.IsValidIndex(CurrentLevel-1) ? Levels[CurrentLevel-1]->AsObject() : nullptr;
            const int32 Type = static_cast<int32>(Number(Building, TEXT("type")));
            const int32 PlannerFrame = Type == 17 ? 200 + CurrentLevel : Type;
            Building->SetStringField(TEXT("plannerClass"), StringField(*Definition, TEXT("type")));
            Building->SetNumberField(TEXT("plannerFrame"), PlannerFrame);
            Building->SetStringField(TEXT("plannerIconTexture"), LocalPlannerIcons.FindRef(PlannerFrame));
            Building->SetNumberField(TEXT("plannerRange"), StringField(*Definition, TEXT("type")) == TEXT("tower") ? Number(Level, TEXT("range")) : 0);
            FString Texture = StringField(Level,TEXT("compositeTexture"));
            if (Texture.IsEmpty()) { Texture = StringField(*Definition,TEXT("texture")); }
            Building->SetStringField(TEXT("texture"),Texture);
            if (Levels.IsValidIndex(CurrentLevel))
            {
                const TSharedPtr<FJsonObject> NextLevel = Levels[CurrentLevel]->AsObject();
                Building->SetObjectField(TEXT("upgradeCost"),MakeCost(NextLevel));
                Building->SetNumberField(TEXT("upgradeTime"),FMath::Clamp(Number(NextLevel,TEXT("time")) * ConstructionTimeMultiplier, 1.0, 31536000.0));
            }
        }
    }
}
