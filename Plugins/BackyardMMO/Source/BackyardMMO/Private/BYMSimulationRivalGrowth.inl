// Plan from the live yard, including existing saves. No parallel AI inventory,
// worker clocks or unlock flags. Execute rechecks and charges each player order.
void FBYMSimulation::FImpl::BotGrowth(FYard& Y)
{
    if (IsBeginnerRival(Y) || Y.bInferno || Busy(Y.Id) || ConstructionBusy(Y)) return;
    const int32 Hall = AttainedLevel(Y, 14);
    const int64 Capacity = Storage(Y);
    const int32 Limit = FMath::Clamp(GetDefault<UBYMSettings>()->MaxBuildingsPerYard, 1, 1000);
    auto Order = [&](const TCHAR* Operation, const FObject& Params)
    {
        FObject Response;
        return Decode(Execute(Y.Id, Operation, Params), Response) && Flag(Response, TEXT("ok"));
    };
    // A reachable milestone can own the next worker budget. Don't save forever
    // for a cost above storage, a missing requirement or a damaged building.
    auto CanSave = [&](const FLevel& Next)
    {
        if (Next.bInfernoCost || !RequirementsMet(Y, Next)) return false;
        for (int32 I = 0; I < 4; ++I)
            if (Next.Cost[I] > Y.Resource[I] && (Next.Cost[I] > Capacity || CountOf(Y, I + 1) == 0)) return false;
        return true;
    };
    int32 FailedSize = TNumericLimits<int32>::Max();
    auto Build = [&](int32 Type, int32 Target, bool bSave = false)
    {
        const FBuildingDef* D = Buildings.Find(Type);
        if (!D || !D->bBuildable || D->Levels.IsEmpty() || Y.Buildings.Num() >= Limit
            || D->Cells >= FailedSize || CountOf(Y, Type) >= FMath::Min(Target, QuantityLimit(Y, *D))) return false;
        if (!CanAfford(Y, D->Levels[0])) return bSave && CanSave(D->Levels[0]);
        if (!BuildReason(Y, *D).IsEmpty()) return false;
        int32 X = 0, PosY = 0;
        if (!FreeSpot(Y, D->Cells, X, PosY, Type))
        {
            // All surface footprints are squares. Don't scan a full board again
            // for the same or a larger footprint during this decision.
            FailedSize = D->Cells;
            return false;
        }
        FObject P = Obj(); P->SetNumberField(TEXT("type"), Type);
        P->SetNumberField(TEXT("x"), X); P->SetNumberField(TEXT("y"), PosY);
        return Order(TEXT("build"), P);
    };
    auto Upgrade = [&](int32 Type, int32 Target, bool bSave = false)
    {
        const FBuildingDef* D = Buildings.Find(Type);
        if (!D) return false;
        const FBuilding* Choice = nullptr;
        for (const FBuilding& B : Y.Buildings)
        {
            if (B.Type != Type || B.Level < 1 || B.Level >= Target || !D->Levels.IsValidIndex(B.Level)
                || HasWork(B) || B.bRepairing || B.HP < D->Levels[B.Level - 1].HP
                || (Choice && Choice->Level <= B.Level)) continue;
            const FLevel& Next = D->Levels[B.Level];
            if (CanAfford(Y, Next) ? UpgradeReason(Y, B).IsEmpty() : (bSave && CanSave(Next))) Choice = &B;
        }
        if (!Choice) return false;
        if (!CanAfford(Y, D->Levels[Choice->Level])) return true;
        FObject P = Obj(); P->SetStringField(TEXT("building"), Choice->Id);
        return Order(TEXT("upgrade"), P);
    };

    // Replace missing foundations first. A starter can afford the Store on
    // decision one and still train. Extra collectors unlock at each Hall tier.
    for (int32 Type : {1, 2, 3, 4, 6, 15, 13, 5, 8, 12})
        if (Build(Type, 1, true)) return;
    for (int32 Type : {1, 2, 4, 3}) if (Build(Type, Limit, true)) return;
    for (int32 Type : {1, 2}) if (Upgrade(Type, 2, true)) return;
    if (Build(21, 1) || Build(11, 1) || Build(9, 1)) return;
    if (Hall >= 2)
    {
        if (Build(6, Limit, true)) return;
        for (int32 Type : {4, 3}) if (Upgrade(Type, 2, true)) return;
        if (Build(13, 2) || Build(20, 2) || Build(15, Limit)) return;
        // Keep several producers running while others upgrade. Grow storage
        // across silos rather than trying to pay an unreachable Hall price.
        const int32 IncomeTier = FMath::Min(10, Hall * 2 - 1);
        for (int32 Tier = 3; Tier <= IncomeTier; ++Tier)
        {
            for (int32 Type : {1, 2}) if (Upgrade(Type, Tier, true)) return;
            if (Tier <= Hall + 1) for (int32 Type : {4, 3}) if (Upgrade(Type, Tier, true)) return;
        }
        if (Upgrade(6, 10, true)) return;
        if (Hall >= 3)
        {
            if (Upgrade(8, Hall - 1, true) || Upgrade(15, Hall - 1) || Upgrade(5, Hall - 1)) return;
            if (Build(26, 1, true) || Build(51, 1) || Build(22, 1) || Build(10, 1)) return;
            if (Upgrade(26, Hall - 2) || Build(116, 1) || Build(23, 1) || Build(25, 1)) return;
        }
    }
    if (Upgrade(14, 10, true)) return;
    // While the Hall is busy or capped, alternate expansion and improvements.
    // Bound optional walls so they can't consume the entire building budget.
    auto Expand = [&]()
    {
        for (int32 Type : {11, 9, 26, 51, 22, 10, 116, 16, 23, 25, 134, 133, 13, 15, 21, 20})
            if (Build(Type, Limit)) return true;
        return Build(17, FMath::Min(12, Hall * 2)) || Build(18, FMath::Min(8, Hall));
    };
    const bool bExpandFirst = (Y.Decisions % 2) == 0;
    if (bExpandFirst && Expand()) return;
    const int32 Priorities[] = {4, 1, 2, 3, 6, 15, 20, 21, 13, 8, 26, 51, 5, 22, 23, 25, 11, 9, 116, 134, 133, 17};
    const int32 Offset = Y.Decisions % UE_ARRAY_COUNT(Priorities);
    for (int32 I = 0; I < UE_ARRAY_COUNT(Priorities); ++I)
        if (Upgrade(Priorities[(Offset + I) % UE_ARRAY_COUNT(Priorities)], 100)) return;
    if (!bExpandFirst) Expand();
}
