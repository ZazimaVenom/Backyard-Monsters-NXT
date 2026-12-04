#pragma once
#include "CoreMinimal.h"
#include <cmath>

/** Pure presentation selectors for original Lab art. No combat authority. */
namespace BYMLabPresentation
{
    // FIREBALL.Render chooses the rocket's original32-direction cell using
    // the screen-space angle. Normalize negative angles before truncating.
    inline int32 RocketFrame(const FVector2D& From, const FVector2D& To)
    {
        const FVector2D Delta = To - From;
        const FVector2D Screen(Delta.X - Delta.Y, (Delta.X + Delta.Y) * .5);
        if (!FMath::IsFinite(Screen.X) || !FMath::IsFinite(Screen.Y) || Screen.IsNearlyZero()) return 0;
        const double Degrees = FMath::Fmod(std::atan2(Screen.Y, Screen.X) * (180. / PI) + 360., 360.);
        return FMath::Clamp(FMath::FloorToInt(Degrees / 11.25), 0, 31);
    }

    // CreepBase's powered Eye-Ra uses Sine.easeOut, then airbursts at the
    // summit. It does not complete a descending jump before exploding.
    inline float AirburstHeight(double Elapsed, double Duration, float Maximum)
    {
        if (!FMath::IsFinite(Elapsed) || !FMath::IsFinite(Duration) || !FMath::IsFinite(Maximum)
            || Duration <= 0. || Maximum <= 0.f) return 0.f;
        const double Alpha = FMath::Clamp(Elapsed / Duration, 0., 1.);
        return FMath::Clamp(Maximum, 0.f, 80.f) * FMath::Sin(Alpha * PI * .5);
    }

    /** Short visual extrapolation only: never advances combat or a projectile
     * collision. Stop at the target plane and after at most a quarter second. */
    inline FVector2D ProjectileDisplayTarget(const FVector2D& Position, const FVector2D& Target,
        const FVector2D& Velocity, double Seconds)
    {
        if (!FMath::IsFinite(Position.X) || !FMath::IsFinite(Position.Y)) return FVector2D::ZeroVector;
        if (!FMath::IsFinite(Target.X) || !FMath::IsFinite(Target.Y)
            || !FMath::IsFinite(Velocity.X) || !FMath::IsFinite(Velocity.Y) || !FMath::IsFinite(Seconds)) return Position;
        const FVector2D Step = Velocity * FMath::Clamp(Seconds, 0., .25);
        const FVector2D Remaining = Target - Position;
        if (Remaining.IsNearlyZero()) return Target;
        if (Step.X * Remaining.X + Step.Y * Remaining.Y >= Remaining.SizeSquared()) return Target;
        return Position + Step;
    }

    inline FString MonsterPose(const FString& OrdinaryPose, bool bCloaked, bool bTravelling)
    {
        if (bCloaked) return TEXT("invisible");
        if (bTravelling) return TEXT("walk");
        return OrdinaryPose == TEXT("walk") ? TEXT("idle") : OrdinaryPose;
    }
}
