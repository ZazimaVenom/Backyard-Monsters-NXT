// Shared strict yard reader. Overworld parsing preserves the original schema
// migrations; the caller supplies secondary-yard domain, ownership and bounds.
// World identity uniqueness and insertion remain the caller's responsibility.
bool FBYMSimulation::FImpl::ReadYard(const FObject& O, FYard& Y, int32 Schema, FString& Error)
{
    auto Fail = [&Error](const TCHAR* Reason) { Error = FString(TEXT("World simulation save is invalid: ")) + Reason + TEXT(". Original save has been preserved."); return false; };
    if (!O || Schema < 1 || Schema > 5) return Fail(TEXT("invalid yard object or schema"));
    Y.Id = Str(O, TEXT("id")); Y.Name = Str(O, TEXT("name"));
    if (!O->TryGetBoolField(TEXT("bot"), Y.bBot)) return Fail(TEXT("missing bot ownership flag"));
    if (O->HasField(TEXT("beginnerVersion")) && (!Y.bBot || !Integer(O, TEXT("beginnerVersion"), 1, 1, Y.BeginnerVersion)))
        return Fail(TEXT("invalid beginner rival migration marker"));
    if (Y.Id.IsEmpty() || Y.Id.Len() > (Y.bInferno ? 128 : 80) || Y.Name.IsEmpty() || Y.Name.Len() > 64) return Fail(TEXT("duplicate or malformed identity"));
    if (!ReadResources(Child(O, TEXT("resources")), Y.Resource)) return Fail(TEXT("invalid resource wallet"));
    const double RP = Number(O, TEXT("rp"), 2 * ResourceLimit);
    if (RP < -ResourceLimit || RP > ResourceLimit || RP != FMath::FloorToDouble(RP)) return Fail(TEXT("invalid ranking points"));
    Y.RP = static_cast<int64>(RP);
    double EarnedValue = 0., BaseValue = 0.;
    const bool HasEarned = O->TryGetNumberField(TEXT("earnedExperience"), EarnedValue);
    const bool HasBase = O->TryGetNumberField(TEXT("baseValue"), BaseValue);
    if ((Schema >= 4 && (!HasEarned || !HasBase))
        || (O->HasField(TEXT("earnedExperience")) && !HasEarned)
        || (O->HasField(TEXT("baseValue")) && !HasBase)
        || !BYMExperience::IsValidSavedPoints(EarnedValue) || !BYMExperience::IsValidSavedPoints(BaseValue))
        return Fail(TEXT("invalid or missing player experience counters"));
    Y.EarnedExperience = static_cast<int64>(EarnedValue); Y.BaseValue = static_cast<int64>(BaseValue);
    if (!Integer(O, TEXT("wins"), 0, 100000000, Y.Wins) || !Integer(O, TEXT("losses"), 0, 100000000, Y.Losses)) return Fail(TEXT("invalid win-loss record"));
    Y.ShieldUntil = Number(O, TEXT("shieldUntil"), -1); Y.LastEconomy = Number(O, TEXT("lastEconomy"), -1);
    if (O->HasField(TEXT("layoutRevision")) && !Integer(O, TEXT("layoutRevision"), 0, 1, Y.LayoutRevision)) return Fail(TEXT("invalid bot layout revision"));
    Y.NextDecision = Number(O, TEXT("nextDecision"), Now); Y.Decisions = static_cast<int32>(FMath::Clamp(Number(O, TEXT("decisions")), 0.0, 1000000000.0));
    if (Y.ShieldUntil < 0 || Y.LastEconomy < 0 || Y.ShieldUntil > Now + 31536000 || Y.LastEconomy > Now + 86400) return Fail(TEXT("invalid yard timestamps"));
    // Secondary yards first appear with the current schema. They have no
    // legacy migration that may mint a new surface wallet or mushrooms.
    if (Y.bInferno && !O->HasField(TEXT("economy"))) return Fail(TEXT("secondary yard is missing its economy state"));
    if (!ReadEconomy(Y, O, Error) || !ReadMissions(Y, O, Error)) return false;
    TSet<FString> BuildingIds, BuildingJobIds;
    const FArray* BuildingArray = nullptr;
    if (!O->TryGetArrayField(TEXT("buildings"), BuildingArray) || !BuildingArray || BuildingArray->Num() > 1000) return Fail(TEXT("building list missing or oversized"));
    for (const TSharedPtr<FJsonValue>& BV : *BuildingArray)
    {
        if (!BV.IsValid() || BV->Type != EJson::Object) return Fail(TEXT("invalid building entry"));
        const FObject BO = BV->AsObject(); FBuilding B; B.bInferno = Y.bInferno; B.Id = Str(BO, TEXT("id"));
        if (B.Id.IsEmpty() || B.Id.Len() > 80 || BuildingIds.Contains(B.Id) || !Integer(BO, TEXT("type"), 1, 100000, B.Type)) return Fail(TEXT("invalid building identity"));
        const FBuildingDef* D = this->Definition(B); if (!D) return Fail(TEXT("building definition no longer exists"));
        if (!Integer(BO, TEXT("level"), 0, D->Levels.Num(), B.Level) || !Integer(BO, TEXT("targetLevel"), 1, D->Levels.Num(), B.TargetLevel)) return Fail(TEXT("invalid building level or position"));
        if (Y.bInferno)
        {
            // Original Inferno layouts retain half-cell source coordinates.
            if (!BO->TryGetNumberField(TEXT("x"), B.X) || !BO->TryGetNumberField(TEXT("y"), B.Y)
                || !FMath::IsFinite(B.X) || !FMath::IsFinite(B.Y)
                || B.X < YardMinX(Y) || B.X > YardMinX(Y) + YardWidth(Y)
                || B.Y < YardMinY(Y) || B.Y > YardMinY(Y) + YardHeight(Y)) return Fail(TEXT("invalid building level or position"));
        }
        else
        {
            int32 SavedX = 0, SavedY = 0;
            if (!Integer(BO, TEXT("x"), YardMinX(Y), YardMinX(Y) + YardWidth(Y), SavedX)
                || !Integer(BO, TEXT("y"), YardMinY(Y), YardMinY(Y) + YardHeight(Y), SavedY)) return Fail(TEXT("invalid building level or position"));
            B.X = SavedX; B.Y = SavedY;
        }
        B.HP = Number(BO, TEXT("hp"), -1); B.ReadyAt = Number(BO, TEXT("readyAt"), -1); B.Stored = Number(BO, TEXT("stored"), -1); B.bRepairing = Flag(BO, TEXT("repairing"));
        // Missing in schema-1/2 and early schema-3 fixtures: start a fresh
        // source cycle without deleting previously accrued collector stock.
        if (BO->HasField(TEXT("productionRemaining"))
            && (!BO->TryGetNumberField(TEXT("productionRemaining"), B.ProductionRemaining)
                || !FMath::IsFinite(B.ProductionRemaining) || B.ProductionRemaining < 0.
                || B.ProductionRemaining > 31536000. || ((B.Type < 1 || B.Type > 4) && B.ProductionRemaining != 0.)))
            return Fail(TEXT("invalid collector production countdown"));

        const FLevel* L = Stats(B);
        if (!L || !FMath::IsFinite(B.HP) || !FMath::IsFinite(B.ReadyAt) || !FMath::IsFinite(B.Stored)
            || B.HP < 0 || B.HP > L->HP || B.ReadyAt < 0 || B.ReadyAt > Now + 31536000
            || B.Stored < 0 || B.Stored > L->Capacity || !FitsDefinition(Y, B.X, B.Y, *D))
            return Fail(*FString::Printf(TEXT("invalid building state or footprint overlap in yard %s, building %s (type %d, level %d, position %.3f/%.3f, HP %.3f/%.3f, stored %.3f/%.3f, ready %.3f, footprint %s)"),
                *Y.Id, *B.Id, B.Type, B.Level, B.X, B.Y, B.HP, L ? L->HP : -1., B.Stored, L ? L->Capacity : -1., B.ReadyAt,
                FitsDefinition(Y, B.X, B.Y, *D) ? TEXT("valid") : TEXT("overlap or outside bounds")));
        if (Schema < 4)
        {
            if ((B.Level == 0 && B.ReadyAt == 0)
                || (B.ReadyAt == 0 && (B.TargetLevel != B.Level || B.bRepairing))
                || (B.ReadyAt > 0 && (B.TargetLevel < B.Level || B.TargetLevel > B.Level + 1 || (B.bRepairing && B.TargetLevel != B.Level))))
                return Fail(TEXT("inconsistent legacy construction or repair state"));
            if (HasWork(B))
            {
                B.JobId = NewId();
                B.WorkRemaining = BYMBuildingLifecycle::MigrateRemaining(B.ReadyAt, Y.LastEconomy, Now);
            }
        }
        else
        {
            if (!BO->TryGetBoolField(TEXT("repairing"), B.bRepairing)
                || !BO->TryGetStringField(TEXT("jobId"), B.JobId)
                || !BO->TryGetNumberField(TEXT("workRemaining"), B.WorkRemaining)
                || !FMath::IsFinite(B.WorkRemaining) || B.WorkRemaining < 0 || B.WorkRemaining > 31536000
                || B.TargetLevel < B.Level || B.TargetLevel > B.Level + 1
                || (HasWork(B) ? (B.JobId.IsEmpty() || B.JobId.Len() > 64 || BuildingJobIds.Contains(B.JobId)) : (!B.JobId.IsEmpty() || B.WorkRemaining != 0.)))
                return Fail(TEXT("invalid building work state or job identity"));
            if (HasWork(B)) BuildingJobIds.Add(B.JobId);
        }
        if (BO->HasField(TEXT("speedupRevision")) && (!Integer(BO, TEXT("speedupRevision"), 0, 1000000000, B.SpeedupRevision)
            || (!HasWork(B) && B.SpeedupRevision != 0))) return Fail(TEXT("invalid building speedup revision"));
        const bool bOrdinaryBunker = !B.bInferno && B.Type == 22;
        if (BO->HasField(TEXT("garrison")) || (Schema >= 5 && bOrdinaryBunker))
        {
            const FObject Stock = Child(BO, TEXT("garrison"));
            if (!Stock || Stock->Values.Num() > 14 || (!bOrdinaryBunker && !Stock->Values.IsEmpty())) return Fail(TEXT("invalid Bunker roster"));
            for (const TPair<FString, TSharedPtr<FJsonValue>>& Entry : Stock->Values)
            {
                int32 Count = 0;
                if (!bOrdinaryBunker || B.Level <= 0 || B.HP <= 0 || !BYMBunkerRules::IsAllowedSpecies(Entry.Key)
                    || !Monsters.Contains(Entry.Key) || !Integer(Stock, *Entry.Key, 1, 1024, Count)) return Fail(TEXT("invalid garrison species or count"));
                B.Garrison.Add(Entry.Key, Count);
            }
        }
        BuildingIds.Add(B.Id); Y.Buildings.Add(MoveTemp(B));
    }
    if (CountOf(Y, 14) != 1) return Fail(TEXT("yard must contain exactly one town hall"));
    if (!O->HasField(TEXT("economy"))) InitializeEconomy(Y, true);
    for (const FYard::FMushroom& M : Y.Mushrooms) if (BuildingIds.Contains(M.Id)) return Fail(TEXT("mushroom shares a building identity"));
    if (!ReadWorkers(Y, O, Error)) return false;
    Y.Buildings.RemoveAll([&](const FBuilding& B) { return !B.bInferno && BYMTrapRules::IsTrap(B.Type) && B.HP <= 0 && B.Level > 0 && !HasWork(B); });
    const FObject Army = Child(O, TEXT("army")); if (!Army.IsValid() || Army->Values.Num() > 100) return Fail(TEXT("invalid army"));
    for (const TPair<FString, TSharedPtr<FJsonValue>>& P : Army->Values)
    {
        int32 Count = 0; if ((!Monsters.Contains(P.Key) || !MonsterInYard(Y, P.Key) || P.Key.StartsWith(TEXT("G"))) || !Integer(Army, *P.Key, 0, 100000, Count)) return Fail(TEXT("unknown or invalid monster count"));
        Y.Army.Add(P.Key, Count);
    }
    if (Schema < 3)
    {
        const FArray* TrainingArray = nullptr;
        if (!O->TryGetArrayField(TEXT("training"), TrainingArray) || !TrainingArray || TrainingArray->Num() > 200) return Fail(TEXT("missing or oversized training queue"));
        for (const TSharedPtr<FJsonValue>& TV : *TrainingArray)
        {
            if (!TV.IsValid() || TV->Type != EJson::Object) return Fail(TEXT("invalid training entry"));
            FTraining T; const FObject TO = TV->AsObject(); T.Type = Str(TO, TEXT("type")); T.ReadyAt = Number(TO, TEXT("readyAt"), -1);
            if (!Monsters.Contains(T.Type) || !MonsterInYard(Y, T.Type) || !Integer(TO, TEXT("count"), 1, 100, T.Count) || T.ReadyAt < 0 || T.ReadyAt > Now + 31536000) return Fail(TEXT("invalid training state"));
            Y.Queue.Add(MoveTemp(T));
        }
    }
    if (Schema == 1)
    {
        // Old worlds had no unlock records. Preserve known owned/queued
        // species at level one, without discarding armies or granting levels.
        // A zero-count army key remains after the last troop is deployed, so
        // it also proves prior ownership and must not re-lock that species.
        for (const TPair<FString, FMonsterDef>& P : Monsters) if (P.Value.bInitiallyUnlocked && MonsterInYard(Y, P.Key)) Y.MonsterLevels.Add(P.Key, 1);
        for (const TPair<FString, int32>& P : Y.Army) Y.MonsterLevels.Add(P.Key, 1);
        for (const FTraining& T : Y.Queue) Y.MonsterLevels.Add(T.Type, 1);
    }
    else
    {
        const FObject Levels = Child(O, TEXT("monsterLevels"));
        if (!Levels.IsValid() || Levels->Values.Num() > 100) return Fail(TEXT("missing or oversized monster progression"));
        for (const TPair<FString, TSharedPtr<FJsonValue>>& P : Levels->Values)
        {
            const FMonsterDef* D = Monsters.Find(P.Key); int32 Level = 0;
            if (!D || !MonsterInYard(Y, P.Key) || P.Key.StartsWith(TEXT("G")) || !Integer(Levels, *P.Key, 1, D->Levels.Num(), Level)) return Fail(TEXT("invalid researched monster level"));
            Y.MonsterLevels.Add(P.Key, Level);
        }
        for (const TPair<FString, FMonsterDef>& P : Monsters)
            if (P.Value.bInitiallyUnlocked && MonsterInYard(Y, P.Key) && MonsterLevel(Y, P.Key) < 1) return Fail(TEXT("initial unlocked monster is missing"));
        for (const TPair<FString, int32>& P : Y.Army)
            if (P.Value > 0 && OwnedMonsterLevel(Y, P.Key) < 1) return Fail(TEXT("owned monster is locked without a mission grant"));
        for (const FTraining& T : Y.Queue) if (MonsterLevel(Y, T.Type) < 1) return Fail(TEXT("queued monster is locked"));

        auto ReadJob = [&](const FObject& JO, FMonsterJob& Job, bool bResearch) -> bool
        {
            if (!JO.IsValid()) return false;
            Job.Type = Str(JO, TEXT("type")); const FMonsterDef* D = Monsters.Find(Job.Type);
            if (!D || !MonsterInYard(Y, Job.Type) || !IsOperationalMonster(Job.Type) || D->bSourceFake || (D->bSourceBlocked && Job.Type != TEXT("C16"))) return false;
            Job.StartedAt = Number(JO, TEXT("startedAt"), -1); Job.ReadyAt = Number(JO, TEXT("readyAt"), -1);
            int32 Paid = 0;
            if (!Integer(JO, TEXT("puttyPaid"), 0, static_cast<int32>(ResourceLimit), Paid)
                || Job.StartedAt < 0 || Job.StartedAt > Now + 86400 || Job.ReadyAt <= Job.StartedAt
                || Job.ReadyAt - Job.StartedAt > 31536000 || Job.ReadyAt > Now + 31536000) return false;
            Job.PuttyPaid = Paid;
            if (JO->HasField(TEXT("jobId")) != JO->HasField(TEXT("speedupRevision"))) return false;
            if (JO->HasField(TEXT("jobId")))
            {
                if (!JO->TryGetStringField(TEXT("jobId"),Job.JobId) || Job.JobId.IsEmpty() || Job.JobId.Len()>80
                    || !Integer(JO,TEXT("speedupRevision"),0,1000000000,Job.SpeedupRevision)) return false;
            }
            else Job.JobId=NewId();
            if (!bResearch)
            {
                if (JO->HasField(TEXT("building")))
                {
                    if (!JO->TryGetStringField(TEXT("building"),Job.Building)) return false;
                    const FBuilding* Locker=FindBuilding(Y,Job.Building);
                    // An empty binding is retained only for old orphaned paid jobs.
                    if (!Job.Building.IsEmpty() && (!Locker || Locker->Type!=8)) return false;
                }
                else
                {
                    const FBuilding* Locker=Y.Buildings.FindByPredicate([](const FBuilding& B){return B.Type==8;});
                    if (Locker) Job.Building=Locker->Id;
                }
                return MonsterLevel(Y,Job.Type)==0 && Job.PuttyPaid==D->UnlockPutty;
            }
            Job.Building = Str(JO, TEXT("building")); const FBuilding* Academy = FindBuilding(Y, Job.Building);
            if (!Integer(JO, TEXT("fromLevel"), 1, D->Levels.Num(), Job.FromLevel)
                || !Integer(JO, TEXT("toLevel"), 2, D->Levels.Num(), Job.ToLevel)
                || Job.ToLevel != Job.FromLevel + 1 || MonsterLevel(Y, Job.Type) != Job.FromLevel
                || !D->Research.IsValidIndex(Job.FromLevel - 1) || !Academy || Academy->Type != 26) return false;
            const FMonsterResearchDef& R = D->Research[Job.FromLevel - 1];
            return Job.PuttyPaid == R.Putty && Academy->Level >= R.AcademyLevel;
        };
        const FObject Unlock = Child(O, TEXT("monsterUnlock"));
        if (!Unlock.IsValid() || (!Unlock->Values.IsEmpty() && !ReadJob(Unlock, Y.MonsterUnlock, false)))
            return Fail(TEXT("invalid monster unlock job"));
        const FArray* Research = nullptr;
        if (!O->TryGetArrayField(TEXT("monsterResearch"), Research) || !Research || Research->Num() > 1000)
            return Fail(TEXT("missing or oversized monster research jobs"));
        TSet<FString> ResearchTypes, ResearchBuildings, MonsterJobIds;
        if (!Y.MonsterUnlock.Type.IsEmpty()) MonsterJobIds.Add(Y.MonsterUnlock.JobId);
        for (const TSharedPtr<FJsonValue>& VJob : *Research)
        {
            FMonsterJob Job;
            if (!VJob.IsValid() || VJob->Type != EJson::Object || !ReadJob(VJob->AsObject(), Job, true)
                || ResearchTypes.Contains(Job.Type) || ResearchBuildings.Contains(Job.Building) || MonsterJobIds.Contains(Job.JobId))
                return Fail(TEXT("invalid or duplicate monster research job"));
            ResearchTypes.Add(Job.Type); ResearchBuildings.Add(Job.Building); MonsterJobIds.Add(Job.JobId); Y.MonsterResearch.Add(MoveTemp(Job));
        }
    }
    if (Schema < 3)
    {
        // Preserve every paid legacy creature. Old previews used one global
        // completion schedule; attach it to the first existing Hatchery and
        // retain the intervals between those deadlines. Excess old entries
        // are grandfathered, never truncated to the new group capacity.
        const FBuilding* Hatchery = Y.Buildings.FindByPredicate([](const FBuilding& B) { return B.Type == 13; });
        if (!Y.Queue.IsEmpty() && !Hatchery) return Fail(TEXT("legacy paid queue has no Hatchery"));
        Y.Queue.StableSort([](const FTraining& A, const FTraining& B) { return A.ReadyAt < B.ReadyAt; });
        // Advance bounds offline catch-up to one year. Use the same anchor
        // here so older paid deadlines are not delayed by the elapsed time
        // that Advance deliberately skips. No paid entries are discarded.
        TArray<FTraining> Migrated;
        double Previous = FMath::Max(0.0, FMath::Min(Now, FMath::Max(Y.LastEconomy, Now - 31536000.0)));
        for (const FTraining& Old : Y.Queue)
        {
            for (int32 Unit = 0; Unit < Old.Count; ++Unit)
            {
                FTraining Entry; Entry.Id = NewId(); Entry.Building = Hatchery->Id; Entry.Type = Old.Type;
                Entry.Count = 1; Entry.bLegacy = true; Entry.Remaining = FMath::Max(0.0, Old.ReadyAt - Previous);
                Previous = FMath::Max(Previous, Old.ReadyAt); Migrated.Add(MoveTemp(Entry));
            }
        }
        Y.Queue = MoveTemp(Migrated);
    }
    else
    {
        const FArray* Hatcheries = nullptr;
        if (!O->TryGetArrayField(TEXT("hatcheries"), Hatcheries) || !Hatcheries || Hatcheries->Num() > 1000
            || Hatcheries->Num() != CountOf(Y, 13)) return Fail(TEXT("missing or inconsistent Hatchery state"));
        TSet<FString> HatcheryIds, EntryIds; int32 TotalCount = 0;
        for (const TSharedPtr<FJsonValue>& HatcheryValue : *Hatcheries)
        {
            if (!HatcheryValue.IsValid() || HatcheryValue->Type != EJson::Object) return Fail(TEXT("invalid Hatchery entry"));
            const FObject HO = HatcheryValue->AsObject(); const FString BuildingId = Str(HO, TEXT("building"));
            const FBuilding* Hatchery = FindBuilding(Y, BuildingId);
            if (!Hatchery || Hatchery->Type != 13 || HatcheryIds.Contains(BuildingId)) return Fail(TEXT("duplicate or foreign Hatchery"));
            HatcheryIds.Add(BuildingId); bool bLegacyWaiting = false;
            auto ReadEntry = [&](const FObject& EntryObject, bool bActive) -> bool
            {
                if (!EntryObject.IsValid()) return false;
                FTraining Entry; Entry.Id = Str(EntryObject, TEXT("id")); Entry.Type = Str(EntryObject, TEXT("type"));
                Entry.Building = BuildingId; Entry.bActive = bActive;
                if (Entry.Id.IsEmpty() || Entry.Id.Len() > 80 || EntryIds.Contains(Entry.Id)
                    || !Monsters.Contains(Entry.Type) || !MonsterInYard(Y, Entry.Type) || MonsterLevel(Y, Entry.Type) < 1
                    || !Integer(EntryObject, TEXT("count"), 1, bActive ? 1 : 20, Entry.Count)
                    || !EntryObject->TryGetBoolField(TEXT("legacy"), Entry.bLegacy)) return false;
                if (EntryObject->HasField(TEXT("priceScale")) && (!Integer(EntryObject, TEXT("priceScale"), 1, 3, Entry.PriceScale) || Entry.PriceScale == 2)) return false;
                Entry.Remaining = Number(EntryObject, TEXT("remaining"), -1);
                if (Entry.Remaining < 0 || Entry.Remaining > (Entry.bLegacy ? Now + 31536000.0 : 86400.0)
                    || (!bActive && !Entry.bLegacy && Entry.Remaining != 0) || (Entry.bLegacy && Entry.Count != 1)) return false;
                TotalCount += Entry.Count; if (TotalCount > 100000) return false;
                if (!bActive && Entry.bLegacy) bLegacyWaiting = true;
                EntryIds.Add(Entry.Id); Y.Queue.Add(MoveTemp(Entry)); return true;
            };
            const FObject Active = Child(HO, TEXT("active"));
            if (!Active.IsValid() || (!Active->Values.IsEmpty() && !ReadEntry(Active, true))) return Fail(TEXT("invalid active Hatchery creature"));
            const FArray* Waiting = nullptr;
            if (!HO->TryGetArrayField(TEXT("queue"), Waiting) || !Waiting || Waiting->Num() > 20000) return Fail(TEXT("missing or oversized Hatchery waiting queue"));
            for (const TSharedPtr<FJsonValue>& WaitingValue : *Waiting)
                if (!WaitingValue.IsValid() || WaitingValue->Type != EJson::Object || !ReadEntry(WaitingValue->AsObject(), false)) return Fail(TEXT("invalid Hatchery waiting group"));
            if (!bLegacyWaiting && Waiting->Num() > 1 + Hatchery->Level) return Fail(TEXT("Hatchery waiting groups exceed its level capacity"));
        }
    }
    for (const TSharedPtr<FJsonValue>& LV : Array(O, TEXT("log")))
        if (LV.IsValid() && LV->Type == EJson::Object && Y.Log.Num() < 20) Y.Log.Add(LV->AsObject());
    int32 GarrisonCount = 0;
    for (const FBuilding& Building : Y.Buildings) if (!Building.bInferno && Building.Type == 22)
    {
        for (const TPair<FString, int32>& Entry : Building.Garrison)
        {
            if (Schema == 1) Y.MonsterLevels.FindOrAdd(Entry.Key) = 1;
            if (OwnedMonsterLevel(Y, Entry.Key) <= 0) return Fail(TEXT("garrison contains a locked monster without a mission grant"));
            GarrisonCount += Entry.Value;
        }
        if (BunkerUsed(Y, Building) > BYMBunkerRules::Capacity(Building.Level)) return Fail(TEXT("garrison exceeds ordinary Bunker capacity"));
    }
    if (GarrisonCount > 1024) return Fail(TEXT("garrison count exceeds the defensive simulation bound"));
    // Older worlds have no recorded action history. Retain any valid
    // counters, derive only known completed value, and award no past actions.
    if (!ReadMonsterManagement(Y, O, Error) || !ReadLab(Y, O, Error) || !ReadChampions(Y, O, Error)
        || !ReadChaos(Y, O, Error) || (!Y.bInferno && !ReadInfernoOwnerState(Y, O, Error))
        || !ValidateMissions(Y, Error)) return false;
    // Each realm validates only its own source mission catalog. Inferno never
    // inherits the primary yard's progress, reward claims or gift entitlement.
    RefreshBaseValue(Y);
    return true;
}
