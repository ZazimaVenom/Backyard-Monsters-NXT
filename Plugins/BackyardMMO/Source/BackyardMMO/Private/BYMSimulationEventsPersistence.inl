FObject FBYMSimulation::FImpl::CarnageMutableJSON(const FYard& Y) const
{
    FObject O = Obj(); O->SetObjectField(TEXT("resources"), ResourceObject(Y.Resource)); FArray BuildingsJSON;
    for (const FBuilding& B : Y.Buildings)
    { FObject S = Obj(); S->SetStringField(TEXT("id"), B.Id); S->SetNumberField(TEXT("hp"), B.HP); S->SetNumberField(TEXT("stored"), B.Stored); BuildingsJSON.Add(MakeShared<FJsonValueObject>(S)); }
    O->SetArrayField(TEXT("buildings"), BuildingsJSON); return O;
}
bool FBYMSimulation::FImpl::ReadCarnageMutable(FYard& Y, const FObject& O, FString& Error) const
{
    auto Fail = [&]() { Error = TEXT("Invalid saved Creature Carnage damage or remaining resources. Original save has been preserved."); return false; };
    int64 Wallet[4]; const FArray* Changes = nullptr;
    if (!O || !BYMCarnage::Resources(Child(O, TEXT("resources")), Wallet) || !O->TryGetArrayField(TEXT("buildings"), Changes) || !Changes || Changes->Num() != Y.Buildings.Num()) return Fail();
    for (int32 I = 0; I < 4; ++I) { if (Wallet[I] > Y.Resource[I]) return Fail(); Y.Resource[I] = Wallet[I]; }
    TSet<FString> Seen;
    for (const auto& Value : *Changes)
    {
        const FObject S = Value.IsValid() && Value->Type == EJson::Object ? Value->AsObject() : FObject(); const FString Id = Str(S, TEXT("id"));
        FBuilding* B = Y.Buildings.FindByPredicate([&](const FBuilding& Item) { return Item.Id == Id; }); double HP = 0, Stored = 0;
        if (!B || !BYMCarnage::Type(S, TEXT("id"), EJson::String) || Seen.Contains(Id) || !BYMCarnage::Num(S, TEXT("hp"), HP) || !FMath::IsFinite(HP) || HP < 0 || HP > B->HP
            || !BYMCarnage::Num(S, TEXT("stored"), Stored) || !FMath::IsFinite(Stored) || Stored < 0 || Stored > B->Stored) return Fail();
        B->HP = HP; B->Stored = Stored; Seen.Add(Id);
    }
    return true;
}
FObject FBYMSimulation::FImpl::CarnageSaveJSON() const
{
    FObject Root = Obj(); Root->SetNumberField(TEXT("schema"), 1); FArray Owners; TArray<FString> Keys; CarnageProgress.GetKeys(Keys); Keys.Sort();
    for (const FString& Owner : Keys)
    {
        const FCarnageProgress& P = CarnageProgress.FindChecked(Owner); FObject O = Obj(); O->SetStringField(TEXT("owner"), Owner);
        O->SetNumberField(TEXT("runStart"), P.RunStart); O->SetNumberField(TEXT("runEnd"), P.RunEnd); O->SetNumberField(TEXT("completed"), P.Completed);
        O->SetBoolField(TEXT("closed"), P.bClosed); O->SetBoolField(TEXT("everStarted"), P.bEverStarted); O->SetBoolField(TEXT("enrolled"), P.bEnrolled);
        O->SetBoolField(TEXT("vorgUnblocked"), P.bVorgUnblocked); O->SetBoolField(TEXT("vorgUnlocked"), P.bVorgUnlocked);
        FArray Camps; TArray<int32> Stages; P.Camps.GetKeys(Stages); Stages.Sort();
        for (int32 Stage : Stages)
        {
            const FCarnageCamp& C = P.Camps.FindChecked(Stage); FObject Camp = Obj(); Camp->SetNumberField(TEXT("stage"), Stage); Camp->SetNumberField(TEXT("generation"), C.Generation);
            Camp->SetNumberField(TEXT("firstAttackAt"), C.FirstAttackAt); const FYard* Loaded = CarnageYards.Find(CarnageYardId(Owner, P.RunStart, Stage));
            if (Loaded) Camp->SetObjectField(TEXT("state"), CarnageMutableJSON(*Loaded)); else if (C.Mutable) Camp->SetObjectField(TEXT("state"), C.Mutable);
            Camps.Add(MakeShared<FJsonValueObject>(Camp));
        }
        O->SetArrayField(TEXT("camps"), Camps); Owners.Add(MakeShared<FJsonValueObject>(O));
    }
    Root->SetArrayField(TEXT("owners"), Owners); return Root;
}
bool FBYMSimulation::FImpl::ReadCarnageSave(const FObject& Saved, FString& Error)
{
    CarnageProgress.Empty(); CarnageYards.Empty(); CarnagePreviewOrder.Empty();
    if (!Saved->HasField(TEXT("events"))) return true;
    auto Fail = [&]() { Error = TEXT("Invalid Creature Carnage progress or entitlement. Original save has been preserved."); return false; };
    const FObject Root = Child(Saved, TEXT("events")); const FArray* Owners = nullptr;
    if (!Root || !BYMCarnage::Type(Root, TEXT("schema"), EJson::Number) || Number(Root, TEXT("schema")) != 1 || !Root->TryGetArrayField(TEXT("owners"), Owners) || !Owners || Owners->Num() > Yards.Num()) return Fail();
    TSet<FString> Active;
    for (const auto& Value : Array(Saved, TEXT("battles")))
    { if (!Value.IsValid() || Value->Type != EJson::Object) return Fail(); Active.Add(Str(Value->AsObject(), TEXT("defender"))); }
    for (const auto& Value : *Owners)
    {
        const FObject O = Value.IsValid() && Value->Type == EJson::Object ? Value->AsObject() : FObject(); const FString OwnerId = Str(O, TEXT("owner"));
        const FYard* Owner = Yards.Find(OwnerId); FCarnageProgress P; const FArray* Camps = nullptr;
        if (!O || !BYMCarnage::Type(O, TEXT("owner"), EJson::String) || !Owner || !Owner->OwnerId.IsEmpty() || IsMapSite(OwnerId) || Owner->bInferno || CarnageProgress.Contains(OwnerId)
            || !BYMCarnage::Num(O, TEXT("runStart"), P.RunStart) || !BYMCarnage::Timestamp(P.RunStart)
            || !BYMCarnage::Num(O, TEXT("runEnd"), P.RunEnd) || !BYMCarnage::Timestamp(P.RunEnd)
            || (P.RunStart == 0 ? P.RunEnd != 0 : (P.RunEnd <= P.RunStart || P.RunEnd - P.RunStart > 7. * 86400.))
            || !BYMCarnage::Int(O, TEXT("completed"), 0, 10, P.Completed) || !BYMCarnage::Bool(O, TEXT("closed"), P.bClosed)
            || !BYMCarnage::Bool(O, TEXT("everStarted"), P.bEverStarted) || !BYMCarnage::Bool(O, TEXT("enrolled"), P.bEnrolled)
            || !BYMCarnage::Bool(O, TEXT("vorgUnblocked"), P.bVorgUnblocked) || !BYMCarnage::Bool(O, TEXT("vorgUnlocked"), P.bVorgUnlocked)
            || !O->TryGetArrayField(TEXT("camps"), Camps) || !Camps || Camps->Num() > 10) return Fail();
        if ((P.bEnrolled && (!P.bEverStarted || P.RunStart <= 0)) || (P.Completed > 0 && !P.bEnrolled)
            || (P.bVorgUnlocked != (P.Completed == 10)) || (P.bVorgUnlocked && (!P.bVorgUnblocked || MonsterLevel(*Owner, TEXT("C16")) < 1))
            || (P.bVorgUnblocked && !P.bVorgUnlocked && AttainedLevel(*Owner, 14) < 5 && MonsterLevel(*Owner, TEXT("C16")) < 1)) return Fail();
        for (const auto& CampValue : *Camps)
        {
            const FObject C = CampValue.IsValid() && CampValue->Type == EJson::Object ? CampValue->AsObject() : FObject(); FCarnageCamp Camp; int32 Stage = 0;
            if (!P.bEnrolled || !BYMCarnage::Int(C, TEXT("stage"), 1, FMath::Min(10, P.Completed + 1), Stage) || P.Camps.Contains(Stage)
                || !BYMCarnage::Int(C, TEXT("generation"), 1, MAX_int32, Camp.Generation) || !BYMCarnage::Num(C, TEXT("firstAttackAt"), Camp.FirstAttackAt)
                || !FMath::IsFinite(Camp.FirstAttackAt) || Camp.FirstAttackAt < 0 || (Camp.FirstAttackAt > 0 && (Camp.FirstAttackAt < P.RunStart || Camp.FirstAttackAt >= P.RunEnd))) return Fail();
            FYard Y = CreateCarnageYard(*Owner, P.RunStart, Stage);
            if (C->HasField(TEXT("state"))) { Camp.Mutable = Child(C, TEXT("state")); if (!ReadCarnageMutable(Y, Camp.Mutable, Error)) return false; }
            const FBuilding* Hall = Y.Buildings.FindByPredicate([](const FBuilding& B) { return B.Type == 14; });
            if (!Hall || (Stage <= P.Completed && (Hall->HP > 0 || Camp.FirstAttackAt <= 0))
                || (Stage > P.Completed && Hall->HP <= 0 && !P.bClosed && !Active.Contains(Y.Id))) return Fail();
            if (Camp.FirstAttackAt <= 0) for (const FBuilding& B : Y.Buildings) { const FLevel* L = Stats(B); if (!L || B.HP != L->HP) return Fail(); }
            if (Active.Contains(Y.Id)) CarnageYards.Add(Y.Id, MoveTemp(Y)); P.Camps.Add(Stage, MoveTemp(Camp));
        }
        for (int32 Stage = 1; Stage <= P.Completed; ++Stage) if (!P.Camps.Contains(Stage)) return Fail();
        CarnageProgress.Add(OwnerId, MoveTemp(P));
    }
    return true;
}
void FBYMSimulation::FImpl::WriteCarnageBattle(const FBattle& B, const FObject& Saved) const
{
    if (!B.CarnageStage) return; FObject O = Obj(); O->SetNumberField(TEXT("schema"), 1); O->SetNumberField(TEXT("stage"), B.CarnageStage);
    O->SetNumberField(TEXT("generation"), B.CarnageGeneration); O->SetNumberField(TEXT("runStart"), B.CarnageRunStart); O->SetNumberField(TEXT("runEnd"), B.CarnageRunEnd);
    O->SetNumberField(TEXT("lootSeed"), static_cast<double>(B.CarnageLootSeed)); O->SetNumberField(TEXT("lootLevel"), B.CarnageLootLevel); O->SetObjectField(TEXT("loot"), ResourceObject(B.CarnageLoot));
    FArray Destroyed; TArray<FString> Ids; for (const FString& Id : B.CarnageLootDestroyed) Ids.Add(Id); Ids.Sort();
    for (const FString& Id : Ids) Destroyed.Add(MakeShared<FJsonValueString>(Id)); O->SetArrayField(TEXT("lootedDestroyed"), Destroyed); Saved->SetObjectField(TEXT("carnageBattle"), O);
}
bool FBYMSimulation::FImpl::ReadCarnageBattle(FBattle& B, const FObject& Saved, FString& Error) const
{
    auto Fail = [&]() { Error = TEXT("Invalid saved Creature Carnage battle. Original save has been preserved."); return false; };
    if (!Saved->HasField(TEXT("carnageBattle"))) return IsCarnageYard(B.Defender) ? Fail() : true;
    const FObject O = Child(Saved, TEXT("carnageBattle")); double Seed = 0; const FArray* Destroyed = nullptr;
    if (!O || !BYMCarnage::Type(O, TEXT("schema"), EJson::Number) || Number(O, TEXT("schema")) != 1 || !BYMCarnage::Int(O, TEXT("stage"), 1, 10, B.CarnageStage) || !BYMCarnage::Int(O, TEXT("generation"), 1, MAX_int32, B.CarnageGeneration)
        || !BYMCarnage::Num(O, TEXT("runStart"), B.CarnageRunStart) || !BYMCarnage::Timestamp(B.CarnageRunStart)
        || !BYMCarnage::Num(O, TEXT("runEnd"), B.CarnageRunEnd) || !BYMCarnage::Timestamp(B.CarnageRunEnd)
        || !BYMCarnage::Num(O, TEXT("lootSeed"), Seed) || !FMath::IsFinite(Seed) || Seed < 0 || Seed > 4294967295. || Seed != std::floor(Seed)
        || !BYMCarnage::Int(O, TEXT("lootLevel"), 1, 99, B.CarnageLootLevel) || !BYMCarnage::Resources(Child(O, TEXT("loot")), B.CarnageLoot)
        || !O->TryGetArrayField(TEXT("lootedDestroyed"), Destroyed) || !Destroyed || Destroyed->Num() > 1000) return Fail();
    B.CarnageLootSeed = static_cast<uint32>(Seed);
    for (const auto& Value : *Destroyed)
    { const FString Id = Value.IsValid() && Value->Type == EJson::String ? Value->AsString() : FString(); if (Id.IsEmpty() || B.CarnageLootDestroyed.Contains(Id)) return Fail(); B.CarnageLootDestroyed.Add(Id); }
    return true;
}
bool FBYMSimulation::FImpl::ValidateCarnageBattle(const FBattle& B, FString& Error) const
{
    auto Fail = [&]() { Error = TEXT("Creature Carnage battle does not match its owner's saved event progress. Original save has been preserved."); return false; };
    if (!B.CarnageStage) return IsCarnageYard(B.Defender) || IsCarnageYard(B.Attacker) ? Fail() : true;
    const FCarnageProgress* P = CarnageProgress.Find(B.Attacker); const FYard* Owner = Yards.Find(B.Attacker); const FYard* Defender = FindYard(B.Defender);
    const FCarnageCamp* Camp = P ? P->Camps.Find(B.CarnageStage) : nullptr;
    if (!P || !P->bEnrolled || !Owner || !Defender || !Camp || B.InfernoKind || B.InfernoMapKind || !B.MapCellId.IsEmpty() || B.bSourceMapRoom3
        || P->Completed + 1 != B.CarnageStage || P->RunStart != B.CarnageRunStart || P->RunEnd != B.CarnageRunEnd || Camp->Generation != B.CarnageGeneration
        || Defender->OwnerId != Owner->Id || B.Defender != CarnageYardId(Owner->Id, P->RunStart, B.CarnageStage) || Camp->FirstAttackAt <= 0) return Fail();
    for (const FString& Id : B.CarnageLootDestroyed)
    { const FBuilding* F = FindBuilding(*Defender, Id); if (!F || F->HP > 0 || !((F->Type >= 1 && F->Type <= 4) || F->Type == 6 || F->Type == 14)) return Fail(); }
    return true;
}
bool FBYMSimulation::FImpl::ValidateCarnageAssociations(FString& Error) const
{
    for (const auto& Pair : Yards)
    {
        const FYard& Y = Pair.Value;
        if (Y.MonsterUnlock.Type == TEXT("C16") && !CarnageVorgAvailable(Y)) { Error = TEXT("Saved Vorg unlock has no event or Town Hall entitlement."); return false; }
        for (const auto& Job : Y.MonsterResearch) if (Job.Type == TEXT("C16") && !CarnageVorgAvailable(Y)) { Error = TEXT("Saved Vorg research has no retained unlock."); return false; }
    }
    for (const auto& Pair : Battles) if (!ValidateCarnageBattle(Pair.Value, Error)) return false;
    return true;
}
