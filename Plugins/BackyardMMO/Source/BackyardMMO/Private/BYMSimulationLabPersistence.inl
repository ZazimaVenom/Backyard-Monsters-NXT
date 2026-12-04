void FBYMSimulation::FImpl::WriteLab(const FYard& Y, const FObject& O) const
{
    FObject State = Obj(), Levels = Obj(), Job = Obj(); State->SetNumberField(TEXT("version"), 1); State->SetNumberField(TEXT("revision"), Y.LabRevision);
    for (const auto& Pair : Y.MonsterPowers) Levels->SetNumberField(Pair.Key, Pair.Value);
    if (!Y.LabResearch.Type.IsEmpty())
    {
        const FYard::FLabJob& J = Y.LabResearch; Job->SetStringField(TEXT("id"), J.Id); Job->SetStringField(TEXT("type"), J.Type);
        Job->SetStringField(TEXT("building"), J.Building); Job->SetNumberField(TEXT("targetLevel"), J.TargetLevel);
        Job->SetNumberField(TEXT("puttyPaid"), static_cast<double>(J.PuttyPaid)); Job->SetNumberField(TEXT("startedAt"), J.StartedAt); Job->SetNumberField(TEXT("readyAt"), J.ReadyAt);
    }
    State->SetObjectField(TEXT("powers"), Levels); State->SetObjectField(TEXT("job"), Job); O->SetObjectField(TEXT("lab"), State);
}

bool FBYMSimulation::FImpl::ReadLab(FYard& Y, const FObject& O, FString& Error) const
{
    if (!O->HasField(TEXT("lab"))) return true;
    auto Fail = [&](const TCHAR* Why) { Error = FString(TEXT("Invalid saved Monster Lab: ")) + Why; return false; };
    const FObject State = Child(O, TEXT("lab")), Powers = Child(State, TEXT("powers")), Job = Child(State, TEXT("job")); int32 Version = 0, Revision = 0;
    if (!Integer(State, TEXT("version"), 1, 1, Version) || !Integer(State, TEXT("revision"), 0, 1000000000, Revision)
        || !Powers || Powers->Values.Num() > 10 || !Job || Job->Values.Num() > 7) return Fail(TEXT("schema or bounded objects"));
    TMap<FString, int32> Loaded;
    for (const TPair<FString, TSharedPtr<FJsonValue>>& Pair : Powers->Values)
    {
        int32 Level = 0;
        if (!LabPower(Pair.Key) || !Integer(Powers, *Pair.Key, 1, 3, Level) || MonsterLevel(Y, Pair.Key) < Level + 1) return Fail(TEXT("power identity or trained prerequisite"));
        Loaded.Add(Pair.Key, Level);
    }
    FYard::FLabJob J;
    if (!Job->Values.IsEmpty())
    {
        J.Id = Str(Job, TEXT("id")); J.Type = Str(Job, TEXT("type")); J.Building = Str(Job, TEXT("building"));
        const FLabPowerDefinition* D = LabPower(J.Type); const FBuilding* Lab = FindBuilding(Y, J.Building); int32 Paid = 0;
        if (J.Id.IsEmpty() || J.Id.Len() > 128 || !D || !Lab || Lab->Type != 116 || Lab->Level < 1 || HasWork(*Lab)
            || !Integer(Job, TEXT("targetLevel"), 1, 3, J.TargetLevel) || J.TargetLevel != Loaded.FindRef(J.Type) + 1
            || Lab->Level < J.TargetLevel || MonsterLevel(Y, J.Type) < J.TargetLevel + 1
            || !Integer(Job, TEXT("puttyPaid"), 1, 1000000000, Paid) || Paid != D->Putty[J.TargetLevel - 1]
            || !Job->TryGetNumberField(TEXT("startedAt"), J.StartedAt) || !Job->TryGetNumberField(TEXT("readyAt"), J.ReadyAt)
            || !FMath::IsFinite(J.StartedAt) || !FMath::IsFinite(J.ReadyAt) || J.StartedAt < 0 || J.ReadyAt <= J.StartedAt
            || J.StartedAt > FMath::Max(Now, Y.LastEconomy) + 86400.
            || J.ReadyAt - J.StartedAt + .001 < FMath::Max(1., D->Seconds[J.TargetLevel - 1] * .01)
            || J.ReadyAt - J.StartedAt > FMath::Max(1., D->Seconds[J.TargetLevel - 1] * 100.) + .001
            || J.ReadyAt > FMath::Max(Now, Y.LastEconomy) + FMath::Max(1., D->Seconds[J.TargetLevel - 1] * 100.) + .001
            || Revision <= 0) return Fail(TEXT("research job, identity, cost or deadline"));
        J.PuttyPaid = Paid;
    }
    // Commit these yard fields only after every Lab field has validated.
    // Failed world initialization never enables command authority.
    Y.MonsterPowers = MoveTemp(Loaded); Y.LabResearch = MoveTemp(J); Y.LabRevision = Revision; return true;
}
