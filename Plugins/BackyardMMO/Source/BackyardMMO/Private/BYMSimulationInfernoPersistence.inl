// Optional, host-local world extension. Full secondary yards use the same
// strict native yard reader; authored camps retain only mutable source state.
FObject FBYMSimulation::FImpl::InfernoSaveJSON() const
{
    FObject Result = Obj(); Result->SetNumberField(TEXT("schema"), 1);
    FArray Owned, Sites, Raiders; TArray<FString> Keys; InfernoYards.GetKeys(Keys); Keys.Sort();
    for (const FString& Key : Keys)
    {
        const FYard& Yard = InfernoYards.FindChecked(Key); FObject O = YardJSON(Yard, true);
        O->SetBoolField(TEXT("inferno"), true); O->SetStringField(TEXT("ownerId"), Key);
        if (FObject Economy = Child(O, TEXT("economy"))) Economy->SetNumberField(TEXT("shiny"), 0);
        Owned.Add(MakeShared<FJsonValueObject>(O));
    }
    InfernoSites.GetKeys(Keys); Keys.Sort();
    for (const FString& Key : Keys)
    {
        const FYard& Yard = InfernoSites.FindChecked(Key); const FYard* Owner = Yards.Find(Yard.OwnerId); if (!Owner) continue;
        FObject O = Obj(); O->SetStringField(TEXT("id"), Yard.Id); O->SetStringField(TEXT("owner"), Yard.OwnerId);
        O->SetNumberField(TEXT("stage"), Owner->InfernoDescentCompleted + 1); O->SetNumberField(TEXT("lastEconomy"), Yard.LastEconomy);
        O->SetObjectField(TEXT("resources"), ResourceObject(Yard.Resource));
        FObject Army = Obj(); for (const auto& Pair : Yard.Army) Army->SetNumberField(Pair.Key, Pair.Value); O->SetObjectField(TEXT("army"), Army);
        FArray BuildingStates;
        for (const FBuilding& B : Yard.Buildings)
        {
            FObject State = Obj(); State->SetStringField(TEXT("id"), B.Id); State->SetNumberField(TEXT("hp"), B.HP);
            State->SetNumberField(TEXT("stored"), B.Stored); State->SetNumberField(TEXT("productionRemaining"), B.ProductionRemaining);
            State->SetBoolField(TEXT("repairing"), B.bRepairing); BuildingStates.Add(MakeShared<FJsonValueObject>(State));
        }
        O->SetArrayField(TEXT("buildings"), BuildingStates); Sites.Add(MakeShared<FJsonValueObject>(O));
    }
    InfernoRaiders.GetKeys(Keys); Keys.Sort();
    for (const FString& Key : Keys)
    {
        const FYard& Yard = InfernoRaiders.FindChecked(Key); const FBattle* Battle = Battles.Find(Key); if (!Battle || Battle->InfernoKind != 2) continue;
        FObject O = Obj(); O->SetStringField(TEXT("id"), Key); O->SetStringField(TEXT("owner"), Yard.OwnerId);
        O->SetNumberField(TEXT("stage"), Battle->InfernoStage); Raiders.Add(MakeShared<FJsonValueObject>(O));
    }
    Result->SetArrayField(TEXT("yards"), Owned); Result->SetArrayField(TEXT("sites"), Sites); Result->SetArrayField(TEXT("raiders"), Raiders);
    return Result;
}

bool FBYMSimulation::FImpl::ReadInfernoSave(const FObject& Saved, FString& Error)
{
    auto Fail = [&Error](const TCHAR* Reason) { Error = FString(TEXT("Invalid Inferno world save: ")) + Reason + TEXT(". Original save has been preserved."); return false; };
    InfernoYards.Empty(); InfernoSites.Empty(); InfernoRaiders.Empty();
    if (!Saved->HasField(TEXT("inferno")))
    {
        for (const auto& Pair : Yards) if (Pair.Value.InfernoDescentCompleted == 13) return Fail(TEXT("unlocked owner is missing its secondary yard"));
        return true;
    }
    const FObject Root = Child(Saved, TEXT("inferno"));
    const FArray *Owned = nullptr, *Sites = nullptr, *Raiders = nullptr;
    if (!Root || Number(Root, TEXT("schema")) != 1 || !Root->TryGetArrayField(TEXT("yards"), Owned)
        || !Root->TryGetArrayField(TEXT("sites"), Sites) || !Root->TryGetArrayField(TEXT("raiders"), Raiders)
        || !Owned || !Sites || !Raiders || Owned->Num() > Yards.Num() || Sites->Num() > Yards.Num() || Raiders->Num() > 100)
        return Fail(TEXT("missing or oversized secondary collections"));
    for (const auto& Value : *Owned)
    {
        const FObject O = Value.IsValid() && Value->Type == EJson::Object ? Value->AsObject() : FObject();
        const FString OwnerId = Str(O, TEXT("ownerId")); const FYard* Owner = Yards.Find(OwnerId);
        bool bDomain = false; FYard Yard; Yard.bInferno = true; Yard.OwnerId = OwnerId;
        if (!Owner || IsMapSite(OwnerId) || Owner->InfernoPortalLevel != 5 || Owner->InfernoDescentCompleted != 13
            || !O->TryGetBoolField(TEXT("inferno"), bDomain) || !bDomain || Str(O, TEXT("id")) != InfernoYardId(OwnerId)
            || InfernoYards.Contains(OwnerId)) return Fail(TEXT("invalid or duplicate Inferno owner identity"));
        if (!ReadYard(O, Yard, 5, Error)) return false;
        if (Yard.bBot != Owner->bBot || Yard.RP != 0 || Yard.Wins || Yard.Losses || Yard.PurchasedWorkers || Yard.Shiny != 0
            || !Yard.Champions.IsEmpty() || Yard.InfernoPortalLevel || Yard.InfernoDescentCompleted)
            return Fail(TEXT("secondary yard duplicates an account, ranking, hired worker or Shiny wallet"));
        InfernoYards.Add(OwnerId, MoveTemp(Yard));
    }
    for (const auto& Pair : Yards)
        if (Pair.Value.InfernoDescentCompleted == 13 && !InfernoYards.Contains(Pair.Key)) return Fail(TEXT("unlocked owner is missing its secondary yard"));
    TSet<FString> CampOwners;
    for (const auto& Value : *Sites)
    {
        const FObject O = Value.IsValid() && Value->Type == EJson::Object ? Value->AsObject() : FObject();
        const FString OwnerId = Str(O, TEXT("owner")); const FYard* Owner = Yards.Find(OwnerId); int32 Stage = 0;
        if (!Owner || !Integer(O, TEXT("stage"), 1, 13, Stage) || Owner->InfernoPortalLevel != 5
            || Owner->InfernoDescentCompleted + 1 != Stage || CampOwners.Contains(OwnerId)
            || Str(O, TEXT("id")) != BYMInfernoState::SiteId(OwnerId, Stage)) return Fail(TEXT("invalid or duplicate Descent camp identity"));
        FYard Yard = CreateInfernoSite(*Owner, Stage); const FArray* BuildingArray = nullptr;
        if (!O->TryGetArrayField(TEXT("buildings"), BuildingArray) || !BuildingArray || BuildingArray->Num() != Yard.Buildings.Num()
            || !ReadResources(Child(O, TEXT("resources")), Yard.Resource)) return Fail(TEXT("incomplete Descent camp state"));
        Yard.LastEconomy = Number(O, TEXT("lastEconomy"), -1);
        if (!FMath::IsFinite(Yard.LastEconomy) || Yard.LastEconomy < 0 || Yard.LastEconomy > Now + 86400) return Fail(TEXT("invalid Descent timestamp"));
        const FObject Template = InfernoTemplates.FindChecked(Stage), TemplateResources = Child(Template, TEXT("resources"));
        for (int32 I = 0; I < 4; ++I)
            if (Yard.Resource[I] > static_cast<int64>(Number(TemplateResources, *FString::Printf(TEXT("r%d"), I + 1)))) return Fail(TEXT("Descent resources exceed the authored camp"));
        TSet<FString> Seen;
        for (const auto& BV : *BuildingArray)
        {
            const FObject BO = BV.IsValid() && BV->Type == EJson::Object ? BV->AsObject() : FObject(); const FString Id = Str(BO, TEXT("id"));
            FBuilding* B = FindBuilding(Yard, Id); if (!B || Seen.Contains(Id)) return Fail(TEXT("unknown or duplicate source camp building"));
            const FLevel* Level = Stats(*B); double HP = 0, Stored = 0, Remaining = 0; bool bRepairing = false;
            if (!Level || !BO->TryGetNumberField(TEXT("hp"), HP) || !FMath::IsFinite(HP) || HP < 0 || HP > Level->HP
                || !BO->TryGetNumberField(TEXT("stored"), Stored) || !FMath::IsFinite(Stored) || Stored < 0 || Stored > Level->Capacity
                || !BO->TryGetNumberField(TEXT("productionRemaining"), Remaining) || !FMath::IsFinite(Remaining) || Remaining < 0 || Remaining > 31536000
                || !BO->TryGetBoolField(TEXT("repairing"), bRepairing) || bRepairing) return Fail(TEXT("invalid source camp building state"));
            B->HP = HP; B->Stored = Stored; B->ProductionRemaining = Remaining; Seen.Add(Id);
        }
        const FObject Army = Child(O, TEXT("army")), OriginalArmy = Child(Template, TEXT("monsters"));
        if (!Army || Army->Values.Num() > 8) return Fail(TEXT("invalid Descent defending army"));
        Yard.Army.Empty();
        for (const auto& Entry : Army->Values)
        {
            const FString Type(*Entry.Key); int32 Count = 0; const int32 OriginalCount = static_cast<int32>(Number(OriginalArmy, *Entry.Key));
            if (!Type.StartsWith(TEXT("IC")) || !Monsters.Contains(Type) || !Integer(Army, *Type, 0, OriginalCount, Count))
                return Fail(TEXT("Descent defenders exceed the authored army"));
            if (Count > 0) Yard.Army.Add(Type, Count);
        }
        CampOwners.Add(OwnerId); const FString YardId = Yard.Id; InfernoSites.Add(YardId, MoveTemp(Yard));
    }
    for (const auto& Value : *Raiders)
    {
        const FObject O = Value.IsValid() && Value->Type == EJson::Object ? Value->AsObject() : FObject();
        const FString OwnerId = Str(O, TEXT("owner")); const FYard* Owner = Yards.Find(OwnerId); int32 Stage = 0;
        const FString Id = BYMInfernoState::RaiderId(OwnerId);
        if (!Owner || !Integer(O, TEXT("stage"), 1, 5, Stage) || Stage != Owner->InfernoPortalLevel
            || Str(O, TEXT("id")) != Id || InfernoRaiders.Contains(Id)) return Fail(TEXT("invalid or duplicate emergence raider"));
        FYard Raider; Raider.Id = Id; Raider.OwnerId = OwnerId; Raider.Name = TEXT("Moloch's emergence"); Raider.LastEconomy = Now;
        for (int32 I = 1; I <= 8; ++I) Raider.MonsterLevels.Add(TEXT("IC") + FString::FromInt(I), 1);
        InfernoRaiders.Add(Id, MoveTemp(Raider));
    }
    return true;
}

bool FBYMSimulation::FImpl::ValidateInfernoSaveAssociations(FString& Error) const
{
    for (const auto& Pair : InfernoRaiders)
    {
        const FBattle* Battle = Battles.Find(Pair.Key);
        if (!Battle || Battle->InfernoKind != 2 || Battle->Attacker != Pair.Key
            || Battle->InfernoOwner != Pair.Value.OwnerId || Battle->Defender != Pair.Value.OwnerId)
        {
            Error = TEXT("Invalid Inferno world save: emergence raider has no matching active battle. Original save has been preserved.");
            return false;
        }
    }
    return true;
}

void FBYMSimulation::FImpl::WriteInfernoBattle(const FBattle& Battle, const FObject& Object) const
{
    if (Battle.InfernoKind == 0) return;
    FObject O = Obj(); O->SetNumberField(TEXT("schema"), 1); O->SetNumberField(TEXT("kind"), Battle.InfernoKind);
    O->SetNumberField(TEXT("stage"), Battle.InfernoStage); O->SetStringField(TEXT("owner"), Battle.InfernoOwner);
    O->SetBoolField(TEXT("hallAliveAtStart"), Battle.bInfernoHallAliveAtStart); O->SetNumberField(TEXT("waveStrength"), Battle.InfernoWaveStrength);
    O->SetNumberField(TEXT("waveLevel"), Battle.InfernoWaveLevel); O->SetNumberField(TEXT("wavePoints"), static_cast<double>(Battle.InfernoWavePoints));
    Object->SetObjectField(TEXT("infernoBattle"), O);
}
bool FBYMSimulation::FImpl::ReadInfernoBattle(FBattle& Battle, const FObject& Object, FString& Error) const
{
    if (!Object->HasField(TEXT("infernoBattle"))) return true;
    const FObject O = Child(Object, TEXT("infernoBattle")); double Points = 0;
    if (!O || Number(O, TEXT("schema")) != 1 || !Integer(O, TEXT("kind"), 1, 2, Battle.InfernoKind)
        || !Integer(O, TEXT("stage"), 1, Battle.InfernoKind == 1 ? 13 : 5, Battle.InfernoStage)
        || !O->TryGetStringField(TEXT("owner"), Battle.InfernoOwner) || Battle.InfernoOwner.IsEmpty()
        || !O->TryGetBoolField(TEXT("hallAliveAtStart"), Battle.bInfernoHallAliveAtStart)
        || !O->TryGetNumberField(TEXT("waveStrength"), Battle.InfernoWaveStrength) || !FMath::IsFinite(Battle.InfernoWaveStrength)
        || !Integer(O, TEXT("waveLevel"), 0, 100, Battle.InfernoWaveLevel)
        || !O->TryGetNumberField(TEXT("wavePoints"), Points) || !BYMExperience::IsValidSavedPoints(Points))
    { Error = TEXT("Invalid saved Inferno battle metadata. Original save has been preserved."); return false; }
    Battle.InfernoWavePoints = static_cast<int64>(Points);
    if ((Battle.InfernoKind == 1 && (Battle.InfernoWaveStrength != 1 || Battle.InfernoWaveLevel || Battle.InfernoWavePoints || !Battle.bInfernoHallAliveAtStart))
        || (Battle.InfernoKind == 2 && (Battle.InfernoWaveStrength != BYMInfernoState::WaveStrength(Battle.InfernoWavePoints)
            || Battle.InfernoWaveLevel < 1 || Battle.bInfernoHallAliveAtStart)))
    { Error = TEXT("Inconsistent saved Inferno battle metadata. Original save has been preserved."); return false; }
    return true;
}
bool FBYMSimulation::FImpl::ValidateInfernoBattle(const FBattle& Battle, FString& Error) const
{
    auto Fail = [&Error](const TCHAR* Message) { Error = FString(TEXT("Invalid Inferno battle: ")) + Message + TEXT(". Original save has been preserved."); return false; };
    const bool bInfernoIdentity = Battle.Attacker.StartsWith(TEXT("emergence:")) || Battle.Defender.StartsWith(TEXT("descent:"));
    if (Battle.InfernoKind == 0) return bInfernoIdentity ? Fail(TEXT("missing campaign identity")) : true;
    const FYard* Owner = Yards.Find(Battle.InfernoOwner);
    if (!Owner || !Battle.MapCellId.IsEmpty()) return Fail(TEXT("invalid campaign owner"));
    if (Battle.InfernoKind == 1)
    {
        if (Owner->InfernoPortalLevel != 5 || Owner->InfernoDescentCompleted + 1 != Battle.InfernoStage || Battle.Attacker != Owner->Id
            || Battle.Defender != BYMInfernoState::SiteId(Owner->Id, Battle.InfernoStage) || !InfernoSites.Contains(Battle.Defender))
            return Fail(TEXT("Descent progress and battle do not agree"));
    }
    else
    {
        if (Battle.Attacker != BYMInfernoState::RaiderId(Owner->Id) || Battle.Defender != Owner->Id
            || Battle.InfernoStage != Owner->InfernoPortalLevel || !InfernoRaiders.Contains(Battle.Attacker)
            || Battle.CatapultUsed || Battle.CatapultLevel || !Battle.Chaos.Id.IsEmpty()) return Fail(TEXT("emergence ownership or unsupported weapon"));
        const FObject Emergence = Child(InfernoRules, TEXT("emergence"));
        const FArray& Waves = Array(Emergence, TEXT("waves"));
        if (!Waves.IsValidIndex(Battle.InfernoStage - 1)) return Fail(TEXT("emergence wave is unavailable"));
        TMap<FString, int32> Expected, Actual;
        const FObject Wave = Waves[Battle.InfernoStage - 1]->AsObject();
        for (const auto& Value : Array(Wave, TEXT("groups")))
        {
            const FObject Group = Value->AsObject(), Count = Child(Group, TEXT("count")); const FString Type = Str(Group, TEXT("monster"));
            const double Raw = Number(Count, TEXT("coefficient")) * BYMInfernoState::WaveScale(Battle.InfernoWaveLevel);
            Expected.FindOrAdd(Type) += Str(Count, TEXT("round")) == TEXT("ceil") ? FMath::CeilToInt(Raw) : static_cast<int32>(FMath::FloorToDouble(Raw));
        }
        for (const FTroop& Unit : Battle.Troops)
        {
            const FMonsterDef* Monster = Monsters.Find(Unit.Type);
            if (!Monster || Unit.Level != 1 || !Expected.Contains(Unit.Type) || Unit.HP > MonsterStats(*Monster, 1).HP * Battle.InfernoWaveStrength + .000001)
                return Fail(TEXT("emergence troop does not match its original wave"));
            ++Actual.FindOrAdd(Unit.Type);
        }
        for (const auto& Pair : Expected) if (Actual.FindRef(Pair.Key) != Pair.Value) return Fail(TEXT("incomplete or duplicated emergence wave"));
    }
    return true;
}
