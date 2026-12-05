// BFOUNDATION.RecycleCost/RecycleB/RecycleC, plus the original building
// overrides. This is completed-building recycling, not cancellation of work.
namespace BYMBuildingRecycleDetail
{
    bool SameString(const FObject& Expected, const FObject& Current, const TCHAR* Key)
    {
        const auto* AV = Expected ? Expected->Values.Find(Key) : nullptr;
        const auto* BV = Current ? Current->Values.Find(Key) : nullptr;
        if (!AV || !BV || !*AV || !*BV || (*AV)->Type != EJson::String || (*BV)->Type != EJson::String) return false;
        FString A, B;
        return Expected->TryGetStringField(Key, A) && Current->TryGetStringField(Key, B) && A == B;
    }
    bool SameNumber(const FObject& Expected, const FObject& Current, const TCHAR* Key)
    {
        const auto* AV = Expected ? Expected->Values.Find(Key) : nullptr;
        const auto* BV = Current ? Current->Values.Find(Key) : nullptr;
        if (!AV || !BV || !*AV || !*BV || (*AV)->Type != EJson::Number || (*BV)->Type != EJson::Number) return false;
        double A = 0, B = 0;
        return Expected->TryGetNumberField(Key, A) && Current->TryGetNumberField(Key, B)
            && FMath::IsFinite(A) && FMath::IsFinite(B) && A == B;
    }
    bool SameResource(const FObject& Expected, const FObject& Current, const TCHAR* Key)
    {
        const FObject A = Child(Expected, Key), B = Child(Current, Key);
        if (!A || !B || A->Values.Num() != 4 || B->Values.Num() != 4) return false;
        for (const TCHAR* Resource : {TEXT("twigs"), TEXT("pebbles"), TEXT("putty"), TEXT("goo")})
            if (!SameNumber(A, B, Resource)) return false;
        return true;
    }
    // Compare typed fields, not JSON text: JSON object member order is not part
    // of a quote. Unknown, missing, nonfinite and incorrectly typed fields fail.
    bool SameQuote(const FObject& Expected, const FObject& Current)
    {
        if (!Expected || !Current || Expected->Values.Num() != Current->Values.Num()) return false;
        for (const TCHAR* Key : {TEXT("building"), TEXT("resourceDomain"), TEXT("unlockType"), TEXT("unlockJob")})
            if (!SameString(Expected, Current, Key)) return false;
        for (const TCHAR* Key : {TEXT("type"), TEXT("level"), TEXT("storedLossLimit"), TEXT("housingAfter"), TEXT("storageAfter")})
            if (!SameNumber(Expected, Current, Key)) return false;
        for (const TCHAR* Key : {TEXT("refund"), TEXT("nominalRefund"), TEXT("unlockRefund"), TEXT("unlockNominalRefund")})
            if (!SameResource(Expected, Current, Key)) return false;
        const FArray* A = nullptr; const FArray* B = nullptr;
        if (!Expected->TryGetArrayField(TEXT("queueLost"), A) || !Current->TryGetArrayField(TEXT("queueLost"), B)
            || !A || !B || A->Num() != B->Num()) return false;
        for (int32 Index = 0; Index < A->Num(); ++Index)
        {
            const auto& AV = (*A)[Index]; const auto& BV = (*B)[Index];
            if (!AV || !BV || AV->Type != EJson::Object || BV->Type != EJson::Object) return false;
            const FObject AO = AV->AsObject(), BO = BV->AsObject();
            if (!AO || !BO || AO->Values.Num() != 3 || BO->Values.Num() != 3
                || !SameString(AO, BO, TEXT("id")) || !SameString(AO, BO, TEXT("type"))
                || !SameNumber(AO, BO, TEXT("count"))) return false;
        }
        const FObject AG = Child(Expected, TEXT("garrisonLost")), BG = Child(Current, TEXT("garrisonLost"));
        if (!AG || !BG || AG->Values.Num() != BG->Values.Num()) return false;
        for (const auto& Entry : BG->Values) if (!SameNumber(AG, BG, *Entry.Key)) return false;
        return true;
    }
}

int64 FBYMSimulation::FImpl::BuildingRecycleStorageAfter(const FYard& Y, const FBuilding& B) const
{
    if (B.Type != 6) return Storage(Y);
    double Capacity = Y.bInferno ? 10000. : FMath::Clamp(static_cast<double>(GetDefault<UBYMSettings>()->ResourceStorageFloor), 0.0, ResourceLimit);
    for (const FBuilding& Other : Y.Buildings) if (Other.Id != B.Id && Other.Type == 6 && Other.Level > 0)
    {
        const FLevel* L = Stats(Other); if (L) Capacity += BYMEconomy::StorageContribution(Other.Level, L->Capacity);
    }
    Capacity *= 1. + .1 * FMath::Clamp(Y.PackingLevel, 0, 10);
    if (!Y.bInferno) Capacity += static_cast<double>(MapStorage(Y.Id));
    return static_cast<int64>(FMath::Clamp(Capacity, 0.0, ResourceLimit));
}

int32 FBYMSimulation::FImpl::BuildingRecycleHousingAfter(const FYard& Y, const FBuilding& B) const
{
    if (B.Type != (Y.bInferno ? 128 : 15)) return Housing(Y);
    double Capacity = 0;
    for (const FBuilding& Other : Y.Buildings)
        if (Other.Id != B.Id && Other.Type == (Y.bInferno ? 128 : 15) && Other.Level > 0 && Other.HP > 10)
        { const FLevel* L = Stats(Other); if (L) Capacity += L->Capacity; }
    return static_cast<int32>(FMath::Clamp(Capacity, 0.0, 100000.0));
}

FString FBYMSimulation::FImpl::BuildingRecycleReason(const FYard& Y, const FBuilding& B) const
{
    const FBuildingDef* D = Definition(B); const FLevel* L = Stats(B);
    if (!D || !L || B.bInferno != Y.bInferno) return TEXT("This building's original recycling data is unavailable.");
    if (IsMapSite(Y.Id) || (Y.bInferno && (Y.OwnerId.IsEmpty() || Y.Id != InfernoYardId(Y.OwnerId))))
        return TEXT("Captured territories retain their fixed buildings. Recycle buildings in your own home yard.");
    if (B.Type == 14) return Y.bInferno ? TEXT("Your Under Hall cannot be recycled.") : TEXT("Your Town Hall cannot be recycled.");
    if (B.Type == 11) return TEXT("Map Room recycling requires the original world-map departure and outpost-abandonment process, which is not available in NXT yet.");
    if (B.Type == 127) return TEXT("The Inferno Cavern is a progression entrance and cannot be recycled.");
    if (D->Type == TEXT("decoration")) return TEXT("Decorations use their storage workflow and cannot be exchanged for resource refunds here.");
    if (Traps.Contains(B.Type)) return TEXT("Use Recycle trap for an unused trap.");
    // An explicit domain allowlist prevents exposing unsupported original event,
    // core, gift, rewarded or future buildings through a generic delete route.
    const bool bSupported = Y.bInferno
        ? (B.Type == 1 || B.Type == 2 || B.Type == 3 || B.Type == 4 || B.Type == 5 || B.Type == 6
            || B.Type == 8 || B.Type == 13 || B.Type == 17 || B.Type == 18 || B.Type == 20
            || B.Type == 26 || B.Type == 128 || B.Type == 129 || B.Type == 130 || B.Type == 132)
        : (B.Type == 1 || B.Type == 2 || B.Type == 3 || B.Type == 4 || B.Type == 5 || B.Type == 6
            || B.Type == 8 || B.Type == 9 || B.Type == 10 || B.Type == 12 || B.Type == 13
            || B.Type == 15 || B.Type == 16 || B.Type == 17 || B.Type == 18 || B.Type == 20
            || B.Type == 21 || B.Type == 22 || B.Type == 23 || B.Type == 25 || B.Type == 26
            || B.Type == 51 || B.Type == 114 || B.Type == 116 || B.Type == 118 || B.Type == 119
            || B.Type == 133 || B.Type == 134);
    if (!bSupported || !D->bBuildable) return TEXT("Recycling this original building is not supported in this version.");
    if (Busy(Y.Id) || (Y.bInferno && Busy(Y.OwnerId))) return TEXT("Recycle buildings after your current invasion or defense finishes.");
    const FYard* Inferno = OwnedInferno(Y);
    if (Inferno && Busy(Inferno->Id)) return TEXT("Recycle buildings after your Inferno invasion or defense finishes.");
    if (D->bInfernoCost && !Inferno) return TEXT("The server could not find your Inferno resource storage.");
    // Original BUILDINGINFO never offers More while damaged, repairing or doing
    // paid building work. Enforce that rule on the host as well as in the UI.
    if (B.Level <= 0) return TEXT("Use Cancel construction for an unfinished building.");
    if (HasWork(B)) return TEXT("Finish or cancel this building's upgrade before recycling it.");
    if (B.bRepairing || B.HP < L->HP) return TEXT("Fully repair this building before recycling it.");
    if (B.Type >= 1 && B.Type <= 4 && (!FMath::IsFinite(B.Stored) || B.Stored < 0. || B.Stored > L->Capacity))
        return TEXT("The server could not verify this producer's stored resources.");
    if ((B.Type == 15 && !Y.bInferno) || (B.Type == 128 && Y.bInferno))
        if (UsedHousing(Y) > BuildingRecycleHousingAfter(Y, B))
            return Y.bInferno ? TEXT("Recycling this Compound would leave trained monsters homeless. Use them in battle or build more Compounds first.")
                : TEXT("Recycling this Housing would leave trained monsters homeless. Use them in battle or build more Housing first.");
    if (B.Type == 26 && AcademyBusy(Y, B.Id)) return TEXT("Finish or cancel this Academy's monster research before recycling it.");
    if (B.Type == 116 && !Y.LabResearch.Type.IsEmpty() && Y.LabResearch.Building == B.Id)
        return TEXT("Finish or cancel this Monster Lab's research before recycling it.");
    const FString ChaosBusy = ChaosBuildingBusyReason(Y, B); if (!ChaosBusy.IsEmpty()) return ChaosBusy;
    if (B.Type == 114 && ActiveChampion(Y)) return TEXT("Freeze or release the champion in your Cage before recycling it.");
    if (B.Type == 119 && Y.Champions.ContainsByPredicate([](const FChampion& C) { return C.bFrozen; }))
        return TEXT("Thaw or release every frozen champion before recycling the Champion Chamber.");
    if (B.Type == 9 && Y.JuicerJourneys.ContainsByPredicate([&B](const FYard::FJuicerJourney& J) { return J.Building == B.Id; }))
        return TEXT("Wait for all reserved monsters to reach this Juicer before recycling it.");
    return FString();
}

FObject FBYMSimulation::FImpl::BuildingRecycleQuote(const FYard& Y, const FBuilding& B, const FRecycleViewLimits* Limits) const
{
    const FBuildingDef* D = Definition(B);
    const bool bInferno = Y.bInferno || (D && D->bInfernoCost);
    int64 Nominal[4] = {}, Actual[4] = {}, UnlockNominal[4] = {}, UnlockActual[4] = {};
    const bool bCancelUnlock = B.Type == 8 && !Y.MonsterUnlock.Type.IsEmpty() && Y.MonsterUnlock.Building == B.Id;
    if (bCancelUnlock) UnlockNominal[2] = Y.MonsterUnlock.PuttyPaid;
    for (int32 Resource = 0; Resource < 4; ++Resource)
    {
        // Sum attained levels then halve once; fortification, spent Shiny,
        // production stock and unfinished levels do not add to this refund.
        if (D && B.Level > 0) for (int32 Level = 0; Level < B.Level && Level < D->Levels.Num(); ++Level)
            Nominal[Resource] += D->Levels[Level].Cost[Resource];
        Nominal[Resource] /= 2;
        const int64 Capacity = Limits ? (bInferno ? Limits->Inferno[Resource] : Limits->Storage)
            : (bInferno ? InfernoCapacity(Y, Resource) : Storage(Y));
        const int64 Balance = bInferno ? InfernoBalance(Y, Resource) : Y.Resource[Resource];
        const int64 Room = FMath::Max<int64>(0, Capacity - Balance);
        // BUILDING8.RecycleB cancels/unlocks BEFORE BFOUNDATION.RecycleB.
        UnlockActual[Resource] = FMath::Min(UnlockNominal[Resource], Room);
        Actual[Resource] = FMath::Min(Nominal[Resource], Room - UnlockActual[Resource]);
    }
    FObject Quote = Obj(); Quote->SetStringField(TEXT("building"), B.Id);
    Quote->SetNumberField(TEXT("type"), B.Type); Quote->SetNumberField(TEXT("level"), B.Level);
    Quote->SetStringField(TEXT("resourceDomain"), bInferno ? TEXT("inferno") : TEXT("overworld"));
    Quote->SetObjectField(TEXT("refund"), ResourceObject(Actual)); Quote->SetObjectField(TEXT("nominalRefund"), ResourceObject(Nominal));
    Quote->SetObjectField(TEXT("unlockRefund"), ResourceObject(UnlockActual)); Quote->SetObjectField(TEXT("unlockNominalRefund"), ResourceObject(UnlockNominal));
    Quote->SetStringField(TEXT("unlockType"), bCancelUnlock ? Y.MonsterUnlock.Type : FString());
    Quote->SetStringField(TEXT("unlockJob"), bCancelUnlock ? Y.MonsterUnlock.JobId : FString());
    FArray Queue;
    if (B.Type == 13 || B.Type == 16) for (const FTraining& T : Y.Queue) if (T.Building == B.Id && T.Count > 0)
    {
        FObject Entry = Obj(); Entry->SetStringField(TEXT("id"), T.Id); Entry->SetStringField(TEXT("type"), T.Type);
        Entry->SetNumberField(TEXT("count"), T.Count); Queue.Add(MakeShared<FJsonValueObject>(Entry));
    }
    Quote->SetArrayField(TEXT("queueLost"), Queue);
    FObject Garrison = Obj();
    if (B.Type == 22) for (const auto& Entry : B.Garrison) if (Entry.Value > 0) Garrison->SetNumberField(Entry.Key, Entry.Value);
    Quote->SetObjectField(TEXT("garrisonLost"), Garrison);
    // Production keeps running while a confirmation is open. Consent binds the
    // producer's source capacity, not a rapidly changing observed amount. The
    // current amount is private display metadata outside the exact quote.
    const FLevel* Level = Stats(B);
    Quote->SetNumberField(TEXT("storedLossLimit"), B.Type >= 1 && B.Type <= 4 && Level ? Level->Capacity : 0.);
    // Storage and housing only need a post-removal scan for the actual
    // capacity buildings. Keep the exact production rounding and caps there.
    const int32 HousingAfter = Limits && B.Type != (Y.bInferno ? 128 : 15)
        ? Limits->Housing : BuildingRecycleHousingAfter(Y, B);
    const int64 StorageAfter = !Y.bInferno && bInferno
        ? (Limits ? Limits->Inferno[0] : InfernoCapacity(Y, 0))
        : (Limits && B.Type != 6 ? Limits->Storage : BuildingRecycleStorageAfter(Y, B));
    Quote->SetNumberField(TEXT("housingAfter"), HousingAfter);
    Quote->SetNumberField(TEXT("storageAfter"), static_cast<double>(StorageAfter));
    return Quote;
}

FObject FBYMSimulation::FImpl::BuildingRecycleJSON(const FYard& Y, const FBuilding& B, const FRecycleViewLimits& Limits) const
{
    const FString Reason = BuildingRecycleReason(Y, B); FObject O = Obj(), Quote = BuildingRecycleQuote(Y, B, &Limits);
    O->SetBoolField(TEXT("canRecycle"), Reason.IsEmpty()); O->SetStringField(TEXT("reason"), Reason); O->SetObjectField(TEXT("quote"), Quote);
    O->SetNumberField(TEXT("storedLost"), B.Type >= 1 && B.Type <= 4 ? FMath::Max(0., B.Stored) : 0.);
    bool bOverflow = false;
    for (const TCHAR* Resource : {TEXT("twigs"), TEXT("pebbles"), TEXT("putty"), TEXT("goo")})
        bOverflow |= Number(Child(Quote, TEXT("refund")), Resource) < Number(Child(Quote, TEXT("nominalRefund")), Resource)
            || Number(Child(Quote, TEXT("unlockRefund")), Resource) < Number(Child(Quote, TEXT("unlockNominalRefund")), Resource);
    O->SetBoolField(TEXT("overflow"), bOverflow);
    FString Warning = TEXT("Recycling permanently removes this building. This cannot be undone.");
    if (Array(Quote, TEXT("queueLost")).Num() > 0) Warning += TEXT("\nIts queued and currently hatching monsters will be lost. Their Goo or Magma is not refunded. Cancel them individually first to recover their paid resources.");
    if (Child(Quote, TEXT("garrisonLost"))->Values.Num() > 0) Warning += TEXT("\nThe monsters inside this Bunker will be permanently removed without a resource refund.");
    if (Number(Quote, TEXT("storedLossLimit")) > 0) Warning += TEXT("\nAll uncollected resources in this producer, including any produced while this confirmation is open, will be lost up to the displayed maximum. Collect them first if you want to keep them.");
    if (!Str(Quote, TEXT("unlockType")).IsEmpty()) Warning += TEXT("\nIts current monster unlock will be cancelled. The separate unlock refund is credited first.");
    if (B.Type == 6) Warning += TEXT("\nStorage capacity falls after recycling. Resources already in your wallet remain, even above the smaller capacity.");
    if (B.Type == 5) Warning += TEXT("\nYou need a completed, functioning Flinger before starting another invasion.");
    if (bOverflow) Warning += TEXT("\nStorage cannot hold the entire refund. The excess will be lost.");
    O->SetStringField(TEXT("warning"), Warning); return O;
}

FString FBYMSimulation::FImpl::ExecuteRecycleBuilding(FYard& Y, const FObject& Params)
{
    FBuilding* B = FindBuilding(Y, Str(Params, TEXT("building")));
    if (!B) return Reply(false, TEXT("That building no longer belongs to your yard."));
    const FString Reason = BuildingRecycleReason(Y, *B); if (!Reason.IsEmpty()) return Reply(false, Reason);
    const FObject Quote = BuildingRecycleQuote(Y, *B);
    if (!BYMBuildingRecycleDetail::SameQuote(Child(Params, TEXT("expectedQuote")), Quote))
        return Reply(false, TEXT("This building, its contents, or your refund has changed. Open Recycle again and review the current confirmation."));
    // All validation precedes mutation. Commit the already compared host quote,
    // never values supplied by the client. Crediting occurs before silo removal.
    const FString Id = B->Id; const int32 Type = B->Type;
    const bool bInferno = Str(Quote, TEXT("resourceDomain")) == TEXT("inferno");
    int64 Refund[4] = {}, UnlockRefund[4] = {};
    if (!ReadResources(Child(Quote, TEXT("refund")), Refund) || !ReadResources(Child(Quote, TEXT("unlockRefund")), UnlockRefund))
        return Reply(false, TEXT("The server could not verify the recycling refund."));
    if (!Str(Quote, TEXT("unlockType")).IsEmpty()) Y.MonsterUnlock = FMonsterJob();
    for (int32 Resource = 0; Resource < 4; ++Resource)
    {
        if (bInferno) AddInfernoResource(Y, Resource, Refund[Resource] + UnlockRefund[Resource]);
        else Y.Resource[Resource] += Refund[Resource] + UnlockRefund[Resource];
    }
    if (Type == 13 || Type == 16) Y.Queue.RemoveAll([&Id](const FTraining& T) { return T.Building == Id; });
    if (Type == 9)
    {
        Y.JuicerActivity.Remove(Id);
        Y.JuicerEffects.RemoveAll([&Id](const FObject& Event) { return Str(Event, TEXT("building")) == Id; });
    }
    Y.Buildings.RemoveAll([&Id](const FBuilding& Entry) { return Entry.Id == Id; });
    // Normally there is no job on a completed idle building. Clear stale visual
    // reservations defensively without touching any unrelated worker or job.
    ReleaseWorker(Y, TEXT("construction"), Id, Now); ReleaseWorker(Y, TEXT("upgrade"), Id, Now);
    return Reply(true, TEXT("Building recycled. The confirmed resources were returned to storage."));
}
