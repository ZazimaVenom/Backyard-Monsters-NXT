#pragma once

#include "CoreMinimal.h"
#include <cmath>

// ResourceBombs/ResourceBomb source constants. Header-only so authority and
// presentation reconstruct identical bounded salvos without particle RPCs.
namespace BYMCatapultRules
{
    constexpr int32 AmmoCount = 11;
    constexpr double VisualSeconds = 7.;
    struct FAmmo
    {
        const TCHAR* Id;
        int32 Resource;
        int64 Cost;
        int32 RequiredLevel, Particles;
        double Radius, Damage, Speed, Duration, Armor;
    };
    inline const FAmmo* All()
    {
        static const FAmmo Items[AmmoCount] = {
            {TEXT("tw0"),1,10000,1,200,200,2200,1,0,0},
            {TEXT("tw1"),1,100000,1,200,200,7000,1,0,0},
            {TEXT("tw2"),1,5000000,1,200,200,50000,1,0,0},
            {TEXT("pb0"),2,10000,2,200,200,2400,1,0,0},
            {TEXT("pb1"),2,100000,2,200,300,9000,1,0,0},
            {TEXT("pb2"),2,2000000,2,200,350,30000,1,0,0},
            {TEXT("pb3"),2,10000000,2,200,400,75000,1,0,0},
            {TEXT("pu0"),3,10000,3,25,150,0,1.2,10,.2},
            {TEXT("pu1"),3,100000,3,37,150,0,1.4,15,.4},
            {TEXT("pu2"),3,5000000,3,43,300,0,1.8,30,.7},
            {TEXT("pu3"),3,10000000,3,50,500,0,2.,40,.9}
        };
        return Items;
    }
    inline const FAmmo* Find(const FString& Id)
    { for(int32 I=0;I<AmmoCount;++I)if(Id==All()[I].Id)return &All()[I];return nullptr; }
    inline uint32 Mix(uint32 X)
    { X^=X>>16;X*=0x7feb352du;X^=X>>15;X*=0x846ca68bu;X^=X>>16;return X; }
    inline double Random(uint32 Seed,int32 Index,int32 Lane)
    { return static_cast<double>(Mix(Seed ^ (static_cast<uint32>(Index)+1u)*0x9e3779b9u ^ (static_cast<uint32>(Lane)+1u)*0x85ebca6bu)) / 4294967296.; }
    struct FParticle
    {
        FVector2D Offset=FVector2D::ZeroVector;
        double Delay=1., Duration=.3;
        int32 Variant=0, ImpactVariant=0;
    };
    inline FParticle Particle(uint32 Seed,const FAmmo& Ammo,int32 Index)
    {
        FParticle P;
        const double Angle=Random(Seed,Index,0)*6.28318530717958647692;
        const double Radius=std::trunc(Random(Seed,Index,1)*Ammo.Radius*.5)/20.;
        // ResourceBomb scatters in projected pixels (sin*r,cos*r*.5).
        // Convert that exact ellipse back to native Cartesian cells.
        P.Offset=FVector2D((std::cos(Angle)+std::sin(Angle))*.5*Radius,
            (std::cos(Angle)-std::sin(Angle))*.5*Radius);
        P.Delay=Ammo.Resource==3?1.:1.+Random(Seed,Index,2)*4.;
        P.Duration=.3+Random(Seed,Index,3)*.5;
        const int32 Variants=Ammo.Resource==1?5:(Ammo.Resource==2?18:4);
        P.Variant=static_cast<int32>(Random(Seed,Index,4)*Variants);
        P.ImpactVariant=static_cast<int32>(Random(Seed,Index,5)*4.);
        return P;
    }
    inline FVector2D Screen(const FVector2D& P)
    { return FVector2D((P.X-P.Y)*20.,(P.X+P.Y)*10.); }
    inline double EllipseEdgeSquared(double Angle,double Width,double Height)
    {
        // BASE.EllipseEdgeDistanceSqrd takes int widths before halving them.
        const double A=std::trunc(Width)*.5,B=std::trunc(Height)*.5;
        if(A<=0||B<=0)return 0.;
        const double C=std::cos(Angle),S=std::sin(Angle);
        return (A*A*B*B)/(B*B*C*C+A*A*S*S);
    }
    inline bool BuildingOverlap(const FVector2D& Target,const FVector2D& Center,double Diameter,double BuildingSize)
    {
        const FVector2D Delta=Screen(Target)-Screen(Center);
        const double Angle=std::atan2(Delta.Y,Delta.X);
        return Delta.SizeSquared()<EllipseEdgeSquared(Angle,Diameter,Diameter*.8)
            +EllipseEdgeSquared(Angle,BuildingSize*.5,BuildingSize*.4);
    }
    inline bool BuildingAdmission(const FVector2D& Target,const FVector2D& Center,double Diameter,double BuildingSize)
    {
        const FVector2D Delta=Screen(Target)-Screen(Center);
        const double Angle=std::atan2(Delta.Y,Delta.X);
        return std::trunc(Delta.Size())<std::sqrt(EllipseEdgeSquared(Angle,Diameter,Diameter*.8))
            +std::sqrt(EllipseEdgeSquared(Angle,BuildingSize*.5,BuildingSize*.4));
    }
    inline bool PuttyOverlap(const FVector2D& Target,const FVector2D& Unit,double Diameter)
    { return FVector2D(std::trunc(Target.X*20.)-std::trunc(Unit.X*20.),
        std::trunc(Target.Y*20.)-std::trunc(Unit.Y*20.)).Size()<Diameter*.5; }
}
