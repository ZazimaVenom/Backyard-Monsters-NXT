#pragma once
#include "CoreMinimal.h"
#include <cmath>

namespace BYMStoreBoostTiming
{
    inline double NewJobSeconds(double SourceSeconds, double HostMultiplier, bool bSharperTools)
    {
        // BFOUNDATION assigns the boosted source countdown to an int. Apply
        // that truncation before NXT's configurable host time multiplier.
        const double SourceWork=bSharperTools?std::floor(SourceSeconds*.8):SourceSeconds;
        return FMath::Clamp(SourceWork*HostMultiplier,1.,31536000.);
    }
}
