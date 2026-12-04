void FBYMSimulation::FImpl::WriteRailguns(const FBattle& Battle, const FObject& Out) const
{
    FObject State = Obj(); State->SetNumberField(TEXT("version"), 1); FArray Entries;
    TArray<FString> Ids; Battle.Railguns.GetKeys(Ids); Ids.Sort();
    for (const FString& Id : Ids)
    {
        const FRailgunState& Railgun = Battle.Railguns.FindChecked(Id); FObject Entry = Obj();
        Entry->SetStringField(TEXT("building"), Id); Entry->SetNumberField(TEXT("level"), Railgun.Level);
        Entry->SetNumberField(TEXT("fireTicks"), Railgun.FireTicks); Entry->SetNumberField(TEXT("accumulator"), Railgun.Accumulator);
        Entry->SetStringField(TEXT("target"), Railgun.Target); Entry->SetBoolField(TEXT("hasTargets"), Railgun.bHasTargets);
        Entry->SetNumberField(TEXT("aimFrame"), Railgun.AimFrame); Entries.Add(MakeShared<FJsonValueObject>(Entry));
    }
    State->SetArrayField(TEXT("states"), Entries); Out->SetObjectField(TEXT("railgunState"), State);
}

bool FBYMSimulation::FImpl::ReadRailguns(FBattle& Battle, const FObject& In, FString& Error) const
{
    auto Fail = [&](const TCHAR* Why) { Error = FString(TEXT("Invalid saved Railgun state: ")) + Why; return false; };
    if (!In->HasField(TEXT("railgunState")))
    {
        // Authored Map Room sites already contained Railguns before their
        // dedicated source firing path existed. Preserve each legacy generic
        // cooldown's remaining time rather than resetting or firing for free.
        const FYard& Yard = *FindYard(Battle.Defender); TArray<FString> Migrated;
        for (const auto& Pair : Battle.DefenseCooldown)
        {
            const FBuilding* Building = FindBuilding(Yard, Pair.Key);
            if (!Building || Building->Type != BYMRailgunRules::BuildingType) continue;
            if (Building->Level <= 0 || !FMath::IsFinite(Pair.Value)
                || Pair.Value < 0 || Pair.Value > BYMRailgunRules::RateTicks * 2. / BYMRailgunRules::SourceHz + .000000001)
                return Fail(TEXT("legacy source cooldown"));
            FRailgunState State; State.Level = Building->Level;
            State.FireTicks = FMath::Clamp(FMath::CeilToInt(Pair.Value * BYMRailgunRules::SourceHz), 1, BYMRailgunRules::RateTicks * 2);
            State.Accumulator = Pair.Value > .000000001 ? FMath::Max(0., State.FireTicks / BYMRailgunRules::SourceHz - Pair.Value) : 0.;
            // Old saves did not retain the target. Once this preserved delay
            // expires, normal source acquisition still waits thirty ticks.
            Battle.Railguns.Add(Pair.Key, State); Migrated.Add(Pair.Key);
        }
        for (const FString& Id : Migrated) Battle.DefenseCooldown.Remove(Id);
        return true;
    }
    const FObject Root = Child(In, TEXT("railgunState")); const FArray* Entries = nullptr; int32 Version = 0;
    const FYard& Yard = *FindYard(Battle.Defender);
    if (!Root || !Integer(Root, TEXT("version"), 1, 1, Version) || !Root->TryGetArrayField(TEXT("states"), Entries)
        || !Entries || Entries->Num() > Yard.Buildings.Num()) return Fail(TEXT("header or bounded array"));
    for (const auto& Value : *Entries)
    {
        if (!Value || Value->Type != EJson::Object) return Fail(TEXT("state object"));
        const FObject Entry = Value->AsObject(); const FString Id = Str(Entry, TEXT("building"));
        const FBuilding* Building = FindBuilding(Yard, Id); FRailgunState State;
        State.Target = Str(Entry, TEXT("target"));
        if (!Building || Building->Type != BYMRailgunRules::BuildingType || Building->Level <= 0 || Battle.Railguns.Contains(Id)
            || !Integer(Entry, TEXT("level"), 1, 8, State.Level) || State.Level > Building->Level
            || !Integer(Entry, TEXT("fireTicks"), 1, BYMRailgunRules::RateTicks * 2, State.FireTicks)
            || !Integer(Entry, TEXT("aimFrame"), 0, 30, State.AimFrame) || !Entry->TryGetBoolField(TEXT("hasTargets"), State.bHasTargets)
            || !Entry->TryGetNumberField(TEXT("accumulator"), State.Accumulator) || !FMath::IsFinite(State.Accumulator)
            || State.Accumulator < 0 || State.Accumulator >= BYMRailgunRules::SourceStep
            || State.bHasTargets != !State.Target.IsEmpty() || Battle.DefenseCooldown.Contains(Id)) return Fail(TEXT("identity, source clock or target phase"));
        if (State.bHasTargets)
        {
            const FTroop* Target = Battle.Troops.FindByPredicate([&](const FTroop& Troop) { return Troop.Id == State.Target; });
            const FMonsterDef* Monster = Target ? Monsters.Find(Target->Type) : nullptr;
            if (!Target || !Monster || UnitFlying(*Target)) return Fail(TEXT("retained target ownership or type"));
        }
        Battle.Railguns.Add(Id, State);
        // Restore the turret direction, never a one-shot beam or sound. Events
        // have a fresh epoch on load and are deliberately not saved.
        FDefenseVisual& Visual = Battle.DefenseVisuals.FindOrAdd(Id); Visual.Target = State.Target;
        if (const FTroop* Target = Battle.Troops.FindByPredicate([&](const FTroop& Troop) { return Troop.Id == State.Target; }))
            Visual.Facing = (Target->Position - (FVector2D(Building->X, Building->Y) + FVector2D(1.75, 1.75))).GetSafeNormal();
    }
    for (const auto& Pair : Battle.DefenseCooldown)
        if (const FBuilding* Building = FindBuilding(Yard, Pair.Key))
            if (Building->Type == BYMRailgunRules::BuildingType) return Fail(TEXT("duplicate legacy Railgun clock"));
    return true;
}
