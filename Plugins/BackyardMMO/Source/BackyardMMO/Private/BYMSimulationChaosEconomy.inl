FObject FBYMSimulation::FImpl::ChaosJobJSON(const FYard& Y, bool bResearch) const
{
    const FYard::FChaosJob& J = bResearch ? Y.ChaosResearch : Y.ChaosProduction;
    FObject O = Obj(); if (J.Type.IsEmpty()) return O;
    FString CancelReason = ChaosAccessReason(Y, bResearch), FinishReason = CancelReason;
    const int32 Price = ChaosTimePrice(J.Remaining);
    if (FinishReason.IsEmpty() && Y.Shiny < Price) FinishReason = TEXT("Not enough Shiny.");
    int64 Refund[4], Lost[4];
    for (int32 I = 0; I < 4; ++I) { Refund[I] = ChaosRefund(Y, J, I); Lost[I] = J.Paid[I] - Refund[I]; }
    O->SetStringField(TEXT("id"), J.Id); O->SetStringField(TEXT("type"), J.Type); O->SetStringField(TEXT("building"), J.Building);
    O->SetNumberField(TEXT("targetLevel"), J.TargetLevel); O->SetNumberField(TEXT("remaining"), J.Remaining);
    O->SetNumberField(TEXT("seconds"), J.Seconds); O->SetNumberField(TEXT("startedAt"), J.StartedAt);
    O->SetBoolField(TEXT("paused"), !ChaosJobRunning(Y, J));
    O->SetObjectField(TEXT("paid"), BYMChaosEconomy::Wallet(J.Paid)); O->SetObjectField(TEXT("refund"), BYMChaosEconomy::Wallet(Refund));
    O->SetObjectField(TEXT("lost"), BYMChaosEconomy::Wallet(Lost));
    O->SetNumberField(TEXT("finishPrice"), Price); O->SetBoolField(TEXT("canFinish"), FinishReason.IsEmpty()); O->SetStringField(TEXT("finishReason"), FinishReason);
    O->SetBoolField(TEXT("canCancel"), CancelReason.IsEmpty()); O->SetStringField(TEXT("cancelReason"), CancelReason);
    return O;
}

FObject FBYMSimulation::FImpl::ChaosJSON(const FYard& Y) const
{
    FObject O = Obj(), Stock = Obj(); O->SetNumberField(TEXT("revision"), Y.ChaosRevision);
    O->SetStringField(TEXT("resourceDomain"), TEXT("inferno")); O->SetBoolField(TEXT("infernoUnlocked"), InfernoUnlocked(Y));
    O->SetNumberField(TEXT("underHallLevel"), UnderHallLevel(Y)); O->SetNumberField(TEXT("shiny"), static_cast<double>(Y.Shiny));
    int64 Balance[4], Capacity[4];
    for (int32 I = 0; I < 4; ++I) { Balance[I] = InfernoBalance(Y, I); Capacity[I] = InfernoCapacity(Y, I); }
    O->SetObjectField(TEXT("resources"), BYMChaosEconomy::Wallet(Balance)); O->SetObjectField(TEXT("capacity"), BYMChaosEconomy::Wallet(Capacity));
    for (bool bResearch : {false, true})
    {
        const FBuilding* B = ChaosBuilding(Y, bResearch); const FString Reason = ChaosAccessReason(Y, bResearch); FObject Building = Obj();
        Building->SetStringField(TEXT("building"), B ? B->Id : FString()); Building->SetNumberField(TEXT("level"), B ? B->Level : 0);
        Building->SetBoolField(TEXT("present"), B != nullptr); Building->SetBoolField(TEXT("canOpen"), Reason.IsEmpty()); Building->SetStringField(TEXT("reason"), Reason);
        Building->SetObjectField(TEXT("job"), ChaosJobJSON(Y, bResearch)); O->SetObjectField(bResearch ? TEXT("lab") : TEXT("factory"), Building);
    }
    if (!Y.ChaosStock.IsEmpty())
    {
        Stock->SetStringField(TEXT("id"), Y.ChaosStockId); Stock->SetStringField(TEXT("type"), Y.ChaosStock);
        Stock->SetNumberField(TEXT("level"), ChaosLevel(Y, Y.ChaosStock));
    }
    O->SetObjectField(TEXT("stock"), Stock);
    auto StatsObject = [](const FChaosLevel& L)
    {
        FObject S = Obj(); S->SetNumberField(TEXT("range"), L.Range); S->SetNumberField(TEXT("duration"), L.Duration);
        S->SetNumberField(TEXT("damage"), L.Damage); S->SetNumberField(TEXT("durability"), L.Durability); S->SetNumberField(TEXT("lootRate"), L.LootRate); return S;
    };
    FArray Weapons;
    for (const FChaosDefinition& D : ChaosWeapons)
    {
        const int32 Level = ChaosLevel(Y, D.Id); FObject W = Obj();
        W->SetStringField(TEXT("type"), D.Id); W->SetStringField(TEXT("name"), D.Name); W->SetStringField(TEXT("description"), D.Description);
        W->SetStringField(TEXT("tooltip"), D.Tooltip); W->SetStringField(TEXT("image"), D.Image); W->SetStringField(TEXT("icon"), D.Icon);
        W->SetNumberField(TEXT("level"), Level); W->SetNumberField(TEXT("maxLevel"), 10);
        W->SetObjectField(TEXT("stats"), StatsObject(D.Levels[FMath::Max(1, Level) - 1]));
        W->SetObjectField(TEXT("nextStats"), StatsObject(D.Levels[FMath::Min(10, Level + 1) - 1]));
        for (bool bResearch : {false, true})
        {
            const int32 Target = bResearch ? FMath::Min(10, Level + 1) : Level;
            const FChaosLevel& L = D.Levels[FMath::Max(1, Target) - 1]; const FChaosCost& C = bResearch ? L.Research : L.Production;
            FObject Quote = Obj(); Quote->SetNumberField(TEXT("targetLevel"), Target);
            Quote->SetObjectField(TEXT("cost"), BYMChaosEconomy::Wallet(C.Cost)); Quote->SetObjectField(TEXT("rawCost"), BYMChaosEconomy::RawWallet(C.RawCost));
            Quote->SetNumberField(TEXT("seconds"), C.Seconds); Quote->SetNumberField(TEXT("instantPrice"), ChaosInstantPrice(C));
            Quote->SetNumberField(TEXT("missingPrice"), ChaosMissingPrice(Y, C));
            const FString Start = ChaosActionReason(Y, D, Target, bResearch, 0), Instant = ChaosActionReason(Y, D, Target, bResearch, 1), Missing = ChaosActionReason(Y, D, Target, bResearch, 2);
            Quote->SetBoolField(TEXT("canStart"), Start.IsEmpty()); Quote->SetStringField(TEXT("startReason"), Start);
            Quote->SetBoolField(TEXT("canInstant"), Instant.IsEmpty()); Quote->SetStringField(TEXT("instantReason"), Instant);
            Quote->SetBoolField(TEXT("canBuyMissing"), Missing.IsEmpty()); Quote->SetStringField(TEXT("missingReason"), Missing);
            W->SetObjectField(bResearch ? TEXT("research") : TEXT("production"), Quote);
        }
        Weapons.Add(MakeShared<FJsonValueObject>(W));
    }
    O->SetArrayField(TEXT("weapons"), Weapons); return O;
}

FString FBYMSimulation::FImpl::ExecuteChaos(FYard& Y, const FString& Op, const FObject& P)
{
    const bool bResearchStart = Op == TEXT("chaosResearch") || Op == TEXT("chaosResearchInstant") || Op == TEXT("chaosResearchMissing");
    const bool bProductionStart = Op == TEXT("chaosProduce") || Op == TEXT("chaosProduceInstant") || Op == TEXT("chaosProduceMissing");
    const bool bCancel = Op == TEXT("chaosCancel"), bFinish = Op == TEXT("chaosFinish");
    if (!bResearchStart && !bProductionStart && !bCancel && !bFinish) return Reply(false, TEXT("Unknown Chaos action."));
    const FString Kind = Str(P, TEXT("kind"));
    if ((bCancel || bFinish) && Kind != TEXT("research") && Kind != TEXT("production")) return Reply(false, TEXT("Choose a current Chaos job."));
    const bool bResearch = bResearchStart || ((bCancel || bFinish) && Kind == TEXT("research"));
    const FString Access = ChaosAccessReason(Y, bResearch); if (!Access.IsEmpty()) return Reply(false, Access);
    const FBuilding* Building = ChaosBuilding(Y, bResearch); int32 Revision = -1;
    if (!Building || Str(P, TEXT("building")) != Building->Id || !Integer(P, TEXT("revision"), 0, 999999999, Revision) || Revision != Y.ChaosRevision)
        return Reply(false, TEXT("The Chaos building or quote changed. Review the current offer."));
    FYard::FChaosJob& Job = bResearch ? Y.ChaosResearch : Y.ChaosProduction;
    if (bCancel || bFinish)
    {
        if (Job.Type.IsEmpty() || Str(P, TEXT("job")) != Job.Id || Job.Building != Building->Id)
            return Reply(false, TEXT("That Chaos job has already finished or changed."));
        if (bCancel)
        {
            int64 Minimum[4], Refund[4];
            if (!BYMChaosEconomy::WalletQuote(Child(P, TEXT("minRefund")), Minimum)) return Reply(false, TEXT("Review the complete Inferno resource refund."));
            bool bLost = false;
            for (int32 I = 0; I < 4; ++I)
            {
                Refund[I] = ChaosRefund(Y, Job, I); bLost = bLost || Refund[I] < Job.Paid[I];
                if (Refund[I] < Minimum[I]) return Reply(false, TEXT("Inferno storage changed. Review the refund before cancelling."));
            }
            for (int32 I = 0; I < 4; ++I) AddInfernoResource(Y, I, Refund[I]);
            Job = FYard::FChaosJob(); ++Y.ChaosRevision;
            return Reply(true, bLost ? TEXT("Chaos job cancelled. Paid resources were refunded within Inferno storage; the confirmed overflow was lost.") : TEXT("Chaos job cancelled and its paid Inferno resources refunded."));
        }
        int32 Maximum = -1; const int32 Price = ChaosTimePrice(Job.Remaining);
        if (!Integer(P, TEXT("maxPrice"), 0, 1000000000, Maximum) || Price > Maximum) return Reply(false, TEXT("Review the current Chaos Finish Now price."));
        if (Y.Shiny < Price) return Reply(false, TEXT("Not enough Shiny."));
        Y.Shiny -= Price; CompleteChaosJob(Y, bResearch);
        return Reply(true, bResearch ? TEXT("Chaos research completed.") : TEXT("Chaos weapon ready in the Factory."));
    }
    const int32 Mode = Op.EndsWith(TEXT("Instant")) ? 1 : (Op.EndsWith(TEXT("Missing")) ? 2 : 0);
    const FString Type = Str(P, TEXT("type")); const FChaosDefinition* D = ChaosWeapon(Type); int32 Target = 0;
    if (!D || !Integer(P, TEXT("targetLevel"), 1, 10, Target)) return Reply(false, TEXT("Choose an original Chaos weapon and review its level."));
    const FString Reason = ChaosActionReason(Y, *D, Target, bResearch, Mode); if (!Reason.IsEmpty()) return Reply(false, Reason);
    const FChaosCost& C = bResearch ? D->Levels[Target - 1].Research : D->Levels[Target - 1].Production;
    const int32 Price = Mode == 1 ? ChaosInstantPrice(C) : (Mode == 2 ? ChaosMissingPrice(Y, C) : 0);
    int32 Maximum = -1; int64 MaximumCost[4];
    if (Mode != 0 && (!Integer(P, TEXT("maxPrice"), 0, 1000000000, Maximum) || Price > Maximum)) return Reply(false, TEXT("The Shiny price exceeds the confirmed Chaos quote."));
    if (Mode != 1)
    {
        if (!BYMChaosEconomy::WalletQuote(Child(P, TEXT("maxCost")), MaximumCost)) return Reply(false, TEXT("Review all four Inferno resource costs."));
        for (int32 I = 0; I < 4; ++I) if (C.Cost[I] > MaximumCost[I]) return Reply(false, TEXT("The resource price exceeds the confirmed Chaos quote."));
    }
    // Every condition is checked before debiting either wallet. A missing-resource
    // purchase consumes its bought resources directly; no transient over-cap stock.
    FYard::FChaosJob NewJob; NewJob.Id = NewId(); NewJob.Type = Type; NewJob.Building = Building->Id;
    NewJob.TargetLevel = Target; NewJob.Remaining = NewJob.Seconds = C.Seconds; NewJob.StartedAt = Now;
    if (Mode != 1)
        for (int32 I = 0; I < 4; ++I)
        {
            NewJob.Paid[I] = C.Cost[I];
            AddInfernoResource(Y, I, -(Mode == 2 ? FMath::Min(InfernoBalance(Y, I), C.Cost[I]) : C.Cost[I]));
        }
    Y.Shiny -= Price; Job = MoveTemp(NewJob);
    if (Mode == 1) CompleteChaosJob(Y, bResearch);
    else ++Y.ChaosRevision;
    return Reply(true, Mode == 1 ? (bResearch ? TEXT("Chaos weapon researched instantly.") : TEXT("Chaos weapon built instantly."))
        : (bResearch ? TEXT("Chaos weapon research started.") : TEXT("Chaos weapon production started.")));
}

void FBYMSimulation::FImpl::CompleteChaosJob(FYard& Y, bool bResearch) const
{
    FYard::FChaosJob& J = bResearch ? Y.ChaosResearch : Y.ChaosProduction;
    if (J.Type.IsEmpty()) return;
    const FChaosDefinition* D = ChaosWeapon(J.Type); if (!D) return;
    if (bResearch) Y.ChaosLevels.Add(J.Type, J.TargetLevel);
    else { Y.ChaosStock = J.Type; Y.ChaosStockId = NewId(); }
    ReportActivity(Y, FString::Printf(TEXT("%s: %s level %d."),
        bResearch ? TEXT("Chaos research completed") : TEXT("Chaos weapon ready"),
        *D->Name, bResearch ? J.TargetLevel : ChaosLevel(Y, J.Type)), TEXT("research completions"));
    J = FYard::FChaosJob(); Y.ChaosRevision = FMath::Min(1000000000, Y.ChaosRevision + 1); Y.bMissionsDirty = true;
    // Finish Now and instant research return directly to the native UI without
    // another economy tick. Publish the completed milestone and its new claim
    // token atomically with the learned level, as timed research already does.
    RefreshMissions(Y);
}

void FBYMSimulation::FImpl::AdvanceChaos(FYard& Y, double Elapsed) const
{
    if (!FMath::IsFinite(Elapsed) || Elapsed < 0) return;
    for (bool bResearch : {true, false})
    {
        FYard::FChaosJob& J = bResearch ? Y.ChaosResearch : Y.ChaosProduction;
        if (!ChaosJobRunning(Y, J)) continue;
        J.Remaining = FMath::Max(0., J.Remaining - Elapsed);
        if (J.Remaining <= 0.) CompleteChaosJob(Y, bResearch);
    }
}

double FBYMSimulation::FImpl::ChaosNextCompletion(const FYard& Y) const
{
    double Seconds = 31536001.;
    if (ChaosJobRunning(Y, Y.ChaosResearch)) Seconds = FMath::Min(Seconds, Y.ChaosResearch.Remaining);
    if (ChaosJobRunning(Y, Y.ChaosProduction)) Seconds = FMath::Min(Seconds, Y.ChaosProduction.Remaining);
    return Seconds;
}

bool FBYMSimulation::FImpl::ChaosBotDecision(FYard& Y)
{
    if (!Y.bBot || IsBeginnerRival(Y) || Y.Decisions % 17 != 0 || !InfernoUnlocked(Y) || ChaosWeapons.IsEmpty()) return false;
    const int32 First = static_cast<int32>((GetTypeHash(Y.Id) + static_cast<uint32>(Y.Decisions / 17)) % 3);
    for (bool bResearch : {false, true})
        for (int32 Offset = 0; Offset < 3; ++Offset)
        {
            const FChaosDefinition& D = ChaosWeapons[(First + Offset) % 3]; const int32 Target = ChaosLevel(Y, D.Id) + (bResearch ? 1 : 0);
            if (!ChaosActionReason(Y, D, Target, bResearch, 0).IsEmpty()) continue;
            const FChaosCost& C = bResearch ? D.Levels[Target - 1].Research : D.Levels[Target - 1].Production;
            bool bAffordableReserve = true;
            for (int32 I = 0; I < 4; ++I) if (C.Cost[I] > InfernoBalance(Y, I) * 3 / 4) bAffordableReserve = false;
            if (!bAffordableReserve) continue;
            const FBuilding* B = ChaosBuilding(Y, bResearch); if (!B) continue;
            FObject P = Obj(), Response; P->SetStringField(TEXT("building"), B->Id); P->SetStringField(TEXT("type"), D.Id);
            P->SetNumberField(TEXT("targetLevel"), Target); P->SetNumberField(TEXT("revision"), Y.ChaosRevision);
            P->SetObjectField(TEXT("maxCost"), BYMChaosEconomy::Wallet(C.Cost));
            Decode(Execute(Y.Id, bResearch ? TEXT("chaosResearch") : TEXT("chaosProduce"), P), Response);
            if (Flag(Response, TEXT("ok"))) return true;
        }
    return false;
}
