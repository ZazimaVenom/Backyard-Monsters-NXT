namespace BYMInfernoMap
{
    int32 First(int32 Band) { return 214 + FMath::Clamp(Band, 0, 2) * 7; }
    int32 TemplateFor(const FString& Owner, const FString& Id)
    {
        for (int32 Template = 214; Template <= 234; ++Template)
            if (Id == TEXT("infernowild:") + Owner + TEXT(":") + FString::FromInt(Template)) return Template;
        return 0;
    }
}

bool FBYMSimulation::FImpl::LoadInfernoMapRules(FString& Error)
{
    const TSharedPtr<IPlugin> Plugin = IPluginManager::Get().FindPlugin(TEXT("BackyardMMO")); FString Text;
    if (!Plugin || !FFileHelper::LoadFileToString(Text, *FPaths::Combine(Plugin->GetContentDir(), TEXT("Data/inferno-map-rules.json")))
        || !Decode(Text, InfernoMapRules) || Number(InfernoMapRules, TEXT("schema")) != 1
        || Number(InfernoMapRules, TEXT("respawnSeconds")) != 3600 || !Flag(InfernoMapRules, TEXT("respawnStrictlyAfter"))
        || Array(InfernoMapRules, TEXT("wildSlots")).Num() != 10 || Array(InfernoRules, TEXT("postDescentTemplates")).Num() != 21)
    { Error = TEXT("Original post-Descent Inferno map rules are missing or invalid."); return false; }
    InfernoWildTemplates.Empty();
    for (const auto& Value : Array(InfernoRules, TEXT("postDescentTemplates")))
    {
        const FObject T = Value->AsObject(); int32 Id = 0; int32 Halls = 0;
        if (!Integer(T, TEXT("baseId"), 214, 234, Id) || InfernoWildTemplates.Contains(Id)
            || Array(T, TEXT("buildings")).IsEmpty() || Array(T, TEXT("buildings")).Num() > 1000)
        { Error = TEXT("Invalid original Inferno wild camp template."); return false; }
        TSet<FString> BuildingIds;
        for (const auto& V : Array(T, TEXT("buildings")))
        {
            const FObject O = V->AsObject(); int32 Type = 0, Level = 0; const FString BuildingId = Str(O, TEXT("id"));
            if (!Integer(O, TEXT("type"), 1, 100000, Type)) { Error = TEXT("Invalid Inferno wild structure type."); return false; }
            const FBuildingDef* D = InfernoBuildings.Find(Type);
            if (!D || !Integer(O, TEXT("level"), 1, D->Levels.Num(), Level) || BuildingId.IsEmpty() || BuildingIds.Contains(BuildingId)
                || FMath::Abs(Number(O, TEXT("sourceX"), 10000)) > 4000 || FMath::Abs(Number(O, TEXT("sourceY"), 10000)) > 4000)
            { Error = TEXT("Invalid Inferno wild structure data."); return false; }
            BuildingIds.Add(BuildingId); if (Type == 14) ++Halls;
        }
        if (Halls != 1) { Error = TEXT("An Inferno wild camp requires its original Under Hall."); return false; }
        InfernoWildTemplates.Add(Id, T);
    }
    return true;
}
int32 FBYMSimulation::FImpl::InfernoMapLevel(const FYard& Owner) const
{ const FYard* Yard = OwnedInferno(Owner); return Yard ? BYMExperience::Progress(Yard->EarnedExperience, Yard->BaseValue).Level : 0; }
int32 FBYMSimulation::FImpl::InfernoMapBand(const FYard& Owner) const
{ const int32 Level = InfernoMapLevel(Owner); return Level <= 10 ? 0 : Level <= 20 ? 1 : 2; }
FString FBYMSimulation::FImpl::InfernoWildId(const FString& Owner, int32 TemplateId) const
{ return TEXT("infernowild:") + Owner + TEXT(":") + FString::FromInt(TemplateId); }
FYard FBYMSimulation::FImpl::CreateInfernoWild(const FYard& Owner, int32 TemplateId) const
{
    FYard Yard; Yard.Id = InfernoWildId(Owner.Id, TemplateId); Yard.OwnerId = Owner.Id; Yard.Name = TEXT("Moloch");
    Yard.bInferno = true; Yard.LastEconomy = Now; Yard.MushroomLastGrowth = Now;
    const FObject* Template = InfernoWildTemplates.Find(TemplateId); if (!Template) return Yard;
    double MinX = 0, MinY = 0, MaxX = 50, MaxY = 40;
    for (const auto& Value : Array(*Template, TEXT("buildings")))
    {
        const FObject O = Value->AsObject(); FBuilding B; B.Id = TEXT("source-") + Str(O, TEXT("id")); B.bInferno = true;
        B.Type = static_cast<int32>(Number(O, TEXT("type"))); B.Level = static_cast<int32>(Number(O, TEXT("level"), 1)); B.TargetLevel = B.Level;
        B.X = 25. + Number(O, TEXT("sourceX")) / SourcePixelsPerCell; B.Y = 20. + Number(O, TEXT("sourceY")) / SourcePixelsPerCell;
        B.Fortification = FMath::Clamp(static_cast<int32>(Number(Child(O, TEXT("source")), TEXT("fort"))), 0, 4);
        const FLevel* Level = Stats(B); const FBuildingDef* D = Definition(B); if (!Level || !D) continue;
        B.HP = Level->HP;
        if (B.Type >= 1 && B.Type <= 4) B.Stored = FMath::Clamp(Number(Child(O, TEXT("source")), TEXT("st")), 0., Level->Capacity);
        MinX = FMath::Min(MinX, B.X - 4.); MinY = FMath::Min(MinY, B.Y - 4.);
        MaxX = FMath::Max(MaxX, B.X + D->Cells + 4.); MaxY = FMath::Max(MaxY, B.Y + D->Cells + 4.);
        Yard.Buildings.Add(MoveTemp(B));
    }
    Yard.MapMinX = static_cast<int32>(std::floor(MinX)); Yard.MapMinY = static_cast<int32>(std::floor(MinY));
    Yard.MapWidth = static_cast<int32>(std::ceil(MaxX)) - Yard.MapMinX; Yard.MapHeight = static_cast<int32>(std::ceil(MaxY)) - Yard.MapMinY;
    const FObject Army = Child(*Template, TEXT("monsters")), Wallet = Child(*Template, TEXT("resources"));
    if (Army) for (const auto& Pair : Army->Values)
    { const FString Type(*Pair.Key); const int32 Count = static_cast<int32>(Number(Army, *Type)); if (Count > 0) { Yard.Army.Add(Type, Count); Yard.MonsterLevels.Add(Type, 1); } }
    for (int32 I = 0; I < 4; ++I) Yard.Resource[I] = static_cast<int64>(Number(Wallet, *FString::Printf(TEXT("r%d"), I + 1)));
    return Yard;
}

bool FBYMSimulation::FImpl::EnsureInfernoWild(const FYard& Owner, const FString& Id, FString& Error)
{
    const int32 Template = BYMInfernoMap::TemplateFor(Owner.Id, Id);
    if (!Template || !InfernoUnlocked(Owner)) { Error = TEXT("This personal Inferno camp does not belong to your account."); return false; }
    FInfernoWildState* State = InfernoWildStates.Find(Id);
    if (!State)
    { FInfernoWildState New; New.Owner = Owner.Id; New.TemplateId = Template; InfernoWildStates.Add(Id, MoveTemp(New)); State = InfernoWildStates.Find(Id); }
    if (State->DestroyedAt > 0 && Now - State->DestroyedAt > 3600. && !Busy(Id))
    { State->DestroyedAt = 0; State->Mutable.Reset(); if (State->Generation < MAX_int32) ++State->Generation; InfernoWildYards.Remove(Id); }
    if (InfernoWildYards.Contains(Id)) return true;
    // Evict only this owner's idle preview; templates and sparse damage remain.
    TArray<FString> Cached; InfernoWildYards.GetKeys(Cached);
    for (const FString& Key : Cached) if (Key != Id && !Busy(Key))
    {
        const FYard& Old = InfernoWildYards.FindChecked(Key);
        const FObject* Completed = CompletedBattles.Find(Key);
        if (Completed && Number(*Completed, TEXT("finishedAt")) + 3. >= Now) continue;
        if (Old.OwnerId == Owner.Id)
        { if (FInfernoWildState* OldState = InfernoWildStates.Find(Key)) OldState->Mutable = InfernoWildMutableJSON(Old); InfernoWildYards.Remove(Key); }
    }
    TrimInfernoWildCache(Id);
    FYard Yard = CreateInfernoWild(Owner, Template);
    if (State->Mutable && !ReadInfernoWildMutable(Yard, State->Mutable, Error)) return false;
    InfernoWildYards.Add(Id, MoveTemp(Yard)); return true;
}

FString FBYMSimulation::FImpl::InfernoMapGate(const FYard& Owner) const
{
    if (Owner.bInferno || !Owner.OwnerId.IsEmpty() || !InfernoUnlocked(Owner)) return TEXT("Complete the Descent and enter your owned Inferno yard first.");
    if (IsBeginnerRival(Owner)) return TEXT("Beginner rivals remain in their starting backyard.");
    if (Owner.bBot && !ActiveBot(Owner.Id)) return TEXT("This rival is not active on the server.");
    return FString();
}
bool FBYMSimulation::FImpl::InfernoMapNeighbourEligible(const FYard& Owner, const FYard& Other) const
{
    if (Owner.Id == Other.Id || !InfernoMapGate(Owner).IsEmpty() || !InfernoMapGate(Other).IsEmpty()) return false;
    const FInfernoNeighbourState* State = InfernoNeighbourStates.Find(Owner.Id);
    return State && State->Neighbours.Contains(Other.Id) && !InfernoNeighbourPairHidden(Owner.Id, Other.Id);
}
void FBYMSimulation::FImpl::RefreshInfernoNeighbours(const FYard& Owner)
{ RefreshInfernoNeighbourLinks(Owner); }
FString FBYMSimulation::FImpl::InfernoMapScoutReason(const FYard& Owner, const FString& Target) const
{
    const FString Gate = InfernoMapGate(Owner); if (!Gate.IsEmpty()) return Gate;
    if (InfernoAccountBusy(Owner.Id)) return TEXT("Finish your current battle first.");
    if (Target == InfernoYardId(Owner.Id)) return FString();
    if (const int32 Template = BYMInfernoMap::TemplateFor(Owner.Id, Target))
    {
        const int32 First = BYMInfernoMap::First(InfernoMapBand(Owner));
        if (Template < First || Template >= First + 7) return TEXT("This camp is outside your current Inferno level band.");
        if (const FInfernoWildState* State = InfernoWildStates.Find(Target))
            if (State->DestroyedAt > 0 && Now - State->DestroyedAt <= 3600.) return TEXT("Moloch's defeated camp has not rebuilt yet.");
        return FString();
    }
    if (!Target.StartsWith(TEXT("inferno:"))) return TEXT("Choose an Inferno neighbour or one of your seven Moloch camps.");
    const FYard* Other = Yards.Find(Target.Mid(8)); const FInfernoNeighbourState* State = InfernoNeighbourStates.Find(Owner.Id);
    if (!Other || !State || !State->Neighbours.Contains(Other->Id) || !InfernoMapNeighbourEligible(Owner, *Other)) return TEXT("This yard is not a current Inferno neighbour.");
    return FString();
}
FString FBYMSimulation::FImpl::InfernoMapAttackReason(const FYard& Owner, const FString& Target) const
{
    const FString Scout = InfernoMapScoutReason(Owner, Target); if (!Scout.IsEmpty()) return Scout;
    if (Target == InfernoYardId(Owner.Id)) return TEXT("You cannot invade your own Inferno yard.");
    if (Battles.Num() >= BattleLimit()) return TEXT("All battle slots are busy. Try again shortly.");
    const FYard* Army = OwnedInferno(Owner);
    if (!Army || LevelOf(*Army, 5) < 1 || ArmyCount(*Army) < 1) return TEXT("Train an Inferno army and complete or repair its Flinger first.");
    if (Busy(Target)) return TEXT("This Inferno yard is already in a battle.");
    if (BYMInfernoMap::TemplateFor(Owner.Id, Target)) return FString();
    const FYard* Other = Yards.Find(Target.Mid(8)); const FYard* Defender = Other ? OwnedInferno(*Other) : nullptr;
    if (!Defender || InfernoAccountBusy(Other->Id)) return TEXT("The defending account is already in a battle.");
    if (Defender->ShieldUntil > Now) return TEXT("This Inferno yard has damage protection.");
    const FBuilding* Hall = Defender->Buildings.FindByPredicate([](const FBuilding& B) { return B.Type == 14; });
    if (!Hall || Hall->HP <= 0) return TEXT("This Inferno yard is rebuilding its Under Hall.");
    const int32 Mine = InfernoMapLevel(Owner), Theirs = InfernoMapLevel(*Other);
    const FInfernoNeighbourState* State = InfernoNeighbourStates.Find(Owner.Id);
    if (!(Mine >= 40 && Theirs >= 40) && Mine - Theirs > 7 && (!State || State->Retaliations.FindRef(Other->Id) <= 0))
        return TEXT("This neighbour is more than seven Inferno levels below you. A retaliation is required.");
    return FString();
}

FObject FBYMSimulation::FImpl::InfernoMapJSON(const FYard& Owner)
{
    FObject O = Obj(); const FString Gate = InfernoMapGate(Owner); const FYard* Yard = OwnedInferno(Owner);
    O->SetNumberField(TEXT("schema"), 1); O->SetNumberField(TEXT("now"), Now); O->SetBoolField(TEXT("unlocked"), Gate.IsEmpty());
    O->SetBoolField(TEXT("available"), Gate.IsEmpty()); O->SetStringField(TEXT("reason"), Gate); O->SetStringField(TEXT("ownYardId"), Yard ? Yard->Id : FString());
    O->SetNumberField(TEXT("level"), InfernoMapLevel(Owner)); O->SetNumberField(TEXT("band"), InfernoMapBand(Owner));
    O->SetNumberField(TEXT("mapWidth"), 1600); O->SetNumberField(TEXT("mapHeight"), 1200);
    O->SetNumberField(TEXT("attackerShieldUntil"), Yard ? Yard->ShieldUntil : 0);
    FArray Entries; if (!Gate.IsEmpty()) { O->SetArrayField(TEXT("entries"), Entries); return O; }
    RefreshInfernoNeighbours(Owner);
    auto Entry = [&](const FString& Id, const FString& Kind, const FString& OwnerId, const FString& Name, int32 Level, double X, double Y)
    {
        FObject E = Obj(); E->SetStringField(TEXT("id"), Id); E->SetStringField(TEXT("kind"), Kind); E->SetStringField(TEXT("ownerId"), OwnerId);
        E->SetStringField(TEXT("name"), Name); E->SetNumberField(TEXT("level"), Level); E->SetNumberField(TEXT("x"), X); E->SetNumberField(TEXT("y"), Y);
        const FString Scout = InfernoMapScoutReason(Owner, Id), Attack = InfernoMapAttackReason(Owner, Id);
        E->SetBoolField(TEXT("canScout"), Scout.IsEmpty()); E->SetStringField(TEXT("scoutReason"), Scout);
        E->SetBoolField(TEXT("canInvade"), Attack.IsEmpty()); E->SetStringField(TEXT("invadeReason"), Attack);
        E->SetNumberField(TEXT("attackerShieldUntil"), Yard->ShieldUntil);
        E->SetStringField(TEXT("warning"), Yard->ShieldUntil > Now ? TEXT("Deploying an Inferno monster removes your current Inferno protection.") : TEXT("Deployed monsters are committed to this invasion."));
        E->SetStringField(TEXT("status"), Attack); Entries.Add(MakeShared<FJsonValueObject>(E)); return E;
    };
    FObject Home = Entry(Yard->Id, TEXT("home"), Owner.Id, Owner.Name, InfernoMapLevel(Owner), 740, 200);
    Home->SetNumberField(TEXT("shieldUntil"), Yard->ShieldUntil); Home->SetStringField(TEXT("pinColor"), TEXT("green"));
    const int32 Pattern[7] = {-2, -1, 0, 0, 0, 1, 3}; const int32 First = BYMInfernoMap::First(InfernoMapBand(Owner));
    for (int32 I = 0; I < 7; ++I)
    {
        const int32 Template = First + I; const FString Id = InfernoWildId(Owner.Id, Template);
        const FArray& Slot = Array(InfernoMapRules, TEXT("wildSlots"))[Template % 10]->AsArray();
        FObject E = Entry(Id, TEXT("wild"), Owner.Id, TEXT("Moloch"), FMath::Max(1, InfernoMapLevel(Owner) + Pattern[I]), Slot[0]->AsNumber() + 30., Slot[1]->AsNumber() - 100.);
        const FInfernoWildState* State = InfernoWildStates.Find(Id); const bool Defeated = State && State->DestroyedAt > 0 && Now - State->DestroyedAt <= 3600.;
        E->SetNumberField(TEXT("templateId"), Template); E->SetNumberField(TEXT("generation"), State ? State->Generation + (State->DestroyedAt > 0 && !Defeated && State->Generation < MAX_int32 ? 1 : 0) : 1);
        E->SetBoolField(TEXT("defeated"), Defeated); E->SetNumberField(TEXT("respawnAt"), Defeated ? State->DestroyedAt + 3600. : 0);
        E->SetNumberField(TEXT("shieldUntil"), 0); E->SetStringField(TEXT("pinColor"), TEXT("red"));
    }
    TArray<FString> Neighbours; for (const FString& Id : InfernoNeighbourStates.FindChecked(Owner.Id).Neighbours) Neighbours.Add(Id);
    Neighbours.Sort([&](const FString& A, const FString& B)
    { const auto& Links = InfernoNeighbourStates.FindChecked(Owner.Id).LinkedAt; const double AT = Links.FindRef(A), BT = Links.FindRef(B); return AT != BT ? AT > BT : A < B; });
    if (Neighbours.Num() > 180) Neighbours.SetNum(180);
    for (const FString& Id : Neighbours)
    {
        const FYard* Other = Yards.Find(Id); if (!Other || !InfernoMapNeighbourEligible(Owner, *Other)) continue;
        const FYard* OtherYard = OwnedInferno(*Other); if (!OtherYard) continue;
        const uint32 Seed = GetTypeHash(Id); const int32 GridX = 1 + Seed % 11, GridY = 1 + (Seed >> 8) % 11;
        FObject E = Entry(OtherYard->Id, TEXT("rival"), Id, Other->Name, InfernoMapLevel(*Other), 30 + GridX * 90 + Seed % 45, 30 + GridY * 90 + Seed % 45);
        const bool bOnline = OnlinePlayers.Contains(Id) || (Other->bBot && ActiveBot(Id));
        E->SetBoolField(TEXT("bot"), Other->bBot); E->SetBoolField(TEXT("online"), bOnline); E->SetNumberField(TEXT("shieldUntil"), OtherYard->ShieldUntil);
        const FInfernoNeighbourState* Activity = InfernoNeighbourStates.Find(Id);
        if (bOnline) E->SetNumberField(TEXT("lastSeen"), Now);
        else if (Activity && Activity->bActivityKnown) E->SetNumberField(TEXT("lastSeen"), Activity->LastActiveAt);
        const FInfernoNeighbourState& Mine = InfernoNeighbourStates.FindChecked(Owner.Id); const FInfernoNeighbourState* Peer = InfernoNeighbourStates.Find(Id);
        const int32 To = Mine.AttacksTo.FindRef(Id), From = Peer ? Peer->AttacksTo.FindRef(Owner.Id) : 0;
        E->SetNumberField(TEXT("attacksTo"), To); E->SetNumberField(TEXT("attacksFrom"), From); E->SetNumberField(TEXT("battleCount"), To + From);
        E->SetNumberField(TEXT("retaliations"), Mine.Retaliations.FindRef(Id));
        E->SetStringField(TEXT("pinColor"), To > From ? TEXT("orange") : From > To ? TEXT("red") : TEXT("yellow"));
    }
    O->SetArrayField(TEXT("entries"), Entries); return O;
}

bool FBYMSimulation::FImpl::ExecuteInfernoMap(FYard& Owner, const FString& Op, const FObject& P, FString& Result)
{
    if (Op != TEXT("infernoMap") && Op != TEXT("infernoMapScout") && Op != TEXT("infernoMapInvade")) return false;
    if (Op == TEXT("infernoMap")) { FObject O = Obj(); O->SetBoolField(TEXT("ok"), true); O->SetObjectField(TEXT("infernoMap"), InfernoMapJSON(Owner)); Result = Encode(O); return true; }
    RefreshInfernoNeighbours(Owner); const FString Target = Str(P, TEXT("target")); const bool bAttack = Op == TEXT("infernoMapInvade");
    const FString Gate = bAttack ? InfernoMapAttackReason(Owner, Target) : InfernoMapScoutReason(Owner, Target);
    if (!Gate.IsEmpty()) { Result = Reply(false, Gate); return true; }
    const int32 Template = BYMInfernoMap::TemplateFor(Owner.Id, Target); FString Error;
    if (Template && !EnsureInfernoWild(Owner, Target, Error)) { Result = Reply(false, Error); return true; }
    FYard* Attacker = OwnedInferno(Owner); FYard* Defender = FindYard(Target);
    if (!Attacker || !Defender) { Result = Reply(false, TEXT("This Inferno yard is unavailable.")); return true; }
    if (P->HasField(TEXT("templateId")) && Number(P, TEXT("templateId"), -1) != Template) { Result = Reply(false, TEXT("The selected camp changed. Refresh the Inferno map.")); return true; }
    if (Template && P->HasField(TEXT("generation")) && Number(P, TEXT("generation"), -1) != InfernoWildStates.FindChecked(Target).Generation)
    { Result = Reply(false, TEXT("This camp has rebuilt. Refresh the Inferno map before attacking.")); return true; }
    if (!bAttack) { if (Template) TouchInfernoWildPreview(Target); Result = BYMInfernoState::Response(true, TEXT("Scouting the Inferno yard."), Target); return true; }
    double Consent = 0; if (!ReadShieldConsent(*Attacker, P, Consent)) { Result = Reply(false, TEXT("Inferno protection changed. Confirm the current shield before invading.")); return true; }
    if (!Template) Advance(*Defender);
    FBattle B; B.Id = NewId(); B.Attacker = Attacker->Id; B.Defender = Target;
    B.InfernoMapKind = Template ? 1 : 2; B.InfernoAttackerOwner = Owner.Id; B.InfernoDefenderOwner = Template ? FString() : Defender->OwnerId;
    B.InfernoWildTemplate = Template; B.InfernoWildGeneration = Template ? InfernoWildStates.FindChecked(Target).Generation : 0;
    B.InfernoLootAttackerLevel = InfernoMapLevel(Owner); B.InfernoLootSeed = GetTypeHash(B.Id);
    B.bInfernoRetaliation = !Template && !(B.InfernoLootAttackerLevel >= 40 && InfernoMapLevel(*Yards.Find(Defender->OwnerId)) >= 40)
        && B.InfernoLootAttackerLevel - InfernoMapLevel(*Yards.Find(Defender->OwnerId)) > 7;
    B.ShieldConsentUntil = Consent; B.StartedAt = Now; B.SimulatedAt = Now; B.EndsAt = Now + BattleSeconds();
    for (const FBuilding& Building : Defender->Buildings) if (Building.HP > 0 && IsCombatObjective(Building)) { B.InitialBuildingHP += Building.HP; ++B.InitialBuildings; }
    InitializeInfernoHousing(B, *Defender); const FString AttackerId = Attacker->Id;
    if (!Template) RecordInfernoNeighbourAttack(Owner, Yards.FindChecked(Defender->OwnerId), B.bInfernoRetaliation);
    Battles.Add(AttackerId, MoveTemp(B)); ReportBattleStart(Battles.FindChecked(AttackerId));
    Result = BYMInfernoState::Response(true, Template ? TEXT("Invade Moloch with your Inferno army. Destroy the Under Hall; earned loot is retained even if you retreat.") : TEXT("Inferno invasion ready. Deploy your trained Inferno monsters on the marked edge."), Target); return true;
}

FString FBYMSimulation::FImpl::InfernoBotRaidTarget(const FYard& Owner)
{
    if (!InfernoMapGate(Owner).IsEmpty()) return FString();
    const int32 First = BYMInfernoMap::First(InfernoMapBand(Owner));
    for (int32 I = 0; I < 7; ++I)
    { const FString Id = InfernoWildId(Owner.Id, First + (I + Owner.Decisions) % 7); if (InfernoMapAttackReason(Owner, Id).IsEmpty()) return Id; }
    RefreshInfernoNeighbours(Owner); const FInfernoNeighbourState* State = InfernoNeighbourStates.Find(Owner.Id); if (!State) return FString();
    TArray<FString> Ids; for (const FString& Id : State->Neighbours) Ids.Add(Id); Ids.Sort();
    for (int32 I = 0; I < FMath::Min(24, Ids.Num()); ++I)
    { const FString Id = InfernoYardId(Ids[(I + Owner.Decisions) % Ids.Num()]); if (InfernoMapAttackReason(Owner, Id).IsEmpty()) return Id; }
    return FString();
}

bool FBYMSimulation::FImpl::FinishInfernoMapBattle(FBattle& B, FYard& Attacker, FYard& Defender, bool bContested, bool bWon, const FString& Reason)
{
    if (!B.InfernoMapKind) return false; FYard* Owner = Yards.Find(B.InfernoAttackerOwner); if (!Owner) return true;
    FYard* Other = B.InfernoMapKind == 2 ? Yards.Find(B.InfernoDefenderOwner) : nullptr;
    if (B.InfernoMapKind == 1)
    {
        const FBuilding* Hall = Defender.Buildings.FindByPredicate([](const FBuilding& Building) { return Building.Type == 14; });
        bWon = bContested && Hall && Hall->HP <= 0;
        if (FInfernoWildState* State = InfernoWildStates.Find(B.Defender))
        { if (bWon) State->DestroyedAt = Now; State->Mutable = InfernoWildMutableJSON(Defender); }
    }
    else if (bContested && Other)
    {
        const UBYMSettings* Settings = GetDefault<UBYMSettings>();
        Defender.ShieldUntil = Now + FMath::Clamp(static_cast<double>(Settings->ShieldSeconds), 0., 31536000.);
        FYard& Winner = bWon ? *Owner : *Other; FYard& Loser = bWon ? *Other : *Owner;
        Winner.RP = FMath::Min<int64>(static_cast<int64>(ResourceLimit), Winner.RP + FMath::Clamp(Settings->RPWin, 0, 1000000));
        const int64 Minimum = Settings->bClampRPAtZero ? 0 : -static_cast<int64>(ResourceLimit);
        Loser.RP = FMath::Max<int64>(Minimum, Loser.RP - FMath::Clamp(Settings->RPLoss, 0, 1000000));
        Winner.Wins = FMath::Min(Winner.Wins + 1, 100000000); Loser.Losses = FMath::Min(Loser.Losses + 1, 100000000);

    }
    int64 TotalLoot = 0; for (int32 I = 0; I < 4; ++I) TotalLoot += B.InfernoMapLoot[I];
    if (bContested) Attacker.EarnedExperience = BYMExperience::Add(Attacker.EarnedExperience, BYMExperience::LootReward(TotalLoot));
    for (FYard* Account : {Owner, Other}) if (Account)
    {
        FObject Log = Obj(); Log->SetStringField(TEXT("battle"), B.Id); Log->SetStringField(TEXT("opponent"), Account == Owner ? Defender.Name : Owner->Name);
        Log->SetStringField(TEXT("role"), Account == Owner ? TEXT("attacker") : TEXT("defender")); Log->SetBoolField(TEXT("won"), bContested && (Account == Owner ? bWon : !bWon));
        Log->SetBoolField(TEXT("contested"), bContested); Log->SetNumberField(TEXT("at"), Now); Log->SetStringField(TEXT("reason"), Reason);
        Log->SetBoolField(TEXT("inferno"), true); Log->SetBoolField(TEXT("wild"), B.InfernoMapKind == 1); Log->SetObjectField(TEXT("loot"), ResourceObject(B.InfernoMapLoot));
        Account->Log.Insert(Log, 0); if (Account->Log.Num() > 20) Account->Log.SetNum(20);
    }
    ReportActivity(*Owner, (bWon ? TEXT("Inferno invasion won against ") : TEXT("Inferno invasion ended against ")) + Defender.Name + TEXT(". ") + Reason, TEXT("Inferno battles"), Other);
    return true;
}

void FBYMSimulation::FImpl::ResetInfernoMapOwner(const FString& OwnerId)
{
    TArray<FString> Keys; InfernoWildStates.GetKeys(Keys);
    for (const FString& Key : Keys) if (InfernoWildStates.FindChecked(Key).Owner == OwnerId)
    { InfernoWildYards.Remove(Key); InfernoWildStates.Remove(Key); }
    InfernoNeighbourStates.Remove(OwnerId);
    for (auto& Pair : InfernoNeighbourStates)
    { Pair.Value.Neighbours.Remove(OwnerId); Pair.Value.AttacksTo.Remove(OwnerId); Pair.Value.Retaliations.Remove(OwnerId); Pair.Value.AttacksToday.Remove(OwnerId); Pair.Value.LastAttackAt.Remove(OwnerId); Pair.Value.LinkedAt.Remove(OwnerId); Pair.Value.NextRefresh = 0; Pair.Value.LastRefreshAt = 0; }
}
bool FBYMSimulation::FImpl::InfernoAccountBusy(const FString& OwnerId) const
{
    const FString InfernoId = InfernoYardId(OwnerId);
    for (const auto& Pair : Battles)
    {
        const FBattle& Battle = Pair.Value; const FMapCell* Cell = MapCells.Find(Battle.MapCellId);
        if (Battle.Attacker == OwnerId || Battle.Defender == OwnerId || Battle.Attacker == InfernoId || Battle.Defender == InfernoId
            || (Cell && Cell->Owner == OwnerId) || (Battle.InfernoKind && Battle.InfernoOwner == OwnerId)) return true;
    }
    return false;
}

void FBYMSimulation::FImpl::TouchInfernoWildPreview(const FString& Id)
{
    if (FInfernoWildState* State = InfernoWildStates.Find(Id)) State->LastPreviewOrder = ++InfernoPreviewOrder;
}
void FBYMSimulation::FImpl::TrimInfernoWildCache(const FString& ProtectedId)
{
    const int32 Capacity = FMath::Clamp(GetDefault<UBYMSettings>()->MaxPlayers, 16, 256);
    if (InfernoWildYards.Num() < Capacity) return;
    TArray<FString> Candidates;
    for (const auto& Pair : InfernoWildYards)
    {
        const FObject* Completed = CompletedBattles.Find(Pair.Key);
        if (Pair.Key != ProtectedId && !Busy(Pair.Key) && !(Completed && Number(*Completed, TEXT("finishedAt")) + 3. >= Now)) Candidates.Add(Pair.Key);
    }
    // Battle and completion pins are additional to the human preview budget.
    // Otherwise a full set of bot battles would churn every human scout view.
    int32 IdleCount = Candidates.Num(); if (IdleCount < Capacity) return;
    Candidates.Sort([&](const FString& A, const FString& B)
    { const auto* AS = InfernoWildStates.Find(A); const auto* BS = InfernoWildStates.Find(B); const uint64 AT = AS ? AS->LastPreviewOrder : 0, BT = BS ? BS->LastPreviewOrder : 0; return AT != BT ? AT < BT : A < B; });
    for (const FString& Id : Candidates)
    {
        if (IdleCount < Capacity) break;
        --IdleCount;
        if (FInfernoWildState* State = InfernoWildStates.Find(Id)) State->Mutable = InfernoWildMutableJSON(InfernoWildYards.FindChecked(Id));
        InfernoWildYards.Remove(Id);
    }
}
