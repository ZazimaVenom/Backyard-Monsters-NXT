FObject FBYMSimulation::FImpl::InfernoWildMutableJSON(const FYard& Yard) const
{
    FObject O = Obj(); O->SetObjectField(TEXT("resources"), ResourceObject(Yard.Resource));
    FObject Army = Obj(); for (const auto& Pair : Yard.Army) Army->SetNumberField(Pair.Key, Pair.Value); O->SetObjectField(TEXT("army"), Army);
    const int32 TemplateId = BYMInfernoMap::TemplateFor(Yard.OwnerId, Yard.Id); const FObject* Template = InfernoWildTemplates.Find(TemplateId);
    TMap<FString, double> OriginalStored;
    if (Template) for (const auto& V : Array(*Template, TEXT("buildings")))
    { const FObject Source = V->AsObject(); OriginalStored.Add(TEXT("source-") + Str(Source, TEXT("id")), Number(Child(Source, TEXT("source")), TEXT("st"))); }
    FArray Changes;
    for (const FBuilding& B : Yard.Buildings)
    {
        const FLevel* L = Stats(B); if (!L) continue;
        const double Stored = B.Type >= 1 && B.Type <= 4 ? FMath::Clamp(OriginalStored.FindRef(B.Id), 0., L->Capacity) : 0.;
        if (B.HP == L->HP && B.Stored == Stored) continue;
        FObject State = Obj(); State->SetStringField(TEXT("id"), B.Id); State->SetNumberField(TEXT("hp"), B.HP); State->SetNumberField(TEXT("stored"), B.Stored);
        Changes.Add(MakeShared<FJsonValueObject>(State));
    }
    O->SetArrayField(TEXT("buildings"), Changes); return O;
}
bool FBYMSimulation::FImpl::ReadInfernoWildMutable(FYard& Yard, const FObject& O, FString& Error) const
{
    auto Fail = [&]() { Error = TEXT("Invalid personal Inferno camp damage or stock. Original save has been preserved."); return false; };
    if (!O) return Fail(); const FObject Army = Child(O, TEXT("army")); const FArray* Changes = nullptr;
    int64 Resource[4]; if (!ReadResources(Child(O, TEXT("resources")), Resource) || !Army || Army->Values.Num() > 8
        || !O->TryGetArrayField(TEXT("buildings"), Changes) || !Changes || Changes->Num() > Yard.Buildings.Num()) return Fail();
    for (int32 I = 0; I < 4; ++I) { if (Resource[I] > Yard.Resource[I]) return Fail(); Yard.Resource[I] = Resource[I]; }
    TMap<FString, int32> Stock;
    for (const auto& Pair : Army->Values)
    {
        const FString Type(*Pair.Key); int32 Count = 0;
        if (!Yard.Army.Contains(Type) || !Integer(Army, *Type, 0, Yard.Army.FindRef(Type), Count)) return Fail();
        if (Count > 0) Stock.Add(Type, Count);
    }
    Yard.Army = MoveTemp(Stock); TSet<FString> Seen;
    for (const auto& Value : *Changes)
    {
        const FObject State = Value.IsValid() && Value->Type == EJson::Object ? Value->AsObject() : FObject();
        const FString Id = Str(State, TEXT("id")); FBuilding* B = Yard.Buildings.FindByPredicate([&](const FBuilding& Building) { return Building.Id == Id; }); double HP = 0, Stored = 0;
        if (!B || Seen.Contains(Id) || !State->TryGetNumberField(TEXT("hp"), HP) || !FMath::IsFinite(HP) || HP < 0 || HP > B->HP
            || !State->TryGetNumberField(TEXT("stored"), Stored) || !FMath::IsFinite(Stored) || Stored < 0 || Stored > B->Stored) return Fail();
        B->HP = HP; B->Stored = Stored; Seen.Add(Id);
    }
    return true;
}

FObject FBYMSimulation::FImpl::InfernoMapSaveJSON() const
{
    FObject O = Obj(); O->SetNumberField(TEXT("schema"), 1); FArray Camps, Neighbours;
    TArray<FString> Keys; InfernoWildStates.GetKeys(Keys); Keys.Sort();
    for (const FString& Id : Keys)
    {
        const FInfernoWildState& S = InfernoWildStates.FindChecked(Id); FObject C = Obj();
        C->SetStringField(TEXT("id"), Id); C->SetStringField(TEXT("owner"), S.Owner); C->SetNumberField(TEXT("templateId"), S.TemplateId);
        C->SetNumberField(TEXT("generation"), S.Generation); C->SetNumberField(TEXT("destroyedAt"), S.DestroyedAt);
        const FYard* Loaded = InfernoWildYards.Find(Id);
        if (Loaded) C->SetObjectField(TEXT("state"), InfernoWildMutableJSON(*Loaded)); else if (S.Mutable) C->SetObjectField(TEXT("state"), S.Mutable);
        Camps.Add(MakeShared<FJsonValueObject>(C));
    }
    InfernoNeighbourStates.GetKeys(Keys); Keys.Sort();
    for (const FString& Id : Keys)
    {
        const FInfernoNeighbourState& S = InfernoNeighbourStates.FindChecked(Id); FObject N = Obj(); N->SetStringField(TEXT("owner"), Id);
        N->SetNumberField(TEXT("lastRefreshAt"), S.LastRefreshAt); N->SetNumberField(TEXT("lastActiveAt"), S.LastActiveAt); N->SetBoolField(TEXT("activityKnown"), S.bActivityKnown);
        N->SetNumberField(TEXT("nextRefresh"), S.NextRefresh); FArray Ids; TArray<FString> Sorted; for (const FString& Peer : S.Neighbours) Sorted.Add(Peer); Sorted.Sort();
        for (const FString& Peer : Sorted) Ids.Add(MakeShared<FJsonValueString>(Peer)); N->SetArrayField(TEXT("neighbours"), Ids);
        FObject Attacks = Obj(), Retaliations = Obj();
        for (const auto& Pair : S.AttacksTo) Attacks->SetNumberField(Pair.Key, Pair.Value);
        for (const auto& Pair : S.Retaliations) Retaliations->SetNumberField(Pair.Key, Pair.Value);
        N->SetObjectField(TEXT("attacksTo"), Attacks); N->SetObjectField(TEXT("retaliations"), Retaliations);
        FObject Today = Obj(), Last = Obj(), Linked = Obj();
        for (const auto& Pair : S.AttacksToday) Today->SetNumberField(Pair.Key, Pair.Value);
        for (const auto& Pair : S.LastAttackAt) Last->SetNumberField(Pair.Key, Pair.Value);
        for (const auto& Pair : S.LinkedAt) Linked->SetNumberField(Pair.Key, Pair.Value);
        N->SetObjectField(TEXT("attacksToday"), Today); N->SetObjectField(TEXT("lastAttackAt"), Last); N->SetObjectField(TEXT("linkedAt"), Linked);
        Neighbours.Add(MakeShared<FJsonValueObject>(N));
    }
    O->SetArrayField(TEXT("camps"), Camps); O->SetArrayField(TEXT("neighbours"), Neighbours); return O;
}
bool FBYMSimulation::FImpl::ReadInfernoMapSave(const FObject& Saved, FString& Error)
{
    InfernoWildYards.Empty(); InfernoWildStates.Empty(); InfernoNeighbourStates.Empty();
    if (!Saved->HasField(TEXT("infernoMap"))) return true;
    auto Fail = [&]() { Error = TEXT("Invalid Inferno neighbour-map save. Original save has been preserved."); return false; };
    const FObject O = Child(Saved, TEXT("infernoMap")); const FArray *Camps = nullptr, *Neighbours = nullptr;
    if (!O || Number(O, TEXT("schema")) != 1 || !O->TryGetArrayField(TEXT("camps"), Camps) || !Camps
        || !O->TryGetArrayField(TEXT("neighbours"), Neighbours) || !Neighbours || Camps->Num() > InfernoYards.Num() * 21 || Neighbours->Num() > InfernoYards.Num()) return Fail();
    TSet<FString> Active;
    for (const auto& Value : Array(Saved, TEXT("battles")))
    { if (!Value.IsValid() || Value->Type != EJson::Object) return Fail(); Active.Add(Str(Value->AsObject(), TEXT("defender"))); }
    for (const auto& Value : *Camps)
    {
        const FObject C = Value.IsValid() && Value->Type == EJson::Object ? Value->AsObject() : FObject(); FInfernoWildState S;
        S.Owner = Str(C, TEXT("owner")); const FString Id = Str(C, TEXT("id")); const FYard* Owner = Yards.Find(S.Owner);
        if (!Owner || !InfernoUnlocked(*Owner) || !Integer(C, TEXT("templateId"), 214, 234, S.TemplateId)
            || Id != InfernoWildId(S.Owner, S.TemplateId) || InfernoWildStates.Contains(Id)
            || !Integer(C, TEXT("generation"), 1, MAX_int32, S.Generation) || !C->TryGetNumberField(TEXT("destroyedAt"), S.DestroyedAt)
            || !FMath::IsFinite(S.DestroyedAt) || S.DestroyedAt < 0 || S.DestroyedAt > Now + 86400.) return Fail();
        FYard Yard = CreateInfernoWild(*Owner, S.TemplateId);
        if (C->HasField(TEXT("state")))
        { S.Mutable = Child(C, TEXT("state")); if (!ReadInfernoWildMutable(Yard, S.Mutable, Error)) return false; }
        const FBuilding* Hall = Yard.Buildings.FindByPredicate([](const FBuilding& B) { return B.Type == 14; });
        if (!Hall || (S.DestroyedAt > 0 && Hall->HP > 0) || (S.DestroyedAt == 0 && Hall->HP <= 0 && !Active.Contains(Id))) return Fail();
        InfernoWildStates.Add(Id, MoveTemp(S)); if (Active.Contains(Id)) InfernoWildYards.Add(Id, MoveTemp(Yard));
    }
    for (const auto& Value : *Neighbours)
    {
        const FObject N = Value.IsValid() && Value->Type == EJson::Object ? Value->AsObject() : FObject(); const FString OwnerId = Str(N, TEXT("owner"));
        const FYard* Owner = Yards.Find(OwnerId); FInfernoNeighbourState S; const FArray* Ids = nullptr;
        if (!Owner || !InfernoUnlocked(*Owner) || InfernoNeighbourStates.Contains(OwnerId)
            || !N->TryGetNumberField(TEXT("nextRefresh"), S.NextRefresh) || !FMath::IsFinite(S.NextRefresh) || S.NextRefresh < 0 || S.NextRefresh > Now + 86400. * 2
            || !N->TryGetArrayField(TEXT("neighbours"), Ids) || !Ids || Ids->Num() >= Yards.Num()) return Fail();
        if (!N->TryGetNumberField(TEXT("lastRefreshAt"), S.LastRefreshAt) || !FMath::IsFinite(S.LastRefreshAt) || S.LastRefreshAt < 0 || S.LastRefreshAt > Now + 86400.
            || !N->TryGetNumberField(TEXT("lastActiveAt"), S.LastActiveAt) || !FMath::IsFinite(S.LastActiveAt) || S.LastActiveAt < 0 || S.LastActiveAt > Now + 86400.) return Fail();
        if (N->HasField(TEXT("activityKnown")) && !N->TryGetBoolField(TEXT("activityKnown"), S.bActivityKnown)) return Fail();
        if (S.bActivityKnown && S.LastActiveAt <= 0) return Fail();
        for (const auto& Peer : *Ids)
        {
            const FString Id = Peer.IsValid() && Peer->Type == EJson::String ? Peer->AsString() : FString(); const FYard* Other = Yards.Find(Id);
            if (!Other || Id == OwnerId || !InfernoUnlocked(*Other) || S.Neighbours.Contains(Id)) return Fail(); S.Neighbours.Add(Id);
        }
        for (const TCHAR* Key : {TEXT("attacksTo"), TEXT("retaliations"), TEXT("attacksToday")})
        {
            const FObject Counts = Child(N, Key); if (!Counts || Counts->Values.Num() > 100000) return Fail();
            TMap<FString, int32>& Dest = FString(Key) == TEXT("attacksTo") ? S.AttacksTo : FString(Key) == TEXT("attacksToday") ? S.AttacksToday : S.Retaliations;
            for (const auto& Pair : Counts->Values)
            {
                const FString Id(*Pair.Key); int32 Count = 0; const FYard* Other = Yards.Find(Id);
                if (!Other || Id == OwnerId || !InfernoUnlocked(*Other) || !Integer(Counts, *Id, 0, 100000000, Count)) return Fail();
                if (Count > 0) Dest.Add(Id, Count);
            }
        }
        for (const TCHAR* Key : {TEXT("lastAttackAt"), TEXT("linkedAt")})
        {
            const FObject Times = Child(N, Key); if (!Times || Times->Values.Num() >= Yards.Num()) return Fail();
            auto& Dest = FString(Key) == TEXT("lastAttackAt") ? S.LastAttackAt : S.LinkedAt;
            for (const auto& Pair : Times->Values)
            {
                const FString Id(*Pair.Key); double At = 0; const FYard* Other = Yards.Find(Id);
                if (!Other || Id == OwnerId || !InfernoUnlocked(*Other) || !Times->TryGetNumberField(Id, At) || !FMath::IsFinite(At) || At <= 0 || At > Now + 86400.) return Fail();
                Dest.Add(Id, At);
            }
        }
        if (S.LinkedAt.Num() != S.Neighbours.Num() || S.LastAttackAt.Num() != S.AttacksTo.Num() || S.AttacksToday.Num() != S.AttacksTo.Num()) return Fail();
        for (const FString& Id : S.Neighbours) if (!S.LinkedAt.Contains(Id)) return Fail();
        for (const auto& Pair : S.AttacksTo) if (!S.LastAttackAt.Contains(Pair.Key) || S.AttacksToday.FindRef(Pair.Key) <= 0 || S.AttacksToday.FindRef(Pair.Key) > Pair.Value) return Fail();
        InfernoNeighbourStates.Add(OwnerId, MoveTemp(S));
    }
    for (const auto& Pair : InfernoNeighbourStates) for (const FString& Peer : Pair.Value.Neighbours)
    { const FInfernoNeighbourState* Other = InfernoNeighbourStates.Find(Peer); if (!Other || !Other->Neighbours.Contains(Pair.Key) || Other->LinkedAt.FindRef(Pair.Key) != Pair.Value.LinkedAt.FindRef(Peer)) return Fail(); }
    return true;
}

void FBYMSimulation::FImpl::WriteInfernoMapBattle(const FBattle& B, const FObject& Object) const
{
    if (!B.InfernoMapKind) return; FObject O = Obj(); O->SetNumberField(TEXT("schema"), 1); O->SetNumberField(TEXT("kind"), B.InfernoMapKind);
    O->SetStringField(TEXT("attackerOwner"), B.InfernoAttackerOwner); O->SetStringField(TEXT("defenderOwner"), B.InfernoDefenderOwner);
    O->SetNumberField(TEXT("templateId"), B.InfernoWildTemplate); O->SetNumberField(TEXT("generation"), B.InfernoWildGeneration);
    O->SetBoolField(TEXT("retaliation"), B.bInfernoRetaliation); O->SetObjectField(TEXT("loot"), ResourceObject(B.InfernoMapLoot));
    O->SetNumberField(TEXT("lootSeed"), static_cast<double>(B.InfernoLootSeed)); O->SetNumberField(TEXT("lootLevel"), B.InfernoLootAttackerLevel);
    FArray Destroyed; TArray<FString> Ids; for (const FString& Id : B.InfernoLootDestroyed) Ids.Add(Id); Ids.Sort();
    for (const FString& Id : Ids) Destroyed.Add(MakeShared<FJsonValueString>(Id)); O->SetArrayField(TEXT("lootedDestroyed"), Destroyed);
    Object->SetObjectField(TEXT("infernoMapBattle"), O);
}
bool FBYMSimulation::FImpl::ReadInfernoMapBattle(FBattle& B, const FObject& Object, FString& Error) const
{
    if (!Object->HasField(TEXT("infernoMapBattle"))) return true;
    const FObject O = Child(Object, TEXT("infernoMapBattle")); const FArray* Destroyed = nullptr; double Seed = 0;
    auto Fail = [&]() { Error = TEXT("Invalid saved Inferno map battle. Original save has been preserved."); return false; };
    if (!O || Number(O, TEXT("schema")) != 1 || !Integer(O, TEXT("kind"), 1, 2, B.InfernoMapKind)
        || !O->TryGetStringField(TEXT("attackerOwner"), B.InfernoAttackerOwner) || !O->TryGetStringField(TEXT("defenderOwner"), B.InfernoDefenderOwner)
        || !Integer(O, TEXT("templateId"), 0, 234, B.InfernoWildTemplate) || !Integer(O, TEXT("generation"), 0, MAX_int32, B.InfernoWildGeneration)
        || !O->TryGetBoolField(TEXT("retaliation"), B.bInfernoRetaliation) || !ReadResources(Child(O, TEXT("loot")), B.InfernoMapLoot)
        || !O->TryGetNumberField(TEXT("lootSeed"), Seed) || !FMath::IsFinite(Seed) || Seed < 0 || Seed > 4294967295. || Seed != std::floor(Seed)
        || !Integer(O, TEXT("lootLevel"), 1, 99, B.InfernoLootAttackerLevel)
        || !O->TryGetArrayField(TEXT("lootedDestroyed"), Destroyed) || !Destroyed || Destroyed->Num() > 1000) return Fail();
    B.InfernoLootSeed = static_cast<uint32>(Seed);
    for (const auto& Value : *Destroyed)
    { const FString Id = Value.IsValid() && Value->Type == EJson::String ? Value->AsString() : FString(); if (Id.IsEmpty() || B.InfernoLootDestroyed.Contains(Id)) return Fail(); B.InfernoLootDestroyed.Add(Id); }
    return true;
}
bool FBYMSimulation::FImpl::ValidateInfernoMapBattle(const FBattle& B, FString& Error) const
{
    auto Fail = [&]() { Error = TEXT("Inferno map battle ownership or camp generation does not match its saved state. Original save has been preserved."); return false; };
    const bool MapIdentity = B.Attacker.StartsWith(TEXT("inferno:")) || B.Defender.StartsWith(TEXT("inferno:")) || B.Defender.StartsWith(TEXT("infernowild:"));
    if (!B.InfernoMapKind) return MapIdentity ? Fail() : true;
    const FYard* Owner = Yards.Find(B.InfernoAttackerOwner); const FYard* Attacker = Owner ? OwnedInferno(*Owner) : nullptr; const FYard* Defender = FindYard(B.Defender);
    if (!Owner || !Attacker || !Defender || !InfernoUnlocked(*Owner) || B.Attacker != Attacker->Id || !Defender->bInferno
        || B.InfernoKind || !B.MapCellId.IsEmpty() || B.CatapultUsed || B.CatapultLevel || !B.Chaos.Id.IsEmpty()) return Fail();
    if (B.InfernoMapKind == 1)
    {
        const FInfernoWildState* State = InfernoWildStates.Find(B.Defender);
        if (!State || State->Owner != Owner->Id || B.Defender != InfernoWildId(Owner->Id, B.InfernoWildTemplate)
            || State->TemplateId != B.InfernoWildTemplate || State->Generation != B.InfernoWildGeneration || State->DestroyedAt > 0
            || !B.InfernoDefenderOwner.IsEmpty() || B.bInfernoRetaliation) return Fail();
    }
    else
    {
        const FYard* Other = Yards.Find(B.InfernoDefenderOwner); const FInfernoNeighbourState* State = InfernoNeighbourStates.Find(Owner->Id);
        if (!Other || !InfernoUnlocked(*Other) || Other->Id == Owner->Id || B.Defender != InfernoYardId(Other->Id)
            || B.InfernoWildTemplate || B.InfernoWildGeneration || !State || !State->Neighbours.Contains(Other->Id)
            || State->AttacksTo.FindRef(Other->Id) <= 0 || State->LastAttackAt.FindRef(Other->Id) != B.StartedAt) return Fail();
    }
    for (const FString& Id : B.InfernoLootDestroyed)
    { const FBuilding* Building = FindBuilding(*Defender, Id); if (!Building || Building->HP > 0 || !((Building->Type >= 1 && Building->Type <= 4) || Building->Type == 6 || Building->Type == 14)) return Fail(); }
    return true;
}

bool FBYMSimulation::FImpl::ValidateInfernoMapAssociations(FString& Error) const
{
    for (const auto& Pair : Battles) if (Pair.Value.InfernoMapKind)
    {
        const FBattle& MapBattle = Pair.Value;
        for (const auto& OtherPair : Battles) if (OtherPair.Key != Pair.Key)
        {
            const FBattle& Other = OtherPair.Value; const FMapCell* Cell = MapCells.Find(Other.MapCellId);
            for (const FString& Owner : {MapBattle.InfernoAttackerOwner, MapBattle.InfernoDefenderOwner}) if (!Owner.IsEmpty())
                if (Other.Attacker == Owner || Other.Defender == Owner || Other.Attacker == InfernoYardId(Owner) || Other.Defender == InfernoYardId(Owner)
                    || (Cell && Cell->Owner == Owner) || (Other.InfernoKind && Other.InfernoOwner == Owner))
                { Error = TEXT("An Inferno map participant is engaged in another realm. Original save has been preserved."); return false; }
        }
    }
    return true;
}
