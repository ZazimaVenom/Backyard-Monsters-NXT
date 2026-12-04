#pragma once

#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS
class SWidget;
class ABYMPlayerController;

// Native editor layout tests use the production widget builders. The lifetime
// owner keeps their brush storage and captured callbacks alive. Most fixtures
// accept a snapshot without a world or connection; Catapult also exercises an
// actual test-world controller and its ordinary command/snapshot entry points.
namespace BYMUIAutomation
{
    struct FFixture
    {
        TSharedPtr<SWidget> OwnerLifetime;
        TSharedPtr<SWidget> Root;
        TMap<FName, TSharedPtr<SWidget>> Probes;
        // Optional native input hooks. Catapult routes these through the real controller
        // with a test transport; other fixtures capture native command payloads.
        TSharedPtr<FString> ObservedAction;
        TFunction<FString()> ReadState;
        TFunction<void(const FString&)> UpdateSnapshot;
        TFunction<void()> InvokePrimaryAction;
        TFunction<void()> InvokeCancelAction;
        TFunction<void(const FVector2D&)> InvokeTargetAction;
        TFunction<void(int32)> InvokePageAction;
        TFunction<void(const FString&)> InvokeScoutAction;
        TFunction<void(const FString&)> InvokeTextAction;
    };

    BACKYARDMMO_API FFixture BuildLayoutFixture(FName Variant);
    // Takes the real controller-enriched snapshot; no synthetic catalog entries.
    BACKYARDMMO_API FFixture BuildMissionFixture(const FString& EnrichedSnapshot, FName Variant = TEXT("HUD"),
        const FString& MissionId = FString(), const FVector2D& InitialViewport = FVector2D(1280,720));
    BACKYARDMMO_API FFixture BuildPlannerFixture(const FString& EnrichedSnapshot, FName Variant = TEXT("Dialog"));
    // Uses the actual controller and normal host command/snapshot entry points.
    BACKYARDMMO_API FFixture BuildCatapultFixture(ABYMPlayerController* Controller,FName Variant=TEXT("Dialog"),const FString& Item=TEXT("tw0"));
    BACKYARDMMO_API FFixture BuildProtectionFixture(ABYMPlayerController* Controller);
    BACKYARDMMO_API FFixture BuildChaosFixture(const FString& EnrichedSnapshot,FName Variant=TEXT("Factory"),const FString& Type=TEXT("decoy"));
    BACKYARDMMO_API FFixture BuildCarnageFixture(const FString& EnrichedSnapshot,FName Variant=TEXT("Dialog"),int32 Stage=1);
    BACKYARDMMO_API FFixture BuildInfernoFixture(const FString& EnrichedSnapshot,FName Variant=TEXT("Dialog"),int32 Stage=1);
    BACKYARDMMO_API FFixture BuildInfernoMapFixture(const FString& EnrichedSnapshot,const FString& MapResponse,FName Variant=TEXT("Map"),const FString& Target=FString());
    BACKYARDMMO_API FFixture BuildChampionFixture(const FString& EnrichedSnapshot, FName Variant = TEXT("Stats"),
        const FString& Id = FString());
    BACKYARDMMO_API FFixture BuildMonsterLabFixture(const FString& EnrichedSnapshot, FName Variant = TEXT("Dialog"),
        const FString& Type = TEXT("C3"));
    BACKYARDMMO_API FFixture BuildStoreExpansionFixture(const FString& EnrichedSnapshot, FName Variant = TEXT("Resources"),
        const FString& ProductCode = TEXT("BR11"));
    BACKYARDMMO_API FFixture BuildConstructionFixture(const FString& EnrichedSnapshot, int32 Group = 2, int32 Page = 0);
    BACKYARDMMO_API FFixture BuildRailgunFixture(ABYMPlayerController* Controller, bool bPlaced = false);
    BACKYARDMMO_API FFixture BuildBuildingRecycleFixture(const FString& EnrichedSnapshot,const FString& BuildingId,bool Confirm=true);
    BACKYARDMMO_API FFixture BuildTrapFixture(ABYMPlayerController* Controller, int32 Type = 24, bool bPlaced = false, bool bRecycle = false);
    BACKYARDMMO_API FFixture BuildRivalsFixture(ABYMPlayerController* Controller, const FString& LadderJson, bool bBeginnerOnly = false);
    // Only the local eligibility/transport services are substituted; native builders and input helpers are real.
    BACKYARDMMO_API FFixture BuildAdminFixture(const FString& HostSnapshot, bool bEligible = true);
    BACKYARDMMO_API FFixture BuildMenuFixture(bool bHost = false, bool bCommandPending = false, bool bSaveFailed = false);
}
#endif
