// Active-source Zafreeti and Vorg, not the disabled rebalance classes. Source evidence:
// CreepBase.findHealingTargets/tickBHeal/Move; Zafreeti/Vorg.rangedAttack;
// FIREBALL.Move; MonsterBase.changeModeRetreat. Included after FImpl is complete.
namespace BYMSim
{
    constexpr int32 MaximumHealingProjectiles = 2000;
    constexpr double HealingSourceStep = 1.0 / SourceSimulationHz;
    FVector2D HealingScreenPoint(const FTroop& T, bool bFlying)
    {
        FVector2D Result((T.Position.X - T.Position.Y) * SourcePixelsPerCell,
            (T.Position.X + T.Position.Y) * SourcePixelsPerCell * .5);
        if (bFlying)
        {
            const double Frame = static_cast<double>(T.HealFrame);
            Result.Y -= 108.0 - std::sin(Frame / 50.0) * 5.0;
        }
        return Result;
    }
}

bool FBYMSimulation::FImpl::ReadHealing(FBattle& B, const FObject& O, FString& Error) const
{
    auto Fail = [&](const TCHAR* Reason) { Error = FString(TEXT("Invalid saved healing state: ")) + Reason; return false; };
    const FYard& Yard = *FindYard(B.Defender);
    const FArray& Troops = Array(O, TEXT("troops"));
    for (int32 Index = 0; Index < B.Troops.Num(); ++Index)
    {
        FTroop& T = B.Troops[Index]; const FObject Item = Troops[Index]->AsObject();
        if (!BYMHealingRules::IsHealer(T.Type))
        {
            if (Item->HasField(TEXT("healer")) || Item->HasField(TEXT("healTarget"))) return Fail(TEXT("non-healer owns healing state"));
            continue;
        }
        if (!T.Target.IsEmpty() || !T.TargetCreep.IsEmpty()) return Fail(TEXT("healer cannot own an enemy target"));
        if (Item->HasField(TEXT("healTarget")) && (!Item->TryGetStringField(TEXT("healTarget"), T.HealTarget) || T.HealTarget.Len() > 80))
            return Fail(TEXT("invalid allied target identity"));
        if (Item->HasField(TEXT("healer")))
        {
            const FObject H = Child(Item, TEXT("healer"));
            T.SpawnPosition = FVector2D(Number(H, TEXT("spawnX"), -1e9), Number(H, TEXT("spawnY"), -1e9));
            if (!H || !Integer(H, TEXT("frame"), 0, 1000000, T.HealFrame)
                || !Integer(H, TEXT("giveUpSearches"), 0, 800, T.HealGiveUpSearches)
                || !Integer(H, TEXT("cooldownTicks"), 0, BYMHealingRules::DelayTicks(T.Type), T.HealCooldownTicks)
                || !H->TryGetBoolField(TEXT("atTarget"), T.bHealAtTarget) || !H->TryGetBoolField(TEXT("attacking"), T.bHealAttacking)
                || !H->TryGetBoolField(TEXT("retreating"), T.bRetreating) || !H->TryGetBoolField(TEXT("retreated"), T.bRetreated)
                || T.SpawnPosition.X < YardMinX(Yard) || T.SpawnPosition.Y < YardMinY(Yard)
                || T.SpawnPosition.X > YardMinX(Yard) + YardWidth(Yard) || T.SpawnPosition.Y > YardMinY(Yard) + YardHeight(Yard)
                || (T.bRetreated && !T.bRetreating) || (T.bHealAttacking && !T.bHealAtTarget)
                || ((T.bRetreating || T.HealTarget.IsEmpty()) && (T.bHealAtTarget || T.bHealAttacking))
                || (T.bRetreating && !T.HealTarget.IsEmpty())
                || (T.bRetreated && ProjectedLength(T.Position - T.SpawnPosition) > .001))
                return Fail(TEXT("invalid healer timer, origin or behavior"));
        }
        // Old saves may have no saved healer state; accept a legacy troop at
        // its current position with a fresh search budget, never an enemy target.
        if (!T.HealTarget.IsEmpty())
        {
            const FTroop* Target = B.Troops.FindByPredicate([&](const FTroop& Candidate) { return Candidate.Id == T.HealTarget; });
            const FMonsterDef* D = Target ? Monsters.Find(Target->Type) : nullptr;
            if (!Target || Target->Id == T.Id || !D || D->bAntiHeal) return Fail(TEXT("healing target is not an eligible ally"));
        }
        T.State = T.HP <= 0 ? TEXT("dead") : (T.bRetreated ? TEXT("retreated") : (T.bRetreating ? TEXT("retreating") : TEXT("idle")));
    }
    if (O->HasField(TEXT("healingAccumulator")))
    {
        B.HealingAccumulator = Number(O, TEXT("healingAccumulator"), -1);
        if (B.HealingAccumulator < 0 || B.HealingAccumulator >= HealingSourceStep + .0000001)
            return Fail(TEXT("invalid source-clock remainder"));
    }
    if (O->HasField(TEXT("healingProjectiles")))
    {
        const FArray* Projectiles = nullptr;
        if (!O->TryGetArrayField(TEXT("healingProjectiles"), Projectiles) || !Projectiles || Projectiles->Num() > MaximumHealingProjectiles)
            return Fail(TEXT("invalid projectile list"));
        for (const TSharedPtr<FJsonValue>& Value : *Projectiles)
        {
            if (!Value || Value->Type != EJson::Object) return Fail(TEXT("invalid projectile record"));
            const FObject P = Value->AsObject(); FHealProjectile Shot;
            Shot.Source = Str(P, TEXT("source")); Shot.Target = Str(P, TEXT("target"));
            Shot.ScreenPosition = FVector2D(Number(P, TEXT("x"), 1e9), Number(P, TEXT("y"), 1e9));
            Shot.ScreenVelocity = FVector2D(Number(P, TEXT("vx"), 1e9), Number(P, TEXT("vy"), 1e9));
            Shot.Amount = Number(P, TEXT("amount"), -1);
            const FTroop* Source = B.Troops.FindByPredicate([&](const FTroop& T) { return T.Id == Shot.Source; });
            const FTroop* Target = B.Troops.FindByPredicate([&](const FTroop& T) { return T.Id == Shot.Target; });
            const FMonsterDef* S = Source ? Monsters.Find(Source->Type) : nullptr;
            const FMonsterDef* D = Target ? Monsters.Find(Target->Type) : nullptr;
            if (!Source || !Target || Source == Target || !BYMHealingRules::IsHealer(Source->Type) || !S || !D || D->bAntiHeal
                || !Integer(P, TEXT("frame"), 0, 720, Shot.Frame)
                || (Shot.Amount != -MonsterStats(*S, Source->Level).Damage && Shot.Amount != -MonsterStats(*S, Source->Level).Damage * 1.25)
                || FMath::Abs(Shot.ScreenPosition.X) > 40000 || FMath::Abs(Shot.ScreenPosition.Y) > 40000
                || Shot.ScreenVelocity.Size() > 12.500001)
                return Fail(TEXT("invalid projectile authority or motion"));
            B.HealingProjectiles.Add(Shot);
        }
    }
    return true;
}

void FBYMSimulation::FImpl::TickHealing(FBattle& B, const FYard& Yard, double Step)
{
    // Only the support actors use these inexpensive source ticks. Normal combat
    // retains its existing bounded host step and network snapshot cadence.
    TArray<int32> Healers, Allies;
    TMap<FString, int32> TroopIndices;
    for (int32 Index = 0; Index < B.Troops.Num(); ++Index)
    {
        const FTroop& T = B.Troops[Index];
        TroopIndices.Add(T.Id, Index);
        const FMonsterDef* D = Monsters.Find(T.Type);
        if (BYMHealingRules::IsHealer(T.Type)) Healers.Add(Index);
        else if (D && !D->bAntiHeal && T.HP > 0 && !T.bRetreating && !T.bRetreated) Allies.Add(Index);
    }
    auto FindTroop = [&](const FString& Id) -> FTroop*
    {
        const int32* Index = TroopIndices.Find(Id);
        return Index ? &B.Troops[*Index] : nullptr;
    };
    if (Healers.IsEmpty() && B.HealingProjectiles.IsEmpty()) { B.HealingAccumulator = 0; return; }
    bool HasObjectives = false;
    for (const FBuilding& Building : Yard.Buildings) if (Building.HP > 0 && IsCombatObjective(Building)) { HasObjectives = true; break; }
    B.HealingAccumulator += Step;
    while (B.HealingAccumulator + .000000001 >= HealingSourceStep)
    {
        B.HealingAccumulator = FMath::Max(0.0, B.HealingAccumulator - HealingSourceStep);
        const double At = B.SimulatedAt - B.HealingAccumulator;
        for (const int32 Index : Allies)
        {
            FTroop& Ally = B.Troops[Index];
            const FMonsterDef* D = Monsters.Find(Ally.Type);
            if (D && UnitFlying(Ally)) ++Ally.HealFrame;
        }
        for (const int32 Index : Healers)
        {
            FTroop& T = B.Troops[Index];
            if (T.HP <= 0 || T.bRetreated) { T.State = T.HP <= 0 ? TEXT("dead") : TEXT("retreated"); continue; }
            const FMonsterDef* Definition = Monsters.Find(T.Type); if (!Definition) continue;
            const FMonsterStats& S = MonsterStats(*Definition, T.Level);
            ++T.HealFrame;
            auto Retreat = [&]()
            {
                T.bRetreating = true; T.bHealAttacking = false; T.bHealAtTarget = false; T.HealTarget.Reset();
                T.Path.Reset(); T.Target.Reset(); T.TargetCreep.Reset();
            };
            if (!HasObjectives) Retreat();
            auto Eligible = [&](const FTroop& Candidate)
            {
                const FMonsterDef* D = Monsters.Find(Candidate.Type);
                return Candidate.Id != T.Id && Candidate.HP > 0 && !Candidate.bRetreating && !Candidate.bRetreated && D && !D->bAntiHeal;
            };
            auto Wounded = [&](const FTroop& Candidate)
            {
                const FMonsterDef* D = Monsters.Find(Candidate.Type);
                return Eligible(Candidate) && D && Candidate.HP < UnitStats(Candidate).HP;
            };
            FTroop* Target = T.HealTarget.IsEmpty() ? nullptr : FindTroop(T.HealTarget);
            auto FindTarget = [&]()
            {
                FTroop* Nearest = nullptr; FTroop* NearestWounded = nullptr;
                double NearestDistance = 600.0, WoundedDistance = 600.0;
                for (const int32 AllyIndex : Allies)
                {
                    FTroop& Candidate = B.Troops[AllyIndex]; if (!Eligible(Candidate)) continue;
                    const double Distance = SourceGroundDistancePixels(T.Position, Candidate.Position);
                    if (Distance < NearestDistance) { NearestDistance = Distance; Nearest = &Candidate; }
                    if (Wounded(Candidate) && Distance < WoundedDistance) { WoundedDistance = Distance; NearestWounded = &Candidate; }
                }
                if (NearestWounded) Target = NearestWounded;
                else if (!(Target && Wounded(*Target)))
                {
                    Target = Nearest;
                    if (T.HealGiveUpSearches > 0) --T.HealGiveUpSearches;
                    else { Target = nullptr; Retreat(); }
                }
                T.HealTarget = Target ? Target->Id : FString();
                T.bHealAtTarget = false; T.bHealAttacking = false;
            };
            if (!T.bRetreating)
            {
                if (!Target || !Eligible(*Target) || (!Wounded(*Target) && T.HealFrame % 100 == 0)) FindTarget();
                else if (!T.bHealAttacking && T.HealFrame % 120 == 0) FindTarget();
            }
            if (T.bRetreating)
            {
                T.State = TEXT("retreating"); T.TargetPosition = T.SpawnPosition;
                const FVector2D Delta = T.SpawnPosition - T.Position; const double Distance = ProjectedLength(Delta);
                const double Budget = S.Speed * CatapultSpeed(T, At) * MovementMultiplier() * HealingSourceStep;
                if (Distance <= Budget + .0001) { T.Position = T.SpawnPosition; T.bRetreated = true; T.State = TEXT("retreated"); }
                else { T.Position += Delta / Distance * Budget; T.Facing = Delta.GetSafeNormal(); }
                continue;
            }
            T.Target.Reset(); T.TargetCreep.Reset();
            if (!Target) { T.State = TEXT("idle"); continue; }
            T.TargetPosition = Target->Position;
            const FVector2D Delta = Target->Position - T.Position;
            const double Distance = ProjectedLength(Delta), Range = S.SourceRange / SourcePixelsPerCell;
            if (Distance < Range) T.bHealAtTarget = true;
            else if (T.bHealAttacking && Distance * Distance > Range * Range * 1.25)
            { T.bHealAtTarget = false; T.bHealAttacking = false; }
            if (T.bHealAtTarget)
            {
                if (Delta.Size() > .0001) T.Facing = Delta.GetSafeNormal();
                // Source tests before decrementing: delay 20/10 means the next
                // eligible pulse is 21/11 source ticks later, not host frames.
                if (T.HealCooldownTicks <= 0)
                {
                    T.HealCooldownTicks = static_cast<int32>(BYMHealingRules::DelayTicks(T.Type) / CatapultSpeed(T, At));
                    T.bHealAttacking = Wounded(*Target);
                    if (T.bHealAttacking && B.HealingProjectiles.Num() < MaximumHealingProjectiles)
                    {
                        FHealProjectile P; P.Source = T.Id; P.Target = Target->Id;
                        P.ScreenPosition = HealingScreenPoint(T, true); P.Amount = -S.Damage * StoreMonsterDamage(T, At);
                        B.HealingProjectiles.Add(P);
                        T.LastAttackAt = At; ++T.AttackSequence;
                        FBuilding EmptyBuilding;
                        CombatEvent(B, TEXT("monsterHeal"), T.Id, Target->Id, T.Position, Target->Position, T.Type, EmptyBuilding, true, 0);
                        FObject E = B.Events.Last(); E->SetNumberField(TEXT("at"), At); E->SetNumberField(TEXT("healing"), P.Amount);
                        const FMonsterDef* TargetDefinition = Monsters.Find(Target->Type);
                        const double Pixels = (HealingScreenPoint(*Target, TargetDefinition && UnitFlying(*Target)) - P.ScreenPosition).Size();
                        E->SetNumberField(TEXT("travelSeconds"), FMath::Max(HealingSourceStep, 4.0 * HealingSourceStep + FMath::Max(0.0, Pixels - 37.5) / (12.5 * SourceSimulationHz)));
                    }
                }
                else --T.HealCooldownTicks;
                T.State = T.bHealAttacking ? TEXT("healing") : TEXT("idle");
            }
            else
            {
                T.bHealAttacking = false;
                const double Budget = FMath::Min(S.Speed * CatapultSpeed(T, At) * MovementMultiplier() * HealingSourceStep, FMath::Max(0.0, Distance - Range + .0001));
                if (Distance > .0001 && Budget > 0) { T.Position += Delta / Distance * Budget; T.Facing = Delta.GetSafeNormal(); T.State = TEXT("moving"); }
                else T.State = TEXT("idle");
            }
        }
        // FIREBALL follows a moving ally, steers every fifth source tick,
        // moves at maxSpeed*.5, and resolves only once. Dead targets are dropped.
        for (int32 Index = B.HealingProjectiles.Num() - 1; Index >= 0; --Index)
        {
            FHealProjectile& P = B.HealingProjectiles[Index];
            FTroop* Target = FindTroop(P.Target);
            const FMonsterDef* D = Target ? Monsters.Find(Target->Type) : nullptr;
            if (!Target || !D || D->bAntiHeal || Target->HP <= 0 || Target->bRetreated || ++P.Frame > 720)
            { B.HealingProjectiles.RemoveAt(Index); continue; }
            const FVector2D Delta = HealingScreenPoint(*Target, UnitFlying(*Target)) - P.ScreenPosition;
            const double Distance = Delta.Size();
            if (P.Frame % 5 == 0) P.ScreenVelocity = Delta.GetSafeNormal() * 12.5;
            P.ScreenPosition += P.ScreenVelocity;
            if (Distance - 12.5 <= 25.0)
            {
                const double Amount = FMath::Min(P.Amount * (IsChampionTroop(*Target) ? .1 : 1.), FMath::Max(0.0, UnitStats(*Target).HP - Target->HP));
                Target->HP += Amount;
                // Impact is accounting feedback only; presentation must not
                // launch another projectile or show a damaging hit effect.
                if (Amount > 0)
                {
                    const FTroop* Source = FindTroop(P.Source);
                    FBuilding EmptyBuilding;
                    CombatEvent(B, TEXT("healImpact"), P.Source, Target->Id, Source ? Source->Position : Target->Position,
                        Target->Position, Source ? Source->Type : FString(TEXT("C15")), EmptyBuilding, false, 0);
                    B.Events.Last()->SetNumberField(TEXT("at"), At); B.Events.Last()->SetNumberField(TEXT("healing"), Amount);
                }
                B.HealingProjectiles.RemoveAt(Index);
            }
        }
    }
}
