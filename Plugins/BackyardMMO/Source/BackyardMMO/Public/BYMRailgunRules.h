#pragma once
#include "CoreMinimal.h"
#include <cmath>

// BUILDING118 / BTOWER geometry. Grid positions are native Cartesian cells;
// ISO positions are original projected source pixels, not world coordinates.
namespace BYMRailgunRules
{
constexpr int32 BuildingType = 118;
constexpr int32 RateTicks = 160;
constexpr int32 ReacquireTicks = 30;
constexpr double SourceHz = 72.;
constexpr double SourceStep = 1. / SourceHz;
constexpr double PixelsPerCell = 20.;
constexpr double BeamLength = 1600.;
constexpr double HitRadius = 20.;
inline FVector2D GridToISO(const FVector2D& P)
{ return FVector2D((P.X - P.Y) * PixelsPerCell, (P.X + P.Y) * PixelsPerCell * .5); }
inline FVector2D ISOToGrid(const FVector2D& P)
{ return FVector2D(P.Y + P.X * .5, P.Y - P.X * .5) / PixelsPerCell; }
inline FVector2D CartesianInt(const FVector2D& P)
{ return FVector2D(std::trunc(P.Y + P.X * .5), std::trunc(P.Y - P.X * .5)); }
inline FVector2D CartesianCeil(const FVector2D& P)
{ return FVector2D(std::ceil(P.Y + P.X * .5), std::ceil(P.Y - P.X * .5)); }
inline double DistanceSquared(const FVector2D& A, const FVector2D& B, bool bCeil = false)
{
    const FVector2D Delta = bCeil ? CartesianCeil(A) - CartesianCeil(B) : CartesianInt(A) - CartesianInt(B);
    return std::trunc(Delta.X * Delta.X + Delta.Y * Delta.Y);
}
inline FVector2D BeamEnd(const FVector2D& Muzzle, const FVector2D& Target)
{
    // atan2(0,0) is zero in the Flash source: a coincident target fires east.
    const double Angle = std::atan2(Target.Y - Muzzle.Y, Target.X - Muzzle.X);
    return Muzzle + FVector2D(std::cos(Angle), std::sin(Angle)) * BeamLength;
}
inline bool LineIntersectsCircle(const FVector2D& Start, const FVector2D& End,
    const FVector2D& Center, double Radius = HitRadius)
{
    const double X = End.X - Start.X, Y = End.Y - Start.Y;
    const double A = X * X + Y * Y;
    if (!FMath::IsFinite(A) || A <= 0 || !FMath::IsFinite(Radius) || Radius <= 0) return false;
    const double B = 2. * (X * (Start.X - Center.X) + Y * (Start.Y - Center.Y));
    const double C = Center.X * Center.X + Center.Y * Center.Y + Start.X * Start.X + Start.Y * Start.Y
        - 2. * (Center.X * Start.X + Center.Y * Start.Y) - Radius * Radius;
    const double Discriminant = B * B - 4. * A * C;
    // Literal source quadratic: tangencies miss, roots on either end hit.
    if (!FMath::IsFinite(Discriminant) || Discriminant <= 0) return false;
    const double Root = std::sqrt(Discriminant);
    const double First = (-B + Root) / (2. * A), Second = (-B - Root) / (2. * A);
    return (First >= 0 && First <= 1) || (Second >= 0 && Second <= 1);
}
inline int32 AimFrame(const FVector2D& AnchorGrid, const FVector2D& TargetGrid)
{
    const FVector2D Delta = CartesianInt(GridToISO(TargetGrid))
        - (CartesianInt(GridToISO(AnchorGrid)) + FVector2D(35, 35));
    int32 Degrees = static_cast<int32>(std::atan2(Delta.Y, Delta.X) * 57.2957795 + 30.);
    if (Degrees < 0) Degrees += 360;
    if (Degrees > 360) Degrees -= 360;
    return Degrees / 12;
}
inline double HealthDamage(double Base, double HP, double MaxHP)
{ return MaxHP > 0 ? Base * (.5 + .5 * FMath::Clamp(HP / MaxHP, 0., 1.)) : 0.; }
}
