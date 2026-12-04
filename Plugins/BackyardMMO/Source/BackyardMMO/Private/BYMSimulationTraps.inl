// Original overworld BTRAP/BHEAVYTRAP rules. Both construction and combat remain
// host-owned; clients receive only owner metadata and already-detonated effects.
bool FBYMSimulation::FImpl::LoadTrapRules(FString& Error)
{
    auto Fail = [&](const TCHAR* Why) { Error = FString(TEXT("Invalid original trap rules: ")) + Why; return false; };
    const auto Plugin = IPluginManager::Get().FindPlugin(TEXT("BackyardMMO"));
    FString Text; FObject Root;
    if (!Plugin || !FFileHelper::LoadFileToString(Text, *FPaths::Combine(Plugin->GetContentDir(), TEXT("Data/traps-rules.json")))
        || !Decode(Text, Root)) return Fail(TEXT("missing data"));
    int32 Schema = 0;
    if (!Integer(Root, TEXT("schema"), 1, 1, Schema) || Number(Root, TEXT("sourceSimulationHz")) != BYMTrapRules::SourceHz
        || Number(Root, TEXT("retargetTicks")) != BYMTrapRules::RetargetTicks || Number(Root, TEXT("detonationDelayTicks")) != 1
        || Number(Root, TEXT("sourcePixelsPerNativeCell")) != BYMTrapRules::PixelsPerCell) return Fail(TEXT("source clock"));
    const FArray* Entries = nullptr;
    if (!Root->TryGetArrayField(TEXT("traps"), Entries) || !Entries || Entries->Num() != 2) return Fail(TEXT("trap definitions"));
    TMap<int32, FTrapDefinition> Loaded;
    for (const auto& Entry : *Entries)
    {
        if (!Entry || Entry->Type != EJson::Object) return Fail(TEXT("trap object"));
        const FObject O = Entry->AsObject(); FTrapDefinition T;
        if (!Integer(O, TEXT("buildingType"), 1, 1000, T.Type) || !BYMTrapRules::IsTrap(T.Type) || Loaded.Contains(T.Type)) return Fail(TEXT("trap identity"));
        T.Damage = Number(O, TEXT("damage")); T.TriggerRadius = Number(O, TEXT("triggerRadius"));
        T.BlastRadius = Number(O, TEXT("blastRadius")); T.AirDamageScale = Number(O, TEXT("airDamageMultiplier"), -1);
        const bool Heavy = T.Type == 117; const FBuildingDef* D = Buildings.Find(T.Type);
        if (!D || D->Type != TEXT("trap") || D->Cells != 1 || D->Levels.Num() != 1 || D->Levels[0].Damage != T.Damage
            || T.Damage != (Heavy ? 10000. : 1000.) || T.TriggerRadius != 20. || T.BlastRadius != (Heavy ? 90. : 50.)
            || T.AirDamageScale != (Heavy ? .5 : 0.) || Number(O, TEXT("groundDamageMultiplier")) != 1.) return Fail(TEXT("catalog or combat parameters"));
        int64 SourceCost[4] = {}, SourceRefund[4] = {};
        if (!ReadResources(Child(O, TEXT("cost")), SourceCost) || !ReadResources(Child(O, TEXT("recycleRefund")), SourceRefund)
            || Number(O, TEXT("recycleRefundFraction")) != .5 || Number(O, TEXT("buildSeconds")) != 5.
            || D->Levels[0].Seconds != 5.) return Fail(TEXT("source construction or recycling"));
        for (int32 I = 0; I < 4; ++I)
            if (SourceCost[I] != D->Levels[0].Cost[I] || SourceRefund[I] != SourceCost[I] / 2) return Fail(TEXT("catalog costs or recycle refund"));
        const FArray* Types = nullptr;
        if (!O->TryGetArrayField(TEXT("triggerTypes"), Types) || !Types || Types->Num() != (Heavy ? 3 : 0)) return Fail(TEXT("trigger species"));
        for (int32 I = 0; I < Types->Num(); ++I)
        {
            const auto& V = (*Types)[I]; const FString Expected = FString(TEXT("C")) + FString::FromInt(10 + I);
            if (!V || V->Type != EJson::String || V->AsString() != Expected || !Monsters.Contains(Expected)) return Fail(TEXT("heavy trigger species"));
            T.TriggerTypes.Add(Expected);
        }
        Loaded.Add(T.Type, MoveTemp(T));
    }
    Traps = MoveTemp(Loaded); return true;
}

FObject FBYMSimulation::FImpl::TrapJSON(int32 Type, const TCHAR* State) const
{
    FObject O = Obj(); const FTrapDefinition* D = Traps.Find(Type); if (!D) return O;
    O->SetNumberField(TEXT("triggerRadiusPixels"), D->TriggerRadius); O->SetNumberField(TEXT("blastRadiusPixels"), D->BlastRadius);
    O->SetNumberField(TEXT("damage"), D->Damage); O->SetNumberField(TEXT("airDamageScale"), D->AirDamageScale);
    O->SetBoolField(TEXT("heavyOnly"), !D->TriggerTypes.IsEmpty()); O->SetBoolField(TEXT("singleUse"), true);
    O->SetStringField(TEXT("state"), State); return O;
}

void FBYMSimulation::FImpl::TickTraps(FBattle& B, FYard& Yard, double Step)
{
    B.TrapAccumulator += Step;
    TArray<FString> Ready; Ready.Reserve(Yard.Buildings.Num());
    while (B.TrapAccumulator + .000000001 >= BYMTrapRules::SourceStep)
    {
        B.TrapAccumulator = FMath::Max(0., B.TrapAccumulator - BYMTrapRules::SourceStep);
        // Build a stable ID list: detonation removes the single-use building.
        Ready.Reset();
        for (const FBuilding& Building : Yard.Buildings)
            if (Traps.Contains(Building.Type) && Building.Level > 0 && Building.HP > 0 && !HasWork(Building) && !Building.bRepairing) Ready.Add(Building.Id);
        for (const FString& Id : Ready)
        {
            BYMTrapRules::FClock& Clock = B.TrapClocks.FindOrAdd(Id);
            const BYMTrapRules::EAction Action = BYMTrapRules::Tick(Clock);
            // Nineteen of every twenty idle source ticks need only the clock.
            // Avoid a linear building search until a scan or detonation fires.
            if (Action == BYMTrapRules::EAction::None) continue;
            FBuilding* Building = FindBuilding(Yard, Id); if (!Building) continue;
            const FTrapDefinition& D = Traps.FindChecked(Building->Type);
            const FVector2D Origin(Building->X, Building->Y);
            if (Action == BYMTrapRules::EAction::Scan)
            {
                for (const FTroop& T : B.Troops)
                {
                    const FMonsterDef* M = Monsters.Find(T.Type);
                    if (M && !UnitFlying(T) && LabTargetable(T, true) && (D.TriggerTypes.IsEmpty() || D.TriggerTypes.Contains(T.Type))
                        && BYMTrapRules::InRange(BYMTrapRules::DistanceSquared(T.Position, Origin), D.TriggerRadius)) { Clock.bTriggered = true; break; }
                }
            }
            else if (Action == BYMTrapRules::EAction::Detonate)
            {
                // A detected attacker can escape before the next source tick.
                // The trap still detonates once and is spent, even with no hits.
                const FBuilding Spent = *Building; bool Scorch = false; int32 Killed = 0; double TotalDamage = 0;
                for (FTroop& T : B.Troops)
                {
                    const FMonsterDef* M = Monsters.Find(T.Type);
                    if (!M || !LabTargetable(T, !UnitFlying(T)) || (UnitFlying(T) && D.AirDamageScale <= 0)) continue;
                    const double Distance = BYMTrapRules::DistanceSquared(T.Position, Origin);
                    if (!BYMTrapRules::InRange(Distance, D.BlastRadius)) continue;
                    Scorch = true;
                    const double Raw = BYMTrapRules::RadialDamage(D.Damage, D.BlastRadius, Distance) * (UnitFlying(T) ? D.AirDamageScale : 1.) * DamageMultiplier();
                    const double Damage = FMath::Min(T.HP, CatapultDamage(T, Raw, B.SimulatedAt));
                    T.HP = FMath::Max(0., T.HP - Damage); TotalDamage += Damage;
                    if (T.HP <= 0)
                    {
                        ++Killed; T.State = TEXT("dead");
                        CombatEvent(B, TEXT("troopDied"), Spent.Id, T.Id, Origin, T.Position, T.Type, Spent, false, Damage);
                    }
                }
                CombatEvent(B, TEXT("trapBlast"), Spent.Id, FString(), Origin, Origin, FString(), Spent, false, TotalDamage);
                FObject Event = B.Events.Last(); Event->SetBoolField(TEXT("scorch"), Scorch); Event->SetNumberField(TEXT("killed"), Killed);
                FObject Visual = Obj(); Visual->SetStringField(TEXT("id"), Str(Event, TEXT("id"))); Visual->SetNumberField(TEXT("at"), Number(Event, TEXT("at")));
                Visual->SetNumberField(TEXT("buildingType"), Spent.Type); Visual->SetNumberField(TEXT("sourceX"), Spent.X); Visual->SetNumberField(TEXT("sourceY"), Spent.Y);
                Visual->SetBoolField(TEXT("scorch"), Scorch); Visual->SetNumberField(TEXT("killed"), Killed); B.TrapBlasts.Add(Visual);
                if (B.TrapBlasts.Num() > BYMTrapRules::HistoryLimit) B.TrapBlasts.RemoveAt(0, B.TrapBlasts.Num() - BYMTrapRules::HistoryLimit);
                // Completed traps have no job; never erase construction rows or
                // release a different worker's paid job as collateral cleanup.
                B.TrapClocks.Remove(Id); Yard.Buildings.RemoveAll([&Id](const FBuilding& V) { return V.Id == Id; });
                if (const FMapCell* Cell = MapCellForYard(Yard.Id)) MapDirtySites.Add(Cell->Id);
            }
        }
    }
}

bool FBYMSimulation::FImpl::BotTrapAction(FYard& Y)
{
    // A bounded ordinary-bot policy preserves economy/progression decisions.
    // BeginnerBotAction has already returned before this point; the server's
    // beginner allowlist also rejects these normal paid build commands.
    if (Y.Decisions % 5 != 0 || IsBeginnerRival(Y) || Busy(Y.Id)) return false;
    for (int32 Type : {24, 117})
    {
        const FBuildingDef* D = Buildings.Find(Type); if (!D || !BuildReason(Y, *D).IsEmpty()) continue;
        const int32 Target = FMath::Min(QuantityLimit(Y, *D), Type == 24 ? FMath::Clamp(AttainedLevel(Y, 14) * 2, 2, 12) : FMath::Clamp(AttainedLevel(Y, 14) / 2, 1, 4));
        if (CountOf(Y, Type) >= Target) continue;
        int32 X = 0, PosY = 0; if (!FreeSpot(Y, D->Cells, X, PosY, Type)) continue;
        FObject Params = Obj(), Response; Params->SetNumberField(TEXT("type"), Type); Params->SetNumberField(TEXT("x"), X); Params->SetNumberField(TEXT("y"), PosY);
        Decode(Execute(Y.Id, TEXT("build"), Params), Response); if (Flag(Response, TEXT("ok"))) return true;
    }
    return false;
}

FString FBYMSimulation::FImpl::TrapRecycleReason(const FYard& Y, const FBuilding& B) const
{
    if (!Traps.Contains(B.Type)) return TEXT("Only an unused trap can be recycled here.");
    if (IsMapSite(Y.Id)) return TEXT("World Map territories retain their fixed defenses.");
    if (Busy(Y.Id)) return TEXT("Recycle traps after the current battle.");
    if (B.Level <= 0 || HasWork(B)) return TEXT("Use Cancel construction for an unfinished trap.");
    if (B.HP <= 0 || B.bRepairing) return TEXT("A spent trap cannot be recycled or refunded.");
    return FString();
}

void FBYMSimulation::FImpl::TrapRecycleRefund(const FYard& Y, const FBuilding& B, int64 (&Actual)[4], int64 (&Nominal)[4]) const
{
    const FBuildingDef* D = Buildings.Find(B.Type);
    for (int32 I = 0; I < 4; ++I)
    {
        Nominal[I] = D && !D->Levels.IsEmpty() ? D->Levels[0].Cost[I] / 2 : 0;
        Actual[I] = FMath::Min(Nominal[I], FMath::Max<int64>(0, Storage(Y) - Y.Resource[I]));
    }
}

FObject FBYMSimulation::FImpl::PlacedTrapJSON(const FYard& Y, const FBuilding& B) const
{
    FObject O = TrapJSON(B.Type, B.Level <= 0 || HasWork(B) ? TEXT("construction") : TEXT("armed"));
    const FString Reason = TrapRecycleReason(Y, B); int64 Actual[4] = {}, Nominal[4] = {}; TrapRecycleRefund(Y, B, Actual, Nominal);
    bool Overflow = false; for (int32 I = 0; I < 4; ++I) if (Actual[I] < Nominal[I]) Overflow = true;
    O->SetBoolField(TEXT("canRecycle"), Reason.IsEmpty()); O->SetStringField(TEXT("recycleReason"), Reason);
    O->SetObjectField(TEXT("recycleRefund"), ResourceObject(Actual)); O->SetObjectField(TEXT("recycleNominalRefund"), ResourceObject(Nominal));
    O->SetBoolField(TEXT("recycleOverflow"), Overflow); return O;
}

FString FBYMSimulation::FImpl::ExecuteRecycleTrap(FYard& Y, const FObject& Params)
{
    FBuilding* Building = FindBuilding(Y, Str(Params, TEXT("building")));
    if (!Building) return Reply(false, TEXT("This unused trap no longer belongs to your backyard."));
    const FString Reason = TrapRecycleReason(Y, *Building); if (!Reason.IsEmpty()) return Reply(false, Reason);
    const FObject Expected = Child(Params, TEXT("expectedRefund")); int64 Quote[4] = {}, Actual[4] = {}, Nominal[4] = {};
    if (!Expected || Expected->Values.Num() != 4 || !ReadResources(Expected, Quote)) return Reply(false, TEXT("Confirm the current trap refund before recycling."));
    TrapRecycleRefund(Y, *Building, Actual, Nominal);
    for (int32 I = 0; I < 4; ++I) if (Quote[I] != Actual[I]) return Reply(false, TEXT("Storage or the trap refund has changed. Review the new refund before recycling."));
    const FString Id = Building->Id;
    Y.Buildings.RemoveAll([&Id](const FBuilding& B) { return B.Id == Id; });
    for (int32 I = 0; I < 4; ++I) Y.Resource[I] += Actual[I];
    return Reply(true, TEXT("Unused trap recycled. Its confirmed refund was returned to storage."));
}
