#pragma once

#include "CoreMinimal.h"

/** Local-host administration policy. No RPCs, console forwarding, or replicated state. */
namespace BYMHostAdmin
{
    constexpr int32 MaximumCommandCharacters = 512;
    constexpr int32 MaximumReasonCharacters = 200;
    constexpr int32 MaximumEvents = 1000;
    constexpr int32 SnapshotEvents = 200;
    constexpr int32 AccountsPerPage = 25;
    constexpr int32 MaximumGrantAmount = 1000000000;

    struct FCommand
    {
        FString Verb;
        TArray<FString> Arguments;
    };

    struct FEvent
    {
        int64 Sequence = 0;
        double Time = 0;
        FString Category;
        FString Actor;
        FString Message;
    };

    BACKYARDMMO_API bool Parse(const FString& Text, FCommand& Out, FString& Error);
    BACKYARDMMO_API bool PositiveInteger(const FString& Text, int32 Maximum, int32& Out);
    BACKYARDMMO_API FString JoinArguments(const FCommand& Command, int32 Start);
    BACKYARDMMO_API FString CleanText(const FString& Text, int32 Maximum);
    BACKYARDMMO_API bool IsBanned(bool bBanned, double UntilUnix, double NowUnix);
    BACKYARDMMO_API bool ValidBanRecord(bool bBanned, double UntilUnix, double AtUnix,
        const FString& Reason, const FString& By);
    BACKYARDMMO_API FString Help();
}
