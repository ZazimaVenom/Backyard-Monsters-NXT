#pragma once

#include "CoreMinimal.h"
#include "BYMMapRoomRules.h"
#include "Dom/JsonObject.h"

/** Client view bounds only. The host validates coordinates against its current world. */
namespace BYMWorldMapViewRules
{
    inline int32 Dimension(const TSharedPtr<FJsonObject>& Data, const TCHAR* Key)
    {
        double Value = 0.;
        if (!Data || !Data->TryGetNumberField(Key, Value) || !FMath::IsFinite(Value)
            || Value < 1. || Value > BYMMapRoomRules::MaximumDimension)
            return BYMMapRoomRules::Width;
        const int32 Size = static_cast<int32>(Value);
        return static_cast<double>(Size) == Value ? Size : BYMMapRoomRules::Width;
    }

    inline int32 TransportCoordinate(int32 Value)
    {
        // Keep the home-location sentinel and permit a newly expanded host
        // region before this client has received its next map snapshot.
        return FMath::Clamp(Value, -1, BYMMapRoomRules::MaximumDimension - 1);
    }

    inline bool ParseCoordinate(const FString& Digits, int32 Size, int32& Out)
    {
        if (Size < 1 || Size > BYMMapRoomRules::MaximumDimension || Digits.IsEmpty() || Digits.Len() > 10)
            return false;
        int64 Value = 0;
        for (const TCHAR Digit : Digits)
        {
            if (Digit < TEXT('0') || Digit > TEXT('9')) return false;
            Value = Value * 10 + static_cast<int64>(Digit - TEXT('0'));
            if (Value >= Size) return false;
        }
        Out = static_cast<int32>(Value);
        return true;
    }
}
