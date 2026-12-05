// Normal MR3 champion lifecycle. All commands consume host-issued quotes and
// mutate the unique server-owned individual, never the ordinary army roster.
bool FBYMSimulation::FImpl::LoadChampionRules(FString& Error)
{
    const TSharedPtr<IPlugin> Plugin = IPluginManager::Get().FindPlugin(TEXT("BackyardMMO"));
    FString Text; FObject Root;
    if (!Plugin || !FFileHelper::LoadFileToString(Text, *(FPaths::Combine(Plugin->GetContentDir(), TEXT("Data/champions-rules.json")))) || !Decode(Text, Root))
    { Error = TEXT("Champion source rules are missing or invalid."); return false; }
    for (const auto& Value : Array(Root, TEXT("champions")))
    {
        if (!Value || Value->Type != EJson::Object) { Error = TEXT("Invalid champion definition."); return false; }
        FObject D = Value->AsObject(); const FString Type = Str(D, TEXT("id"));
        if (Type.IsEmpty() || ChampionDefinitions.Contains(Type)) { Error = TEXT("Duplicate champion definition."); return false; }
        ChampionDefinitions.Add(Type, D);
        if (!BYMChampionRules::Ordinary(Type)) continue;
        if (!Flag(D, TEXT("trainable")) || Array(D, TEXT("levels")).Num() != 6 || Array(D, TEXT("bonusLevels")).Num() != 3)
        { Error = TEXT("Normal champion levels or bonus tiers are incomplete."); return false; }
        FMonsterDef Monster; Monster.Id = Type; Monster.Name = Str(D, TEXT("name")); Monster.bSourceBlocked = true;
        for (int32 Index = 0; Index < 6; ++Index)
        {
            FChampion C; C.Type = Type; C.Level = Index + 1;
            FObject L = ChampionLevel(C);
            if (Number(L, TEXT("health")) <= 0 || Number(L, TEXT("healSeconds")) <= 0 || Number(L, TEXT("damage")) <= 0)
            { Error = TEXT("Invalid champion source combat values."); return false; }
            Monster.Levels.Add(ChampionStats(C));
        }
        static_cast<FMonsterStats&>(Monster) = Monster.Levels[0];
        Monsters.Add(Type, MoveTemp(Monster));
    }
    if (ChampionDefinitions.Num() != 5) { Error = TEXT("The source champion catalog must contain all five entries."); return false; }
    for (const TCHAR* Type : {TEXT("G1"),TEXT("G2"),TEXT("G3"),TEXT("G4"),TEXT("G5")})
        if (!ChampionDefinitions.Contains(Type)) { Error=TEXT("The source champion catalog has an invalid identity."); return false; }
    return true;
}
FObject FBYMSimulation::FImpl::ChampionDefinition(const FString& Type) const { return ChampionDefinitions.FindRef(Type); }
FObject FBYMSimulation::FImpl::ChampionLevel(const FChampion& C) const
{
    const FObject Definition = ChampionDefinition(C.Type);
    const FArray& Levels = Array(Definition, TEXT("levels"));
    return Levels.IsValidIndex(C.Level - 1) ? Levels[C.Level - 1]->AsObject() : FObject();
}
FObject FBYMSimulation::FImpl::ChampionBonus(const FChampion& C) const
{
    const FObject Definition = ChampionDefinition(C.Type);
    const FArray& Levels = Array(Definition, TEXT("bonusLevels"));
    return C.Level == 6 && Levels.IsValidIndex(C.Bonus - 1) ? Levels[C.Bonus - 1]->AsObject() : FObject();
}
FMonsterStats FBYMSimulation::FImpl::ChampionStats(const FChampion& C) const
{
    FObject L = ChampionLevel(C), Bonus = ChampionBonus(C); FMonsterStats S;
    S.HP = Number(L, TEXT("health"), 1) + Number(Bonus, TEXT("health"));
    S.Damage = Number(L, TEXT("damage")) + Number(Bonus, TEXT("damage"));
    S.SourceSpeed = Number(L, TEXT("speed")) + Number(Bonus, TEXT("speed"));
    S.SourceRange = Number(L, TEXT("range")) + Number(Bonus, TEXT("range"));
    S.Speed = S.SourceSpeed * SourceSimulationHz / 4. / SourcePixelsPerCell;
    S.Range = S.SourceRange / SourcePixelsPerCell; S.Housing = 0;
    S.AttackInterval = Number(L, TEXT("attackIntervalSeconds"), C.Type == TEXT("G3") ? 9. / 72. : 57. / 72.);
    return S;
}
double FBYMSimulation::FImpl::ChampionBuff(const FChampion& C) const
{ return Number(ChampionLevel(C), TEXT("buffs")) + Number(ChampionBonus(C), TEXT("buffs")); }
FChampion* FBYMSimulation::FImpl::FindChampion(FYard& Y, const FString& Id)
{ return Y.Champions.FindByPredicate([&](const FChampion& C) { return C.Id == Id; }); }
const FChampion* FBYMSimulation::FImpl::FindChampion(const FYard& Y, const FString& Id) const
{ return Y.Champions.FindByPredicate([&](const FChampion& C) { return C.Id == Id; }); }
FChampion* FBYMSimulation::FImpl::ActiveChampion(FYard& Y)
{ return Y.Champions.FindByPredicate([](const FChampion& C) { return !C.bFrozen; }); }
const FChampion* FBYMSimulation::FImpl::ActiveChampion(const FYard& Y) const
{ return Y.Champions.FindByPredicate([](const FChampion& C) { return !C.bFrozen; }); }
bool FBYMSimulation::FImpl::ChampionCommitted(const FYard& Y, const FChampion& C) const
{
    for (const auto& Pair : Battles)
    {
        if (Pair.Value.Attacker != Y.Id && Pair.Value.Defender != Y.Id) continue;
        for (const FTroop& T : Pair.Value.Troops) if (T.ChampionOwner == Y.Id && T.ChampionId == C.Id && !T.bRetreated) return true;
        for (const FBunkerDefender& T : Pair.Value.Defenders) if (T.ChampionOwner == Y.Id && T.ChampionId == C.Id && !T.bRetreated) return true;
    }
    return false;
}
FString FBYMSimulation::FImpl::ChampionAccessReason(const FYard& Y) const
{
    if (IsBeginnerRival(Y)) return TEXT("Beginner rivals keep their original Pokey army.");
    if (AttainedLevel(Y, 14) < 4) return TEXT("Upgrade your Town Hall to level 4.");
    if (LevelOf(Y, 114) < 1) return TEXT("Complete your Champion Cage first.");
    return FString();
}
FObject FBYMSimulation::FImpl::ChampionDiet(const FChampion& C) const
{
    if (C.Level < 6) return Child(ChampionLevel(C), TEXT("feeds"));
    const FObject Definition = ChampionDefinition(C.Type);
    const FArray& Bonuses = Array(Definition, TEXT("bonusLevels"));
    return Bonuses.IsEmpty() ? FObject() : Child(Bonuses[0]->AsObject(), TEXT("feeds"));
}
int32 FBYMSimulation::FImpl::ChampionPrice(const FChampion& C, const FString& Op, bool Paid) const
{
    if (Op == TEXT("championHeal")) return BYMChampionRules::HealPrice(C.HP, ChampionStats(C).HP, Number(ChampionLevel(C), TEXT("healSeconds")));
    if (Op == TEXT("championEvolve")) return 2 * static_cast<int32>(Number(ChampionLevel(C), TEXT("feedShiny"))) * FMath::Max(0, static_cast<int32>(Number(ChampionLevel(C), TEXT("feedCount"))) - C.Feeds);
    if (Op == TEXT("championFeed") && Paid)
    {
        if (C.Level < 6) return static_cast<int32>(Number(ChampionLevel(C), TEXT("feedShiny")));
        const FObject Definition = ChampionDefinition(C.Type);
        const FArray& Bonus = Array(Definition, TEXT("bonusLevels"));
        return Bonus.IsEmpty() ? 0 : static_cast<int32>(Number(Bonus[0]->AsObject(), TEXT("feedShiny"))) * (Now <= C.FeedReadyAt ? 2 : 1);
    }
    return 0;
}
FString FBYMSimulation::FImpl::ChampionReason(const FYard& Y, const FChampion* C, const FString& Op, bool Paid, const FString& Type) const
{
    if (Op == TEXT("championRaise"))
    {
        if (!BYMChampionRules::Ordinary(Type)) return TEXT("This champion requires its original event or special game mode and cannot be raised here.");
        const FString Gate = ChampionAccessReason(Y); if (!Gate.IsEmpty()) return Gate;
        if (Busy(Y.Id)) return TEXT("Finish the current battle first.");
        if (ActiveChampion(Y)) return TEXT("Freeze or release your active champion first.");
        if (Y.Champions.ContainsByPredicate([&](const FChampion& Owned) { return Owned.Type == Type; })) return TEXT("You already own this champion in your Chamber.");
        return FString();
    }
    if (!C) return TEXT("This champion is no longer owned by your yard.");
    if (IsBeginnerRival(Y)) return TEXT("Beginner rivals do not raise champions.");
    if (Op == TEXT("championRetreat"))
    {
        const FBattle* B=Battles.Find(Y.Id);
        if (!B || B->EndsAt<=Now) return TEXT("There is no active invasion to withdraw from.");
        const FTroop* T=B->Troops.FindByPredicate([&](const FTroop& Unit){return Unit.ChampionId==C->Id && Unit.ChampionOwner==Y.Id;});
        if (!T || T->HP<=0 || T->bRetreating || T->bRetreated) return TEXT("Your champion is not deployed or is already returning home.");
        return FString();
    }
    if (Op == TEXT("championDeploy"))
    {
        const FBattle* B = Battles.Find(Y.Id);
        if (!B || B->EndsAt <= Now) return TEXT("Start an invasion first.");
        if (C->bFrozen) return TEXT("Thaw this champion first.");
        if (C->HP <= 0) return TEXT("Your champion is recovering and cannot deploy yet.");
        if (B->Troops.ContainsByPredicate([&](const FTroop& T){return T.ChampionId==C->Id && T.ChampionOwner==Y.Id;})) return TEXT("This champion has already joined this battle and cannot be redeployed.");
        if (LevelOf(Y, 5) < 1) return TEXT("Repair or complete your Flinger first.");
        if (B->Deployed >= TroopLimit()) return TEXT("This battle has reached its troop limit.");
        return FString();
    }
    if (Busy(Y.Id)) return TEXT("Champion management resumes after the battle.");
    if (Op == TEXT("championRename")) return FString();
    if (Op == TEXT("championRelease"))
    {
        if (C->bFrozen) return TEXT("Thaw this champion before releasing it through the Monster Juicer.");
        return JuicerReason(Y);
    }
    if (Op == TEXT("championThaw"))
    {
        if (!C->bFrozen) return TEXT("This champion is already active.");
        if (ActiveChampion(Y)) return TEXT("Freeze or release your active champion first.");
        const FBuilding* Chamber = Y.Buildings.FindByPredicate([&](const FBuilding& B) { const FLevel* L = Stats(B); return B.Type == 119 && B.Level > 0 && !HasWork(B) && L && B.HP >= L->HP; });
        if (!Chamber) return TEXT("Complete and fully repair your Champion Chamber first.");
        const FString Gate = ChampionAccessReason(Y); if (!Gate.IsEmpty()) return Gate;
        return FString();
    }
    if (C->bFrozen) return TEXT("Thaw this champion to manage it.");
    const FString Gate = ChampionAccessReason(Y); if (!Gate.IsEmpty()) return Gate;
    if (Op == TEXT("championFreeze"))
    {
        if (LevelOf(Y, 119) < 1) return TEXT("Complete your Champion Chamber first.");
        if (C->HP < ChampionStats(*C).HP) return TEXT("Your champion must be fully healed before freezing.");
        if (C->FeedReadyAt < Now) return TEXT("Feed your hungry champion before freezing.");
        return FString();
    }
    if (Op == TEXT("championHeal"))
    {
        if (C->HP >= ChampionStats(*C).HP) return TEXT("Your champion is already fully healed.");
    }
    else if (Op == TEXT("championEvolve"))
    {
        if (C->Level >= 6) return TEXT("Your champion has reached level 6.");
    }
    else if (Op == TEXT("championFeed"))
    {
        // MR3 ordinary feeding waits 23 hours. The Shiny shortcut for levels
        // 1-5 also waits; early progression uses the distinct evolve action.
        if (Now <= C->FeedReadyAt && (!Paid || C->Level < 6)) return TEXT("Your champion is not hungry yet.");
        if (C->Level == 6 && C->Bonus >= 3 && Now <= C->FeedReadyAt) return TEXT("Your champion already has the maximum food bonus.");
        if (!Paid)
        {
            const FObject Diet = ChampionDiet(*C); if (!Diet) return TEXT("Champion food rules are unavailable.");
            for (const auto& Pair : Diet->Values) if (Y.Army.FindRef(FString(*Pair.Key)) < Number(Diet, *Pair.Key)) return TEXT("Train the required ready monsters in your Housing first.");
        }
    }
    else return TEXT("Unknown champion action.");
    if (Y.Shiny < ChampionPrice(*C, Op, Paid)) return TEXT("You do not have enough Shiny.");
    return FString();
}
FObject FBYMSimulation::FImpl::ChampionAction(const FYard& Y, const FChampion* C, const FString& Op, bool Paid, const FString& Type) const
{
    FObject A = Obj(), P = Obj(); FString Reason = ChampionReason(Y, C, Op, Paid, Type);
    const int32 Price = C ? ChampionPrice(*C, Op, Paid) : 0;
    A->SetBoolField(TEXT("allowed"), Reason.IsEmpty()); A->SetStringField(TEXT("reason"), Reason); A->SetStringField(TEXT("operation"), Op);
    A->SetNumberField(TEXT("shiny"), Price); P->SetNumberField(TEXT("revision"), Y.ChampionRevision);
    if (C) { P->SetStringField(TEXT("id"), C->Id); P->SetNumberField(TEXT("quoteShiny"), Price); P->SetNumberField(TEXT("feedReadyAt"), C->FeedReadyAt); }
    else P->SetStringField(TEXT("type"), Type);
    if (Op == TEXT("championFeed")) { P->SetBoolField(TEXT("paid"), Paid); A->SetObjectField(TEXT("feeds"), CopySnapshotRecord(ChampionDiet(*C))); }
    if (Op == TEXT("championDeploy") || Op == TEXT("championRetreat")) { const FBattle* B = Battles.Find(Y.Id); P->SetStringField(TEXT("battle"), B ? B->Id : FString()); }
    A->SetObjectField(TEXT("payload"), P); return A;
}
FObject FBYMSimulation::FImpl::ChampionJSON(const FYard& Y, const FChampion& C) const
{
    FObject O = Obj(), Actions = Obj(); const FMonsterStats S = ChampionStats(C);
    O->SetStringField(TEXT("id"), C.Id); O->SetStringField(TEXT("type"), C.Type); O->SetStringField(TEXT("name"), C.Name);
    O->SetNumberField(TEXT("revision"), Y.ChampionRevision); O->SetNumberField(TEXT("level"), C.Level); O->SetNumberField(TEXT("feeds"), C.Feeds);
    O->SetNumberField(TEXT("feedRequired"), Number(ChampionLevel(C), TEXT("feedCount"))); O->SetNumberField(TEXT("bonus"), C.Bonus);
    O->SetNumberField(TEXT("hp"), C.HP); O->SetNumberField(TEXT("maxHp"), S.HP); O->SetBoolField(TEXT("frozen"), C.bFrozen);
    O->SetNumberField(TEXT("feedReadyAt"), C.FeedReadyAt); O->SetNumberField(TEXT("starveAt"), C.bFrozen ? 0 : C.FeedReadyAt + BYMChampionRules::StarveSeconds);
    O->SetNumberField(TEXT("healSeconds"), Number(ChampionLevel(C), TEXT("healSeconds")));
    const double HealPerTick=FMath::Max(1.,std::floor(S.HP*5./Number(ChampionLevel(C),TEXT("healSeconds"))));
    O->SetNumberField(TEXT("healReadyAt"), C.bFrozen || C.HP>=S.HP || ChampionCommitted(Y,C) ? 0 : Now+FMath::Max(0.,std::ceil((S.HP-C.HP)/HealPerTick)*5.-C.HealAccumulator));
    auto StatsObject = [&](const FChampion& Individual) { const FMonsterStats StatsValue = ChampionStats(Individual); FObject R = Obj(); R->SetNumberField(TEXT("damage"), StatsValue.Damage); R->SetNumberField(TEXT("speed"), StatsValue.SourceSpeed); R->SetNumberField(TEXT("range"), StatsValue.SourceRange); R->SetNumberField(TEXT("maxHp"), StatsValue.HP); R->SetNumberField(TEXT("level"), Individual.Level); R->SetNumberField(TEXT("buff"), ChampionBuff(Individual)); return R; };
    O->SetObjectField(TEXT("stats"), StatsObject(C)); FChampion Next = C; Next.Level = FMath::Min(6, C.Level + 1); Next.Bonus = 0; O->SetObjectField(TEXT("nextStats"), StatsObject(Next));
    struct FAction { const TCHAR* Key; const TCHAR* Op; bool Paid; };
    static const FAction Options[] = {{TEXT("feed"),TEXT("championFeed"),false},{TEXT("feedShiny"),TEXT("championFeed"),true},{TEXT("evolve"),TEXT("championEvolve"),false},{TEXT("heal"),TEXT("championHeal"),false},{TEXT("rename"),TEXT("championRename"),false},{TEXT("freeze"),TEXT("championFreeze"),false},{TEXT("thaw"),TEXT("championThaw"),false},{TEXT("release"),TEXT("championRelease"),false},{TEXT("deploy"),TEXT("championDeploy"),false},{TEXT("retreat"),TEXT("championRetreat"),false}};
    for (const auto& A : Options) Actions->SetObjectField(A.Key, ChampionAction(Y, &C, A.Op, A.Paid));
    O->SetObjectField(TEXT("actions"), Actions); O->SetBoolField(TEXT("canDeploy"), ChampionReason(Y, &C, TEXT("championDeploy")).IsEmpty()); O->SetBoolField(TEXT("canRetreat"),ChampionReason(Y,&C,TEXT("championRetreat")).IsEmpty()); return O;
}
FObject FBYMSimulation::FImpl::ChampionsJSON(const FYard& Y, bool bIncludePresentation) const
{
    FObject O = Obj(); O->SetNumberField(TEXT("revision"), Y.ChampionRevision); const FString Reason = ChampionAccessReason(Y);
    O->SetBoolField(TEXT("enabled"), Reason.IsEmpty()); O->SetStringField(TEXT("reason"), Reason);
    FArray Choices, Frozen; TArray<FString> Types; ChampionDefinitions.GetKeys(Types); Types.Sort();
    for (const FString& Type : Types)
    {
        const FObject Def = ChampionDefinition(Type); FObject D = Obj(); D->SetStringField(TEXT("type"), Type); D->SetStringField(TEXT("name"), Str(Def,TEXT("name")));
        D->SetBoolField(TEXT("trainable"), BYMChampionRules::Ordinary(Type));
        D->SetStringField(TEXT("reason"), ChampionReason(Y,nullptr,TEXT("championRaise"),false,Type)); D->SetObjectField(TEXT("raise"),ChampionAction(Y,nullptr,TEXT("championRaise"),false,Type)); Choices.Add(MakeShared<FJsonValueObject>(D));
    }
    for (const FChampion& C : Y.Champions) if (C.bFrozen) Frozen.Add(MakeShared<FJsonValueObject>(ChampionJSON(Y,C))); else O->SetObjectField(TEXT("active"),ChampionJSON(Y,C));
    FArray Presentation;
    if (bIncludePresentation) for (const FObject& Event : Y.ChampionPresentationEvents)
        if (Number(Event,TEXT("at")) <= Now && Number(Event,TEXT("at")) > Now - 120.)
            Presentation.Add(MakeShared<FJsonValueObject>(CopySnapshotRecord(Event)));
    O->SetArrayField(TEXT("presentationEvents"),Presentation);
    O->SetArrayField(TEXT("choices"),Choices); O->SetArrayField(TEXT("frozen"),Frozen); return O;
}
FObject FBYMSimulation::FImpl::ChampionResident(const FYard& Y) const
{
    const FChampion* C = ActiveChampion(Y); if (!C || ChampionCommitted(Y,*C)) return FObject();
    const FBuilding* Cage = Y.Buildings.FindByPredicate([](const FBuilding& B) { return B.Type == 114 && B.Level > 0; }); if (!Cage) return FObject();
    FObject O = Obj(); O->SetStringField(TEXT("id"),C->Id); O->SetStringField(TEXT("type"),C->Type); O->SetStringField(TEXT("name"),C->Name);
    O->SetNumberField(TEXT("level"),C->Level); O->SetNumberField(TEXT("bonus"),C->Bonus); O->SetNumberField(TEXT("hp"),C->HP); O->SetNumberField(TEXT("maxHp"),ChampionStats(*C).HP);
    const FVector2D Center = CombatCenter(*Cage); O->SetNumberField(TEXT("x"),Center.X); O->SetNumberField(TEXT("y"),Center.Y);
    O->SetNumberField(TEXT("cageX"),Cage->X); O->SetNumberField(TEXT("cageY"),Cage->Y); O->SetNumberField(TEXT("cageSize"),Footprint(*Cage));
    O->SetNumberField(TEXT("fx"),0); O->SetNumberField(TEXT("fy"),1); O->SetStringField(TEXT("state"),C->HP>0?TEXT("idle"):TEXT("resting"));
    O->SetNumberField(TEXT("sourcePenSpeedPixelsPerSecond"),ChampionStats(*C).SourceSpeed*9.);
    O->SetBoolField(TEXT("flying"),C->Type==TEXT("G3") && C->Level>=3); return O;
}
void FBYMSimulation::FImpl::AdvanceChampions(FYard& Y, double At) const
{
    PruneChampionPresentationEvents(Y,At);
    for (FChampion& C : Y.Champions)
    {
        if (At <= C.LastAdvance) continue;
        const double Elapsed = At - C.LastAdvance; C.LastAdvance = At;
        if (C.bFrozen || UnderAttack(Y.Id) || ChampionCommitted(Y,C) || LevelOf(Y,114) < 1) continue;
        const FMonsterStats S = ChampionStats(C); C.HealAccumulator += Elapsed;
        const double Ticks = std::floor(C.HealAccumulator / 5.); C.HealAccumulator -= Ticks * 5.;
        C.HP = FMath::Min(S.HP, C.HP + Ticks * std::floor(S.HP * 5. / Number(ChampionLevel(C),TEXT("healSeconds"))));
        // Each starvation event resets the 23-hour feeding clock in the source.
        if (At > C.FeedReadyAt + BYMChampionRules::StarveSeconds)
        {
            // Observe one source starvation event, then restart its clock at
            // the current host time. Original Flash catch-up passed unrelated
            // building tick lengths into bonus decay; deliberately never apply
            // that client-dependent bulk penalty to a server-owned individual.
            if (C.Level < 6) C.Feeds = FMath::Max(0,C.Feeds-1); else C.Bonus = FMath::Max(0,C.Bonus-1);
            C.FeedReadyAt = At + BYMChampionRules::FeedSeconds;
            C.HP = FMath::Min(C.HP,ChampionStats(C).HP); BYMChampionRules::Bump(Y.ChampionRevision);
        }
    }
}
FString FBYMSimulation::FImpl::ExecuteChampion(FYard& Y, const FString& Op, const FObject& P)
{
    int32 Revision = -1; if (!Integer(P,TEXT("revision"),0,1000000000,Revision) || Revision != Y.ChampionRevision) return Reply(false,TEXT("The champion changed. Refresh this window and try again."));
    const FString Type = Str(P,TEXT("type")); FChampion* C = FindChampion(Y,Str(P,TEXT("id"))); const bool Paid = Flag(P,TEXT("paid"));
    const FString Reason = ChampionReason(Y,C,Op,Paid,Type); if (!Reason.IsEmpty()) return Reply(false,Reason);
    if (Op == TEXT("championRaise"))
    {
        FChampion New; New.Id=NewId(); New.Type=Type; New.Name=Str(ChampionDefinition(Type),TEXT("name")); New.HP=ChampionStats(New).HP; New.FeedReadyAt=Now+BYMChampionRules::FeedSeconds; New.LastAdvance=Now;
        Y.Champions.Add(MoveTemp(New)); BYMChampionRules::Bump(Y.ChampionRevision); return Reply(true,TEXT("Your champion has arrived in the Cage."));
    }
    if (!C) return Reply(false,TEXT("Choose an owned champion."));
    int32 Quote=0; const int32 Price=ChampionPrice(*C,Op,Paid);
    if (!Integer(P,TEXT("quoteShiny"),0,1000000000,Quote) || Quote!=Price || Number(P,TEXT("feedReadyAt"),-1)!=C->FeedReadyAt) return Reply(false,TEXT("This champion quote has changed. Refresh before continuing."));
    // Freeze/release can remove or mutate the individual. Food may evolve it.
    // Capture source appearance and the exact paid diet before those commits,
    // but publish this receipt only after the command succeeds below.
    const FObject Presentation = ChampionPresentationEvent(Y,*C,Op,Paid);
    if (Op == TEXT("championRetreat"))
    {
        FBattle* B=Battles.Find(Y.Id); if (!B || Str(P,TEXT("battle"))!=B->Id) return Reply(false,TEXT("This invasion changed. Refresh the champion command."));
        FTroop* T=B->Troops.FindByPredicate([&](const FTroop& Unit){return Unit.ChampionId==C->Id && Unit.ChampionOwner==Y.Id;});
        if (!T) return Reply(false,TEXT("Your champion is no longer deployed."));
        C->HP=T->HP; C->LastAdvance=Now; C->HealAccumulator=0; ChampionRetreat(*T,*B);
    }
    else if (Op == TEXT("championDeploy"))
    {
        FBattle* B=Battles.Find(Y.Id); FYard* Defender=B?FindYard(B->Defender):nullptr; int32 X=0,PosY=0;
        if (!B || !Defender || Str(P,TEXT("battle"))!=B->Id || !Integer(P,TEXT("x"),YardMinX(*Defender),YardMinX(*Defender)+YardWidth(*Defender)-1,X) || !Integer(P,TEXT("y"),YardMinY(*Defender),YardMinY(*Defender)+YardHeight(*Defender)-1,PosY)) return Reply(false,TEXT("The invasion or deployment position changed."));
        if (X>=YardMinX(*Defender)+3 && PosY>=YardMinY(*Defender)+3 && X<YardMinX(*Defender)+YardWidth(*Defender)-3 && PosY<YardMinY(*Defender)+YardHeight(*Defender)-3) return Reply(false,TEXT("Deploy within the outer three cells of the yard."));
        const FVector2D Position(X+.5,PosY+.5); for (const FBuilding& Building:Defender->Buildings) if (Building.HP>0 && InsideCombat(Building,Position)) return Reply(false,TEXT("The deployment cell is blocked by a building."));
        const FString ConsentError=ShieldConsentReason(Y,*B,P); if (!ConsentError.IsEmpty()) return Reply(false,ConsentError);
        B->Troops.Add(CreateChampionTroop(Y,*C,*B,Position)); ++B->Deployed; BreakAttackProtection(Y,*B); C->LastAdvance=Now; C->HealAccumulator=0;
    }
    else if (Op == TEXT("championRename"))
    {
        FString Name=Str(P,TEXT("name")); if (Name.Len()>BYMChampionRules::RenameLimit) return Reply(false,TEXT("Champion names may contain at most 12 characters."));
        for (const TCHAR Ch:Name) if (Ch<32 || Ch==127) return Reply(false,TEXT("Champion names cannot contain control characters."));
        C->Name=Name.IsEmpty()?Str(ChampionDefinition(C->Type),TEXT("name")):Name;
    }
    else if (Op == TEXT("championRelease")) { const FString Identity=C->Id; Y.Champions.RemoveAll([&](const FChampion& Individual){return Individual.Id==Identity;}); }
    else if (Op == TEXT("championFreeze")) { C->bFrozen=true; C->FeedReadyAt=FMath::Max(0.,C->FeedReadyAt-Now); C->HealAccumulator=0; }
    else if (Op == TEXT("championThaw")) { C->bFrozen=false; C->FeedReadyAt+=Now; C->LastAdvance=Now; }
    else if (Op == TEXT("championHeal")) { Y.Shiny-=Price; C->HP=ChampionStats(*C).HP; C->HealAccumulator=0; }
    else if (Op == TEXT("championEvolve")) { Y.Shiny-=Price; ++C->Level; C->Feeds=0; C->Bonus=0; C->HP=ChampionStats(*C).HP; C->FeedReadyAt=Now+BYMChampionRules::FeedSeconds; C->HealAccumulator=0; }
    else if (Op == TEXT("championFeed"))
    {
        if (Paid) Y.Shiny-=Price;
        else { const FObject Diet=ChampionDiet(*C); for (const auto& Pair:Diet->Values) Y.Army.FindChecked(FString(*Pair.Key))-=static_cast<int32>(Number(Diet,*Pair.Key)); }
        if (C->Level<6) { ++C->Feeds; if (C->Feeds>=Number(ChampionLevel(*C),TEXT("feedCount"))) { ++C->Level; C->Feeds=0; C->HP=ChampionStats(*C).HP; C->HealAccumulator=0; } }
        else { C->Bonus=FMath::Min(3,C->Bonus+1); C->HP=FMath::Min(ChampionStats(*C).HP,C->HP+Number(ChampionBonus(*C),TEXT("health"))); }
        C->FeedReadyAt=Now+BYMChampionRules::FeedSeconds;
    }
    BYMChampionRules::Bump(Y.ChampionRevision);
    QueueChampionPresentationEvent(Y,Presentation);
    return Reply(true,TEXT("Champion action completed."));
}
