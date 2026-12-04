#pragma once
#include "CoreMinimal.h"
#include <cmath>

// BTRAP.TickAttack / Targeting.getCreepsInRange. No world, network or clock
// authority is hidden in these helpers; the host owns the state that uses them.
namespace BYMTrapRules
{
constexpr double SourceHz = 72.;
constexpr double SourceStep = 1. / SourceHz;
constexpr double PixelsPerCell = 20.;
constexpr int32 RetargetTicks = 20;
constexpr int32 HistoryLimit = 128;
inline bool IsTrap(int32 Type) { return Type == 24 || Type == 117; }
enum class EAction { None, Scan, Detonate };
struct FClock { int32 ScanTicks = 0; bool bTriggered = false; };
inline EAction Tick(FClock& State)
{
    if (State.bTriggered) { State.bTriggered = false; return EAction::Detonate; }
    if (State.ScanTicks == 0) { State.ScanTicks = RetargetTicks - 1; return EAction::Scan; }
    --State.ScanTicks; return EAction::None;
}
inline double DistanceSquared(const FVector2D& A, const FVector2D& B)
{
    // PATHING.FromISO truncates both Cartesian endpoints before the integer
    // QuickDistanceSquared comparison. This is separate from projected art.
    const double X = std::trunc(A.X * PixelsPerCell) - std::trunc(B.X * PixelsPerCell);
    const double Y = std::trunc(A.Y * PixelsPerCell) - std::trunc(B.Y * PixelsPerCell);
    return std::trunc(X * X + Y * Y);
}
inline bool InRange(double SquaredDistance, double Radius) { return SquaredDistance < Radius * Radius; }
inline double RadialDamage(double Damage, double Radius, double SquaredDistance)
{ return InRange(SquaredDistance, Radius) ? Damage / Radius * (Radius - std::sqrt(SquaredDistance) * .5) : 0.; }
}
