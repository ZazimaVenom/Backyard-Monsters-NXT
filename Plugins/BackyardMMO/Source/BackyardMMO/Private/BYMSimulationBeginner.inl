// Permanent starter rivals use original costs, housing, repairs and battles.
// Selection is independent of save ordering and spreads each rounded-up quota
// across the active, sorted population without reshuffling an existing prefix.
int64 FBYMSimulation::FImpl::BeginnerBaseValue() const
{
    int64 Total = 0;
    for (const int32 Type : {14, 15, 5, 6, 13, 8, 1, 2, 3, 4, 20})
    {
        const FBuildingDef* D = Buildings.Find(Type);
        if (D && !D->Levels.IsEmpty()) Total = BYMExperience::Add(Total,
            BYMExperience::Add(D->Levels[0].SourceSeconds, SourceResourceCost(D->Levels[0])));
    }
    return BYMExperience::RetainBaseValue(0, Total);
}

bool FBYMSimulation::FImpl::ValidBeginnerProfile(const FYard& Y) const
{
    if (!Y.bBot || Y.BeginnerVersion != 1 || Y.Buildings.Num() != 11
        || Y.EarnedExperience != 0 || Y.BaseValue != BeginnerBaseValue()
        || Y.ExpansionLevel != 0 || Y.PackingLevel != 0 || Y.PurchasedWorkers != 0
        || Y.MonsterLevels.Num() != 1 || Y.MonsterLevels.FindRef(TEXT("C1")) != 1
        || !Y.MonsterUnlock.Type.IsEmpty() || !Y.MonsterResearch.IsEmpty()
        || Y.InfernoPortalLevel != 0 || Y.InfernoDescentCompleted != 0 || InfernoYards.Contains(Y.Id)
        || !Y.ChaosLevels.IsEmpty() || !Y.ChaosStock.IsEmpty() || !Y.ChaosResearch.Type.IsEmpty() || !Y.ChaosProduction.Type.IsEmpty()
        || !Y.MonsterPowers.IsEmpty() || !Y.LabResearch.Type.IsEmpty() || !Y.Champions.IsEmpty()
        || !Y.JuicerJourneys.IsEmpty() || !Y.JuicerActivity.IsEmpty()
        || !Y.MissionGrants.IsEmpty() || !Y.MissionGiftTotals.IsEmpty()
        || Y.ProductionOverdriveExpires > Now || MapParticipant(Y.Id)) return false;
    for (const double Expiry : Y.HatcheryOverdriveExpires) if (Expiry > Now) return false;
    for (const double Expiry : Y.StoreBoostExpires) if (Expiry > Now) return false;
    for (const int32 Type : {14, 15, 5, 6, 13, 8, 1, 2, 3, 4, 20}) if (CountOf(Y, Type) != 1) return false;
    for (const FBuilding& B : Y.Buildings)
        if (B.Level != 1 || B.TargetLevel != 1 || B.Fortification != 0 || HasWork(B)
            || B.WorkRemaining != 0. || !B.JobId.IsEmpty() || !B.Garrison.IsEmpty()) return false;
    for (const FWorker& Worker : Y.Workers) if (!Worker.Kind.IsEmpty()) return false;
    for (const FYard::FMushroom& Mushroom : Y.Mushrooms) if (Mushroom.bPicking) return false;
    for (const auto& Mission : Y.MissionStates) if (Mission.Value == 2) return false;
    const FMonsterDef* Pokey = Monsters.Find(TEXT("C1"));
    if (!Pokey) return false;
    // Existing creatures survive damage to Housing. Validation must use its
    // attained starter capacity, not the HP-gated live hatching capacity.
    const FBuildingDef* HousingDefinition = Buildings.Find(15);
    if (!HousingDefinition || HousingDefinition->Levels.IsEmpty()) return false;
    const int32 Capacity = static_cast<int32>(HousingDefinition->Levels[0].Capacity) / MonsterStats(*Pokey, 1).Housing;
    for (const auto& Stock : Y.Army)
        if (Stock.Key != TEXT("C1") || Stock.Value < 0 || Stock.Value > Capacity) return false;
    for (const FTraining& Training : Y.Queue)
    {
        const FBuilding* Hatchery = FindBuilding(Y, Training.Building);
        if (Training.Type != TEXT("C1") || Training.PriceScale != 1 || !Hatchery || Hatchery->Type != 13) return false;
    }
    if (const TArray<FString>* Owned = MapOwned.Find(Y.Id)) for (const FString& Id : *Owned)
        if (const FMapCell* Cell = MapCells.Find(Id)) if (Cell->Kind != 101) return false;
    return true;
}

bool FBYMSimulation::FImpl::BeginnerMigrationBusy(const FString& Id) const
{
    if (Busy(Id) || Busy(InfernoYardId(Id))) return true;
    for (const auto& Entry : Battles) if (Entry.Value.InfernoOwner == Id) return true;
    // Territory defense settles against its owning main yard, not its site ID.
    for (const auto& Entry : Battles)
        if (const FMapCell* Cell = MapCells.Find(Entry.Value.MapCellId)) if (Cell->Owner == Id) return true;
    return false;
}

void FBYMSimulation::FImpl::NormalizeBeginnerRival(FYard& Y)
{
    if (!Y.bBot || !BeginnerRivals.Contains(Y.Id) || BeginnerMigrationBusy(Y.Id)) return;
    if (ValidBeginnerProfile(Y)) { PendingBeginnerRivals.Remove(Y.Id); return; }

    // Build a complete legal profile before replacing anything. NewYard uses
    // the same original starter buildings and identity-specific layout planner.
    FYard Starter = NewYard(Y.Id, Y.Name, true);
    if (Starter.Buildings.Num() != 11) return;
    Starter.BeginnerVersion = 1;
    Starter.MonsterLevels.Empty(); Starter.MonsterLevels.Add(TEXT("C1"), 1);
    Starter.RP = Y.RP; Starter.Wins = Y.Wins; Starter.Losses = Y.Losses;
    Starter.ShieldUntil = Y.ShieldUntil;
    const bool bPaidProtection=Y.StoreBoostExpires[0]>Now || Y.StoreBoostExpires[1]>Now || Y.StoreBoostExpires[2]>Now;
    const double DamageShieldSeconds=FMath::Clamp(static_cast<double>(GetDefault<UBYMSettings>()->ShieldSeconds),0.,31536000.);
    // Purchased multi-day protection would undermine this starter population.
    // Keep short protection that cannot be distinguished from the configured
    // post-invasion shield; a prior purchase record alone must not remove it.
    if (bPaidProtection && Starter.ShieldUntil>Now+DamageShieldSeconds) Starter.ShieldUntil=0.;
    if (FMapCell* Home=MapCellForYard(Y.Id)) if (Home->Kind==101 && Home->Owner==Y.Id) Home->ShieldUntil=Starter.ShieldUntil;
    Starter.Shiny = Y.Shiny; Starter.Log = Y.Log;
    Starter.Decisions = Y.Decisions; Starter.NextDecision = Y.NextDecision;

    // Abandon only this rival's non-home territory. Keep its map home, human
    // ownership, surrounding neutral defenses and everyone's bookmarks intact.
    bool bOwnershipChanged = false;
    if (const TArray<FString>* Owned = MapOwned.Find(Y.Id))
    {
        const TArray<FString> Territory = *Owned;
        for (const FString& Id : Territory) if (FMapCell* Cell = MapCells.Find(Id))
        {
            if (Cell->Owner != Y.Id || Cell->Kind == 101) continue;
            Cell->Owner.Reset(); Cell->ShieldUntil = 0.; ++Cell->Revision;
            if (FYard* Site = Yards.Find(Cell->YardId)) Site->ShieldUntil = 0.;
            MapDirtySites.Add(Cell->Id); bOwnershipChanged = true;
        }
    }
    if (bOwnershipChanged) ReindexMapOwners();
    if (FMapPlayer* Player = MapPlayers.Find(Y.Id))
    { Player->bEntered = false; Player->ProductionAt = Now; Player->ProductionFraction = 0.; }
    const int64 Capacity = Storage(Starter);
    for (int32 Resource = 0; Resource < 4; ++Resource) Starter.Resource[Resource] = FMath::Clamp<int64>(Y.Resource[Resource], 0, Capacity);
    const FMonsterDef* Pokey = Monsters.Find(TEXT("C1"));
    const int32 PokeyCount = Pokey ? FMath::Clamp(Y.Army.FindRef(TEXT("C1")), 0, Housing(Starter) / MonsterStats(*Pokey, 1).Housing) : 0;
    if (PokeyCount > 0) Starter.Army.Add(TEXT("C1"), PokeyCount);
    Starter.EarnedExperience = 0; Starter.BaseValue = BeginnerBaseValue();
    ResetInfernoMapOwner(Y.Id);
    ResetCarnageOwner(Y.Id);
    InfernoYards.Remove(Y.Id);
    TArray<FString> InfernoKeys; InfernoSites.GetKeys(InfernoKeys);
    for (const FString& Key : InfernoKeys) if (InfernoSites.FindChecked(Key).OwnerId == Y.Id) InfernoSites.Remove(Key);
    Y = MoveTemp(Starter);
    PendingBeginnerRivals.Remove(Y.Id);
}

void FBYMSimulation::FImpl::RefreshBeginnerRivals(bool bForce)
{
    const int32 Population = FMath::Min(BotIds.Num(), FMath::Clamp(GetDefault<UBYMSettings>()->RivalBotCount, 0, 10000));
    const int32 Percent = FMath::Clamp(GetDefault<UBYMSettings>()->BeginnerRivalPercent, 0, 100);
    if (!bForce && Population == BeginnerPopulation && Percent == BeginnerPercent) return;
    BeginnerPopulation = Population; BeginnerPercent = Percent;
    BeginnerRivals.Empty(); PendingBeginnerRivals.Empty();
    for (int32 Index = 0; Index < Population; ++Index)
    {
        const int32 Before = (Index * Percent + 99) / 100;
        const int32 After = ((Index + 1) * Percent + 99) / 100;
        if (After > Before) BeginnerRivals.Add(BotIds[Index]);
    }
    // A saved marker is not authority: verify the entire profile on startup or
    // re-entry after a settings change before advertising a beginner target.
    for (const FString& Id : BeginnerRivals) if (FYard* Yard = Yards.Find(Id))
        if (!ValidBeginnerProfile(*Yard)) PendingBeginnerRivals.Add(Id);
    BeginnerMigrationCheckAt = 0.;
    FinishPendingBeginnerMigrations();
}

void FBYMSimulation::FImpl::FinishPendingBeginnerMigrations()
{
    if (PendingBeginnerRivals.IsEmpty() || Now < BeginnerMigrationCheckAt) return;
    BeginnerMigrationCheckAt = Now + 1.;
    TArray<FString> Pending;
    for (const FString& Id : PendingBeginnerRivals) Pending.Add(Id);
    Pending.Sort();
    for (const FString& Id : Pending) if (FYard* Yard = Yards.Find(Id))
        if (!BeginnerMigrationBusy(Id)) NormalizeBeginnerRival(*Yard);
}

FString FBYMSimulation::FImpl::BeginnerCommandReason(const FYard& Y, const FString& Op, const FObject& Params) const
{
    if (!BeginnerRivals.Contains(Y.Id)) return FString();
    if (PendingBeginnerRivals.Contains(Y.Id))
    {
        if (Op == TEXT("inspect") || Op == TEXT("retreat") || (Battles.Contains(Y.Id)
            && (Op == TEXT("deploy") || Op == TEXT("catapultArm") || Op == TEXT("catapultFire") || Op == TEXT("catapultCancel")))) return FString();
        return TEXT("This rival will enter the beginner population after its current battle finishes.");
    }
    if (!IsBeginnerRival(Y)) return TEXT("This beginner rival is waiting for its starter profile.");
    if (Op == TEXT("inspect") || Op == TEXT("collect") || Op == TEXT("repair")
        || Op == TEXT("retreat") || Op == TEXT("cancelTraining")) return FString();
    if (Op == TEXT("train") || Op == TEXT("deploy"))
        return Str(Params, TEXT("type")) == TEXT("C1") ? FString() : FString(TEXT("Beginner rivals only train and deploy level-one Pokeys."));
    if (Op == TEXT("invade"))
    {
        const FYard* Target = Yards.Find(Str(Params, TEXT("target")));
        if (Target && !IsMapSite(Target->Id) && AttainedLevel(*Target, 14) <= 2
            && !MapParticipant(Target->Id) && (!Target->bBot || ActiveBot(Target->Id))) return FString();
        return TEXT("Beginner rivals attack active starter backyards up to Town Hall level two.");
    }
    return TEXT("Beginner rivals stay at starter strength: collect, repair, train Pokeys and invade.");
}

void FBYMSimulation::FImpl::BeginnerBotAction(FYard& Y)
{
    Advance(Y);
    auto Command = [&](const TCHAR* Operation, const FObject& Params)
    { FObject Response; Decode(Execute(Y.Id, Operation, Params), Response); return Flag(Response, TEXT("ok")); };
    auto DeployPokeys = [&]()
    {
        FBattle* Battle = Battles.Find(Y.Id); if (!Battle) return;
        const FYard* Target = Yards.Find(Battle->Defender); const FMonsterDef* Pokey = Monsters.Find(TEXT("C1"));
        if (!Target || !Pokey) return;
        const int32 Space = static_cast<int32>(FMath::Max<int64>(0, FlingerCapacity(Y) - FlingerUsed(*Battle)) / MonsterStats(*Pokey, 1).Housing);
        const int32 Count = FMath::Min3(Y.Army.FindRef(TEXT("C1")), Space, FMath::Min(100, TroopLimit() - Battle->Deployed));
        if (Count <= 0) return;
        FObject Params = Obj(); Params->SetStringField(TEXT("type"), TEXT("C1")); Params->SetNumberField(TEXT("count"), Count);
        const bool bNorth = (GetTypeHash(Y.Id) + Y.Decisions) % 2 == 0;
        Params->SetNumberField(TEXT("x"), YardMinX(*Target) + (bNorth ? YardWidth(*Target) / 2 : 1));
        Params->SetNumberField(TEXT("y"), YardMinY(*Target) + (bNorth ? 1 : YardHeight(*Target) / 2));
        Params->SetNumberField(TEXT("acceptedShieldUntil"),Y.ShieldUntil);
        Command(TEXT("deploy"), Params);
    };
    if (Battles.Contains(Y.Id)) { DeployPokeys(); return; }
    if (UnderAttack(Y.Id)) return;
    ++Y.Decisions;
    Command(TEXT("collect"), Obj());
    for (const FBuilding& Building : Y.Buildings)
        if (const FLevel* Level = Stats(Building)) if (Building.HP < Level->HP && !Building.bRepairing)
        {
            FObject Params = Obj(); Params->SetStringField(TEXT("building"), Building.Id);
            if (Command(TEXT("repair"), Params)) return;
        }
    const FMonsterDef* Pokey = Monsters.Find(TEXT("C1")); if (!Pokey) return;
    const int32 PokeyHousing = MonsterStats(*Pokey, 1).Housing;
    if (Y.Army.FindRef(TEXT("C1")) * PokeyHousing >= 100 && Y.Decisions % 3 == 0 && Battles.Num() < BattleLimit())
    {
        const int32 Start = YardIds.IsEmpty() ? 0 : static_cast<int32>((GetTypeHash(Y.Id) + static_cast<uint32>(Y.Decisions) * 104729U) % static_cast<uint32>(YardIds.Num()));
        for (int32 Index = 0; Index < FMath::Min(24, YardIds.Num()); ++Index)
        {
            const FYard* Target = Yards.Find(YardIds[(Start + Index * 37) % YardIds.Num()]);
            if (!Target || Target->Id == Y.Id || Busy(Target->Id) || Target->ShieldUntil > Now
                || IsMapSite(Target->Id) || AttainedLevel(*Target, 14) > 2 || MapParticipant(Target->Id)
                || (Target->bBot && !ActiveBot(Target->Id))) continue;
            FObject Params = Obj(); Params->SetStringField(TEXT("target"), Target->Id); Params->SetNumberField(TEXT("acceptedShieldUntil"),Y.ShieldUntil);
            if (Command(TEXT("invade"), Params)) { DeployPokeys(); return; }
        }
    }
    // Paid queue, actual Goo and normal Hatchery timing. Avoid filling waiting
    // groups beyond housing merely because the ordinary player API allows it.
    const int32 Room = FMath::Max(0, Housing(Y) / PokeyHousing - Y.Army.FindRef(TEXT("C1")) - QueuedMonsters(Y));
    const int32 Count = FMath::Min3(5, Room, MaxTrainCount(Y, *Pokey));
    if (Count > 0)
    { FObject Params = Obj(); Params->SetStringField(TEXT("type"), TEXT("C1")); Params->SetNumberField(TEXT("count"), Count); Command(TEXT("train"), Params); }
}
