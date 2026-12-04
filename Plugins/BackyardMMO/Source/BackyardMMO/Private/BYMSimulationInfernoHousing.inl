// HOUSINGBUNKER owns the Inferno army. It dispatches existing trained stock;
// these defenders are neither free reinforcements nor ordinary Bunker garrison.
void FBYMSimulation::FImpl::InitializeInfernoHousing(FBattle& Battle, const FYard& Yard)
{
    if (!Yard.bInferno) return;
    TArray<FString> Houses;
    for (const FBuilding& House : Yard.Buildings) if (House.Type == 128 && House.Level > 0)
    {
        Battle.InfernoHousing.FindOrAdd(House.Id);
        if (House.HP > 0) Houses.Add(House.Id);
    }
    if (Houses.IsEmpty()) return;
    Houses.Sort(); TArray<FString> Species; Yard.Army.GetKeys(Species); Species.Sort();
    TMap<FString, int32> Assigned; int32 AssignedCount = 0;
    for (const auto& House : Battle.InfernoHousing) for (const auto& Pair : House.Value.Residents)
    { Assigned.FindOrAdd(Pair.Key) += Pair.Value; AssignedCount += Pair.Value; }
    uint32 Seed = GetTypeHash(Battle.Id + FString::FromInt(AssignedCount));
    // HOUSING.Populate chooses a random surviving house for every creature.
    // Persist host-side assignments so reloading cannot move surviving stock.
    // Advance can finish an already queued Hatchery batch during defense. Give
    // only that newly trained stock a house; existing residents never move.
    for (const FString& Type : Species) for (int32 I = Assigned.FindRef(Type); I < Yard.Army.FindRef(Type); ++I)
    {
        Seed = Seed * 1664525u + 1013904223u;
        const int32 Index = static_cast<int32>((Seed >> 8) % static_cast<uint32>(Houses.Num()));
        ++Battle.InfernoHousing.FindChecked(Houses[Index]).Residents.FindOrAdd(Type);
    }
}

void FBYMSimulation::FImpl::RemoveInfernoHousingDefender(FBattle& Battle, FYard& Yard, FBunkerDefender& Unit)
{
    if (!Unit.bInfernoHousing || Unit.HP > 0 || Unit.bDeathHandled) return;
    Unit.bDeathHandled = true; Unit.bReturned = false; Unit.State = TEXT("dead"); Unit.Target.Reset(); Unit.Path.Reset();
    const int32 Left = FMath::Max(0, Yard.Army.FindRef(Unit.Type) - 1);
    if (Left > 0) Yard.Army.Add(Unit.Type, Left); else Yard.Army.Remove(Unit.Type);
    if (FBattle::FInfernoHousingState* House = Battle.InfernoHousing.Find(Unit.Bunker))
    {
        const int32 Residents = FMath::Max(0, House->Residents.FindRef(Unit.Type) - 1);
        if (Residents > 0) House->Residents.Add(Unit.Type, Residents); else House->Residents.Remove(Unit.Type);
    }
    FBuilding EventBuilding; if (const FBuilding* House = FindBuilding(Yard, Unit.Bunker)) EventBuilding = *House;
    CombatEvent(Battle, TEXT("troopDied"), Unit.Id, Unit.Id, Unit.Position, Unit.Position, Unit.Type, EventBuilding, false, 0);
}

void FBYMSimulation::FImpl::CleanupInfernoHousingResidents(FBattle& Battle, FYard& Yard)
{
    if (!Yard.bInferno) return;
    InitializeInfernoHousing(Battle, Yard);
    bool bLostHouse = false;
    for (const FBuilding& House : Yard.Buildings) if (House.Type == 128 && House.HP <= 0)
    {
        FBattle::FInfernoHousingState* Clock = Battle.InfernoHousing.Find(House.Id); if (!Clock) continue;
        bLostHouse |= !Clock->Residents.IsEmpty();
        for (FBunkerDefender& Unit : Battle.Defenders) if (Unit.bInfernoHousing && Unit.Bunker == House.Id && Unit.HP > 0)
        { Unit.HP = 0; RemoveInfernoHousingDefender(Battle, Yard, Unit); }
        for (const auto& Pair : Clock->Residents)
        {
            const int32 Left = FMath::Max(0, Yard.Army.FindRef(Pair.Key) - Pair.Value);
            if (Left > 0) Yard.Army.Add(Pair.Key, Left); else Yard.Army.Remove(Pair.Key);
        }
        Clock->Residents.Empty(); Clock->Targets.Reset(); Clock->AirTargets.Reset();
    }
    if (bLostHouse)
    {
        // HOUSING.Cull also removes surplus stock if destruction reduced total
        // housing below the surviving army's required space.
        TArray<FString> Species; Yard.Army.GetKeys(Species); Species.Sort();
        while (UsedHousing(Yard) > Housing(Yard))
        {
            bool bRemoved = false;
            for (const FString& Type : Species) if (Yard.Army.FindRef(Type) > 0)
            {
                for (auto& Pair : Battle.InfernoHousing) if (Pair.Value.Residents.FindRef(Type) > 0)
                {
                    FBunkerDefender* Unit = Battle.Defenders.FindByPredicate([&](const FBunkerDefender& Candidate)
                    { return Candidate.bInfernoHousing && Candidate.Bunker == Pair.Key && Candidate.Type == Type && Candidate.HP > 0; });
                    if (Unit) { Unit->HP = 0; RemoveInfernoHousingDefender(Battle, Yard, *Unit); }
                    else
                    {
                        const int32 Left = Yard.Army.FindRef(Type) - 1, Residents = Pair.Value.Residents.FindRef(Type) - 1;
                        if (Left > 0) Yard.Army.Add(Type, Left); else Yard.Army.Remove(Type);
                        if (Residents > 0) Pair.Value.Residents.Add(Type, Residents); else Pair.Value.Residents.Remove(Type);
                    }
                    bRemoved = true; break;
                }
            }
            if (!bRemoved) break;
        }
    }
}

void FBYMSimulation::FImpl::TickInfernoHousing(FBattle& Battle, FYard& Yard, double Step)
{
    if (!Yard.bInferno) return;
    CleanupInfernoHousingResidents(Battle, Yard);
    for (const FBuilding& House : Yard.Buildings) if (House.Type == 128 && House.Level > 0)
    {
        FBattle::FInfernoHousingState& Clock = Battle.InfernoHousing.FindOrAdd(House.Id);
        if (House.HP <= 0)
        {
            continue;
        }
        const FLevel* Level = Stats(House); if (!Level) continue;
        const FVector2D Origin = CombatCenter(House);
        Clock.TargetRefreshRemaining = FMath::Max(0., Clock.TargetRefreshRemaining - Step);
        bool bInvalid = Clock.Targets.IsEmpty() && Clock.AirTargets.IsEmpty();
        for (const FString& Id : Clock.Targets)
            if (!Battle.Troops.ContainsByPredicate([&](const FTroop& Unit) { return Unit.Id == Id && LabTargetable(Unit, true); })) bInvalid = true;
        for (const FString& Id : Clock.AirTargets)
            if (!Battle.Troops.ContainsByPredicate([&](const FTroop& Unit) { return Unit.Id == Id && LabTargetable(Unit, true); })) bInvalid = true;
        if (bInvalid)
        { Clock.Targets.Reset(); Clock.AirTargets.Reset(); Clock.TargetRefreshRemaining = FMath::Min(Clock.TargetRefreshRemaining, 10. / 40.); }
        if (!HasWork(House) && Clock.TargetRefreshRemaining <= .000001)
        {
            TArray<FTroop*> Ground, Air;
            const bool bCanAir = Clock.Residents.FindRef(TEXT("IC5")) > 0 || Clock.Residents.FindRef(TEXT("IC7")) > 0;
            for (FTroop& Unit : Battle.Troops) if (LabTargetable(Unit))
            {
                if (SourceGroundDistancePixels(Unit.Position, Origin) >= Level->Range * SourcePixelsPerCell) continue;
                if (UnitGroundTarget(Unit)) Ground.Add(&Unit);
                if (bCanAir && UnitAirTarget(Unit)) Air.Add(&Unit);
            }
            auto Nearer = [&](const FTroop& A, const FTroop& B) { return SourceGroundDistancePixels(A.Position, Origin) < SourceGroundDistancePixels(B.Position, Origin); };
            Ground.Sort(Nearer); Air.Sort(Nearer);
            // Original addTargetCreeps uses index <=3: four, not three, targets.
            if (Ground.Num() > 4) Ground.SetNum(4); if (Air.Num() > 4) Air.SetNum(4);
            Clock.Targets.Reset(); Clock.AirTargets.Reset();
            for (const FTroop* Unit : Ground) Clock.Targets.Add(Unit->Id);
            for (const FTroop* Unit : Air) Clock.AirTargets.Add(Unit->Id);
            Clock.TargetRefreshRemaining = Ground.IsEmpty() && Air.IsEmpty() ? 10. / 40. : 60. / 40.;
        }
        Clock.ReleaseRemaining -= Step;
        if (Clock.ReleaseRemaining > .000001) continue;
        Clock.ReleaseRemaining += 30. / 40.;
        if (Clock.Targets.IsEmpty() && Clock.AirTargets.IsEmpty()) continue;
        TArray<FString> Species; Clock.Residents.GetKeys(Species); Species.Sort();
        auto Dispatch = [&](const FString& Type, const FString& TargetId)
        {
            const FMonsterDef* Monster = Monsters.Find(Type); if (!Monster) return false;
            FTroop* Target = Battle.Troops.FindByPredicate([&](const FTroop& Unit) { return Unit.Id == TargetId && LabTargetable(Unit, true); }); if (!Target) return false;
            int32 Active = 0;
            for (const FBunkerDefender& Unit : Battle.Defenders) if (Unit.bInfernoHousing && Unit.Bunker == House.Id && Unit.Type == Type && Unit.HP > 0 && !Unit.bReturned) ++Active;
            if (Active >= Clock.Residents.FindRef(Type)) return false;
            FBunkerDefender* Unit = Battle.Defenders.FindByPredicate([&](const FBunkerDefender& Candidate)
            { return Candidate.bInfernoHousing && Candidate.Bunker == House.Id && Candidate.Type == Type && Candidate.HP > 0 && Candidate.bReturned; });
            if (!Unit)
            {
                if (Battle.Defenders.Num() >= 1024) return false;
                FBunkerDefender NewUnit; NewUnit.Id = NewId(); NewUnit.Type = Type; NewUnit.Bunker = House.Id; NewUnit.bInfernoHousing = true;
                NewUnit.Level = FMath::Max(1, MonsterLevel(Yard, Type)); NewUnit.HP = MonsterStats(*Monster, NewUnit.Level).HP;
                Battle.Defenders.Add(MoveTemp(NewUnit)); Unit = &Battle.Defenders.Last();
            }
            Unit->bReturned = false; Unit->bDeathHandled = false; Unit->Target = TargetId; Unit->TargetPosition = Target->Position;
            Unit->Position = BunkerDoorPoint(House, Target->Position); Unit->SpawnPosition = Unit->Position;
            Unit->Facing = (Target->Position - Unit->Position).GetSafeNormal(); Unit->State = TEXT("moving");
            Unit->AttackCooldown = 0; Unit->RetargetRemaining = 150. / 40.; Unit->Path.Reset(); Unit->RepathAt = 0; Unit->PathIndex = 0;
            Unit->bInfernoDefenseBurrow=BYMInfernoMonsterRules::DefenseBurrow(false,std::pow(ProjectedLength(Target->Position-Unit->Position)*20.,2));
            Unit->bInfernoBurrowed=false;Unit->InfernoJumpRemaining=0;Unit->InfernoEmergeRemaining=0;
            Unit->DeployedAt = Battle.SimulatedAt; return true;
        };
        for (const FString& AirTarget : Clock.AirTargets)
            for (const FString& Type : Species) if ((Type == TEXT("IC5") || Type == TEXT("IC7")) && Dispatch(Type, AirTarget)) break;
        if (!Clock.Targets.IsEmpty())
            for (const FString& Type : Species)
                for (int32 Count = 0; Count < Clock.Residents.FindRef(Type); ++Count) if (!Dispatch(Type, Clock.Targets[0])) break;
    }
    for (FBunkerDefender& Unit : Battle.Defenders) if (Unit.bInfernoHousing)
    {
        if (Unit.HP <= 0) { RemoveInfernoHousingDefender(Battle, Yard, Unit); continue; }
        if (Unit.bReturned) continue;
        if (ChaosLureDefender(Battle, Yard, Unit, Step)) continue;
        const FMonsterDef* Monster = Monsters.Find(Unit.Type); if (!Monster) continue;
        const FMonsterStats& StatsForUnit = MonsterStats(*Monster, Unit.Level);
        const bool bAir = Unit.Type == TEXT("IC5") || Unit.Type == TEXT("IC7");
        FBuilding* House = FindBuilding(Yard, Unit.Bunker);
        FTroop* Target = Battle.Troops.FindByPredicate([&](const FTroop& Candidate) { return Candidate.Id == Unit.Target && LabTargetable(Candidate, true) && (bAir || UnitGroundTarget(Candidate)); });
        Unit.RetargetRemaining = FMath::Max(0., Unit.RetargetRemaining - Step);
        const double Range = StatsForUnit.SourceRange > 0 ? StatsForUnit.Range : BYMBunkerRules::DefensiveMeleeRangePixels / SourcePixelsPerCell;
        const bool bContact = Target && ProjectedLength(Target->Position - Unit.Position) <= Range && ClearTroopSegment(Yard, Unit, Unit.Position, Target->Position, Unit.Bunker);
        if (!Target || (Unit.RetargetRemaining <= .000001 && !bContact))
        {
            Unit.RetargetRemaining = 150. / 40.; double Best = BYMBunkerRules::DefenseSearchRangePixels;
            for (FTroop& Candidate : Battle.Troops) if (LabTargetable(Candidate) && (Unit.Type!=TEXT("IC5")||Candidate.Type!=TEXT("C5")) && (bAir || UnitGroundTarget(Candidate)))
            {
                const double Distance = SourceGroundDistancePixels(Unit.Position, Candidate.Position);
                if (Distance < Best) { Target = &Candidate; Best = Distance; }
            }
            if (!Target && House)
                if (const FBattle::FInfernoHousingState* Clock = Battle.InfernoHousing.Find(House->Id))
                {
                    TArray<FString> Cached = Clock->Targets; if (bAir) for (const FString& Id : Clock->AirTargets) Cached.Add(Id);
                    for (const FString& Id : Cached)
                    { Target = Battle.Troops.FindByPredicate([&](const FTroop& Candidate) { return Candidate.Id == Id && LabTargetable(Candidate, true); }); if (Target) break; }
                }
        }
        if (!Target)
        {
            Unit.Target.Reset();
            if (House && House->HP > 0 && MoveToUnit(Unit, Yard, BunkerDoorPoint(*House, Unit.Position), .5,
                StatsForUnit.Speed * BYMBunkerRules::DefenderSpeedMultiplier, Step, Unit.Bunker, Battle.SimulatedAt))
            { Unit.bReturned = true; Unit.State = TEXT("returned"); Unit.Path.Reset(); }
            continue;
        }
        if (Unit.Target != Target->Id) { Unit.bInfernoDefenseBurrow=BYMInfernoMonsterRules::DefenseBurrow(!Unit.Target.IsEmpty(),std::pow(ProjectedLength(Target->Position-Unit.Position)*20.,2)); Unit.Target = Target->Id; Unit.Path.Reset(); Unit.RepathAt = 0; }
        if (!MoveToUnit(Unit, Yard, Target->Position, Range, StatsForUnit.Speed * BYMBunkerRules::DefenderSpeedMultiplier, Step, Unit.Bunker, Battle.SimulatedAt)) continue;
        Unit.State = TEXT("attacking"); const FVector2D Aim = Target->Position - Unit.Position;
        if (Aim.Size() > .0001) Unit.Facing = Aim.GetSafeNormal();
        if (Target->Type != TEXT("C5") && !BYMHealingRules::IsHealer(Target->Type) && Target->TargetCreep.IsEmpty())
        { Target->TargetCreep = Unit.Id; Target->Path.Reset(); Target->RepathAt = 0; }
        Unit.AttackCooldown = FMath::Max(0., Unit.AttackCooldown - Step); if (Unit.AttackCooldown > .000001) continue;
        Unit.AttackCooldown = LabAttackInterval(Unit,StatsForUnit,Battle.SimulatedAt); Unit.LastAttackAt = Battle.SimulatedAt; ++Unit.AttackSequence;
        if(LabLaunchAttack(Battle,Yard,Unit,true,Target->Id,false))continue;
        const double Strike = FMath::Max(0., StatsForUnit.Damage) * DamageMultiplier()*(StatsForUnit.TargetGroup==6?3.:1.);
        const double Damage = FMath::Min(Target->HP, CatapultDamage(*Target, Strike, Battle.SimulatedAt));
        Target->HP = FMath::Max(0., Target->HP - Damage); FBuilding EventBuilding; if (House) EventBuilding = *House;
        CombatEvent(Battle, TEXT("monsterAttack"), Unit.Id, Target->Id, Unit.Position, Target->Position, Unit.Type, EventBuilding, StatsForUnit.SourceRange > 0, Damage);
        if (Target->HP <= 0)
        { Target->State = TEXT("dead"); CombatEvent(Battle, TEXT("troopDied"), Unit.Id, Target->Id, Unit.Position, Target->Position, Target->Type, EventBuilding, false, Damage); Unit.Target.Reset(); }
    }
}

bool FBYMSimulation::FImpl::ReadInfernoHousingDefender(const FObject& O, FBattle& Battle, const FYard& Yard, TSet<FString>& TroopIds, FString& Error)
{
    auto Fail = [&Error]() { Error = TEXT("Invalid Inferno Housing defender. Original save has been preserved."); return false; };
    FBunkerDefender Unit; Unit.bInfernoHousing = true; Unit.Id = Str(O, TEXT("id")); Unit.Type = Str(O, TEXT("type")); Unit.Bunker = Str(O, TEXT("bunker")); Unit.Target = Str(O, TEXT("target"));
    const FBuilding* House = FindBuilding(Yard, Unit.Bunker); const FMonsterDef* Monster = Monsters.Find(Unit.Type);
    if (!Yard.bInferno || !House || House->Type != 128 || !House->bInferno || !Monster || !Unit.Type.StartsWith(TEXT("IC"))
        || Unit.Id.IsEmpty() || Unit.Id.Len() > 80 || TroopIds.Contains(Unit.Id) || !Integer(O, TEXT("level"), 1, MonsterLevel(Yard, Unit.Type), Unit.Level)
        || !O->TryGetNumberField(TEXT("hp"), Unit.HP) || !FMath::IsFinite(Unit.HP) || Unit.HP < 0 || Unit.HP > MonsterStats(*Monster, Unit.Level).HP
        || !O->TryGetNumberField(TEXT("x"), Unit.Position.X) || !O->TryGetNumberField(TEXT("y"), Unit.Position.Y)
        || !FMath::IsFinite(Unit.Position.X) || !FMath::IsFinite(Unit.Position.Y)
        || Unit.Position.X < YardMinX(Yard) || Unit.Position.X > YardMinX(Yard) + YardWidth(Yard)
        || Unit.Position.Y < YardMinY(Yard) || Unit.Position.Y > YardMinY(Yard) + YardHeight(Yard)
        || !O->TryGetBoolField(TEXT("returned"), Unit.bReturned) || !O->TryGetBoolField(TEXT("deathHandled"), Unit.bDeathHandled)
        || !O->TryGetNumberField(TEXT("attackCooldown"), Unit.AttackCooldown) || !FMath::IsFinite(Unit.AttackCooldown) || Unit.AttackCooldown < 0 || Unit.AttackCooldown > 60
        || !O->TryGetNumberField(TEXT("retargetRemaining"), Unit.RetargetRemaining) || !FMath::IsFinite(Unit.RetargetRemaining) || Unit.RetargetRemaining < 0 || Unit.RetargetRemaining > 150. / 40.
        || Unit.bDeathHandled != (Unit.HP <= 0) || (Unit.bReturned && Unit.HP <= 0) || !Str(O, TEXT("championId")).IsEmpty()) return Fail();
    if (!Unit.Target.IsEmpty() && !Battle.Troops.ContainsByPredicate([&](const FTroop& Target)
        { return Target.Id == Unit.Target && (UnitGroundTarget(Target) || Unit.Type == TEXT("IC5") || Unit.Type == TEXT("IC7")); })) return Fail();
    Unit.TargetPosition = Unit.Position; Unit.State = Unit.HP <= 0 ? TEXT("dead") : Unit.bReturned ? TEXT("returned") : TEXT("idle");
    TroopIds.Add(Unit.Id); Battle.Defenders.Add(MoveTemp(Unit)); return true;
}
void FBYMSimulation::FImpl::WriteInfernoHousing(const FBattle& Battle, const FObject& Object, bool bSave) const
{
    if (Battle.InfernoHousing.IsEmpty()) return;
    FArray States; TArray<FString> Keys; Battle.InfernoHousing.GetKeys(Keys); Keys.Sort();
    for (const FString& Key : Keys)
    {
        const FBattle::FInfernoHousingState& Clock = Battle.InfernoHousing.FindChecked(Key); FObject O = Obj(); O->SetStringField(TEXT("building"), Key);
        if (bSave)
        {
            O->SetNumberField(TEXT("releaseRemaining"), FMath::Max(0., Clock.ReleaseRemaining)); O->SetNumberField(TEXT("targetRefreshRemaining"), FMath::Max(0., Clock.TargetRefreshRemaining));
            FArray Ground, Air; for (const FString& Id : Clock.Targets) Ground.Add(MakeShared<FJsonValueString>(Id));
            for (const FString& Id : Clock.AirTargets) Air.Add(MakeShared<FJsonValueString>(Id)); O->SetArrayField(TEXT("targets"), Ground); O->SetArrayField(TEXT("airTargets"), Air);
            FObject Residents = Obj(); for (const auto& Pair : Clock.Residents) Residents->SetNumberField(Pair.Key, Pair.Value);
            O->SetObjectField(TEXT("residents"), Residents);
        }
        else
        {
            int32 Active = 0;
            for (const FBunkerDefender& Unit : Battle.Defenders)
                if (Unit.bInfernoHousing && Unit.Bunker == Key && Unit.HP > 0 && !Unit.bReturned) ++Active;
            O->SetNumberField(TEXT("active"), Active);
            O->SetStringField(TEXT("state"), Active > 0 ? TEXT("defending") : TEXT("idle"));
        }
        States.Add(MakeShared<FJsonValueObject>(O));
    }
    Object->SetArrayField(TEXT("infernoHousing"), States);
}
bool FBYMSimulation::FImpl::ReadInfernoHousing(FBattle& Battle, const FObject& Object, FString& Error) const
{
    auto Fail = [&Error]() { Error = TEXT("Invalid Inferno Housing release state. Original save has been preserved."); return false; };
    const FYard* Yard = FindYard(Battle.Defender); if (!Yard) return Fail();
    if (Object->HasField(TEXT("infernoHousing")))
    {
        const FArray* States = nullptr;
        if (!Object->TryGetArrayField(TEXT("infernoHousing"), States) || !States || States->Num() > 1000 || !Yard->bInferno) return Fail();
        for (const auto& Value : *States)
        {
            const FObject O = Value.IsValid() && Value->Type == EJson::Object ? Value->AsObject() : FObject(); const FString Id = Str(O, TEXT("building"));
            const FBuilding* House = FindBuilding(*Yard, Id); FBattle::FInfernoHousingState Clock;
            if (!O || !House || House->Type != 128 || Battle.InfernoHousing.Contains(Id)
                || !O->TryGetNumberField(TEXT("releaseRemaining"), Clock.ReleaseRemaining) || !FMath::IsFinite(Clock.ReleaseRemaining) || Clock.ReleaseRemaining < 0 || Clock.ReleaseRemaining > 30. / 40.
                || !O->TryGetNumberField(TEXT("targetRefreshRemaining"), Clock.TargetRefreshRemaining) || !FMath::IsFinite(Clock.TargetRefreshRemaining) || Clock.TargetRefreshRemaining < 0 || Clock.TargetRefreshRemaining > 60. / 40.) return Fail();
            const FObject Residents = Child(O, TEXT("residents"));
            if (!Residents || Residents->Values.Num() > 8) return Fail();
            for (const auto& Pair : Residents->Values)
            {
                const FString Type(*Pair.Key); int32 Count = 0;
                if (!Type.StartsWith(TEXT("IC")) || !Monsters.Contains(Type)
                    || !Integer(Residents, *Type, 1, Yard->Army.FindRef(Type), Count)) return Fail();
                Clock.Residents.Add(Type, Count);
            }
            for (int32 Category = 0; Category < 2; ++Category)
            {
                const FArray* Targets = nullptr; TArray<FString>& Dest = Category == 0 ? Clock.Targets : Clock.AirTargets;
                if (!O->TryGetArrayField(Category == 0 ? TEXT("targets") : TEXT("airTargets"), Targets) || !Targets || Targets->Num() > 4) return Fail();
                for (const auto& TargetValue : *Targets)
                {
                    if (!TargetValue || TargetValue->Type != EJson::String) return Fail(); const FString TargetId = TargetValue->AsString();
                    if (Dest.Contains(TargetId) || !Battle.Troops.ContainsByPredicate([&](const FTroop& Unit) { return Unit.Id == TargetId && (Category==1?UnitAirTarget(Unit):UnitGroundTarget(Unit)); })) return Fail();
                    Dest.Add(TargetId);
                }
            }
            Battle.InfernoHousing.Add(Id, MoveTemp(Clock));
        }
    }
    TMap<FString, int32> Residents;
    if (!Battle.InfernoHousing.IsEmpty())
    {
        for (const FBuilding& House : Yard->Buildings)
            if (House.Type == 128 && House.Level > 0 && !Battle.InfernoHousing.Contains(House.Id)) return Fail();
        for (const auto& House : Battle.InfernoHousing)
            for (const auto& Pair : House.Value.Residents) Residents.FindOrAdd(Pair.Key) += Pair.Value;
        for (const auto& Pair : Yard->Army) if (Residents.FindRef(Pair.Key) != Pair.Value) return Fail();
        for (const auto& Pair : Residents) if (Pair.Value != Yard->Army.FindRef(Pair.Key)) return Fail();
    }
    TMap<FString, int32> Living;
    for (const FBunkerDefender& Unit : Battle.Defenders) if (Unit.bInfernoHousing)
    {
        if (!Battle.InfernoHousing.Contains(Unit.Bunker)) return Fail();
        if (Unit.HP > 0)
        {
            const FString Key = Unit.Bunker + TEXT(":") + Unit.Type;
            if (++Living.FindOrAdd(Key) > Battle.InfernoHousing.FindChecked(Unit.Bunker).Residents.FindRef(Unit.Type)) return Fail();
        }
    }
    return true;
}
