// Optional extension to the existing host world/battle save. Hidden clocks are
// never included in client snapshots; consumed buildings are never recreated.
void FBYMSimulation::FImpl::WriteTraps(const FBattle& B, const FObject& Out, bool bSave) const
{
    FArray Visuals;
    for (const FObject& Visual : B.TrapBlasts)
    {
        if (!bSave) { Visuals.Add(MakeShared<FJsonValueObject>(CopySnapshotRecord(Visual))); continue; }
        // The simulation clock can lead wall time and host clocks can roll
        // back. Persist effect age, as Catapult does, rather than replaying a
        // fresh one-shot or rejecting an otherwise valid battle on reload.
        FObject Saved = Obj(); Saved->SetStringField(TEXT("id"), Str(Visual, TEXT("id")));
        Saved->SetNumberField(TEXT("age"), FMath::Max(0., B.SimulatedAt - Number(Visual, TEXT("at"))));
        Saved->SetNumberField(TEXT("buildingType"), Number(Visual, TEXT("buildingType")));
        Saved->SetNumberField(TEXT("sourceX"), Number(Visual, TEXT("sourceX"))); Saved->SetNumberField(TEXT("sourceY"), Number(Visual, TEXT("sourceY")));
        Saved->SetBoolField(TEXT("scorch"), Flag(Visual, TEXT("scorch"))); Saved->SetNumberField(TEXT("killed"), Number(Visual, TEXT("killed")));
        Visuals.Add(MakeShared<FJsonValueObject>(Saved));
    }
    Out->SetArrayField(TEXT("trapBlasts"), Visuals);
    if (!bSave) return;
    FObject State = Obj(); State->SetNumberField(TEXT("version"), 1); State->SetNumberField(TEXT("accumulator"), B.TrapAccumulator);
    FArray Clocks; TArray<FString> Ids; B.TrapClocks.GetKeys(Ids); Ids.Sort();
    for (const FString& Id : Ids)
    {
        const BYMTrapRules::FClock& Clock = B.TrapClocks.FindChecked(Id); FObject C = Obj();
        C->SetStringField(TEXT("building"), Id); C->SetNumberField(TEXT("scanTicks"), Clock.ScanTicks); C->SetBoolField(TEXT("triggered"), Clock.bTriggered);
        Clocks.Add(MakeShared<FJsonValueObject>(C));
    }
    State->SetArrayField(TEXT("states"), Clocks); Out->SetObjectField(TEXT("trapState"), State);
}

bool FBYMSimulation::FImpl::ReadTraps(FBattle& B, const FObject& In, FString& Error) const
{
    auto Fail = [&](const TCHAR* Why) { Error = FString(TEXT("Invalid saved trap state: ")) + Why; return false; };
    const FYard* ResolvedYard = FindYard(B.Defender); if (!ResolvedYard) return Fail(TEXT("defending yard unavailable"));
    const FYard& Yard = *ResolvedYard;
    if (In->HasField(TEXT("trapState")))
    {
        const FObject State = Child(In, TEXT("trapState")); int32 Version = 0; const FArray* Entries = nullptr;
        if (!State || !Integer(State, TEXT("version"), 1, 1, Version)
            || !State->TryGetNumberField(TEXT("accumulator"), B.TrapAccumulator) || !FMath::IsFinite(B.TrapAccumulator)
            || B.TrapAccumulator < 0 || B.TrapAccumulator >= BYMTrapRules::SourceStep
            || !State->TryGetArrayField(TEXT("states"), Entries) || !Entries || Entries->Num() > Yard.Buildings.Num()) return Fail(TEXT("clock header or array"));
        for (const auto& Value : *Entries)
        {
            if (!Value || Value->Type != EJson::Object) return Fail(TEXT("clock object"));
            const FObject O = Value->AsObject(); const FString Id = Str(O, TEXT("building")); BYMTrapRules::FClock Clock;
            const FBuilding* Building = FindBuilding(Yard, Id);
            if (!Building || !Traps.Contains(Building->Type) || Building->HP <= 0 || Building->Level <= 0 || HasWork(*Building) || Building->bRepairing
                || B.TrapClocks.Contains(Id) || !Integer(O, TEXT("scanTicks"), 0, BYMTrapRules::RetargetTicks - 1, Clock.ScanTicks)
                || !O->TryGetBoolField(TEXT("triggered"), Clock.bTriggered) || (Clock.bTriggered && Clock.ScanTicks != BYMTrapRules::RetargetTicks - 1)) return Fail(TEXT("clock identity, readiness or poll phase"));
            B.TrapClocks.Add(Id, Clock);
        }
    }
    if (In->HasField(TEXT("trapBlasts")))
    {
        const FArray* Visuals = nullptr; TSet<FString> Ids;
        if (!In->TryGetArrayField(TEXT("trapBlasts"), Visuals) || !Visuals || Visuals->Num() > BYMTrapRules::HistoryLimit) return Fail(TEXT("bounded blast history"));
        for (const auto& Value : *Visuals)
        {
            if (!Value || Value->Type != EJson::Object) return Fail(TEXT("blast object"));
            const FObject V = Value->AsObject(); const FString Id = Str(V, TEXT("id")); int32 Type = 0, Killed = 0; bool Scorch = false;
            const double Age = Number(V, TEXT("age"), -1), At = B.SimulatedAt - Age, X = Number(V, TEXT("sourceX"), 1e9), Y = Number(V, TEXT("sourceY"), 1e9);
            if (Id.IsEmpty() || Id.Len() > 160 || !Id.StartsWith(B.Id + TEXT(":")) || Ids.Contains(Id)
                || !Integer(V, TEXT("buildingType"), 1, 1000, Type) || !Traps.Contains(Type)
                || !Integer(V, TEXT("killed"), 0, 500, Killed) || !V->TryGetBoolField(TEXT("scorch"), Scorch) || (!Scorch && Killed != 0)
                || !FMath::IsFinite(Age) || Age < 0 || Age > 7200. || !FMath::IsFinite(X) || !FMath::IsFinite(Y) || X < YardMinX(Yard) || Y < YardMinY(Yard)
                || X >= YardMinX(Yard) + YardWidth(Yard) || Y >= YardMinY(Yard) + YardHeight(Yard)) return Fail(TEXT("blast identity, clock or bounds"));
            FObject Clean = Obj(); Clean->SetStringField(TEXT("id"), Id); Clean->SetNumberField(TEXT("at"), At);
            Clean->SetNumberField(TEXT("buildingType"), Type); Clean->SetNumberField(TEXT("sourceX"), X); Clean->SetNumberField(TEXT("sourceY"), Y);
            Clean->SetBoolField(TEXT("scorch"), Scorch); Clean->SetNumberField(TEXT("killed"), Killed);
            Clean->SetBoolField(TEXT("restored"), true); // Persisted effects restore silently, even when saved at age zero.
            Ids.Add(Id); B.TrapBlasts.Add(Clean);
        }
    }
    auto IsHiddenBuilding = [&](const FString& Id)
    { const FBuilding* Target = FindBuilding(Yard, Id); return Target && BYMTrapRules::IsTrap(Target->Type); };
    for (const FLabProjectile& Projectile : B.LabProjectiles)
        if ((Projectile.bBuilding && IsHiddenBuilding(Projectile.Target)) || IsHiddenBuilding(Projectile.PreviousTarget))
            return Fail(TEXT("a Laboratory projectile cannot target an invisible trap"));
    for (const FTroop& Troop : B.Troops)
        if (IsHiddenBuilding(Troop.WormLastTarget) || IsHiddenBuilding(Troop.AirburstTarget))
            return Fail(TEXT("a Laboratory power cannot target an invisible trap"));
    // Defensive saved target references must never turn a hidden trap into a
    // public target ID/coordinate. They are not legal combat objectives.
    for (FTroop& T : B.Troops)
    {
        const FBuilding* Target = FindBuilding(Yard, T.Target);
        if (Target && BYMTrapRules::IsTrap(Target->Type)) { T.Target.Reset(); T.TargetPosition = T.Position; T.Path.Reset(); }
    }
    return true;
}
