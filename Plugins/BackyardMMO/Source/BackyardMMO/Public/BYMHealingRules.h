#pragma once

#include "CoreMinimal.h"

/** Active CREATURELOCKER / CreepBase rules, not the disabled rebalance classes. */
namespace BYMHealingRules
{
    inline bool IsHealer(const FString& Type)
    {
        return Type == TEXT("C15") || Type == TEXT("C16");
    }

    inline int32 DelayTicks(const FString& Type)
    {
        // tickBHeal tests before decrementing: delay 10 means 11 source ticks
        // between eligible Vorg pulses; Zafreeti retains delay 20.
        return Type == TEXT("C16") ? 10 : 20;
    }
}
