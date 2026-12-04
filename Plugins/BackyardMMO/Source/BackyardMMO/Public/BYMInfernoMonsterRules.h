#pragma once

#include "CoreMinimal.h"

/** Active original Inferno creature rules (CREATURELOCKER's rebalance switch is
 * false). Pure rules shared by the authoritative simulation and presentation.
 * Pixel distances in this API are original projected source coordinates unless
 * a function explicitly states otherwise; a logical yard cell is 20 pixels.
 */
namespace BYMInfernoMonsterRules
{
    constexpr double SourceHz = 72.;
    constexpr double SourcePixelsPerCell = 20.;
    constexpr double JumpRiseSeconds = .4;
    constexpr double JumpDurationSeconds = .8;
    constexpr double JumpHeightPixels = 60.;
    constexpr double BurrowEmergeRiseSeconds = .3;
    constexpr double BurrowEmergeDurationSeconds = .9;
    constexpr double BurrowEmergeHeightPixels = 15.;
    constexpr double InfernoVenomDamage = 10.;
    constexpr int32 InfernoVenomTicks = 60;
    constexpr int32 SourceMeleeIntervalTicks = 61;
    constexpr double KingBurstRadiusPixels = 100.;

    BACKYARDMMO_API bool IsInfernoMonster(const FString& Type);
    BACKYARDMMO_API bool IsBurrower(const FString& Type);
    BACKYARDMMO_API bool IsJumper(const FString& Type);

    /** Balthazar clears both GROUND and FLYING defense bits. The source subset
     * test therefore admits either layer's weapons, not neither layer.
     */
    BACKYARDMMO_API bool IsDualLayerTarget(const FString& Type);

    /** The resource preference adds 1.5 to the default .5 loot multiplier.
     * Pass the monster's original target group, not its exhausted fallback.
     */
    BACKYARDMMO_API double LootFactor(int32 OriginalTargetGroup);

    /** The IC8 on-hit fourfold damage pulse is explicitly disabled in MR3.
     * AppliedDamage is the positive, actually applied direct hit before this
     * additional pulse; armor/remaining health must already be accounted for.
     */
    BACKYARDMMO_API bool KingBurstEnabled(const FString& Type, bool bMapRoom3);
    BACKYARDMMO_API double KingBurstDamage(double AppliedDamage);

    /** Source pixels travelled per simulation tick. CreepBase first halves
     * source speed on construction, then halves it again in move().
     * JumpPhase: 0 = normal, 1 = rising, 2 = falling. Attack-stationary and
     * housing/pen behavior are handled by the calling state machine.
     */
    BACKYARDMMO_API double GroundStepSpeed(double SourceSpeed, bool bDefending = false, int32 JumpPhase = 0);

    /** A jump starts when consuming a waypoint within ten source pixels, only
     * when the NEXT waypoint contains a living registered wall. PATHING's
     * generic building field is populated only by BWALL. This does not change
     * the monster's ground target category or grant damage immunity.
     */
    BACKYARDMMO_API bool CanBeginJump(bool bJumper, bool bAlreadyJumping,
        double WaypointDistanceSquared, bool bNextWaypointHasLivingWall);

    /** Burrowing toggles invisibility only in attack/defense behavior. It is
     * target filtering, not blanket immunity to area damage or existing hits.
     */
    BACKYARDMMO_API bool ShouldBurrow(bool bMoving, bool bAttacking, bool bDefending, bool bDefenseBurrow);

    /** A newly acquired defender within 120 source pixels approaches above
     * ground. Existing targets and more distant targets use burrowing.
     */
    BACKYARDMMO_API bool DefenseBurrow(bool bHadTarget, double TargetDistanceSquared);
}
