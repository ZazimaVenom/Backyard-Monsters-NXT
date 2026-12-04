// Original Locker / Academy SP1-SP4 shortcuts, included once after Economy.inl.
// STORE.as CalcCost's remaining time and GetTimeCost parameter are int: unlike
// a building's continuous work clock, absolute research deadlines truncate the
// remaining seconds. Keep that distinction at both quotation and execution.
const FMonsterJob* FBYMSimulation::FImpl::SelectMonsterSpeedupJob(const FYard& Y, const FBuilding& B, const FString& Kind) const
{
    if (Kind == TEXT("unlock") && B.Type == 8 && !Y.MonsterUnlock.Type.IsEmpty()
        && Y.MonsterUnlock.Building == B.Id) return &Y.MonsterUnlock;
    if (Kind == TEXT("research") && B.Type == 26)
        return Y.MonsterResearch.FindByPredicate([&B](const FMonsterJob& Job) { return Job.Building == B.Id; });
    return nullptr;
}

FString FBYMSimulation::FImpl::MonsterSpeedupReason(const FYard& Y, const FBuilding& B, const FString& Kind, const FString& Code) const
{
    if (Busy(Y.Id)) return TEXT("Finish the battle before speeding up monster research.");
    // Source STORE always chooses repair, construction, upgrade or fortification
    // before a monster job. A stale monster quote must never buy that other job.
    if (B.bRepairing) return TEXT("Finish the current building repair before speeding up its monster job.");
    if (HasWork(B)) return TEXT("Finish this building's construction or upgrade before speeding up its monster job.");
    const FMonsterJob* Job = SelectMonsterSpeedupJob(Y, B, Kind);
    if (!Job || Job->JobId.IsEmpty() || Job->ReadyAt <= Now) return TEXT("That monster job has already finished or changed.");
    const double Seconds = std::floor(FMath::Max(0., Job->ReadyAt - Now));
    if (Seconds <= 0.) return TEXT("That monster job is finishing. Please wait a moment.");
    if (Job->SpeedupRevision >= 1000000000) return TEXT("This job cannot accept another speedup purchase.");
    if (Code == TEXT("SP1")) { if (Seconds > 300.) return TEXT("More than five minutes remain."); }
    else if (Code == TEXT("SP2")) { if (Seconds < 3600.) return TEXT("Less than one hour remains. Choose Finish Now instead."); }
    else if (Code == TEXT("SP3")) { if (Seconds < 7200.) return TEXT("Less than two hours remain. Choose Finish Now instead."); }
    else if (Code == TEXT("SP4")) { if (Seconds <= 300.) return TEXT("Use the free Close Enough option."); }
    else return TEXT("That speedup is unavailable.");
    if (Y.Shiny < BYMStoreRules::SpeedupPrice(Code, Seconds)) return TEXT("Not enough Shiny.");
    return FString();
}

FObject FBYMSimulation::FImpl::MonsterSpeedupOptions(const FYard& Y, const FBuilding& B) const
{
    // Do not display an underlying research target while the source-selected
    // work is repair or building work. The ordinary building row owns that slot.
    if (B.bRepairing || HasWork(B)) return nullptr;
    const FString Kind = B.Type == 8 ? FString(TEXT("unlock")) : FString(TEXT("research"));
    const FMonsterJob* Job = SelectMonsterSpeedupJob(Y, B, Kind);
    if (!Job || Job->JobId.IsEmpty() || Job->ReadyAt <= Now) return nullptr;
    const FMonsterDef* Definition = Monsters.Find(Job->Type);
    const FString Name = Definition ? Definition->Name : Job->Type;
    const double Seconds = std::floor(FMath::Max(0., Job->ReadyAt - Now));
    FObject Offer = Obj(); Offer->SetStringField(TEXT("building"), B.Id); Offer->SetStringField(TEXT("job"), Job->JobId);
    Offer->SetStringField(TEXT("kind"), Kind); Offer->SetStringField(TEXT("monster"), Job->Type); Offer->SetStringField(TEXT("monsterName"), Name);
    Offer->SetStringField(TEXT("name"), Kind == TEXT("unlock") ? TEXT("Unlocking ") + Name
        : FString::Printf(TEXT("Researching %s level %d"), *Name, Job->ToLevel));
    Offer->SetNumberField(TEXT("remaining"), Seconds); Offer->SetNumberField(TEXT("readyAt"), Job->ReadyAt);
    Offer->SetNumberField(TEXT("revision"), Job->SpeedupRevision);
    Offer->SetNumberField(TEXT("fromLevel"), Job->FromLevel); Offer->SetNumberField(TEXT("toLevel"), Job->ToLevel);
    static const TCHAR* Codes[] = {TEXT("SP1"), TEXT("SP2"), TEXT("SP3"), TEXT("SP4")};
    static const TCHAR* Names[] = {TEXT("Close enough"), TEXT("Reduce by 1 hour"), TEXT("Reduce by 2 hours"), TEXT("FINISH NOW!")};
    FArray Options;
    for (int32 Index = 0; Index < 4; ++Index)
    {
        FObject Option = Obj(); Option->SetStringField(TEXT("code"), Codes[Index]); Option->SetStringField(TEXT("name"), Names[Index]);
        Option->SetNumberField(TEXT("price"), BYMStoreRules::SpeedupPrice(Codes[Index], Seconds));
        const FString Reason = MonsterSpeedupReason(Y, B, Kind, Codes[Index]);
        Option->SetBoolField(TEXT("canBuy"), Reason.IsEmpty()); Option->SetStringField(TEXT("reason"), Reason);
        Options.Add(MakeShared<FJsonValueObject>(Option));
    }
    Offer->SetArrayField(TEXT("options"), Options); return Offer;
}

FString FBYMSimulation::FImpl::BuyMonsterSpeedup(FYard& Y, const FObject& Params)
{
    const FString Kind = Str(Params, TEXT("kind")), Code = Str(Params, TEXT("code"));
    FBuilding* Building = FindBuilding(Y, Str(Params, TEXT("building")));
    const FMonsterJob* Selected = Building ? SelectMonsterSpeedupJob(Y, *Building, Kind) : nullptr;
    int32 Revision = -1, MaxPrice = -1;
    if (!Selected || Str(Params, TEXT("job")).IsEmpty() || Str(Params, TEXT("job")) != Selected->JobId
        || !Integer(Params, TEXT("revision"), 0, 1000000000, Revision) || Revision != Selected->SpeedupRevision
        || !Integer(Params, TEXT("maxPrice"), 0, 1000000000, MaxPrice))
        return Reply(false, TEXT("That monster job or speedup quote has changed. Review it before purchasing."));
    const FString Reason = MonsterSpeedupReason(Y, *Building, Kind, Code);
    if (!Reason.IsEmpty()) return Reply(false, Reason);
    const int32 Price = BYMStoreRules::SpeedupPrice(Code, std::floor(FMath::Max(0., Selected->ReadyAt - Now)));
    if (Price > MaxPrice) return Reply(false, TEXT("The current price exceeds your displayed quote. Review it before purchasing."));
    FMonsterJob* Job = Kind == TEXT("unlock") ? &Y.MonsterUnlock
        : Y.MonsterResearch.FindByPredicate([&Building](const FMonsterJob& Entry) { return Entry.Building == Building->Id; });
    if (!Job) return Reply(false, TEXT("That monster job has already finished or changed."));
    Y.Shiny -= Price; ++Job->SpeedupRevision;
    const double Reduction = Code == TEXT("SP1") ? 300. : (Code == TEXT("SP2") ? 3600. : 7200.);
    if (Code == TEXT("SP4") || Job->ReadyAt - Reduction < Now)
        // STORE.as:2113 completes Locker at Timestamp; :2124 schedules Academy
        // at Timestamp+1. Preserve that source distinction and its natural tick.
        Job->ReadyAt = Now + (Kind == TEXT("research") ? 1. : 0.);
    else Job->ReadyAt -= Reduction;
    // Natural advancement is the only completion path. It clears the identity,
    // updates the researched level once, and checks quests without building XP.
    Advance(Y, Now);
    return Reply(true, Kind == TEXT("unlock") ? TEXT("Monster unlock speedup applied.") : TEXT("Monster research speedup applied."));
}

void FBYMSimulation::FImpl::CompleteMonsterJobs(FYard& Y, double At)
{
    // CREATURELOCKER.Tick and ACADEMY.Tick use absolute deadlines. Damaged,
    // repairing or upgrading buildings do not pause already-paid monster jobs.
    if (!Y.MonsterUnlock.Type.IsEmpty() && Y.MonsterUnlock.ReadyAt <= At)
    {
        const FMonsterDef* Definition = Monsters.Find(Y.MonsterUnlock.Type);
        ReportActivity(Y, TEXT("Monster unlocked: ") + (Definition ? Definition->Name : Y.MonsterUnlock.Type) + TEXT("."), TEXT("research completions"));
        Y.MonsterLevels.FindOrAdd(Y.MonsterUnlock.Type) = 1; Y.MonsterUnlock = FMonsterJob(); Y.bMissionsDirty = true;
    }
    for (int32 Index = Y.MonsterResearch.Num() - 1; Index >= 0; --Index)
    {
        const FMonsterJob& Job = Y.MonsterResearch[Index];
        if (Job.ReadyAt > At) continue;
        const FMonsterDef* Definition = Monsters.Find(Job.Type);
        const FString Name = Definition ? Definition->Name : Job.Type;
        ReportActivity(Y, FString::Printf(TEXT("Monster research completed: %s level %d."), *Name, Job.ToLevel), TEXT("research completions"));
        Y.MonsterLevels.FindOrAdd(Job.Type) = Job.ToLevel; Y.MonsterResearch.RemoveAt(Index); Y.bMissionsDirty = true;
    }
}
