#pragma once
#include "CoreMinimal.h"
#include <cmath>

/** Source display interpolation only; never changes server movement or damage. */
namespace BYMInfernoMonsterPresentation
{
    inline double BounceOut(double T)
    {
        T=FMath::Clamp(T,0.,1.);
        if(T<1./2.75)return 7.5625*T*T;
        if(T<2./2.75){T-=1.5/2.75;return 7.5625*T*T+.75;}
        if(T<2.5/2.75){T-=2.25/2.75;return 7.5625*T*T+.9375;}
        T-=2.625/2.75;return 7.5625*T*T+.984375;
    }
    inline double WallJumpHeight(double Age,double Duration=.8,double Height=60.)
    {
        if(!FMath::IsFinite(Age)||!FMath::IsFinite(Duration)||!FMath::IsFinite(Height)||Age<0.||Duration<=0.||Age>=Duration)return 0.;
        const double Half=Duration*.5;
        return FMath::Clamp(Height,0.,80.)*(Age<Half?std::sin(Age/Half*PI*.5):1.-BounceOut((Age-Half)/Half));
    }
    inline double EmergeHeight(double Age)
    {
        if(!FMath::IsFinite(Age)||Age<0.||Age>=.9)return 0.;
        return Age<.3?15.*(1.-std::cos(Age/.3*PI*.5)):15.*(1.-BounceOut((Age-.3)/.6));
    }
    inline double FlightLift(double SnapshotLift,double SourceFrame,double Advance,bool bHighFlight)
    {
        if(!FMath::IsFinite(SnapshotLift)||!FMath::IsFinite(SourceFrame)||!FMath::IsFinite(Advance))return 0.;
        const double Lift=bHighFlight?SnapshotLift+10.*(std::sin(SourceFrame/50.)-std::sin((SourceFrame+FMath::Clamp(Advance,0.,.5)*72.)/50.)):SnapshotLift;
        return FMath::Clamp(Lift,0.,120.);
    }
    inline double DeathFall(double Age)
    {return FMath::IsFinite(Age)?1.-std::sin(FMath::Clamp(Age/.4,0.,1.)*PI*.5):0.;}
}
