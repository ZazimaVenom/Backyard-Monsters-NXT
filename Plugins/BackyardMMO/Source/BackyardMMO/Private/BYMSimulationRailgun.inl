bool FBYMSimulation::FImpl::LoadRailgunRules(FString& Error)
{
    auto Fail = [&](const TCHAR* Why) { Error = FString(TEXT("Invalid original Railgun rules: ")) + Why; return false; };
    const auto Plugin = IPluginManager::Get().FindPlugin(TEXT("BackyardMMO")); FString Text; FObject Root;
    if (!Plugin || !FFileHelper::LoadFileToString(Text, *FPaths::Combine(Plugin->GetContentDir(), TEXT("Data/railgun-rules.json")))
        || !Decode(Text, Root)) return Fail(TEXT("missing data"));
    int32 Schema = 0; const FBuildingDef* Definition = Buildings.Find(BYMRailgunRules::BuildingType);
    if (!Integer(Root, TEXT("schema"), 1, 1, Schema) || Number(Root, TEXT("buildingType")) != BYMRailgunRules::BuildingType
        || Number(Root, TEXT("sourceSimulationHz")) != BYMRailgunRules::SourceHz || Number(Root, TEXT("sourcePixelsPerNativeCell")) != BYMRailgunRules::PixelsPerCell
        || !Definition || Definition->Type != TEXT("tower") || Definition->Cells != 4 || Definition->TargetFlyerMode != 0 || Definition->Levels.Num() != 8)
        return Fail(TEXT("catalog identity, clock or targeting"));
    const FArray* Quantities = nullptr; const FArray* Levels = nullptr;
    if (!Root->TryGetArrayField(TEXT("quantityByTownHall"), Quantities) || !Quantities || Quantities->Num() != Definition->Quantities.Num()
        || !Root->TryGetArrayField(TEXT("levels"), Levels) || !Levels || Levels->Num() != 8) return Fail(TEXT("levels or quantities"));
    for (int32 Index = 0; Index < Quantities->Num(); ++Index)
        if (!(*Quantities)[Index] || (*Quantities)[Index]->Type != EJson::Number
            || (*Quantities)[Index]->AsNumber() != Definition->Quantities[Index]) return Fail(TEXT("catalog quantities"));
    for (int32 Index = 0; Index < Levels->Num(); ++Index)
    {
        const auto& Value = (*Levels)[Index]; if (!Value || Value->Type != EJson::Object) return Fail(TEXT("level object"));
        const FObject Entry = Value->AsObject(); const FLevel& Level = Definition->Levels[Index]; int64 Cost[4] = {};
        if (Number(Entry, TEXT("level")) != Index + 1 || !ReadResources(Child(Entry, TEXT("cost")), Cost)
            || Number(Entry, TEXT("hp")) != Level.HP || Number(Entry, TEXT("damage")) != Level.Damage
            || Number(Entry, TEXT("rangePixels")) != Level.Range * BYMRailgunRules::PixelsPerCell
            || Number(Entry, TEXT("buildSeconds")) != Level.Seconds || Number(Entry, TEXT("repairSeconds")) != Level.RepairSeconds
            || Number(Entry, TEXT("rateTicks")) != BYMRailgunRules::RateTicks || Number(Entry, TEXT("initialCooldownTicks")) != BYMRailgunRules::RateTicks
            || Number(Entry, TEXT("shotCooldownTicks")) != BYMRailgunRules::RateTicks * 2
            || FMath::Abs(Number(Entry, TEXT("attackIntervalSeconds")) - Level.AttackInterval) > .000000001)
            return Fail(TEXT("catalog level or source interval"));
        for (int32 Resource = 0; Resource < 4; ++Resource) if (Cost[Resource] != Level.Cost[Resource]) return Fail(TEXT("catalog costs"));
    }
    const FObject Combat = Child(Root, TEXT("combatRules"));
    if (!Combat || Number(Combat, TEXT("acquisitionTargetMode"), 1) != 0 || Number(Combat, TEXT("beamTargetMode")) != -1
        || Number(Combat, TEXT("reacquireTicks")) != BYMRailgunRules::ReacquireTicks || Number(Combat, TEXT("crowdedThreshold")) != 150
        || Number(Combat, TEXT("crowdedDivisor")) != 15 || Number(Combat, TEXT("beamLengthISOPixels")) != BYMRailgunRules::BeamLength
        || Number(Combat, TEXT("candidateRadiusCartesianPixels")) != 1600 || Number(Combat, TEXT("hitRadiusISOPixels")) != BYMRailgunRules::HitRadius
        || Number(Combat, TEXT("beamSegmentISOPixels")) != 32 || Number(Combat, TEXT("beamSegments")) != 50
        || Number(Combat, TEXT("damageHealthBase")) != .5 || Number(Combat, TEXT("damageHealthScale")) != .5
        || Flag(Combat, TEXT("tangentHits"), true) || Flag(Combat, TEXT("damageUsesIntegerTruncation"), true)
        || Flag(Combat, TEXT("flyingVictims"), true) || Flag(Combat, TEXT("beamBlockedByBuildings"), true)
        || !Flag(Combat, TEXT("primaryTargetMustBeVisible")) || !Flag(Combat, TEXT("beamGroundInvisibleEligible")) || !Flag(Combat, TEXT("defendersExcluded")))
        return Fail(TEXT("source beam semantics"));
    auto OffsetMatches = [&](const TCHAR* Key, double X, double Y)
    {
        const FArray* Offset = nullptr;
        return Combat->TryGetArrayField(Key, Offset) && Offset && Offset->Num() == 2 && (*Offset)[0] && (*Offset)[1]
            && (*Offset)[0]->Type == EJson::Number && (*Offset)[1]->Type == EJson::Number
            && (*Offset)[0]->AsNumber() == X && (*Offset)[1]->AsNumber() == Y;
    };
    return OffsetMatches(TEXT("acquisitionISOOffset"), 0, 35) && OffsetMatches(TEXT("retainedTargetCartesianOffset"), 0, 0)
        && OffsetMatches(TEXT("aimCartesianOffset"), 35, 35) && OffsetMatches(TEXT("muzzleISOOffset"), 0, 15)
        ? true : Fail(TEXT("source coordinate origins"));
}

FObject FBYMSimulation::FImpl::RailgunJSON(int32 Level, double HP) const
{
    FObject Out = Obj(); const FBuildingDef* Definition = Buildings.Find(BYMRailgunRules::BuildingType);
    if (!Definition || !Definition->Levels.IsValidIndex(Level - 1)) return Out;
    const FLevel& LevelStats = Definition->Levels[Level - 1];
    Out->SetNumberField(TEXT("level"), Level); Out->SetNumberField(TEXT("maxLevel"), Definition->Levels.Num());
    Out->SetNumberField(TEXT("baseDamage"), LevelStats.Damage);
    Out->SetNumberField(TEXT("healthScaledDamage"), BYMRailgunRules::HealthDamage(LevelStats.Damage, HP < 0 ? LevelStats.HP : HP, LevelStats.HP));
    Out->SetNumberField(TEXT("acquisitionRangePixels"), LevelStats.Range * BYMRailgunRules::PixelsPerCell);
    Out->SetNumberField(TEXT("beamLengthPixels"), BYMRailgunRules::BeamLength); Out->SetNumberField(TEXT("beamRadiusPixels"), BYMRailgunRules::HitRadius);
    Out->SetNumberField(TEXT("attackIntervalSeconds"), BYMRailgunRules::RateTicks * 2. / BYMRailgunRules::SourceHz);
    Out->SetNumberField(TEXT("initialAimDelaySeconds"), BYMRailgunRules::RateTicks / BYMRailgunRules::SourceHz);
    Out->SetNumberField(TEXT("reacquireDelaySeconds"), BYMRailgunRules::ReacquireTicks / BYMRailgunRules::SourceHz);
    return Out;
}

bool FBYMSimulation::FImpl::TickRailgun(FBattle& Battle, FYard& Yard, FBuilding& Building, double Step)
{
    if (Building.Type != BYMRailgunRules::BuildingType) return false;
    const FLevel* LevelStats = this->Stats(Building);
    // Original BTOWER.canAttack pauses the source clock while building work or
    // destruction prevents firing. Ordinary ongoing repairs do not block it.
    if (!LevelStats || Building.HP <= 0 || Building.Level <= 0 || HasWork(Building)) return true;
    FRailgunState& State = Battle.Railguns.FindOrAdd(Building.Id);
    if (State.Level != Building.Level) { State.Level = Building.Level; State.FireTicks = BYMRailgunRules::RateTicks; }
    const FVector2D AnchorGrid(Building.X, Building.Y), Anchor = BYMRailgunRules::GridToISO(AnchorGrid);
    auto VisibleGround = [&](const FTroop& Troop)
    {
        const FMonsterDef* Monster = Monsters.Find(Troop.Type);
        return Monster && UnitGroundTarget(Troop) && LabTargetable(Troop)
            && !(Troop.Type == TEXT("C13") && Troop.State == TEXT("moving"));
    };
    auto FindTarget = [&]() -> FTroop*
    { return Battle.Troops.FindByPredicate([&](const FTroop& Troop) { return Troop.Id == State.Target; }); };
    auto Acquire = [&]()
    {
        State.Target.Reset(); State.bHasTargets = false;
        double Closest = LevelStats->Range * LevelStats->Range * BYMRailgunRules::PixelsPerCell * BYMRailgunRules::PixelsPerCell;
        const FVector2D Search = Anchor + FVector2D(0, 35);
        for (const FTroop& Troop : Battle.Troops) if (VisibleGround(Troop))
        {
            const double Distance = BYMRailgunRules::DistanceSquared(Search, BYMRailgunRules::GridToISO(Troop.Position));
            if (Distance < Closest) { Closest = Distance; State.Target = Troop.Id; State.bHasTargets = true; }
        }
        int32 LiveCreeps = 0;
        for (const FTroop& Troop : Battle.Troops) if (Troop.HP > 0 && !Troop.bRetreated) ++LiveCreeps;
        // Source CREEPS._creepCount tracks attackers; Bunker units are spawned
        // through CREATURES and do not increase this acquisition delay.
        State.FireTicks = BYMRailgunRules::ReacquireTicks + (LiveCreeps > 150 ? LiveCreeps / 15 : 0);
    };
    State.Accumulator += Step;
    while (State.Accumulator + .000000001 >= BYMRailgunRules::SourceStep)
    {
        State.Accumulator = FMath::Max(0., State.Accumulator - BYMRailgunRules::SourceStep);
        if (--State.FireTicks <= 0)
        {
            State.FireTicks += BYMRailgunRules::RateTicks * 2;
            FTroop* Target = FindTarget();
            const bool InRange = Target && BYMRailgunRules::DistanceSquared(Anchor, BYMRailgunRules::GridToISO(Target->Position), true)
                < LevelStats->Range * LevelStats->Range * BYMRailgunRules::PixelsPerCell * BYMRailgunRules::PixelsPerCell;
            // BTOWER.targetInRange ignores the return from Point.add; retaining
            // the original art anchor here is deliberate, unlike acquisition.
            if (!State.bHasTargets || !InRange || !Target || !VisibleGround(*Target)) Acquire();
            else FireRailgun(Battle, Building, *Target);
        }
        if (State.bHasTargets)
            if (const FTroop* Target = FindTarget())
            {
                State.AimFrame = BYMRailgunRules::AimFrame(AnchorGrid, Target->Position);
                FDefenseVisual& Visual = Battle.DefenseVisuals.FindOrAdd(Building.Id);
                Visual.Target = Target->Id; Visual.Facing = (Target->Position - (AnchorGrid + FVector2D(1.75, 1.75))).GetSafeNormal();
            }
    }
    return true;
}

void FBYMSimulation::FImpl::FireRailgun(FBattle& Battle, FBuilding& Building, FTroop& Target)
{
    const FLevel* LevelStats = this->Stats(Building); if (!LevelStats) return;
    if (ChaosJarShot(Battle,Building,Target.Id,Target.Position)) return;
    const FVector2D AnchorGrid(Building.X, Building.Y), TargetGrid = Target.Position;
    const FVector2D Muzzle = BYMRailgunRules::GridToISO(AnchorGrid) + FVector2D(0, 15);
    const FVector2D End = BYMRailgunRules::BeamEnd(Muzzle, BYMRailgunRules::GridToISO(TargetGrid));
    // Unlike ordinary tower Fire bodies, BUILDING118 does not truncate damage.
    const double Raw = BYMRailgunRules::HealthDamage(LevelStats->Damage, Building.HP, LevelStats->HP) * DamageMultiplier() * MapTowerBonus(Battle) * StoreTowerDamage(Battle, Building.Type, Battle.SimulatedAt);
    double Total = 0;
    for (FTroop& Victim : Battle.Troops)
    {
        const FMonsterDef* Monster = Monsters.Find(Victim.Type);
        if (!Monster || !UnitGroundTarget(Victim) || !LabTargetable(Victim, true)) continue;
        const FVector2D Point = BYMRailgunRules::GridToISO(Victim.Position);
        if (BYMRailgunRules::DistanceSquared(Muzzle, Point) >= 1600. * 1600.
            || !BYMRailgunRules::LineIntersectsCircle(Muzzle, End, Point)) continue;
        const double Damage = FMath::Min(Victim.HP, CatapultDamage(Victim, Raw, Battle.SimulatedAt));
        Victim.HP = FMath::Max(0., Victim.HP - Damage); Total += Damage;
        if (Victim.HP <= 0)
        { Victim.State = TEXT("dead"); CombatEvent(Battle, TEXT("troopDied"), Building.Id, Victim.Id, AnchorGrid, Victim.Position, Victim.Type, Building, true, Damage); }
    }
    FDefenseVisual& Visual = Battle.DefenseVisuals.FindOrAdd(Building.Id);
    Visual.Target = Target.Id; Visual.LastAttackAt = Battle.SimulatedAt; ++Visual.AttackSequence;
    CombatEvent(Battle, TEXT("railgunFire"), Building.Id, Target.Id, AnchorGrid, TargetGrid, Target.Type, Building, true, Total);
    const FObject Event = Battle.Events.Last(); const FVector2D MuzzleGrid = BYMRailgunRules::ISOToGrid(Muzzle), EndGrid = BYMRailgunRules::ISOToGrid(End);
    Event->SetNumberField(TEXT("muzzleX"), MuzzleGrid.X); Event->SetNumberField(TEXT("muzzleY"), MuzzleGrid.Y);
    Event->SetNumberField(TEXT("beamEndX"), EndGrid.X); Event->SetNumberField(TEXT("beamEndY"), EndGrid.Y);
}

bool FBYMSimulation::FImpl::BotRailgunAction(FYard& Yard)
{
    if (Yard.Decisions % 11 != 0 || IsBeginnerRival(Yard) || Busy(Yard.Id)) return false;
    const FBuildingDef* Definition = Buildings.Find(BYMRailgunRules::BuildingType); if (!Definition) return false;
    if (BuildReason(Yard, *Definition).IsEmpty())
    {
        int32 X = 0, Y = 0;
        if (FreeSpot(Yard, Definition->Cells, X, Y, Definition->Id))
        {
            FObject Params = Obj(), Response; Params->SetNumberField(TEXT("type"), Definition->Id);
            Params->SetNumberField(TEXT("x"), X); Params->SetNumberField(TEXT("y"), Y);
            Decode(Execute(Yard.Id, TEXT("build"), Params), Response); if (Flag(Response, TEXT("ok"))) return true;
        }
    }
    // A bounded policy buys a real upgrade instead of granting AI levels.
    for (const FBuilding& Building : Yard.Buildings) if (Building.Type == BYMRailgunRules::BuildingType)
    {
        FObject Params = Obj(), Response; Params->SetStringField(TEXT("building"), Building.Id);
        Decode(Execute(Yard.Id, TEXT("upgrade"), Params), Response); if (Flag(Response, TEXT("ok"))) return true;
    }
    return false;
}
