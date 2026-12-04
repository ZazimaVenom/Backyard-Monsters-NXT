// CHAMPIONCAGE / ChampionBase / Fomor / AOEEnrage / FIREBALL source rules.
// G4 and G5 require their original event/Inferno progression and are not
// substituted with ordinary overworld purchases or ordinary trained troops.
namespace BYMChampionCombat
{
    constexpr double Step = 1. / 72.;
    constexpr int32 MaximumProjectiles = 2048;
    FVector2D Screen(const FVector2D& P) { return FVector2D((P.X - P.Y) * 20., (P.X + P.Y) * 10.); }
    FVector2D Grid(const FVector2D& P) { return FVector2D((P.Y + P.X * .5) / 20., (P.Y - P.X * .5) / 20.); }
}

bool FBYMSimulation::FImpl::IsChampionTroop(const FTroop& T) const
{ return !T.ChampionId.IsEmpty(); }

bool FBYMSimulation::FImpl::UnitFlying(const FTroop& T) const
{
    if (IsChampionTroop(T)) return T.Type == TEXT("G3") && T.Level >= 3;
    if (T.Type == TEXT("IC5")) return !T.bInfernoLowFlight;
    const FMonsterDef* D = Monsters.Find(T.Type); return D && D->bFlying;
}

FMonsterStats FBYMSimulation::FImpl::ChampionCombatStats(const FTroop& T) const
{
    FChampion C; C.Type = T.Type; C.Level = T.Level; C.Bonus = T.ChampionFoodBonus;
    return ChampionStats(C);
}

FMonsterStats FBYMSimulation::FImpl::UnitStats(const FTroop& T) const
{
    if (IsChampionTroop(T)) return ChampionCombatStats(T);
    const FMonsterDef* D = Monsters.Find(T.Type); return D ? MonsterStats(*D, T.Level) : FMonsterStats();
}

double FBYMSimulation::FImpl::ChampionBuffForTroop(const FTroop& T) const
{
    FChampion C; C.Type = T.Type; C.Level = T.Level; C.Bonus = T.ChampionFoodBonus;
    return ChampionBuff(C);
}

FTroop FBYMSimulation::FImpl::CreateChampionTroop(FYard& Owner, FChampion& Champion, const FBattle& Battle, const FVector2D& Position) const
{
    FTroop T; T.Id = NewId(); T.Type = Champion.Type; T.Level = Champion.Level;
    T.ChampionId = Champion.Id; T.ChampionOwner = Owner.Id; T.ChampionFoodBonus = Champion.Bonus;
    T.HP = FMath::Clamp(Champion.HP, 0., ChampionStats(Champion).HP);
    T.Position = Position; T.SpawnPosition = Position; T.TargetPosition = Position;
    T.DeployedAt = Battle.SimulatedAt; T.State = TEXT("idle");
    Champion.LastAdvance = Now; Champion.HealAccumulator = 0;
    return T;
}

void FBYMSimulation::FImpl::InitializeChampionDefense(FBattle& B, FYard& Defender)
{
    // Home-yard champions are individuals, never copied into outpost stock.
    if (IsMapSite(Defender.Id)) return;
    FChampion* Champion = ActiveChampion(Defender);
    if (!Champion || Champion->HP <= 0 || Champion->bFrozen
        || B.Defenders.ContainsByPredicate([&](const FBunkerDefender& T) { return T.ChampionId == Champion->Id; })) return;
    const FBuilding* Cage = Defender.Buildings.FindByPredicate([](const FBuilding& Building)
    { return Building.Type == 114 && Building.Level > 0; });
    if (!Cage) return;
    // Do not duplicate a champion that is already away on an outgoing raid.
    for (const auto& Pair : Battles)
        if (Pair.Value.Troops.ContainsByPredicate([&](const FTroop& T)
            { return T.ChampionOwner == Defender.Id && T.ChampionId == Champion->Id && !T.bRetreated; })) return;
    FVector2D Position = CombatCenter(*Cage);
    const FBuildingDef* Definition = Buildings.Find(Cage->Type);
    if (Definition && !Definition->CombatRects.IsEmpty())
        Position = FVector2D(Cage->X, Cage->Y) + Definition->CombatRects[0].Max + FVector2D(.5, .5);
    auto Open = [&](const FVector2D& Point)
    {
        if (Point.X < YardMinX(Defender) || Point.Y < YardMinY(Defender)
            || Point.X >= YardMinX(Defender) + YardWidth(Defender) || Point.Y >= YardMinY(Defender) + YardHeight(Defender)) return false;
        for (const FBuilding& Building : Defender.Buildings) if (Building.HP > 0 && InsideCombat(Building, Point)) return false;
        return true;
    };
    if (!Open(Position))
    {
        const FVector2D Origin = CombatCenter(*Cage); double Best = TNumericLimits<double>::Max();
        // A Cage can legally touch an expanded-yard edge. Find a bounded open
        // cell rather than spawning half a cell beyond the saved world bounds.
        for (int32 Y = YardMinY(Defender); Y < YardMinY(Defender) + YardHeight(Defender); ++Y)
            for (int32 X = YardMinX(Defender); X < YardMinX(Defender) + YardWidth(Defender); ++X)
            {
                const FVector2D Candidate(X + .5, Y + .5); const double Distance = (Candidate - Origin).SizeSquared();
                if (Distance < Best && Open(Candidate)) { Best = Distance; Position = Candidate; }
            }
        if (Best == TNumericLimits<double>::Max()) return;
    }
    FBunkerDefender T;
    static_cast<FTroop&>(T) = CreateChampionTroop(Defender, *Champion, B, Position);
    T.bChampionDefending = true; T.Bunker.Reset(); T.bReturned = false;
    B.Defenders.Add(MoveTemp(T));
}

void FBYMSimulation::FImpl::SettleChampionHealth(FBattle& B)
{
    auto Settle = [&](FTroop& T)
    {
        if (!IsChampionTroop(T)) return;
        if (T.bRetreated) return; // An arrived champion resumes its own recovery clock.
        FYard* Owner = FindYard(T.ChampionOwner); if (!Owner) return;
        FChampion* C = FindChampion(*Owner, T.ChampionId); if (!C) return;
        const double HP = FMath::Clamp(T.HP, 0., ChampionStats(*C).HP);
        if (C->HP != HP) { C->HP = HP; BYMChampionRules::Bump(Owner->ChampionRevision); }
        C->LastAdvance = Now; C->HealAccumulator = 0;
        if (T.HP <= 0 && !T.bRetreating && !T.bRetreated) ChampionRetreat(T, B);
    };
    for (FTroop& T : B.Troops) Settle(T);
    for (FBunkerDefender& T : B.Defenders) Settle(T);
}

void FBYMSimulation::FImpl::ChampionRetreat(FTroop& T, FBattle& B)
{
    if (!IsChampionTroop(T) || T.bRetreating || T.bRetreated) return;
    T.bRetreating = true; T.State = TEXT("retreating"); T.Target.Reset(); T.TargetCreep.Reset(); T.ChampionAlly.Reset();
    T.Path.Reset(); T.PathIndex = 0; T.RepathAt = 0; T.ChampionCooldownTicks = 0;
    // Removing the owner also removes its component: no permanent aura remains
    // after injury, a retreat, an ended battle or a source disappearing.
    auto Remove = [&](FTroop& Recipient)
    { if (Recipient.ChampionAuraSource == T.Id) { Recipient.ChampionAuraSource.Reset(); Recipient.ChampionAuraSpeed = 1; Recipient.ChampionAuraArmor = 0; } };
    for (FTroop& Unit : B.Troops) Remove(Unit);
    for (FBunkerDefender& Unit : B.Defenders) Remove(Unit);
    FBuilding Empty; CombatEvent(B, TEXT("championRetreat"), T.Id, T.Id, T.Position, T.SpawnPosition, T.Type, Empty, false, 0);
}

void FBYMSimulation::FImpl::ChampionAura(FBattle& B, FTroop& Fomor, bool bDefending)
{
    if (Fomor.Type != TEXT("G3")) return;
    const bool Active = Fomor.HP > 0 && !Fomor.bRetreating && !Fomor.bRetreated;
    const double Buff = FMath::Clamp(ChampionBuffForTroop(Fomor), 0., .99);
    auto Update = [&](FTroop& T, bool bReturned)
    {
        const bool InRange = Active && T.Id != Fomor.Id && T.HP > 0 && !bReturned && !T.bRetreating && !T.bRetreated
            && SourceGroundDistancePixels(Fomor.Position, T.Position) < 250.;
        if (InRange && (T.ChampionAuraSource.IsEmpty() || T.ChampionAuraSource == Fomor.Id))
        { T.ChampionAuraSource = Fomor.Id; T.ChampionAuraSpeed = 1. + Buff * 2.; T.ChampionAuraArmor = Buff; }
        else if (!InRange && T.ChampionAuraSource == Fomor.Id)
        { T.ChampionAuraSource.Reset(); T.ChampionAuraSpeed = 1; T.ChampionAuraArmor = 0; }
    };
    if (bDefending) { for (FBunkerDefender& T : B.Defenders) Update(T, T.bReturned); }
    else for (FTroop& T : B.Troops) Update(T, false);
}

void FBYMSimulation::FImpl::ChampionAggro(FBattle& B, FTroop& Champion, FTroop& Victim)
{
    auto CanRetaliate = [&](const FTroop& T)
    {
        return T.HP > 0 && !T.bRetreated && !T.bRetreating && T.Type != TEXT("C5") && !BYMHealingRules::IsHealer(T.Type)
            && (UnitGroundTarget(Champion) || T.Type == TEXT("C14") || T.Type == TEXT("G3") || LabCanAttackFlying(T));
    };
    auto SetTarget = [&](FTroop& T)
    { if (T.TargetCreep != Champion.Id) { T.TargetCreep = Champion.Id; T.Target.Reset(); T.Path.Reset(); T.RepathAt = 0; } };
    if (CanRetaliate(Victim)) SetTarget(Victim);
    int32 Count = 0;
    for (FTroop& T : B.Troops)
        if (Count < 5 && CanRetaliate(T) && UnitGroundTarget(T) && SourceGroundDistancePixels(T.Position, Champion.Position) < 50.)
        { SetTarget(T); ++Count; }
}

void FBYMSimulation::FImpl::ChampionHarvest(FBattle& B, FYard& Yard, FBuilding& Building, const FTroop& Source, double AppliedDamage)
{
    // BFOUNDATION.modifyHealth only calls Loot when the hit leaves the building
    // alive. The champion's additive1.5 modifier combines with base0.5 to make
    // two resources of harvesting pressure per point of applied damage.
    // FIREBALL.Move passes DummyTarget for building impacts, so the original
    // Fomor projectile uses the default1.0 multiplier rather than this property.
    if (B.CarnageStage || Source.bChampionDefending || Source.ChampionOwner != B.Attacker || Building.HP <= 0 || AppliedDamage <= 0) return;
    FYard* Attacker = FindYard(B.Attacker); if (!Attacker) return;
    FYard* Bank = &Yard;
    if (const FMapCell* Cell = MapCells.Find(B.MapCellId))
        if (Cell->Kind != 101 && !Cell->Owner.IsEmpty()) if (FYard* Owner = FindYard(Cell->Owner)) Bank = Owner;
    const int64 Pressure = static_cast<int64>(FMath::Min(ResourceLimit, std::floor(AppliedDamage * (Source.Type == TEXT("G3") ? 1. : 2.))));
    const int64 Capacity = Storage(*Attacker); int32 Resource = -1; int64 Debit = 0, Credit = 0;
    if (Building.Type >= 1 && Building.Type <= 4)
    {
        Resource = Building.Type - 1;
        Debit = FMath::Min3(Pressure, static_cast<int64>(FMath::Max(0., std::floor(Building.Stored))), FMath::Max<int64>(0, Capacity - Attacker->Resource[Resource]));
        Credit = Debit; Building.Stored = FMath::Max(0., Building.Stored - Debit);
    }
    else if (Building.Type == 6 || Building.Type == 14 || Building.Type == 112)
    {
        TArray<int32> Available;
        for (int32 I = 0; I < 4; ++I) if (Bank->Resource[I] > 0 && Attacker->Resource[I] < Capacity) Available.Add(I);
        if (Available.IsEmpty()) return;
        // Keep the choice host-owned and saveable. Unlike a presentation RNG,
        // reloading the same battle cannot reroll its next resource selection.
        const uint32 Random = GetTypeHash(B.Id + FString::FromInt(B.ChampionLootSequence));
        B.ChampionLootSequence = (B.ChampionLootSequence + 1) % 1000000000;
        Resource = Available[static_cast<int32>(Random % static_cast<uint32>(Available.Num()))];
        const int64 Room = FMath::Max<int64>(0, Capacity - Attacker->Resource[Resource]);
        Debit = FMath::Min3(Pressure, Bank->Resource[Resource], static_cast<int64>(std::ceil(Room / .9)));
        Credit = FMath::Min(Room, static_cast<int64>(std::floor(Debit * .9)));
        Bank->Resource[Resource] -= Debit;
        // BSTORAGE's90% normalattack branch applies to MR3. The separate /5
        // wmattack branch belongs to the older legacy map mode, not MR3 sites.
    }
    if (Resource < 0 || Debit <= 0) return;
    Attacker->Resource[Resource] += Credit;
    B.ChampionLoot[Resource] = FMath::Min<int64>(static_cast<int64>(ResourceLimit), B.ChampionLoot[Resource] + Credit);
    if (!IsBeginnerRival(*Attacker)) Attacker->EarnedExperience = BYMExperience::Add(Attacker->EarnedExperience, BYMExperience::LootReward(Credit));
    CombatEvent(B, TEXT("championLoot"), Source.Id, Building.Id, Source.Position, CombatCenter(Building), Source.Type, Building, false, 0);
    if (!B.Events.IsEmpty())
    { FObject E = B.Events.Last(); E->SetNumberField(TEXT("resource"), Resource + 1); E->SetNumberField(TEXT("amount"), static_cast<double>(Credit)); }
    // NXT's existing victory-only InvasionLootFraction is evaluated against
    // the remaining bank. This accumulator is history, not another payout.
}

void FBYMSimulation::FImpl::LaunchChampionProjectile(FBattle& B, FYard& Yard, FTroop& Source, bool bDefending, const FString& Id, bool bBuilding)
{
    if (B.ChampionProjectiles.Num() >= BYMChampionCombat::MaximumProjectiles) return;
    FBuilding Empty; FVector2D Target;
    if (bBuilding)
    { const FBuilding* Building = FindBuilding(Yard, Id); if (!Building || Building->HP <= 0 || !IsCombatObjective(*Building)) return; Empty = *Building; Target = BYMChampionCombat::Screen(FVector2D(Building->X, Building->Y)); }
    else
    { const FTroop* T = FindLabUnit(B, Id); if (!T || T->HP <= 0 || T->bRetreated) return; Target = BYMChampionCombat::Screen(T->Position); }
    FChampionProjectile P; P.Id = NewId(); P.Source = Source.Id; P.Target = Id; P.bBuilding = bBuilding; P.bDefending = bDefending;
    const FVector2D Launch = BYMChampionCombat::Screen(Source.Position) - FVector2D(0, UnitFlying(Source) ? 108. : 0.);
    // Point.interpolate(first, second, .8) is 80% first, 20% second.
    P.ScreenPosition = Launch * .8 + Target * .2; P.TargetPoint = Target; P.CreatedAt = B.SimulatedAt;
    P.Damage = ChampionCombatStats(Source).Damage * DamageMultiplier() * StoreMonsterDamage(Source, B.SimulatedAt) * (bDefending ? 1. : MapAttackBonus(B));
    CombatEvent(B, TEXT("championProjectile"), Source.Id, Id, BYMChampionCombat::Grid(P.ScreenPosition), BYMChampionCombat::Grid(Target), Source.Type, Empty, true, 0);
    if (!B.Events.IsEmpty())
    {
        FObject E = B.Events.Last(); E->SetStringField(TEXT("projectile"), TEXT("fomor")); E->SetStringField(TEXT("projectileId"), P.Id);
        E->SetStringField(TEXT("targetKind"), bBuilding ? TEXT("building") : (bDefending ? TEXT("troop") : TEXT("defender")));
        E->SetNumberField(TEXT("travelSeconds"), FMath::Max(BYMChampionCombat::Step, ((Target - P.ScreenPosition).Size() - 8.) / 4. * BYMChampionCombat::Step));
    }
    B.ChampionProjectiles.Add(MoveTemp(P));
}

void FBYMSimulation::FImpl::TickChampionUnit(FBattle& B, FYard& Yard, FTroop& T, bool bDefending, double Step)
{
    if (!IsChampionTroop(T) || T.bRetreated) return;
    T.ChampionTicks = (T.ChampionTicks + 1) % 72000;
    const FMonsterStats S = ChampionCombatStats(T);
    if (T.HP <= 0) ChampionRetreat(T, B);
    if (T.bRetreating)
    {
        T.State = TEXT("retreating"); T.TargetPosition = T.SpawnPosition;
        const FVector2D Delta = T.SpawnPosition - T.Position; const double Distance = ProjectedLength(Delta);
        const double Budget = S.Speed * StoreMonsterSpeed(T, B.SimulatedAt) * MovementMultiplier() * Step;
        if (Distance <= Budget + .0001) { T.Position = T.SpawnPosition; T.bRetreated = true; T.bRetreating = false; T.State = TEXT("retreated"); }
        else { T.Position += Delta / Distance * Budget; T.Facing = Delta.GetSafeNormal(); }
        return;
    }
    const bool WasAttacking = T.State == TEXT("attacking");
    T.State = TEXT("idle");
    if (T.ChampionTicks % 30 == 0) ChampionAura(B, T, bDefending);
    auto CanFight = [&](const FTroop& Candidate, bool bRetained)
    { return LabTargetable(Candidate, bRetained) && !Candidate.bRetreating && !Candidate.bRetreated
        && (UnitGroundTarget(Candidate) || T.Type == TEXT("G3")); };
    FTroop* Enemy = nullptr;
    if (bDefending)
    {
        Enemy = B.Troops.FindByPredicate([&](const FTroop& Unit) { return Unit.Id == T.TargetCreep && CanFight(Unit, true); });
        const bool Holding = Enemy && ProjectedLength(Enemy->Position - T.Position) <= S.Range * (WasAttacking ? 2. : 1.);
        if (!Enemy || (!Holding && T.ChampionTicks % 60 == 0))
        {
            FTroop* Nearest = nullptr; double Closest = 800.;
            for (FTroop& Candidate : B.Troops) if (CanFight(Candidate, false) && (UnitFlying(T) || Candidate.Type != TEXT("C5")))
            { const double Distance = SourceGroundDistancePixels(T.Position, Candidate.Position); if (Distance < Closest) { Closest = Distance; Nearest = &Candidate; } }
            if (Nearest) Enemy = Nearest;
        }
        if (!Enemy)
        {
            T.TargetCreep.Reset(); T.Target.Reset();
            MoveToUnit(T, Yard, T.SpawnPosition, .25, S.Speed * 1.5, Step, FString(), B.SimulatedAt);
            return;
        }
        if (T.TargetCreep != Enemy->Id) { T.TargetCreep = Enemy->Id; T.Path.Reset(); T.RepathAt = 0; }
    }
    else
    {
        Enemy = B.Defenders.FindByPredicate([&](const FBunkerDefender& Unit)
        { return Unit.Id == T.TargetCreep && !Unit.bReturned && CanFight(Unit, true); });
        if (!Enemy) T.TargetCreep.Reset();
    }
    if (Enemy)
    {
        T.Target.Reset();
        if (!MoveToUnit(T, Yard, Enemy->Position, S.Range * (bDefending && WasAttacking ? 2. : 1.), S.Speed * (bDefending ? 1.5 : 1.), Step, FString(), B.SimulatedAt)) return;
        T.State = TEXT("attacking"); T.Facing = (Enemy->Position - T.Position).GetSafeNormal();
        if (T.ChampionCooldownTicks > 0) { --T.ChampionCooldownTicks; return; }
        T.ChampionCooldownTicks = FMath::Max(0, static_cast<int32>((T.Type == TEXT("G3") ? 8. : 56.) / CatapultSpeed(T, B.SimulatedAt)));
        T.LastAttackAt = B.SimulatedAt; ++T.AttackSequence;
        const FString TargetId = Enemy->Id;
        if (bDefending) ChampionAggro(B, T, *Enemy);
        if (T.Type == TEXT("G3")) LaunchChampionProjectile(B, Yard, T, bDefending, TargetId, false);
        else LabDamageUnit(B, Yard, TargetId, T, S.Damage * DamageMultiplier() * StoreMonsterDamage(T, B.SimulatedAt) * (bDefending ? 1. : MapAttackBonus(B)), TEXT("monsterAttack"));
        return;
    }
    if (bDefending) return;
    FBuilding* Target = FindBuilding(Yard, T.Target);
    if (T.Type == TEXT("G3") && (T.ChampionTicks % 100 == 0 || !Target))
    {
        FTroop* Ally = nullptr; double Nearest = 1500.;
        for (FTroop& Candidate : B.Troops)
            if (Candidate.Id != T.Id && !BYMHealingRules::IsHealer(Candidate.Type) && Candidate.HP > 0 && !Candidate.bRetreating && !Candidate.bRetreated && Candidate.HP < UnitStats(Candidate).HP)
            { const double Distance = SourceGroundDistancePixels(T.Position, Candidate.Position); if (Distance < Nearest) { Nearest = Distance; Ally = &Candidate; } }
        T.ChampionAlly = Ally ? Ally->Id : FString();
        if (Ally)
        {
            if (FBuilding* AllyTarget = FindBuilding(Yard, Ally->Target))
                if (AllyTarget->HP > 0 && !ChaosBuildingImmune(B,AllyTarget->Id) && IsCombatObjective(*AllyTarget)) { Target = AllyTarget; T.Target = Target->Id; }
            if (!Target && ProjectedLength(Ally->Position - T.Position) > S.Range)
            { MoveToUnit(T, Yard, Ally->Position, S.Range, S.Speed, Step, FString(), B.SimulatedAt); return; }
        }
    }
    if (!Target || Target->HP <= 0 || ChaosBuildingImmune(B,Target->Id) || !IsCombatObjective(*Target))
    {
        Target = nullptr; double Best = TNumericLimits<double>::Max(); int32 BestTier = 2;
        for (FBuilding& Candidate : Yard.Buildings) if (Candidate.HP > 0 && !ChaosBuildingImmune(B,Candidate.Id) && Candidate.Type != 139 && IsCombatObjective(Candidate))
        {
            const FBuildingDef* D = this->Definition(Candidate); if (!D) continue;
            const bool BunkerActive = Candidate.Type == 22 && (BunkerUsed(Yard, Candidate) > 0
                || B.Defenders.ContainsByPredicate([&](const FBunkerDefender& Unit) { return Unit.Bunker == Candidate.Id; }));
            const int32 Tier = D->Type == TEXT("resource") || Candidate.Type == 6 || Candidate.Type == 14 || Candidate.Type == 112
                || (D->Type == TEXT("tower") && Candidate.Type != 22) || BunkerActive ? 0 : 1;
            const double HalfHeight = D->CombatRects.IsEmpty() ? .5 : (D->CombatRects[0].Max.Y - D->CombatRects[0].Min.Y) * .5;
            const double Distance = BYMCombatRules::TargetDistance(T.Position, FVector2D(Candidate.X, Candidate.Y), HalfHeight);
            if (Tier < BestTier || (Tier == BestTier && Distance < Best)) { Target = &Candidate; Best = Distance; BestTier = Tier; }
        }
        T.Target = Target ? Target->Id : FString(); T.Path.Reset(); T.PathIndex = 0; T.RepathAt = 0;
    }
    if (!Target) { ChampionRetreat(T, B); return; }
    const FVector2D Destination(Target->X, Target->Y);
    bool AtTarget = false;
    if (UnitFlying(T))
    {
        const FVector2D Delta = Destination - T.Position; const double Distance = ProjectedLength(Delta);
        const double Budget = S.Speed * CatapultSpeed(T, B.SimulatedAt) * MovementMultiplier() * Step;
        if (Distance > S.Range && Distance > .0001)
        { T.Position += Delta / Distance * FMath::Min(Budget, Distance - S.Range); T.State = TEXT("moving"); T.Facing = Delta.GetSafeNormal(); }
        T.TargetPosition = Destination; AtTarget = ProjectedLength(Destination - T.Position) <= S.Range + .0001;
    }
    else
    {
        const bool CanRetry = T.RepathAt <= Now;
        AtTarget = MoveToUnit(T, Yard, Destination, S.Range, S.Speed, Step, Target->Id, B.SimulatedAt);
        if (!AtTarget && T.Path.IsEmpty() && CanRetry)
        {
            // Use the existing bounded obstacle search when the selected
            // objective is enclosed. Otherwise a ground champion would idle
            // forever outside walls that ordinary invaders can break through.
            BuildPath(T, Yard, *Target, S.Range);
            if (T.Target != Target->Id) return;
        }
    }
    if (!AtTarget) return;
    T.State = TEXT("attacking"); const FVector2D Aim = Destination - T.Position;
    if (Aim.Size() > .0001) T.Facing = Aim.GetSafeNormal();
    if (T.ChampionCooldownTicks > 0) { --T.ChampionCooldownTicks; return; }
    T.ChampionCooldownTicks = FMath::Max(0, static_cast<int32>((T.Type == TEXT("G3") ? 8. : 56.) / CatapultSpeed(T, B.SimulatedAt)));
    T.LastAttackAt = B.SimulatedAt; ++T.AttackSequence;
    if (T.Type == TEXT("G3")) LaunchChampionProjectile(B, Yard, T, false, Target->Id, true);
    else
    {
        const double Damage = S.Damage * DamageMultiplier() * StoreMonsterDamage(T, B.SimulatedAt) * MapBuildingDamageMultiplier(B)
            * (Target->Fortification > 0 ? 1. - (Target->Fortification * 10. + 10.) * .01 : 1.);
        LabDamageBuilding(B, Yard, Target->Id, T, Damage, TEXT("monsterAttack"));
    }
}

void FBYMSimulation::FImpl::TickChampionProjectiles(FBattle& B, FYard& Yard, double At)
{
    for (int32 Index = B.ChampionProjectiles.Num() - 1; Index >= 0; --Index)
    {
        FChampionProjectile& P = B.ChampionProjectiles[Index]; if (At + .000000001 < P.CreatedAt) continue;
        const FTroop* Shooter = FindLabUnit(B, P.Source);
        FBuilding* Building = P.bBuilding ? FindBuilding(Yard, P.Target) : nullptr;
        bool TargetDefending = false; FTroop* Unit = P.bBuilding ? nullptr : FindLabUnit(B, P.Target, &TargetDefending);
        if (!Shooter || !IsChampionTroop(*Shooter) || ++P.Frame > 1800
            || (P.bBuilding && (!Building || Building->HP <= 0 || !IsCombatObjective(*Building)))
            || (!P.bBuilding && (!Unit || Unit->HP <= 0 || Unit->bRetreated || (TargetDefending && static_cast<FBunkerDefender*>(Unit)->bReturned))))
        { B.ChampionProjectiles.RemoveAt(Index); continue; }
        if (Building) P.TargetPoint = BYMChampionCombat::Screen(CombatCenter(*Building));
        else P.TargetPoint = BYMChampionCombat::Screen(Unit->Position) - FVector2D(0, Unit->Type==TEXT("IC5")?UnitAltitude(*Unit):(UnitFlying(*Unit)?108.:0.));
        const FVector2D Delta = P.TargetPoint - P.ScreenPosition; const double Distance = Delta.Size();
        if (P.Frame % 5 == 0) P.ScreenVelocity = Delta.GetSafeNormal() * 4.;
        P.ScreenPosition += P.ScreenVelocity;
        if (Distance - 4. > 8.) continue;
        const FTroop Source = *Shooter;
        FBuilding EventBuilding; if (Building) EventBuilding = *Building;
        const double Raw = Building ? LabBuildingDamage(B, *Building, P.Damage) : P.Damage;
        const double Applied = Building ? FMath::Min(Building->HP, Raw) : FMath::Min(Unit->HP, CatapultDamage(*Unit, Raw, At));
        CombatEvent(B, TEXT("championImpact"), Source.Id, P.Target, BYMChampionCombat::Grid(P.ScreenPosition), BYMChampionCombat::Grid(P.TargetPoint), Source.Type, EventBuilding, false, Applied);
        if (!B.Events.IsEmpty()) { B.Events.Last()->SetStringField(TEXT("projectileId"), P.Id); B.Events.Last()->SetStringField(TEXT("projectile"), TEXT("fomor")); }
        // Copy IDs before damage: a destroyed building may erase reusable
        // Bunker rows, but can never invalidate a champion's saved identity.
        const FString TargetId = P.Target; const bool IsBuilding = P.bBuilding;
        B.ChampionProjectiles.RemoveAt(Index);
        if (IsBuilding) LabDamageBuilding(B, Yard, TargetId, Source, Raw, TEXT("championHit"));
        else LabDamageUnit(B, Yard, TargetId, Source, Raw, TEXT("championHit"));
    }
}

void FBYMSimulation::FImpl::TickChampionCombat(FBattle& B, FYard& Yard, double Step)
{
    bool HasChampion = !B.ChampionProjectiles.IsEmpty();
    for (const FTroop& T : B.Troops) HasChampion |= IsChampionTroop(T) && !T.bRetreated;
    for (const FBunkerDefender& T : B.Defenders) HasChampion |= IsChampionTroop(T) && !T.bRetreated;
    if (!HasChampion) { B.ChampionAccumulator = 0; return; }
    const double End = B.SimulatedAt; B.ChampionAccumulator += Step;
    while (B.ChampionAccumulator + .000000001 >= BYMChampionCombat::Step)
    {
        B.ChampionAccumulator = FMath::Max(0., B.ChampionAccumulator - BYMChampionCombat::Step);
        B.SimulatedAt = End - B.ChampionAccumulator;
        for (FTroop& T : B.Troops) if (IsChampionTroop(T)) TickChampionUnit(B, Yard, T, false, BYMChampionCombat::Step);
        // Damage can remove returned ordinary Bunker records. Keep the champion
        // IDs stable across those nested mutations rather than holding a range.
        TArray<FString> Defenders;
        for (const FBunkerDefender& T : B.Defenders) if (IsChampionTroop(T)) Defenders.Add(T.Id);
        for (const FString& Id : Defenders)
            if (FBunkerDefender* T = B.Defenders.FindByPredicate([&](const FBunkerDefender& Unit) { return Unit.Id == Id; }))
                TickChampionUnit(B, Yard, *T, true, BYMChampionCombat::Step);
        TickChampionProjectiles(B, Yard, B.SimulatedAt);
    }
    B.SimulatedAt = End;
}

void FBYMSimulation::FImpl::WriteChampionTroop(const FTroop& T, const FObject& Out, bool bSave) const
{
    if (IsChampionTroop(T))
    {
        Out->SetStringField(TEXT("championId"), T.ChampionId); Out->SetStringField(TEXT("championOwner"), T.ChampionOwner);
        Out->SetNumberField(TEXT("foodBonus"), T.ChampionFoodBonus); Out->SetBoolField(TEXT("flying"), UnitFlying(T));
        Out->SetNumberField(TEXT("maxHp"), UnitStats(T).HP);
        if (bSave)
        {
            Out->SetBoolField(TEXT("championDefending"), T.bChampionDefending); Out->SetNumberField(TEXT("championTicks"), T.ChampionTicks);
            Out->SetNumberField(TEXT("championCooldownTicks"), T.ChampionCooldownTicks); Out->SetStringField(TEXT("championAlly"), T.ChampionAlly);
            Out->SetBoolField(TEXT("championRetreating"), T.bRetreating); Out->SetBoolField(TEXT("championRetreated"), T.bRetreated);
            Out->SetStringField(TEXT("championState"), T.State);
            Out->SetNumberField(TEXT("championSpawnX"), T.SpawnPosition.X); Out->SetNumberField(TEXT("championSpawnY"), T.SpawnPosition.Y);
        }
    }
    // Explicit defaults clear a preceding network snapshot's expired aura.
    Out->SetStringField(TEXT("championAuraSource"), T.ChampionAuraSource);
    Out->SetNumberField(TEXT("championAuraSpeed"), T.ChampionAuraSpeed); Out->SetNumberField(TEXT("championAuraArmor"), T.ChampionAuraArmor);
}

bool FBYMSimulation::FImpl::ReadChampionTroop(FTroop& T, const FObject& In, FString& Error) const
{
    auto Fail = [&](const TCHAR* Why) { Error = FString(TEXT("Invalid champion combat unit: ")) + Why; return false; };
    T.ChampionId = Str(In, TEXT("championId")); T.ChampionOwner = Str(In, TEXT("championOwner"));
    if (!T.ChampionId.IsEmpty())
    {
        if (T.ChampionOwner.IsEmpty() || T.ChampionId.Len() > 128 || T.ChampionOwner.Len() > 128
            || (T.Type != TEXT("G1") && T.Type != TEXT("G2") && T.Type != TEXT("G3")) || T.Level < 1 || T.Level > 6
            || !Integer(In, TEXT("foodBonus"), 0, 3, T.ChampionFoodBonus)
            || !Integer(In, TEXT("championTicks"), 0, 71999, T.ChampionTicks)
            || !Integer(In, TEXT("championCooldownTicks"), 0, 56, T.ChampionCooldownTicks)) return Fail(TEXT("identity, level or source clock"));
        T.bChampionDefending = Flag(In, TEXT("championDefending")); T.ChampionAlly = Str(In, TEXT("championAlly"));
        T.bRetreating = Flag(In, TEXT("championRetreating")); T.bRetreated = Flag(In, TEXT("championRetreated"));
        T.State = Str(In, TEXT("championState"), TEXT("idle")); T.TargetCreep = Str(In, TEXT("targetCreep"));
        T.SpawnPosition = FVector2D(Number(In, TEXT("championSpawnX"), TNumericLimits<double>::Max()), Number(In, TEXT("championSpawnY"), TNumericLimits<double>::Max()));
        if (FMath::Abs(T.SpawnPosition.X) > 10000 || FMath::Abs(T.SpawnPosition.Y) > 10000 || (T.bRetreated && T.bRetreating)
            || Flag(In, TEXT("flying")) != UnitFlying(T)) return Fail(TEXT("retreat or flight state"));
        if (T.State != TEXT("idle") && T.State != TEXT("moving") && T.State != TEXT("attacking")
            && T.State != TEXT("retreating") && T.State != TEXT("retreated")) return Fail(TEXT("champion behavior"));
        // Saved owner lifecycle cross-validation is performed by ReadChampions
        // after all yards and both battle sides have been loaded.
    }
    else if (!T.ChampionOwner.IsEmpty() || T.Type.StartsWith(TEXT("G"))) return Fail(TEXT("ordinary stock cannot impersonate a champion"));
    T.ChampionAuraSource = Str(In, TEXT("championAuraSource"));
    T.ChampionAuraSpeed = Number(In, TEXT("championAuraSpeed"), 1); T.ChampionAuraArmor = Number(In, TEXT("championAuraArmor"));
    if (T.ChampionAuraSource.Len() > 128 || T.ChampionAuraSpeed < 1 || T.ChampionAuraSpeed > 2.5
        || T.ChampionAuraArmor < 0 || T.ChampionAuraArmor > .75
        || FMath::Abs(T.ChampionAuraSpeed - (1. + T.ChampionAuraArmor * 2.)) > .000001
        || (T.ChampionAuraSource.IsEmpty() && (T.ChampionAuraSpeed != 1 || T.ChampionAuraArmor != 0))) return Fail(TEXT("aura parameters"));
    return true;
}

void FBYMSimulation::FImpl::WriteChampionCombat(const FBattle& B, const FObject& Out, bool bSave) const
{
    Out->SetObjectField(TEXT("championLoot"), ResourceObject(B.ChampionLoot));
    if (bSave) Out->SetNumberField(TEXT("championLootSequence"), B.ChampionLootSequence);
    FArray Projectiles;
    for (const FChampionProjectile& P : B.ChampionProjectiles)
    {
        FObject O = Obj(); O->SetStringField(TEXT("id"), P.Id); O->SetStringField(TEXT("source"), P.Source); O->SetStringField(TEXT("target"), P.Target);
        O->SetStringField(TEXT("kind"), TEXT("fomor")); O->SetBoolField(TEXT("defending"), P.bDefending); O->SetBoolField(TEXT("building"), P.bBuilding);
        const FVector2D Position = bSave ? P.ScreenPosition : BYMChampionCombat::Grid(P.ScreenPosition);
        const FVector2D Target = bSave ? P.TargetPoint : BYMChampionCombat::Grid(P.TargetPoint);
        O->SetNumberField(TEXT("x"), Position.X); O->SetNumberField(TEXT("y"), Position.Y);
        O->SetNumberField(TEXT("targetX"), Target.X); O->SetNumberField(TEXT("targetY"), Target.Y);
        if (bSave)
        {
            O->SetNumberField(TEXT("velocityX"), P.ScreenVelocity.X); O->SetNumberField(TEXT("velocityY"), P.ScreenVelocity.Y);
            O->SetNumberField(TEXT("damage"), P.Damage); O->SetNumberField(TEXT("frame"), P.Frame); O->SetNumberField(TEXT("age"), FMath::Max(0., B.SimulatedAt - P.CreatedAt));
        }
        else
        {
            const FVector2D Velocity = BYMChampionCombat::Grid(P.Frame == 4 ? (P.TargetPoint - P.ScreenPosition).GetSafeNormal() * 4. : P.ScreenVelocity) * SourceSimulationHz;
            O->SetNumberField(TEXT("velocityX"), Velocity.X); O->SetNumberField(TEXT("velocityY"), Velocity.Y);
        }
        Projectiles.Add(MakeShared<FJsonValueObject>(O));
    }
    Out->SetArrayField(TEXT("championProjectiles"), Projectiles);
    if (bSave) Out->SetNumberField(TEXT("championAccumulator"), B.ChampionAccumulator);
}

bool FBYMSimulation::FImpl::ReadChampionCombat(FBattle& B, const FObject& In, FString& Error) const
{
    auto Fail = [&](const TCHAR* Why) { Error = FString(TEXT("Invalid champion combat state: ")) + Why; return false; };
    if (In->HasField(TEXT("championLoot")))
        if (!ReadResources(Child(In, TEXT("championLoot")), B.ChampionLoot)
            || !Integer(In, TEXT("championLootSequence"), 0, 999999999, B.ChampionLootSequence)) return Fail(TEXT("harvest totals or resource choice clock"));
    TSet<FString> Champions;
    auto ValidChampion = [&](const FTroop& T, bool Defending)
    {
        if (!IsChampionTroop(T)) return true;
        const FYard* Owner = FindYard(T.ChampionOwner);
        const FChampion* Champion = Owner ? FindChampion(*Owner, T.ChampionId) : nullptr;
        const FString Key = T.ChampionOwner + TEXT(":") + T.ChampionId;
        if (!Champion || Champion->bFrozen || Champion->Type != T.Type || (!T.bRetreated && (Champion->Level != T.Level || Champion->Bonus != T.ChampionFoodBonus))
            || T.bChampionDefending != Defending || T.ChampionOwner != (Defending ? B.Defender : B.Attacker)
            || (Defending && IsMapSite(B.Defender)) || Champions.Contains(Key)
            || T.HP < 0 || T.HP > UnitStats(T).HP || (!T.bRetreated && FMath::Abs(Champion->HP - T.HP) > .000001)
            || T.ChampionCooldownTicks > (T.Type == TEXT("G3") ? 8 : 56) || T.LabLevel != 0) return false;
        for (const auto& Pair : Battles) if (!T.bRetreated && Pair.Value.Id != B.Id)
        {
            auto Same = [&](const FTroop& Other) { return !Other.bRetreated && Other.ChampionOwner == T.ChampionOwner && Other.ChampionId == T.ChampionId; };
            if (Pair.Value.Troops.ContainsByPredicate(Same) || Pair.Value.Defenders.ContainsByPredicate(Same)) return false;
        }
        Champions.Add(Key); return true;
    };
    for (const FTroop& T : B.Troops) if (!ValidChampion(T, false)) return Fail(TEXT("attacking champion ownership or identity"));
    for (const FBunkerDefender& T : B.Defenders) if (!ValidChampion(T, true) || (IsChampionTroop(T) && (!T.Bunker.IsEmpty() || T.bReturned)))
        return Fail(TEXT("defending champion ownership or identity"));
    B.ChampionAccumulator = Number(In, TEXT("championAccumulator"));
    if (B.ChampionAccumulator < 0 || B.ChampionAccumulator >= BYMChampionCombat::Step + .00000001) return Fail(TEXT("source accumulator"));
    const FArray& Projectiles = Array(In, TEXT("championProjectiles"));
    if (Projectiles.Num() > BYMChampionCombat::MaximumProjectiles) return Fail(TEXT("projectile bound"));
    TSet<FString> Ids;
    for (const auto& Value : Projectiles)
    {
        if (!Value || Value->Type != EJson::Object) return Fail(TEXT("projectile object"));
        const FObject O = Value->AsObject(); FChampionProjectile P;
        P.Id = Str(O, TEXT("id")); P.Source = Str(O, TEXT("source")); P.Target = Str(O, TEXT("target"));
        P.bDefending = Flag(O, TEXT("defending")); P.bBuilding = Flag(O, TEXT("building"));
        P.ScreenPosition = FVector2D(Number(O, TEXT("x")), Number(O, TEXT("y")));
        P.ScreenVelocity = FVector2D(Number(O, TEXT("velocityX")), Number(O, TEXT("velocityY")));
        P.TargetPoint = FVector2D(Number(O, TEXT("targetX")), Number(O, TEXT("targetY")));
        P.Damage = Number(O, TEXT("damage"), -1); const double Age = Number(O, TEXT("age"), -1); P.CreatedAt = B.SimulatedAt - Age;
        bool SourceDefending = false; const FTroop* Source = FindLabUnit(B, P.Source, &SourceDefending);
        if (P.Id.IsEmpty() || P.Id.Len() > 128 || Ids.Contains(P.Id) || P.Target.IsEmpty() || Str(O, TEXT("kind")) != TEXT("fomor")
            || !Source || !IsChampionTroop(*Source) || Source->Type != TEXT("G3") || SourceDefending != P.bDefending || (P.bDefending && P.bBuilding)
            || P.Damage < 0 || P.Damage > ResourceLimit || Age < 0 || Age > 60
            || !Integer(O, TEXT("frame"), 4, 1800, P.Frame) || P.ScreenVelocity.Size() > 4.000001
            || FMath::Abs(P.ScreenPosition.X) > 40000 || FMath::Abs(P.ScreenPosition.Y) > 40000
            || FMath::Abs(P.TargetPoint.X) > 40000 || FMath::Abs(P.TargetPoint.Y) > 40000) return Fail(TEXT("projectile motion or authority"));
        if (P.bBuilding)
        { const FYard* Yard = FindYard(B.Defender); const FBuilding* Target = Yard ? FindBuilding(*Yard, P.Target) : nullptr; if (!Target || !IsCombatObjective(*Target)) return Fail(TEXT("building target")); }
        else
        { bool TargetDefending = false; const FTroop* Target = FindLabUnit(B, P.Target, &TargetDefending); if (!Target || TargetDefending == P.bDefending) return Fail(TEXT("hostile unit target")); }
        Ids.Add(P.Id); B.ChampionProjectiles.Add(MoveTemp(P));
    }
    auto ValidAura = [&](const FTroop& T, bool Defending)
    {
        if (T.ChampionAuraSource.IsEmpty()) return true;
        bool SourceDefending = false; const FTroop* Source = FindLabUnit(B, T.ChampionAuraSource, &SourceDefending);
        return Source && Source->Id != T.Id && IsChampionTroop(*Source) && Source->Type == TEXT("G3") && SourceDefending == Defending
            && Source->HP > 0 && !Source->bRetreated && !Source->bRetreating && FMath::Abs(T.ChampionAuraArmor - ChampionBuffForTroop(*Source)) < .000001;
    };
    for (const FTroop& T : B.Troops) if (!ValidAura(T, false)) return Fail(TEXT("friendly aura source"));
    for (const FBunkerDefender& T : B.Defenders) if (!ValidAura(T, true)) return Fail(TEXT("defender aura source"));
    return true;
}
