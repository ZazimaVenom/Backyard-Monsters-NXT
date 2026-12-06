// Server-only transient scheduling. The saved yard remains the source of truth.
void FBYMSimulation::FImpl::RunRivals(int32 Budget)
{
    const UBYMSettings* Settings = GetDefault<UBYMSettings>();
    const int32 Population = FMath::Min(BotIds.Num(), FMath::Clamp(Settings->RivalBotCount, 0, 10000));
    if (ScheduledPopulation != Population)
    {
        RefreshBeginnerRivals(false);
        RivalTurns = std::priority_queue<FRivalTurn>();
        for (int32 Index = 0; Index < Population; ++Index)
            RivalTurns.push({Yards.FindChecked(BotIds[Index]).NextDecision, Index});
        ScheduledPopulation = Population;
    }
    const double Interval = FMath::Clamp(static_cast<double>(Settings->BotDecisionSeconds), 1.0, 86400.0);
    while (Budget-- > 0 && !RivalTurns.empty() && RivalTurns.top().Due <= Now)
    {
        const int32 Index = RivalTurns.top().Index;
        RivalTurns.pop();
        FYard& Rival = Yards.FindChecked(BotIds[Index]);
        Rival.NextDecision = Now + Interval;
        RivalTurns.push({Rival.NextDecision, Index});
        BotAction(Rival);
    }
}

bool FBYMSimulation::FImpl::TryBackyardRaid(FYard& Y, bool bBeginner)
{
    if (!RivalBattleAvailable() || FlingerCapacity(Y) <= 0 || MapParticipant(Y.Id) || MapGate(Y).IsEmpty())
        return false;
    auto TryTarget = [&](const FString& Id)
    {
        const FYard* Target = Yards.Find(Id);
        if (!Target || Id == Y.Id || Target->ShieldUntil > Now || Busy(Id) || IsMapSite(Id)
            || MapParticipant(Id) || (Target->bBot && !ActiveBot(Id))
            || (bBeginner && AttainedLevel(*Target, 14) > 2)
            || (!Target->bBot && NextRivalDefense.FindRef(Id) > Now)) return false;
        const bool bHuman = !Target->bBot;
        FObject Params = Obj(), Response;
        Params->SetStringField(TEXT("target"), Id);
        Params->SetNumberField(TEXT("acceptedShieldUntil"), Y.ShieldUntil);
        if (!Decode(Execute(Y.Id, TEXT("invade"), Params), Response) || !Flag(Response, TEXT("ok"))) return false;
        // Even if the owner immediately gives up their shield to attack, don't
        // send another AI army straight back. This is not a player PvP shield.
        if (bHuman) NextRivalDefense.Add(Id, Now + 300.);
        return true;
    };
    // One rotating online candidate, then a bounded sample of the whole roster.
    // The regular invade command still decides all eligibility and protection.
    if (!OnlineRaidTargets.IsEmpty())
    {
        if (RaidTargetCursor >= OnlineRaidTargets.Num()) RaidTargetCursor = 0;
        if (TryTarget(OnlineRaidTargets[RaidTargetCursor++])) return true;
    }
    if (YardIds.IsEmpty()) return false;
    const int32 Start = static_cast<int32>((GetTypeHash(Y.Id) + static_cast<uint32>(Y.Decisions) * 104729U)
        % static_cast<uint32>(YardIds.Num()));
    // A fixed stride of 37 used to inspect the same yard 24 times in a 37-yard world.
    for (int32 I = 0; I < FMath::Min(24, YardIds.Num()); ++I)
        if (TryTarget(YardIds[(Start + I) % YardIds.Num()])) return true;
    return false;
}

bool FBYMSimulation::FImpl::DeployRivalGroup(FYard& Y, const FYard& Target, const FString& Type, int32 Count)
{
    FObject Params = Obj();
    Params->SetStringField(TEXT("type"), Type);
    Params->SetNumberField(TEXT("count"), Count);
    Params->SetNumberField(TEXT("acceptedShieldUntil"), Y.ShieldUntil);
    // Keep the original alternating approach. A player may have built over it.
    // Try the other edges through the same collision, stock and capacity gates.
    const int32 W = YardWidth(Target), H = YardHeight(Target);
    const int32 X[] = {W / 2, 1, W / 2, W - 2};
    const int32 Row[] = {1, H / 2, H - 2, H / 2};
    const int32 First = static_cast<int32>((GetTypeHash(Y.Id) + Y.Decisions) % 2);
    for (int32 I = 0; I < 4; ++I)
    {
        const int32 Edge = (First + I) % 4;
        Params->SetNumberField(TEXT("x"), YardMinX(Target) + X[Edge]);
        Params->SetNumberField(TEXT("y"), YardMinY(Target) + Row[Edge]);
        FObject Response;
        if (Decode(Execute(Y.Id, TEXT("deploy"), Params), Response) && Flag(Response, TEXT("ok"))) return true;
    }
    return false;
}

// Check the AI's decision to withdraw at combat cadence, independent of the
// per-yard economy deadline. This never issues orders for a human attacker.
bool FBYMSimulation::FImpl::RivalShouldWithdraw(FBattle& B, double Step, bool bContested)
{
    const FYard* Attacker = FindYard(B.Attacker);
    if (!Attacker || !Attacker->bBot || B.InfernoKind == 2 || B.SimulatedAt < B.StartedAt) return false;

    // A shot already in flight can still win. Unspent ammunition, passive
    // jars, healer effects and unused reserves cannot damage this yard.
    if (CatapultPending(B)
        || B.LabProjectiles.ContainsByPredicate([](const FLabProjectile& P) { return !P.bDefending; })
        || B.ChampionProjectiles.ContainsByPredicate([](const FChampionProjectile& P) { return !P.bDefending; })
        || (!B.Chaos.Id.IsEmpty() && !B.Chaos.bFinished && B.Chaos.Type != TEXT("jars")))
    {
        B.RivalIdleSeconds = 0.;
        return false;
    }

    bool bFighter = false, bProgress = false;
    for (FTroop& T : B.Troops)
    {
        if (T.HP <= 0 || T.bRetreating || T.bRetreated || BYMHealingRules::IsHealer(T.Type)) continue;
        bFighter = true;
        // Movement labels and target acquisition can repeat on a failed path.
        // Accumulate displacement so genuinely slow monsters still make progress.
        if ((T.Position - T.RivalCheckpoint).SizeSquared() >= 0.0625 || T.AttackSequence != T.RivalAttackSequence)
        {
            T.RivalCheckpoint = T.Position;
            T.RivalAttackSequence = T.AttackSequence;
            bProgress = true;
        }
    }
    B.RivalIdleSeconds = bProgress ? 0. : B.RivalIdleSeconds + Step;
    // Empty launches are cancelled without contest. A stranded live force
    // gets time to retry its route, unlike a spent or support-only wave.
    const double Grace = !bContested ? 5. : (bFighter ? 15. : 2.);
    return B.RivalIdleSeconds + 1.e-6 >= Grace;
}
