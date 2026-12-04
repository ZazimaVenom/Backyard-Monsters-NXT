#include "BYMInfernoMonsterRules.h"

#include <cmath>

namespace BYMInfernoMonsterRules
{
    bool IsInfernoMonster(const FString& Type)
    {
        return Type == TEXT("IC1") || Type == TEXT("IC2") || Type == TEXT("IC3") || Type == TEXT("IC4")
            || Type == TEXT("IC5") || Type == TEXT("IC6") || Type == TEXT("IC7") || Type == TEXT("IC8");
    }

    bool IsBurrower(const FString& Type)
    {
        return Type == TEXT("IC4") || Type == TEXT("IC8");
    }

    bool IsJumper(const FString& Type)
    {
        return Type == TEXT("IC3");
    }

    bool IsDualLayerTarget(const FString& Type)
    {
        return Type == TEXT("IC5");
    }

    double LootFactor(int32 OriginalTargetGroup)
    {
        // MonsterBase.as:260 + CreepBase.as:224-226; this survives target fallback.
        return OriginalTargetGroup == 3 ? 2. : .5;
    }

    bool KingBurstEnabled(const FString& Type, bool bMapRoom3)
    {
        // KingWormzer's constructor omits AOEDamageOnAttackOncePerTarget in MR3.
        return Type == TEXT("IC8") && !bMapRoom3;
    }

    double KingBurstDamage(double AppliedDamage)
    {
        if (!std::isfinite(AppliedDamage) || AppliedDamage <= 0.) return 0.;
        const double Result = AppliedDamage * 4.;
        return std::isfinite(Result) ? Result : 0.;
    }

    double GroundStepSpeed(double SourceSpeed, bool bDefending, int32 JumpPhase)
    {
        if (!std::isfinite(SourceSpeed) || SourceSpeed <= 0.) return 0.;
        // CreepBase.as:84,1456,1463-1478.
        double Speed = SourceSpeed * .25;
        if (bDefending) Speed *= 1.5;
        if (JumpPhase == 1) Speed *= 3.;
        else if (JumpPhase == 2) Speed *= 2.;
        return std::isfinite(Speed) ? Speed : 0.;
    }

    bool CanBeginJump(bool bJumper, bool bAlreadyJumping, double WaypointDistanceSquared,
        bool bNextWaypointHasLivingWall)
    {
        // CreepBase.as:1497-1528; the live-building test follows waypoint removal.
        return bJumper && !bAlreadyJumping && bNextWaypointHasLivingWall
            && std::isfinite(WaypointDistanceSquared) && WaypointDistanceSquared >= 0.
            && WaypointDistanceSquared <= 100.;
    }

    bool ShouldBurrow(bool bMoving, bool bAttacking, bool bDefending, bool bDefenseBurrow)
    {
        // MonsterBase.as:625-626,656-657.
        return bMoving && (bAttacking || (bDefending && bDefenseBurrow));
    }

    bool DefenseBurrow(bool bHadTarget, double TargetDistanceSquared)
    {
        // CreepBase.as:577-584; caller has already selected the direct-path branch.
        return std::isfinite(TargetDistanceSquared) && TargetDistanceSquared >= 0.
            && (bHadTarget || TargetDistanceSquared >= 14400.);
    }
}
