#pragma once

#include "CoreMinimal.h"
#include <cmath>

// The host uses a bounded odd-row map. Treat the current neighbourhood as an
// orthographic hemisphere in source pixels. No wrapping, poles or duplicate ids.
namespace BYMPlanet
{
    constexpr double HalfPi = 1.57079632679489661923;
    constexpr float MinZoom = .65f, MaxZoom = 2.25f;
    constexpr double PickLimit = .92; // Leave the last, edge-on band to the atmosphere.

    inline double Smooth(double X)
    {
        X = FMath::Clamp(X, 0., 1.);
        return X * X * (3. - 2. * X);
    }

    inline bool InsideHex(const FVector2D& P)
    {
        if (P.X < 0. || P.X > 104. || P.Y < 0. || P.Y > 68.) return false;
        const double Side = std::abs(P.X - 52.) / 52.;
        return P.Y >= Side * 17. && P.Y <= 68. - Side * 18.;
    }

    struct FView
    {
        FVector2D Pivot, Radius, Extent;

        FView(const FVector2D& Size, double Scale)
        {
            Scale = FMath::Clamp(Scale, double(MinZoom), double(MaxZoom));
            const double Overview = Smooth((1. - Scale) / (1. - MinZoom));
            const double Detail = Smooth((Scale - 1.) / (MaxZoom - 1.));
            const double Fit = FMath::Max(1., FMath::Min(Size.Y, Size.X / 1.87));
            const double R = Fit * (.561 * Scale + .086 * Overview);
            Radius = FVector2D(1.87 * R, R);
            Pivot = FVector2D(.5 * Size.X, Size.Y * (.644 - .134 * Overview - .134 * Detail));
            // At widest framing a radius-15 response still has two rows to spare.
            const double Cells = 11.25 + 1.6 * Overview - 1.25 * Detail;
            Extent = FVector2D(104. * Cells, 50. * Cells);
        }

        double Distance(const FVector2D& Offset) const
        {
            return FVector2D(Offset.X / Extent.X, Offset.Y / Extent.Y).Size();
        }

        FVector2D Project(const FVector2D& Offset) const
        {
            const double R = Distance(Offset);
            const double S = R > 1.e-9 ? std::sin(HalfPi * FMath::Min(1., R)) / R : HalfPi;
            return Pivot + FVector2D(Radius.X * S * Offset.X / Extent.X, Radius.Y * S * Offset.Y / Extent.Y);
        }

        bool Unproject(const FVector2D& Local, FVector2D& Out) const
        {
            const FVector2D Q((Local.X - Pivot.X) / Radius.X, (Local.Y - Pivot.Y) / Radius.Y);
            const double R = Q.Size();
            if (!std::isfinite(R) || R > std::sin(HalfPi * PickLimit)) return false;
            const double S = R > 1.e-9 ? std::asin(R) / (HalfPi * R) : 1. / HalfPi;
            Out = FVector2D(Extent.X * Q.X * S, Extent.Y * Q.Y * S);
            return true;
        }

        // Use a bounded tangent speed off the limb, where inverse projection
        // becomes singular. Dragging across space can always bring cells back.
        FVector2D TangentDelta(const FVector2D& Delta) const
        {
            return FVector2D(Delta.X * Extent.X / (HalfPi * Radius.X), Delta.Y * Extent.Y / (HalfPi * Radius.Y));
        }

        double SpriteScale(double R) const
        {
            const double Depth = std::cos(HalfPi * FMath::Clamp(R, 0., 1.));
            return HalfPi * Radius.X / Extent.X * (.32 + .68 * Depth);
        }
    };
}
