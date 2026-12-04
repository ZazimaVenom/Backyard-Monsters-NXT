#pragma once
#include "CoreMinimal.h"
#include <cmath>

/** Source-only visual sampling. Never spends stock, changes HP or awards loot. */
namespace BYMChaosPresentation
{
    constexpr int32 MaximumJarSprites=256,MaximumPipeSegments=64,MaximumProjectileSprites=96;
    inline double ExpoIn(double T)
    {T=FMath::Clamp(T,0.,1.);return T<=0.?0.:(T>=1.?1.:std::pow(2.,10.*(T-1.)));}
    inline double ExpoOut(double T)
    {T=FMath::Clamp(T,0.,1.);return T>=1.?1.:(T<=0.?0.:1.-std::pow(2.,-10.*T));}
    inline double DropOffset(double Age)
    {return std::isfinite(Age)?-300.*(1.-ExpoIn(FMath::Max(0.,Age)/.6)):-300.;}
    inline int32 WaveFrame(double AgeAfterLanding)
    {
        if(!std::isfinite(AgeAfterLanding)||AgeAfterLanding<=0.)return 0;
        // SpriteSheetAnimation resets at >45 and renders modulo45.
        const int32 Tick=static_cast<int32>(std::fmod(std::floor(AgeAfterLanding*40.+1.e-7),46.));
        return Tick%45;
    }
    inline int32 OneShotFrame(double Age,int32 Frames,double Hz,int32 Start=0)
    {
        if(!std::isfinite(Age)||!std::isfinite(Hz)||Age<0.||Frames<1||Hz<=0.||Start<0||Start>=Frames)return -1;
        const double Frame=Start+std::floor(Age*Hz+1.e-7);
        return Frame>=Frames?-1:static_cast<int32>(Frame);
    }
    inline int32 HoseFrame(double Age)
    {
        if(!std::isfinite(Age)||Age<0.)return 0;
        return (static_cast<int32>(std::fmod(std::floor(Age*40.+1.e-7),15.))+1)%15;
    }
    inline double HoseY(double Age,double EndY)
    {return -400.+(400.+EndY)*ExpoOut(FMath::Max(0.,Age)/2.);}
    inline double HoseReturnY(double FinishedAge,double StartY)
    {return StartY+(-400.-StartY)*ExpoOut(FMath::Max(0.,FinishedAge)/2.);}
}
