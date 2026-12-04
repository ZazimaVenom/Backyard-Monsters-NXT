#pragma once
#include "CoreMinimal.h"
#include <cmath>
namespace BYMChampionRules
{
    constexpr double FeedSeconds = 82800.;
    constexpr double StarveSeconds = 86400.;
    constexpr int32 Cage = 114, Chamber = 119, RenameLimit = 12;
    inline bool Ordinary(const FString& Type) { return Type == TEXT("G1") || Type == TEXT("G2") || Type == TEXT("G3"); }
    inline int32 HealPrice(double HP, double MaxHP, double HealSeconds)
    {
        const double Seconds = std::floor(FMath::Clamp((MaxHP - HP) / FMath::Max(1., MaxHP), 0., 1.) * HealSeconds);
        return FMath::Max(0, static_cast<int32>(FMath::Min(std::ceil(Seconds * 20. / 3600.), std::floor(std::sqrt(Seconds * .8)))));
    }
    inline void Bump(int32& Revision) { Revision = Revision >= 1000000000 ? 0 : Revision + 1; }
}
