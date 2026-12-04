void FBYMSimulation::FImpl::WriteChaos(const FYard& Y, const FObject& O) const
{
    FObject State = Obj(), Levels = Obj(), Stock = Obj();
    State->SetNumberField(TEXT("version"), 1); State->SetNumberField(TEXT("revision"), Y.ChaosRevision);
    for (const auto& Pair : Y.ChaosLevels) if (Pair.Value > 0) Levels->SetNumberField(Pair.Key, Pair.Value);
    if (!Y.ChaosStock.IsEmpty())
    { Stock->SetStringField(TEXT("id"), Y.ChaosStockId); Stock->SetStringField(TEXT("type"), Y.ChaosStock); }
    State->SetObjectField(TEXT("levels"), Levels); State->SetObjectField(TEXT("stock"), Stock);
    for (bool bResearch : {true, false})
    {
        const FYard::FChaosJob& J = bResearch ? Y.ChaosResearch : Y.ChaosProduction; FObject Job = Obj();
        if (!J.Type.IsEmpty())
        {
            Job->SetStringField(TEXT("id"), J.Id); Job->SetStringField(TEXT("type"), J.Type); Job->SetStringField(TEXT("building"), J.Building);
            Job->SetNumberField(TEXT("targetLevel"), J.TargetLevel); Job->SetNumberField(TEXT("remaining"), J.Remaining);
            Job->SetNumberField(TEXT("seconds"), J.Seconds); Job->SetNumberField(TEXT("startedAt"), J.StartedAt);
            Job->SetObjectField(TEXT("paid"), BYMChaosEconomy::Wallet(J.Paid));
        }
        State->SetObjectField(bResearch ? TEXT("research") : TEXT("production"), Job);
    }
    O->SetObjectField(TEXT("chaos"), State);
}

bool FBYMSimulation::FImpl::ReadChaos(FYard& Y, const FObject& O, FString& Error) const
{
    // Older schema-5 saves are valid and receive no research or free weapon.
    if (!O->HasField(TEXT("chaos"))) return true;
    auto Fail = [&](const TCHAR* Why) { Error = FString(TEXT("Invalid saved Chaos state: ")) + Why; return false; };
    const FObject State = Child(O, TEXT("chaos")), Levels = Child(State, TEXT("levels")), Stock = Child(State, TEXT("stock"));
    int32 Version = 0, Revision = 0;
    if (!State || State->Values.Num() != 6 || !Integer(State, TEXT("version"), 1, 1, Version)
        || !Integer(State, TEXT("revision"), 0, 1000000000, Revision) || !Levels || Levels->Values.Num() > 3
        || !Stock || Stock->Values.Num() > 2) return Fail(TEXT("schema or bounded objects"));
    TMap<FString, int32> Learned;
    for (const TPair<FString, TSharedPtr<FJsonValue>>& Pair : Levels->Values)
    {
        int32 Level = 0;
        if (!ChaosWeapon(Pair.Key) || !Integer(Levels, *Pair.Key, 1, 10, Level) || Revision == 0) return Fail(TEXT("research identity or level"));
        Learned.Add(Pair.Key, Level);
    }
    FString StockType, StockId;
    if (!Stock->Values.IsEmpty())
    {
        StockType = Str(Stock, TEXT("type")); StockId = Str(Stock, TEXT("id"));
        if (Stock->Values.Num() != 2 || StockId.IsEmpty() || StockId.Len() > 128 || !ChaosWeapon(StockType)
            || Learned.FindRef(StockType) < 1 || !ChaosBuilding(Y, false) || Revision == 0) return Fail(TEXT("stock identity, researched level or Factory"));
    }
    FYard::FChaosJob Research, Production;
    for (bool bResearch : {true, false})
    {
        const FObject Job = Child(State, bResearch ? TEXT("research") : TEXT("production"));
        if (!Job || Job->Values.Num() > 8) return Fail(TEXT("job object"));
        if (Job->Values.IsEmpty()) continue;
        FYard::FChaosJob& J = bResearch ? Research : Production;
        J.Id = Str(Job, TEXT("id")); J.Type = Str(Job, TEXT("type")); J.Building = Str(Job, TEXT("building"));
        const FChaosDefinition* D = ChaosWeapon(J.Type); const FBuilding* B = FindBuilding(Y, J.Building);
        if (Job->Values.Num() != 8 || J.Id.IsEmpty() || J.Id.Len() > 128 || J.Building.Len() > 128 || !D || !B
            || B->Type != (bResearch ? 134 : 133) || B->Level < 1 || HasWork(*B) || Revision == 0
            || !Integer(Job, TEXT("targetLevel"), 1, 10, J.TargetLevel)
            || (bResearch ? J.TargetLevel != Learned.FindRef(J.Type) + 1 || B->Level < J.TargetLevel
                          : J.TargetLevel > Learned.FindRef(J.Type) || !StockType.IsEmpty())) return Fail(TEXT("job identity, single stock or research prerequisite"));
        const FChaosCost& C = bResearch ? D->Levels[J.TargetLevel - 1].Research : D->Levels[J.TargetLevel - 1].Production;
        if (!BYMChaosEconomy::WalletQuote(Child(Job, TEXT("paid")), J.Paid)) return Fail(TEXT("recorded resource debit"));
        for (int32 I = 0; I < 4; ++I) if (J.Paid[I] != C.Cost[I]) return Fail(TEXT("recorded resource debit does not match paid level"));
        if (!Job->TryGetNumberField(TEXT("remaining"), J.Remaining) || !FMath::IsFinite(J.Remaining)
            || !Job->TryGetNumberField(TEXT("seconds"), J.Seconds) || J.Seconds != C.Seconds
            || J.Remaining < 0 || J.Remaining > J.Seconds
            || !Job->TryGetNumberField(TEXT("startedAt"), J.StartedAt) || !FMath::IsFinite(J.StartedAt) || J.StartedAt < 0
            || J.StartedAt > FMath::Max(Now, Y.LastEconomy) + 86400.) return Fail(TEXT("source timer or start time"));
    }
    if ((!Research.Id.IsEmpty() && Research.Id == Production.Id)
        || (!StockId.IsEmpty() && (StockId == Research.Id || StockId == Production.Id))) return Fail(TEXT("reused job or stock identity"));
    if (Y.bInferno && (Revision != 0 || !Learned.IsEmpty() || !StockType.IsEmpty() || !Research.Type.IsEmpty() || !Production.Type.IsEmpty()))
        return Fail(TEXT("Chaos ownership belongs to the surface backyard, not the secondary Inferno yard"));
    Y.ChaosLevels = MoveTemp(Learned); Y.ChaosResearch = MoveTemp(Research); Y.ChaosProduction = MoveTemp(Production);
    Y.ChaosStock = StockType; Y.ChaosStockId = StockId; Y.ChaosRevision = Revision; return true;
}

bool FBYMSimulation::FImpl::ValidateChaosAfterLoad(FString& Error) const
{
    // Inferno yards may follow their owner in the save. Validate this cross-yard
    // relationship only once every yard and Inferno unlock has been loaded.
    for (const auto& Pair : Yards)
    {
        const FYard& Y = Pair.Value;
        if (Y.ChaosLevels.IsEmpty() && Y.ChaosStock.IsEmpty() && Y.ChaosResearch.Type.IsEmpty() && Y.ChaosProduction.Type.IsEmpty()) continue;
        if (IsMapSite(Y.Id) || !InfernoUnlocked(Y) || UnderHallLevel(Y) < 1)
        { Error = TEXT("Invalid saved Chaos state: researched weapons require the owner's unlocked Inferno yard and Under Hall."); return false; }
        const FBuilding* Factory = ChaosBuilding(Y, false);
        if (!Y.ChaosStock.IsEmpty() && (!Factory || HasWork(*Factory)))
        { Error = TEXT("Invalid saved Chaos state: stocked weapon requires its completed Factory."); return false; }
    }
    return true;
}
