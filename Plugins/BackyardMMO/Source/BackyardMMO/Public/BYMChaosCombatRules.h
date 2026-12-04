#pragma once
#include "CoreMinimal.h"
#include <cmath>

// Original siege weapons / BTOWER. No client or visual frame decides damage.
namespace BYMChaosCombatRules
{
    constexpr double SourceHz = 72., Step = 1. / SourceHz;
    constexpr double LandingSeconds = .6, JarFrames = 23., VisualHz = 40.;
    inline bool Jarable(int32 Type)
    { return Type==20||Type==21||Type==23||Type==25||Type==115||Type==118||Type==129||Type==130||Type==132||Type==136; }
    inline bool CanShootHose(int32 Type) { return Type==21||Type==25||Type==115||Type==132; }
    inline double JarFactor(int32 Type)
    { return Type==20?6.:(Type==23?25.:(Type==118||Type==129?3.:(Type==136?.25:1.))); }
    inline int32 CrackFrame(double HP,double Maximum)
    { return Maximum<=0?2:(HP/Maximum<.3?2:(HP/Maximum<.6?1:0)); }
    inline double LinearDamage(double Damage,double Distance,double Radius)
    {
        const double D=std::trunc(Distance);
        if(!std::isfinite(D)||Radius<=0||D>Radius)return 0.;
        return FMath::Max(std::trunc(Damage*(Radius-D)/Radius),std::trunc(Damage/5.));
    }
    inline double ShotDamage(double Base,double HP,double Maximum,double Multiplier,int32 Type)
    { return Maximum>0?std::trunc(Base*(.5+.5*FMath::Clamp(HP/Maximum,0.,1.))*Multiplier*JarFactor(Type)):0.; }
    inline FVector2D Screen(const FVector2D& Grid)
    { return FVector2D((Grid.X-Grid.Y)*20.,(Grid.X+Grid.Y)*10.); }
    inline FVector2D Grid(const FVector2D& ScreenPoint)
    { return FVector2D((ScreenPoint.Y+ScreenPoint.X*.5)/20.,(ScreenPoint.Y-ScreenPoint.X*.5)/20.); }
}
