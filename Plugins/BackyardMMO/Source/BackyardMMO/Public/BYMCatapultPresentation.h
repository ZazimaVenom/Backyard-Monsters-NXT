#pragma once

#include "CoreMinimal.h"
#include <cmath>

/** Original ResourceBombParticle bitmap crops and TweenLite Sine.easeIn.
 * Pure presentation: timing/landing positions are supplied by BYMCatapultRules;
 * this helper cannot apply damage, spend currency or mutate the trained army.
 */
namespace BYMCatapultPresentation
{
    constexpr int32 MaximumBatches = 3;
    constexpr int32 MaximumParticles = 450; // 200 twigs + 200 pebbles + 50 putty.
    constexpr int32 TargetSegments = 48;
    struct FSheet
    {
        const TCHAR* Texture;
        int32 FrameWidth, FrameHeight, Width, Height, Columns, Rows;
    };
    inline const FSheet& Sheet(int32 Index)
    {
        static const FSheet Sheets[] = {
            {TEXT("effects/twigs.png"),24,30,240,60,10,2},
            {TEXT("effects/pebble.png"),27,17,486,17,18,1},
            {TEXT("effects/pebblehit.png"),80,85,1600,340,20,4},
            {TEXT("effects/putty.png"),81,52,1215,208,15,4}
        };
        return Sheets[FMath::Clamp(Index,0,3)];
    }
    struct FSample
    {
        int32 SheetIndex = 0, Column = 0, Row = 0;
        FVector2D CenterOffset = FVector2D::ZeroVector;
        bool bVisible = false, bAirborne = false, bSettled = false;
    };
    inline double EaseIn(double Progress)
    { return 1.-std::cos(FMath::Clamp(Progress,0.,1.)*1.57079632679489661923); }
    inline FVector2D TargetSize(double SourceRadius)
    {
        if(!std::isfinite(SourceRadius)||SourceRadius<=0.||SourceRadius>500.)return FVector2D::ZeroVector;
        // DROPZONE.Update: ring1.width=size*1.2; height=width*.5.
        return FVector2D(SourceRadius*1.2,SourceRadius*.6);
    }
    inline FSample Sample(int32 Resource,int32 Variant,int32 ImpactVariant,double Age,
        double Delay,double Duration,double StageHeight)
    {
        FSample Result;
        if(Resource<1||Resource>3||!std::isfinite(Age)||!std::isfinite(Delay)||!std::isfinite(Duration)
            ||!std::isfinite(StageHeight)||Delay<0.||Duration<=0.||StageHeight<=0.||Age<Delay)return Result;
        Result.bVisible=true;
        Result.bAirborne=Age<Delay+Duration;
        Result.SheetIndex=Resource==1?0:(Resource==2?(Result.bAirborne?1:2):3);
        const auto& SpriteSheet=Sheet(Result.SheetIndex);
        const double HalfWidth=SpriteSheet.FrameWidth*.5,HalfHeight=SpriteSheet.FrameHeight*.5;
        if(Result.bAirborne)
        {
            Result.Column=Resource==1?FMath::Clamp(Variant,0,4):(Resource==2?FMath::Clamp(Variant,0,17):0);
            // Source tweens bitmap TOP LEFT to the landing point, then Hit()
            // recentres the ground bitmap. Preserve even the pebble's odd pivot.
            const FVector2D Pivot=Resource==1?FVector2D(-12,-15):(Resource==2?FVector2D(-40,-42):FVector2D(-40,-26));
            const FVector2D Start(100.+Pivot.X+HalfWidth,-StageHeight+Pivot.Y+HalfHeight);
            const FVector2D End(HalfWidth,HalfHeight);
            Result.CenterOffset=Start+(End-Start)*EaseIn((Age-Delay)/Duration);
        }
        else if(Resource==1)
        {
            // Hit selects the second row, then immediately RemoveParticle()
            // disposes the Twig bitmap. Raster clear copies only non-Twig
            // effects to the ground: no lasting Twig debris is rendered.
            Result.Column=FMath::Clamp(Variant,0,4);Result.Row=1;Result.bSettled=true;Result.bVisible=false;
        }
        else
        {
            const int32 FrameCount=Resource==2?20:14;
            // Hit displays frame zero; the first ENTER_FRAME also copies zero.
            // Keep the final original bitmap as bounded local ground debris.
            const double ImpactTicks=(Age-Delay-Duration)*40.;
            Result.Column=ImpactTicks>=FrameCount+1?FrameCount-1:
                FMath::Clamp(static_cast<int32>(std::floor(ImpactTicks))-1,0,FrameCount-1);
            Result.Row=FMath::Clamp(ImpactVariant,0,3);
            Result.CenterOffset=Resource==2?FVector2D(0,-7.5):FVector2D(.5,0);
            Result.bSettled=ImpactTicks>=FrameCount+1;
            // Actual putty frames are 81x52. Original copyPixels uses an invalid
            // 81px row stride; the atlas uses 52px to keep every crop in bounds.
        }
        return Result;
    }
}
