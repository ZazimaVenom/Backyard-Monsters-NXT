// MONSTERLAB and MONSTERLABPOPUP's active ordinary-yard research branch.
bool FBYMSimulation::FImpl::LoadLabRules(FString& Error)
{
    const auto Plugin = IPluginManager::Get().FindPlugin(TEXT("BackyardMMO"));
    FString Text; FObject Root;
    auto Fail = [&](const TCHAR* Why) { Error = FString(TEXT("Invalid original Monster Lab rules: ")) + Why; return false; };
    if (!Plugin || !FFileHelper::LoadFileToString(Text, *FPaths::Combine(Plugin->GetContentDir(), TEXT("Data/lab-rules.json")))
        || !Decode(Text, Root)) return Fail(TEXT("missing data"));
    int32 Schema = 0, Type = 0, Maximum = 0; const FArray* Powers = nullptr;
    if (!Integer(Root, TEXT("schema"), 1, 1, Schema) || !Integer(Root, TEXT("buildingType"), 116, 116, Type)
        || !Integer(Root, TEXT("maxPowerLevel"), 3, 3, Maximum) || !Root->TryGetArrayField(TEXT("powers"), Powers)
        || !Powers || Powers->Num() != 10) return Fail(TEXT("schema or power count"));
    const TArray<FString> Expected{TEXT("C3"), TEXT("C4"), TEXT("C7"), TEXT("C8"), TEXT("C5"), TEXT("C9"), TEXT("C11"), TEXT("C13"), TEXT("C14"), TEXT("C12")};
    TArray<FLabPowerDefinition> Loaded;
    for (int32 Index = 0; Index < Powers->Num(); ++Index)
    {
        const auto& Value = (*Powers)[Index];
        if (!Value || Value->Type != EJson::Object) return Fail(TEXT("power object"));
        const FObject Power = Value->AsObject(); FLabPowerDefinition D; D.Type = Str(Power, TEXT("type"));
        const FArray* Levels = nullptr;
        if (D.Type != Expected[Index] || !Monsters.Contains(D.Type) || !Integer(Power, TEXT("order"), Index + 1, Index + 1, D.Order)
            || !Power->TryGetArrayField(TEXT("levels"), Levels) || !Levels || Levels->Num() != 3) return Fail(TEXT("power identity or levels"));
        for (int32 Level = 0; Level < 3; ++Level)
        {
            const auto& LevelValue = (*Levels)[Level];
            if (!LevelValue || LevelValue->Type != EJson::Object) return Fail(TEXT("level object"));
            const FObject L = LevelValue->AsObject(); int32 NumberValue = 0, LabLevel = 0, MonsterLevelValue = 0;
            if (!Integer(L, TEXT("level"), Level + 1, Level + 1, NumberValue)
                || !Integer(L, TEXT("requiredLabLevel"), Level + 1, Level + 1, LabLevel)
                || !Integer(L, TEXT("requiredMonsterLevel"), Level + 2, Level + 2, MonsterLevelValue)
                || !Integer(L, TEXT("putty"), 1, 1000000000, D.Putty[Level])
                || !Integer(L, TEXT("seconds"), 1, 31536000, D.Seconds[Level])) return Fail(TEXT("level costs or prerequisites"));
        }
        Loaded.Add(MoveTemp(D));
    }
    LabPowers = MoveTemp(Loaded); return true;
}

const FBYMSimulation::FImpl::FLabPowerDefinition* FBYMSimulation::FImpl::LabPower(const FString& Type) const
{ return LabPowers.FindByPredicate([&Type](const FLabPowerDefinition& D) { return D.Type == Type; }); }

const FBuilding* FBYMSimulation::FImpl::MonsterLab(const FYard& Y) const
{ return Y.Buildings.FindByPredicate([](const FBuilding& B) { return B.Type == 116 && B.Level > 0; }); }

FString FBYMSimulation::FImpl::LabAccessReason(const FYard& Y) const
{
    if (IsMapSite(Y.Id)) return TEXT("Use the Monster Lab in your own backyard.");
    if (Busy(Y.Id)) return TEXT("Manage Monster Lab research after the current battle.");
    const FBuilding* B = MonsterLab(Y);
    if (!B) return TEXT("Complete a Monster Lab first.");
    const FLevel* L = Stats(*B);
    if (!L || B->HP < L->HP || B->bRepairing) return TEXT("Repair the Monster Lab to full health first.");
    if (HasWork(*B)) return TEXT("Wait for the Monster Lab upgrade to finish.");
    return FString();
}

int32 FBYMSimulation::FImpl::LabInstantPrice(const FLabPowerDefinition& D, int32 Target) const
{
    if (Target < 1 || Target > 3) return 0;
    // GetTimeCost(full source duration, false) plus the original Putty fee.
    // Administrative research timing does not change this source purchase price.
    const double Seconds = D.Seconds[Target - 1];
    const double Time = FMath::Min(std::ceil(Seconds * 20. / 3600.), std::floor(std::sqrt(Seconds * .8)));
    const double Resource = std::ceil(std::pow(std::sqrt(D.Putty[Target - 1] / 2.), .75));
    return static_cast<int32>(Time + Resource);
}

int32 FBYMSimulation::FImpl::LabFinishPrice(const FYard& Y) const
{
    // STORE.GetTimeCost receives an int from the absolute Lab expiry. Keep
    // that truncation, including the source free finish at <=300 seconds.
    const double Remaining = std::floor(FMath::Max(0., Y.LabResearch.ReadyAt - Now));
    return Remaining <= 300. ? 0 : static_cast<int32>(FMath::Min(std::ceil(Remaining * 20. / 3600.), std::floor(std::sqrt(Remaining * .8))));
}

int64 FBYMSimulation::FImpl::LabRefund(const FYard& Y) const
{ return FMath::Min<int64>(Y.LabResearch.PuttyPaid, FMath::Max<int64>(0, Storage(Y) - Y.Resource[2])); }

FString FBYMSimulation::FImpl::LabResearchReason(const FYard& Y, const FLabPowerDefinition& D, int32 Target, bool bInstant) const
{
    const FString Access = LabAccessReason(Y); if (!Access.IsEmpty()) return Access;
    if (Y.LabRevision >= 1000000000) return TEXT("This yard cannot accept another Monster Lab action.");
    if (!Y.LabResearch.Type.IsEmpty()) return TEXT("Finish or cancel the current Monster Lab research first.");
    const int32 Current = Y.MonsterPowers.FindRef(D.Type);
    if (Current >= 3) return TEXT("This monster power is fully researched.");
    if (Target != Current + 1 || Target < 1 || Target > 3) return TEXT("Review this monster's next power level.");
    if (MonsterLevel(Y, D.Type) < 1) return TEXT("Unlock this monster in the Monster Locker first.");
    const FBuilding* Lab = MonsterLab(Y);
    if (!Lab || Lab->Level < Target) return TEXT("Upgrade the Monster Lab for this power level.");
    if (MonsterLevel(Y, D.Type) < Target + 1) return TEXT("Train this monster to the required level in the Monster Academy.");
    if (bInstant)
    { if (Y.Shiny < LabInstantPrice(D, Target)) return TEXT("Not enough Shiny."); }
    else if (Y.Resource[2] < D.Putty[Target - 1]) return TEXT("Not enough Putty.");
    return FString();
}

FObject FBYMSimulation::FImpl::LabJSON(const FYard& Y) const
{
    FObject O = Obj(), Job = Obj(); const FBuilding* Lab = MonsterLab(Y); const FString Access = LabAccessReason(Y);
    O->SetBoolField(TEXT("present"), Lab != nullptr); O->SetStringField(TEXT("building"), Lab ? Lab->Id : FString());
    O->SetNumberField(TEXT("level"), Lab ? Lab->Level : 0); O->SetNumberField(TEXT("revision"), Y.LabRevision);
    O->SetBoolField(TEXT("canOpen"), Access.IsEmpty()); O->SetStringField(TEXT("reason"), Access);
    FArray Powers;
    for (const FLabPowerDefinition& D : LabPowers)
    {
        FObject P = Obj(); const int32 Level = Y.MonsterPowers.FindRef(D.Type), Target = FMath::Min(3, Level + 1);
        const FString StartReason = LabResearchReason(Y, D, Target, false), InstantReason = LabResearchReason(Y, D, Target, true);
        P->SetStringField(TEXT("type"), D.Type); P->SetNumberField(TEXT("order"), D.Order); P->SetNumberField(TEXT("level"), Level);
        P->SetNumberField(TEXT("targetLevel"), Target); P->SetNumberField(TEXT("maxLevel"), 3);
        P->SetNumberField(TEXT("requiredLabLevel"), Target); P->SetNumberField(TEXT("requiredMonsterLevel"), Target + 1);
        P->SetNumberField(TEXT("putty"), D.Putty[Target - 1]); P->SetNumberField(TEXT("sourceSeconds"), D.Seconds[Target - 1]);
        P->SetNumberField(TEXT("seconds"), FMath::Max(1., D.Seconds[Target - 1] * ProgressionMultiplier()));
        P->SetNumberField(TEXT("instantPrice"), LabInstantPrice(D, Target));
        P->SetBoolField(TEXT("canStart"), StartReason.IsEmpty()); P->SetStringField(TEXT("startReason"), StartReason);
        P->SetBoolField(TEXT("canInstant"), InstantReason.IsEmpty()); P->SetStringField(TEXT("instantReason"), InstantReason);
        Powers.Add(MakeShared<FJsonValueObject>(P));
    }
    if (!Y.LabResearch.Type.IsEmpty())
    {
        const FYard::FLabJob& J = Y.LabResearch; FString CancelReason = Access, FinishReason = Access;
        if (Y.LabRevision >= 1000000000) CancelReason = FinishReason = TEXT("This yard cannot accept another Monster Lab action.");
        const int32 Price = LabFinishPrice(Y);
        if (FinishReason.IsEmpty() && Y.Shiny < Price) FinishReason = TEXT("Not enough Shiny.");
        Job->SetStringField(TEXT("id"), J.Id); Job->SetStringField(TEXT("type"), J.Type); Job->SetStringField(TEXT("building"), J.Building);
        Job->SetNumberField(TEXT("targetLevel"), J.TargetLevel); Job->SetNumberField(TEXT("startedAt"), J.StartedAt);
        Job->SetNumberField(TEXT("readyAt"), J.ReadyAt); Job->SetNumberField(TEXT("remaining"), FMath::Max(0., J.ReadyAt - Now));
        Job->SetNumberField(TEXT("puttyPaid"), static_cast<double>(J.PuttyPaid)); Job->SetNumberField(TEXT("refundPutty"), static_cast<double>(LabRefund(Y)));
        Job->SetNumberField(TEXT("lostPutty"), static_cast<double>(J.PuttyPaid - LabRefund(Y)));
        Job->SetBoolField(TEXT("canCancel"), CancelReason.IsEmpty()); Job->SetStringField(TEXT("cancelReason"), CancelReason);
        Job->SetNumberField(TEXT("finishPrice"), Price); Job->SetBoolField(TEXT("canFinish"), FinishReason.IsEmpty()); Job->SetStringField(TEXT("finishReason"), FinishReason);
    }
    O->SetObjectField(TEXT("job"), Job); O->SetArrayField(TEXT("powers"), Powers); return O;
}

FString FBYMSimulation::FImpl::ExecuteLab(FYard& Y, const FString& Op, const FObject& P)
{
    const FString Access = LabAccessReason(Y); if (!Access.IsEmpty()) return Reply(false, Access);
    const FBuilding* Lab = MonsterLab(Y); int32 Revision = -1;
    if (!Lab || Str(P, TEXT("building")) != Lab->Id || !Integer(P, TEXT("revision"), 0, 999999999, Revision) || Revision != Y.LabRevision)
        return Reply(false, TEXT("The Monster Lab or research quote changed. Review the current offer."));
    if (Op == TEXT("labStart") || Op == TEXT("labInstant"))
    {
        const FString Type = Str(P, TEXT("type")); const FLabPowerDefinition* D = LabPower(Type); int32 Target = 0, Maximum = -1;
        const bool Instant = Op == TEXT("labInstant");
        if (!D || !Integer(P, TEXT("targetLevel"), 1, 3, Target) || !Integer(P, Instant ? TEXT("maxPrice") : TEXT("maxPutty"), 0, 1000000000, Maximum))
            return Reply(false, TEXT("Choose a valid original monster power and review its price."));
        const FString Reason = LabResearchReason(Y, *D, Target, Instant); if (!Reason.IsEmpty()) return Reply(false, Reason);
        const int32 Cost = Instant ? LabInstantPrice(*D, Target) : D->Putty[Target - 1];
        if (Cost > Maximum) return Reply(false, TEXT("The research price exceeds the confirmed quote."));
        if (Instant) { Y.Shiny -= Cost; Y.MonsterPowers.Add(Type, Target); }
        else
        {
            FYard::FLabJob J; J.Id = NewId(); J.Type = Type; J.Building = Lab->Id; J.TargetLevel = Target;
            J.PuttyPaid = Cost; J.StartedAt = Now; J.ReadyAt = Now + FMath::Max(1., D->Seconds[Target - 1] * ProgressionMultiplier());
            Y.Resource[2] -= Cost; Y.LabResearch = MoveTemp(J);
        }
        ++Y.LabRevision;
        return Reply(true, Instant ? TEXT("Monster power researched instantly.") : TEXT("Monster power research started."));
    }
    if (Op != TEXT("labCancel") && Op != TEXT("labFinish")) return Reply(false, TEXT("Unknown Monster Lab action."));
    if (Y.LabResearch.Type.IsEmpty() || Str(P, TEXT("job")) != Y.LabResearch.Id || Y.LabResearch.Building != Lab->Id)
        return Reply(false, TEXT("That research job has already finished or changed."));
    if (Op == TEXT("labCancel"))
    {
        int32 Minimum = -1;
        if (!Integer(P, TEXT("minRefund"), 0, 1000000000, Minimum) || LabRefund(Y) < Minimum)
            return Reply(false, TEXT("Storage changed. Review the Putty refund before cancelling."));
        const int64 Refund = LabRefund(Y), Lost = Y.LabResearch.PuttyPaid - Refund;
        Y.Resource[2] += Refund; Y.LabResearch = FYard::FLabJob(); ++Y.LabRevision;
        return Reply(true, Lost > 0 ? TEXT("Research cancelled. Putty refunded within available storage; the confirmed overflow was lost.") : TEXT("Research cancelled and paid Putty refunded."));
    }
    int32 Maximum = -1; const int32 Price = LabFinishPrice(Y);
    if (!Integer(P, TEXT("maxPrice"), 0, 1000000000, Maximum) || Price > Maximum)
        return Reply(false, TEXT("Review the current research Finish Now price."));
    if (Y.Shiny < Price) return Reply(false, TEXT("Not enough Shiny."));
    Y.Shiny -= Price; Y.MonsterPowers.Add(Y.LabResearch.Type, Y.LabResearch.TargetLevel);
    Y.LabResearch = FYard::FLabJob(); ++Y.LabRevision;
    return Reply(true, TEXT("Monster power research completed."));
}

void FBYMSimulation::FImpl::AdvanceLab(FYard& Y, double At) const
{
    if (!Y.LabResearch.Type.IsEmpty() && Y.LabResearch.ReadyAt <= At)
    {
        // Original absolute expiry continues through damage, battles and downtime.
        const FMonsterDef* ResearchDefinition = Monsters.Find(Y.LabResearch.Type);
        const FString MonsterName = ResearchDefinition ? ResearchDefinition->Name : Y.LabResearch.Type;
        ReportActivity(Y, FString::Printf(TEXT("Monster Lab research completed: %s power level %d."), *MonsterName, Y.LabResearch.TargetLevel), TEXT("research completions"));
        Y.MonsterPowers.Add(Y.LabResearch.Type, Y.LabResearch.TargetLevel);
        Y.LabResearch = FYard::FLabJob(); Y.LabRevision = FMath::Min(1000000000, Y.LabRevision + 1);
    }
}

bool FBYMSimulation::FImpl::LabBotDecision(FYard& Y)
{
    if (Y.Decisions % 31 != 0 || !Y.LabResearch.Type.IsEmpty() || !LabAccessReason(Y).IsEmpty()) return false;
    // Rotate among researched species for variety. Rivals pay through the same
    // host action and retain one quarter of their Putty for ordinary progression.
    const int32 Count = LabPowers.Num(); if (Count == 0) return false;
    const int32 First = static_cast<int32>((GetTypeHash(Y.Id) + static_cast<uint32>(Y.Decisions / 31)) % static_cast<uint32>(Count));
    for (int32 Offset = 0; Offset < Count; ++Offset)
    {
        const FLabPowerDefinition& D = LabPowers[(First + Offset) % Count]; const int32 Target = Y.MonsterPowers.FindRef(D.Type) + 1;
        if (!LabResearchReason(Y, D, Target, false).IsEmpty() || D.Putty[Target - 1] > Y.Resource[2] * 3 / 4) continue;
        const FBuilding* Lab = MonsterLab(Y); FObject P = Obj(), Response;
        P->SetStringField(TEXT("building"), Lab->Id); P->SetStringField(TEXT("type"), D.Type); P->SetNumberField(TEXT("targetLevel"), Target);
        P->SetNumberField(TEXT("revision"), Y.LabRevision); P->SetNumberField(TEXT("maxPutty"), D.Putty[Target - 1]);
        Decode(Execute(Y.Id, TEXT("labStart"), P), Response); return Flag(Response, TEXT("ok"));
    }
    return false;
}
