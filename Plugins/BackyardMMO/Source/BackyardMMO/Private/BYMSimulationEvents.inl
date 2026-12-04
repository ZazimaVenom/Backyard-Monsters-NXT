namespace BYMCarnage
{
    constexpr int32 StageCount = 10;
    bool Type(const FObject& O, const TCHAR* Key, EJson Expected)
    { const TSharedPtr<FJsonValue>* V = O ? O->Values.Find(Key) : nullptr; return V && V->IsValid() && (*V)->Type == Expected; }
    bool Int(const FObject& O, const TCHAR* Key, int32 Min, int32 Max, int32& Value)
    { return Type(O, Key, EJson::Number) && Integer(O, Key, Min, Max, Value); }
    bool Num(const FObject& O, const TCHAR* Key, double& Value)
    { return Type(O, Key, EJson::Number) && O->TryGetNumberField(Key, Value); }
    bool Bool(const FObject& O, const TCHAR* Key, bool& Value)
    { return Type(O, Key, EJson::Boolean) && O->TryGetBoolField(Key, Value); }
    bool Resources(const FObject& O, int64* Values)
    {
        if (!O || O->Values.Num() != 4) return false;
        for (const TCHAR* Key : {TEXT("twigs"), TEXT("pebbles"), TEXT("putty"), TEXT("goo")}) if (!Type(O, Key, EJson::Number)) return false;
        return ReadResources(O, Values);
    }
    bool Timestamp(double Value) { return FMath::IsFinite(Value) && Value >= 0. && Value <= 253402214400. && Value == std::floor(Value); }
    FString Stamp(double Value) { return FString::Printf(TEXT("%.0f"), Value); }
    FString Label(double Value)
    {
        char Text[96] = {};
        if (!BYMEventCalendar::FormatLocal(Value, Text, sizeof(Text))) return FString();
        int32 Length = 0; while (Text[Length]) ++Length;
        const FUTF8ToTCHAR Converted(Text, Length);
        return FString(Converted.Length(), Converted.Get());
    }
}

bool FBYMSimulation::FImpl::LoadCarnageRules(FString& Error)
{
    const TSharedPtr<IPlugin> Plugin = IPluginManager::Get().FindPlugin(TEXT("BackyardMMO")); FString Text; FObject Rules;
    auto Fail = [&]() { Error = TEXT("The original Creature Carnage rules or ten authored yards are missing or invalid."); return false; };
    if (!Plugin || !FFileHelper::LoadFileToString(Text, *FPaths::Combine(Plugin->GetContentDir(), TEXT("Data/creature-carnage-rules.json")))
        || !Decode(Text, Rules) || Number(Rules, TEXT("schema")) != 1 || Number(Rules, TEXT("eventId")) != 1
        || Number(Rules, TEXT("durationSeconds")) != 518400 || Number(Rules, TEXT("repairSeconds")) != 86400
        || Str(Rules, TEXT("rewardMonster")) != TEXT("C16") || Array(Rules, TEXT("templates")).Num() != BYMCarnage::StageCount) return Fail();
    CarnageTemplates.Empty();
    for (const auto& Value : Array(Rules, TEXT("templates")))
    {
        const FObject T = Value.IsValid() && Value->Type == EJson::Object ? Value->AsObject() : FObject(); int32 Stage = 0, Id = 0, Halls = 0;
        if (!Integer(T, TEXT("stage"), 1, 10, Stage) || !Integer(T, TEXT("baseId"), 906, 915, Id) || Id != Stage + 905
            || CarnageTemplates.Contains(Stage) || Array(T, TEXT("buildings")).IsEmpty() || Array(T, TEXT("buildings")).Num() > 1000) return Fail();
        TSet<FString> Ids;
        for (const auto& BValue : Array(T, TEXT("buildings")))
        {
            const FObject O = BValue.IsValid() && BValue->Type == EJson::Object ? BValue->AsObject() : FObject(); int32 Type = 0, Level = 0;
            if (!Integer(O, TEXT("type"), 1, 100000, Type)) return Fail(); const FBuildingDef* D = Buildings.Find(Type);
            const FString Building = Str(O, TEXT("id")); double X = 0, Y = 0;
            if (!D || !Integer(O, TEXT("level"), 1, D->Levels.Num(), Level) || Building.IsEmpty() || Ids.Contains(Building)
                || !O->TryGetNumberField(TEXT("sourceX"), X) || !O->TryGetNumberField(TEXT("sourceY"), Y)
                || !FMath::IsFinite(X) || !FMath::IsFinite(Y) || FMath::Abs(X) > 4000 || FMath::Abs(Y) > 4000) return Fail();
            Ids.Add(Building); if (Type == 14) ++Halls;
        }
        if (Halls != 1 || !Child(T, TEXT("resources")) || !Child(T, TEXT("monsters")) || Child(T, TEXT("monsters"))->Values.Num() != 0) return Fail();
        for (int32 I = 1; I <= 4; ++I)
        { const double V = Number(Child(T, TEXT("resources")), *FString::Printf(TEXT("r%d"), I), -1); if (!FMath::IsFinite(V) || V < 0 || V > ResourceLimit || V != std::floor(V)) return Fail(); }
        CarnageTemplates.Add(Stage, T);
    }
    return true;
}

bool FBYMSimulation::FImpl::IsCarnageYard(const FString& Id) const { return Id.StartsWith(TEXT("carnage:")); }
FString FBYMSimulation::FImpl::CarnageYardId(const FString& Owner, double Run, int32 Stage) const
{ return TEXT("carnage:") + Owner + TEXT(":") + BYMCarnage::Stamp(Run) + TEXT(":") + FString::FromInt(Stage); }

void FBYMSimulation::FImpl::RefreshCarnage(FYard& Owner)
{
    if (Owner.bInferno || !Owner.OwnerId.IsEmpty() || IsMapSite(Owner.Id) || IsBeginnerRival(Owner)) return;
    const auto Window = CarnageWindow(); FCarnageProgress* Existing = CarnageProgress.Find(Owner.Id);
    const int32 Hall = AttainedLevel(Owner, 14);
    // Source auto-enrolment happens when an eligible event is offered at home.
    // A separate permanent entitlement survives schedule rollover and clock corrections.
    if (!Existing && !(Window.Active && Hall >= 2 && Hall <= 4) && Hall < 5) return;
    FCarnageProgress& Progress = CarnageProgress.FindOrAdd(Owner.Id);
    if (Progress.bVorgUnlocked) { Progress.bVorgUnblocked = true; return; }
    if (Progress.RunEnd > 0 && Window.Now >= Progress.RunEnd) Progress.bClosed = true;
    const bool bActiveBattle = Battles.Contains(Owner.Id) && Battles.FindChecked(Owner.Id).CarnageStage != 0;
    if (!bActiveBattle && Window.Valid && Window.Start > Progress.RunStart)
    {
        TArray<FString> Keys; CarnageYards.GetKeys(Keys);
        for (const FString& Key : Keys) if (CarnageYards.FindChecked(Key).OwnerId == Owner.Id && !Busy(Key)) { CarnageYards.Remove(Key); CarnagePreviewOrder.Remove(Key); }
        Progress.RunStart = Window.Start; Progress.RunEnd = Window.End; Progress.Completed = 0; Progress.Camps.Empty(); Progress.bEnrolled = false; Progress.bClosed = Window.Now >= Window.End;
    }
    if (!Progress.bClosed && Window.Active && Progress.RunStart == Window.Start && Progress.RunEnd == Window.End && Hall >= 2 && Hall <= 4 && !Progress.bVorgUnlocked)
    { Progress.bEnrolled = true; Progress.bEverStarted = true; }
    // NXT adaptation: an enrolled player may finish that run after upgrading.
    // Once it expires, TH5+ keeps the source paid-Locker fallback rather than
    // permanently losing access because an earlier calendar offer was seen.
    if (Hall >= 5 && (!Progress.bEverStarted || !Progress.bEnrolled || Window.Now >= Progress.RunEnd)) Progress.bVorgUnblocked = true;
    if (Progress.bVorgUnlocked) Progress.bVorgUnblocked = true;
}
bool FBYMSimulation::FImpl::CarnageVorgAvailable(const FYard& Owner) const
{
    if (Owner.bInferno || !Owner.OwnerId.IsEmpty()) return false;
    const FCarnageProgress* P = CarnageProgress.Find(Owner.Id); return MonsterLevel(Owner, TEXT("C16")) > 0 || (P && P->bVorgUnblocked);
}

FYard FBYMSimulation::FImpl::CreateCarnageYard(const FYard& Owner, double Run, int32 Stage) const
{
    FYard Y; Y.Id = CarnageYardId(Owner.Id, Run, Stage); Y.OwnerId = Owner.Id;
    Y.Name = FString::Printf(TEXT("Creature Carnage — Yard %d"), Stage); Y.LastEconomy = Now; Y.MushroomLastGrowth = Now;
    const FObject* Template = CarnageTemplates.Find(Stage); if (!Template) return Y;
    double MinX = 0, MinY = 0, MaxX = 50, MaxY = 40;
    for (const auto& Value : Array(*Template, TEXT("buildings")))
    {
        const FObject O = Value->AsObject(); FBuilding B; B.Id = TEXT("source-") + Str(O, TEXT("id"));
        B.Type = static_cast<int32>(Number(O, TEXT("type"))); B.Level = static_cast<int32>(Number(O, TEXT("level"))); B.TargetLevel = B.Level;
        B.X = 25. + Number(O, TEXT("sourceX")) / SourcePixelsPerCell; B.Y = 20. + Number(O, TEXT("sourceY")) / SourcePixelsPerCell;
        const FLevel* L = Stats(B); const FBuildingDef* D = Definition(B); if (!L || !D) continue; B.HP = L->HP;
        if (B.Type >= 1 && B.Type <= 4) B.Stored = FMath::Clamp(Number(Child(O, TEXT("source")), TEXT("st")), 0., L->Capacity);
        MinX = FMath::Min(MinX, B.X - 4.); MinY = FMath::Min(MinY, B.Y - 4.);
        MaxX = FMath::Max(MaxX, B.X + D->Cells + 4.); MaxY = FMath::Max(MaxY, B.Y + D->Cells + 4.); Y.Buildings.Add(MoveTemp(B));
    }
    Y.MapMinX = static_cast<int32>(std::floor(MinX)); Y.MapMinY = static_cast<int32>(std::floor(MinY));
    Y.MapWidth = static_cast<int32>(std::ceil(MaxX)) - Y.MapMinX; Y.MapHeight = static_cast<int32>(std::ceil(MaxY)) - Y.MapMinY;
    for (int32 I = 0; I < 4; ++I) Y.Resource[I] = static_cast<int64>(Number(Child(*Template, TEXT("resources")), *FString::Printf(TEXT("r%d"), I + 1))); return Y;
}

bool FBYMSimulation::FImpl::EnsureCarnageYard(const FYard& Owner, int32 Stage, FString& Error)
{
    FCarnageProgress* P = CarnageProgress.Find(Owner.Id);
    if (!P || Stage != P->Completed + 1 || !CarnageTemplates.Contains(Stage)) { Error = TEXT("Choose your next Creature Carnage yard."); return false; }
    const FString Id = CarnageYardId(Owner.Id, P->RunStart, Stage); FCarnageCamp& Camp = P->Camps.FindOrAdd(Stage);
    if (Camp.FirstAttackAt > 0 && EventWallNow >= Camp.FirstAttackAt + 86400. && !Busy(Id))
    {
        // The original repairs damage after24hours. Retain depleted loot stock
        // so repeated failed attempts cannot regenerate resources for farming.
        FYard Rebuilt = CreateCarnageYard(Owner, P->RunStart, Stage);
        FYard* Loaded = CarnageYards.Find(Id); FYard Old = Rebuilt;
        if (Loaded) Old = *Loaded; else if (Camp.Mutable && !ReadCarnageMutable(Old, Camp.Mutable, Error)) return false;
        for (int32 I = 0; I < 4; ++I) Rebuilt.Resource[I] = Old.Resource[I];
        for (FBuilding& B : Rebuilt.Buildings) if (const FBuilding* Previous = FindBuilding(Old, B.Id)) B.Stored = Previous->Stored;
        Camp.FirstAttackAt = 0.; if (Camp.Generation < MAX_int32) ++Camp.Generation;
        Camp.Mutable = CarnageMutableJSON(Rebuilt); CarnageYards.Remove(Id);
    }
    if (!CarnageYards.Contains(Id))
    {
        TrimCarnagePreviews(Id); FYard Y = CreateCarnageYard(Owner, P->RunStart, Stage);
        if (Camp.Mutable && !ReadCarnageMutable(Y, Camp.Mutable, Error)) return false; CarnageYards.Add(Id, MoveTemp(Y));
    }
    CarnagePreviewOrder.Add(Id, ++CarnagePreviewSerial); return true;
}
void FBYMSimulation::FImpl::TrimCarnagePreviews(const FString& Protected)
{
    const int32 Cap = FMath::Clamp(GetDefault<UBYMSettings>()->MaxPlayers, 16, 256); TArray<FString> Idle;
    for (const auto& Pair : CarnageYards)
    { const FObject* Ended = CompletedBattles.Find(Pair.Key); if (Pair.Key != Protected && !Busy(Pair.Key) && !(Ended && Number(*Ended, TEXT("finishedAt")) + 3. >= Now)) Idle.Add(Pair.Key); }
    if (Idle.Num() < Cap) return;
    Idle.Sort([&](const FString& A, const FString& B) { return CarnagePreviewOrder.FindRef(A) < CarnagePreviewOrder.FindRef(B); });
    for (int32 I = 0; I <= Idle.Num() - Cap; ++I)
    {
        const FString Id = Idle[I]; const FYard& Y = CarnageYards.FindChecked(Id);
        if (FCarnageProgress* P = CarnageProgress.Find(Y.OwnerId)) for (auto& C : P->Camps)
            if (Id == CarnageYardId(Y.OwnerId, P->RunStart, C.Key)) C.Value.Mutable = CarnageMutableJSON(Y);
        CarnageYards.Remove(Id); CarnagePreviewOrder.Remove(Id);
    }
}

FString FBYMSimulation::FImpl::CarnageGate(const FYard& Owner) const
{
    if (Owner.bInferno || !Owner.OwnerId.IsEmpty() || IsMapSite(Owner.Id)) return TEXT("Open Events from your main backyard.");
    if (IsBeginnerRival(Owner)) return TEXT("Beginner rivals remain at starter strength.");
    const auto W = CarnageWindow(); if (!W.Valid || !W.Enabled) return TEXT("Creature Carnage is disabled by this host.");
    const FCarnageProgress* P = CarnageProgress.Find(Owner.Id);
    if (P && P->bVorgUnlocked) return TEXT("Creature Carnage completed. Vorg is permanently unlocked.");
    if (!W.Active || (P && P->RunStart == W.Start && P->bClosed)) return TEXT("Creature Carnage is outside its host-calendar run.");
    if (!P || P->RunStart != W.Start || P->RunEnd != W.End) return TEXT("Refresh the event. The host calendar has changed.");
    if (!P->bEnrolled) return AttainedLevel(Owner, 14) < 2 ? TEXT("Reach Town Hall level 2 to enter Creature Carnage.") : TEXT("At Town Hall 5 or higher, unlock Vorg through the Monster Locker.");
    return FString();
}
FString FBYMSimulation::FImpl::CarnageScoutReason(const FYard& Owner, int32 Stage) const
{
    const FString Gate = CarnageGate(Owner); if (!Gate.IsEmpty()) return Gate;
    const FCarnageProgress& P = CarnageProgress.FindChecked(Owner.Id);
    if (Stage < 1 || Stage > 10 || Stage != P.Completed + 1) return TEXT("Destroy the current event Town Hall before advancing to the next yard.");
    if (InfernoAccountBusy(Owner.Id)) return TEXT("Finish your current invasion or defense first.");
    return FString();
}
FString FBYMSimulation::FImpl::CarnageAttackReason(const FYard& Owner, int32 Stage) const
{
    const FString Gate = CarnageScoutReason(Owner, Stage); if (!Gate.IsEmpty()) return Gate;
    if (LevelOf(Owner, 11) < 1 || LevelOf(Owner, 5) < 1 || LevelOf(Owner, 15) < 1 || ArmyCount(Owner) < 1)
        return TEXT("Complete or repair your Map Room, Flinger and Housing, and train monsters to enter Creature Carnage.");
    if (Battles.Num() >= BattleLimit()) return TEXT("All server battle slots are busy. Try again shortly.");
    return FString();
}

FObject FBYMSimulation::FImpl::CarnageEventsJSON(const FYard& Owner) const
{
    const auto W = CarnageWindow(); const FCarnageProgress* P = CarnageProgress.Find(Owner.Id); const FString Gate = CarnageGate(Owner);
    FObject O = Obj(); O->SetStringField(TEXT("code"), TEXT("creatureCarnage")); O->SetStringField(TEXT("name"), TEXT("Creature Carnage"));
    O->SetNumberField(TEXT("now"), W.Now); O->SetNumberField(TEXT("start"), W.Start); O->SetNumberField(TEXT("end"), W.End); O->SetNumberField(TEXT("nextStart"), W.NextStart);
    O->SetStringField(TEXT("startLabel"), BYMCarnage::Label(W.Start)); O->SetStringField(TEXT("endLabel"), BYMCarnage::Label(W.End)); O->SetStringField(TEXT("nextStartLabel"), BYMCarnage::Label(W.NextStart));
    O->SetBoolField(TEXT("calendarEnabled"), W.Valid && W.Enabled); O->SetBoolField(TEXT("active"), W.Active && !(P && P->RunStart == W.Start && P->bClosed));
    const bool Current = P && P->RunStart == W.Start && P->RunEnd == W.End;
    O->SetNumberField(TEXT("completedStages"), P && (Current || P->bVorgUnlocked) ? P->Completed : 0);
    O->SetBoolField(TEXT("enrolled"), Current && P->bEnrolled); O->SetBoolField(TEXT("everStarted"), P && P->bEverStarted);
    O->SetBoolField(TEXT("vorgAvailable"), P && P->bVorgUnblocked); O->SetBoolField(TEXT("vorgUnlocked"), P && P->bVorgUnlocked);
    O->SetBoolField(TEXT("canParticipate"), Gate.IsEmpty()); O->SetStringField(TEXT("reason"), Gate); O->SetStringField(TEXT("rewardMonster"), TEXT("C16"));
    FArray Entries;
    for (int32 Stage = 1; Stage <= 10; ++Stage)
    {
        const FCarnageCamp* C = Current ? P->Camps.Find(Stage) : nullptr; const FString Scout = CarnageScoutReason(Owner, Stage), Attack = CarnageAttackReason(Owner, Stage);
        FObject E = Obj(); E->SetNumberField(TEXT("stage"), Stage); E->SetNumberField(TEXT("baseId"), Stage + 905); E->SetNumberField(TEXT("level"), Number(CarnageTemplates.FindRef(Stage), TEXT("level")));
        E->SetStringField(TEXT("target"), CarnageYardId(Owner.Id, W.Start, Stage)); E->SetBoolField(TEXT("cleared"), P && (Current || P->bVorgUnlocked) && Stage <= P->Completed);
        E->SetBoolField(TEXT("current"), Current && Stage == P->Completed + 1); E->SetBoolField(TEXT("canScout"), Scout.IsEmpty()); E->SetBoolField(TEXT("canInvade"), Attack.IsEmpty());
        E->SetStringField(TEXT("scoutReason"), Scout); E->SetStringField(TEXT("invadeReason"), Attack); E->SetNumberField(TEXT("runStart"), W.Start);
        E->SetNumberField(TEXT("generation"), C ? C->Generation : 1); E->SetNumberField(TEXT("attackerShieldUntil"), Owner.ShieldUntil); Entries.Add(MakeShared<FJsonValueObject>(E));
    }
    O->SetArrayField(TEXT("entries"), Entries); return O;
}

bool FBYMSimulation::FImpl::ExecuteCarnage(FYard& Owner, const FString& Op, const FObject& P, FString& Result)
{
    if (Op != TEXT("eventInfo") && Op != TEXT("eventScout") && Op != TEXT("eventInvade")) return false;
    RefreshCarnage(Owner);
    if (Op == TEXT("eventInfo")) { FObject O = Obj(); O->SetBoolField(TEXT("ok"), true); O->SetObjectField(TEXT("events"), CarnageEventsJSON(Owner)); Result = Encode(O); return true; }
    int32 Stage = 0, Generation = 0; double Run = 0.; const auto W = CarnageWindow();
    if (!BYMCarnage::Type(P, TEXT("event"), EJson::String) || !BYMCarnage::Type(P, TEXT("target"), EJson::String) || Str(P, TEXT("event")) != TEXT("creatureCarnage") || !BYMCarnage::Int(P, TEXT("stage"), 1, 10, Stage) || !BYMCarnage::Int(P, TEXT("generation"), 1, MAX_int32, Generation)
        || !BYMCarnage::Num(P, TEXT("runStart"), Run) || Run != W.Start || Str(P, TEXT("target")) != CarnageYardId(Owner.Id, Run, Stage))
    { Result = Reply(false, TEXT("This event selection is stale or belongs to another account. Reopen Events.")); return true; }
    const bool Attack = Op == TEXT("eventInvade"); const FString Gate = Attack ? CarnageAttackReason(Owner, Stage) : CarnageScoutReason(Owner, Stage);
    if (!Gate.IsEmpty()) { Result = Reply(false, Gate); return true; }
    FString Error; if (!EnsureCarnageYard(Owner, Stage, Error)) { Result = Reply(false, Error); return true; }
    FCarnageProgress& Progress = CarnageProgress.FindChecked(Owner.Id); FCarnageCamp& Camp = Progress.Camps.FindChecked(Stage);
    if (Generation != Camp.Generation) { Result = Reply(false, TEXT("This event yard has repaired. Review its refreshed entry before attacking.")); return true; }
    const FString Target = CarnageYardId(Owner.Id, Run, Stage); FYard& Defender = CarnageYards.FindChecked(Target);
    if (!Attack) { Result = BYMInfernoState::Response(true, TEXT("Scouting your next Creature Carnage yard."), Target); return true; }
    double Consent = 0; if (!ReadShieldConsent(Owner, P, Consent)) { Result = Reply(false, TEXT("Protection changed. Confirm your current shield before invading.")); return true; }
    if (Camp.FirstAttackAt <= 0) Camp.FirstAttackAt = EventWallNow;
    FBattle B; B.Id = NewId(); B.Attacker = Owner.Id; B.Defender = Target; B.CarnageStage = Stage; B.CarnageGeneration = Generation;
    B.CarnageRunStart = Progress.RunStart; B.CarnageRunEnd = Progress.RunEnd; B.CarnageLootSeed = GetTypeHash(B.Id);
    B.CarnageLootLevel = BYMExperience::Progress(Owner.EarnedExperience, Owner.BaseValue).Level;
    B.StartedAt = Now; B.SimulatedAt = Now; B.EndsAt = Now + BattleSeconds(); B.ShieldConsentUntil = Consent;
    B.CatapultLevel = FMath::Clamp(AttainedLevel(Owner, 51), 0, 4); B.bSourceMapRoom3 = false; // Original event attacks explicitly select WM1.
    for (const FBuilding& Building : Defender.Buildings) if (Building.HP > 0 && IsCombatObjective(Building)) { B.InitialBuildingHP += Building.HP; ++B.InitialBuildings; }
    Battles.Add(Owner.Id, MoveTemp(B)); ReportBattleStart(Battles.FindChecked(Owner.Id));
    Result = BYMInfernoState::Response(true, TEXT("Creature Carnage invasion ready. Destroy the Town Hall before the host event ends."), Target); return true;
}

bool FBYMSimulation::FImpl::CarnageBattleActive(const FBattle& B) const
{
    if (!B.CarnageStage) return true; const auto W = CarnageWindow(); const FCarnageProgress* P = CarnageProgress.Find(B.Attacker);
    return P && !P->bClosed && W.Active && W.Start == B.CarnageRunStart && W.End == B.CarnageRunEnd && EventWallNow >= B.CarnageRunStart && EventWallNow < B.CarnageRunEnd;
}
bool FBYMSimulation::FImpl::FinishCarnageBattle(FBattle& B, FYard& Attacker, FYard& Defender, bool bContested, const FString& Reason)
{
    if (!B.CarnageStage) return false; FCarnageProgress* P = CarnageProgress.Find(Attacker.Id); if (!P) return true;
    if (!CarnageBattleActive(B)) P->bClosed = true;
    const FBuilding* Hall = FindBuilding(Defender, TEXT("source-0"));
    if (!Hall || Hall->Type != 14) Hall = Defender.Buildings.FindByPredicate([](const FBuilding& F) { return F.Type == 14; });
    const bool Won = bContested && CarnageBattleActive(B) && Hall && Hall->HP <= 0 && P->RunStart == B.CarnageRunStart && P->Completed + 1 == B.CarnageStage;
    if (FCarnageCamp* Camp = P->Camps.Find(B.CarnageStage)) Camp->Mutable = CarnageMutableJSON(Defender);
    if (Won)
    {
        ++P->Completed;
        if (P->Completed == 10 && !P->bVorgUnlocked)
        { P->bVorgUnlocked = true; P->bVorgUnblocked = true; Attacker.MonsterLevels.FindOrAdd(TEXT("C16")) = FMath::Max(1, MonsterLevel(Attacker, TEXT("C16"))); Attacker.bMissionsDirty = true; }
    }
    int64 Total = 0; for (int32 I = 0; I < 4; ++I) Total += B.CarnageLoot[I];
    if (bContested) Attacker.EarnedExperience = BYMExperience::Add(Attacker.EarnedExperience, BYMExperience::LootReward(Total));
    FObject Log = Obj(); Log->SetStringField(TEXT("battle"), B.Id); Log->SetStringField(TEXT("opponent"), Defender.Name); Log->SetStringField(TEXT("role"), TEXT("attacker"));
    Log->SetBoolField(TEXT("won"), Won); Log->SetBoolField(TEXT("contested"), bContested); Log->SetNumberField(TEXT("at"), Now); Log->SetStringField(TEXT("reason"), Reason);
    int64 TotalLoot[4]; for (int32 I = 0; I < 4; ++I) TotalLoot[I] = B.CarnageLoot[I] + B.Chaos.Loot[I];
    Log->SetStringField(TEXT("event"), TEXT("creatureCarnage")); Log->SetNumberField(TEXT("stage"), B.CarnageStage); Log->SetObjectField(TEXT("loot"), ResourceObject(TotalLoot));
    Attacker.Log.Insert(Log, 0); if (Attacker.Log.Num() > 20) Attacker.Log.SetNum(20);
    ReportActivity(Attacker, Won ? TEXT("Creature Carnage Town Hall destroyed.") : TEXT("Creature Carnage attempt ended."), TEXT("event battles")); return true;
}
bool FBYMSimulation::FImpl::BotCarnageAction(FYard& Owner)
{
    if (!Owner.bBot || IsBeginnerRival(Owner) || Owner.Decisions % 11 != 0) return false; RefreshCarnage(Owner);
    const FCarnageProgress* P = CarnageProgress.Find(Owner.Id); if (!P || !CarnageAttackReason(Owner, P->Completed + 1).IsEmpty()) return false;
    const int32 Stage = P->Completed + 1; const FCarnageCamp* Camp = P->Camps.Find(Stage); FObject Request = Obj();
    Request->SetStringField(TEXT("event"), TEXT("creatureCarnage")); Request->SetNumberField(TEXT("stage"), Stage); Request->SetNumberField(TEXT("runStart"), P->RunStart);
    Request->SetNumberField(TEXT("generation"), Camp ? Camp->Generation : 1); Request->SetStringField(TEXT("target"), CarnageYardId(Owner.Id, P->RunStart, Stage)); Request->SetNumberField(TEXT("acceptedShieldUntil"), Owner.ShieldUntil);
    FObject Response; return Decode(Execute(Owner.Id, TEXT("eventInvade"), Request), Response) && Flag(Response, TEXT("ok"));
}
void FBYMSimulation::FImpl::ResetCarnageOwner(const FString& Owner)
{
    TArray<FString> Keys; CarnageYards.GetKeys(Keys); for (const FString& Key : Keys) if (CarnageYards.FindChecked(Key).OwnerId == Owner) { CarnageYards.Remove(Key); CarnagePreviewOrder.Remove(Key); }
    CarnageProgress.Remove(Owner);
}

// Only this account's quoted current yard (or its briefly retained battle result)
// can be materialized. Snapshot callers never grant access by supplying an id.
bool FBYMSimulation::FImpl::ResolveCarnageView(const FYard& Owner, FString& View, FString& Error)
{
    if (!IsCarnageYard(View)) return true;
    const FBattle* B = Battles.Find(Owner.Id); if (B && B->CarnageStage && B->Defender == View) return true;
    const FCarnageProgress* P = CarnageProgress.Find(Owner.Id);
    if (P && View == CarnageYardId(Owner.Id, P->RunStart, P->Completed + 1) && CarnageScoutReason(Owner, P->Completed + 1).IsEmpty())
        return EnsureCarnageYard(Owner, P->Completed + 1, Error);
    const FYard* Y = CarnageYards.Find(View); const FObject* Ended = CompletedBattles.Find(View);
    if (Y && Y->OwnerId == Owner.Id && Ended && Number(*Ended, TEXT("finishedAt")) + 3. >= Now) return true;
    View = Owner.Id; return true;
}
