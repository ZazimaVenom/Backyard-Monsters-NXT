#pragma once

#include "CoreMinimal.h"
#include "Dom/JsonObject.h"
#include "Templates/Function.h"

/** Bounded, transient host monitoring event. Never saved or included in client state. */
struct BACKYARDMMO_API FBYMServerActivity
{
    double Time = 0;
    FString Category, Actor, Message;
};

/** Server-owned game model. Never construct or expose this model on a remote client. */
class BACKYARDMMO_API FBYMSimulation final
{
public:
    FBYMSimulation();
    ~FBYMSimulation();
    FBYMSimulation(const FBYMSimulation&) = delete;
    FBYMSimulation& operator=(const FBYMSimulation&) = delete;

    /** Reads world schemas 1-5. Missing optional worker/economy extensions are migrated without deleting paid jobs. */
    bool Initialize(const TSharedPtr<FJsonObject>& Saved, FString& Error);
#if WITH_DEV_AUTOMATION_TESTS
    /** Instance-scoped restart clock for native tests. Only before Initialize;
     * no RPC, config, Blueprint or Shipping entry point. */
    bool SetHostClockForAutomation(double UnixNow);
    /** Instance-scoped synthetic source fixture, parsed by the normal loader. Only before Initialize; never an RPC or Shipping API. */
    bool SetMapRulesForAutomation(const FString& Json);
    /** Transient cache invariants only; not exposed to clients or Shipping builds. */
    int32 GetCachedInfernoWildCountForAutomation() const;
    bool HasCachedInfernoWildForAutomation(const FString& Id) const;
#endif
    /** Writes schema 5 with host-owned worker/economy state; native account SaveGame storage is unchanged. */
    TSharedPtr<FJsonObject> Serialize() const;
    bool AddPlayer(const FString& Id, const FString& DisplayName, FString& Error);
    void RemovePlayer(const FString& Id);
    void SetPlayerOnline(const FString& Id, bool bOnline);
    bool HasYard(const FString& Id) const;
    bool HasActiveBattles() const;
    /** Local authority monitoring only. Draining consumes the private bounded queue. */
    void DrainServerActivity(TArray<FBYMServerActivity>& Out);
    int32 GetActiveRivalCount() const;
    int32 GetActiveBattleCount() const;
    /** Standalone ticks include rival work. The live host pumps it separately on each frame. */
    void Tick(double NowSeconds, float DeltaSeconds, bool bDeferRivals = false);
    /** Run at most BotActionsPerTick due decisions on the authority game thread. */
    void PumpRivals();
    FString Execute(const FString& Id, const FString& Operation, const FString& Payload);
    /** Detached, client-safe view for the authenticated authority path. Build
     * on the game thread. No retained model records are exposed to local UI. */
    TSharedPtr<FJsonObject> SnapshotObject(const FString& Id, const FString& ViewedYardId) const;
    FString Snapshot(const FString& Id, const FString& ViewedYardId) const;
    FString Ladder(int32 Page, bool bBeginnerOnly = false) const;
    /** Local host-admin transaction only; deliberately absent from Execute/RPCs.
     * Commit must synchronously save the mutated world without ticking gameplay.
     * Failure restores only this grant's target fields; no world clone/reload. */
    bool GrantAdmin(const FString& Id, const FString& Kind, const FString& Item, int64 Amount,
        TFunctionRef<bool(FString&)> Commit, FString& Result, FString& Error);

private:
    struct FImpl;
    TUniquePtr<FImpl> Impl;
};
