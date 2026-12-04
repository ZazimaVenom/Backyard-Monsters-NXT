// Original Cavern emergence and Moloch Descent, executed by the host. Inferno
// identity and resource state stay separate from account/ranking identity.
namespace BYMInfernoState
{
    FString SiteId(const FString& Owner, int32 Stage)
    { return TEXT("descent:") + Owner + TEXT(":") + FString::FromInt(Stage); }
    FString RaiderId(const FString& Owner) { return TEXT("emergence:") + Owner; }
    FString Response(bool bOk, const FString& Message, const FString& View = FString())
    {
        FObject O = Obj(); O->SetBoolField(TEXT("ok"), bOk);
        O->SetStringField(bOk ? TEXT("message") : TEXT("error"), Message);
        if (bOk && !View.IsEmpty()) O->SetStringField(TEXT("viewYardId"), View);
        return Encode(O);
    }
    double WaveScale(int32 Level)
    {
        return Level <= 30 ? FMath::Max(.01, Level / 60. - .25)
            : FMath::Clamp((Level - 30.) / 16. + .25, .25, 1.);
    }
    double WaveStrength(int64 Points)
    {
        if (Points > 50000000) return .9;
        if (Points > 15000000) return .8;
        if (Points > 6000000) return .7;
        if (Points > 3000000) return .6;
        if (Points > 1000000) return .5;
        return .4;
    }
}

FString FBYMSimulation::FImpl::InfernoYardId(const FString& OwnerId) const
{ return TEXT("inferno:") + OwnerId; }
const FYard* FBYMSimulation::FImpl::OwnedInferno(const FYard& Owner) const
{ return InfernoYards.Find(Owner.bInferno ? Owner.OwnerId : Owner.Id); }
FYard* FBYMSimulation::FImpl::OwnedInferno(FYard& Owner)
{ return InfernoYards.Find(Owner.bInferno ? Owner.OwnerId : Owner.Id); }
int64 FBYMSimulation::FImpl::InfernoBalance(const FYard& Owner, int32 Resource) const
{
    const FYard* Yard = OwnedInferno(Owner);
    return Yard && Resource >= 0 && Resource < 4 ? Yard->Resource[Resource] : 0;
}
int64 FBYMSimulation::FImpl::InfernoCapacity(const FYard& Owner, int32 Resource) const
{
    const FYard* Yard = OwnedInferno(Owner); if (!Yard || Resource < 0 || Resource >= 4) return 0;
    int64 Capacity = 10000;
    for (const FBuilding& Building : Yard->Buildings) if (Building.Type == 6 && Building.Level > 0)
    { const FLevel* Level = Stats(Building); if (Level) Capacity += static_cast<int64>(Level->Capacity); }
    return FMath::Min<int64>(static_cast<int64>(ResourceLimit), static_cast<int64>(FMath::FloorToDouble(Capacity * (1. + .1 * FMath::Clamp(Yard->PackingLevel, 0, 10)))));
}
bool FBYMSimulation::FImpl::InfernoUnlocked(const FYard& Owner) const
{
    const FYard* Primary = Owner.bInferno ? Yards.Find(Owner.OwnerId) : &Owner;
    return Primary && Primary->InfernoPortalLevel == 5 && Primary->InfernoDescentCompleted == 13 && OwnedInferno(*Primary);
}
int32 FBYMSimulation::FImpl::UnderHallLevel(const FYard& Owner) const
{
    const FYard* Yard = OwnedInferno(Owner);
    return InfernoUnlocked(Owner) && Yard ? AttainedLevel(*Yard, 14) : 0;
}
void FBYMSimulation::FImpl::AddInfernoResource(FYard& Owner, int32 Resource, int64 Delta)
{
    FYard* Yard = OwnedInferno(Owner); if (!Yard || Resource < 0 || Resource >= 4) return;
    // Callers validate the entire transaction before committing any component.
    Yard->Resource[Resource] = FMath::Clamp<int64>(Yard->Resource[Resource] + Delta, 0, static_cast<int64>(ResourceLimit));
}

bool FBYMSimulation::FImpl::LoadInfernoRules(FString& Error)
{
    const TSharedPtr<IPlugin> Plugin = IPluginManager::Get().FindPlugin(TEXT("BackyardMMO"));
    FString Text;
    if (!Plugin || !FFileHelper::LoadFileToString(Text, *FPaths::Combine(Plugin->GetContentDir(), TEXT("Data/inferno-rules.json")))
        || !Decode(Text, InfernoRules) || Number(InfernoRules, TEXT("schema")) != 1)
    { Error = TEXT("Original Inferno rules are missing or invalid. Restore the full source content."); return false; }
    const FObject Emergence = Child(InfernoRules, TEXT("emergence")), Descent = Child(InfernoRules, TEXT("descent"));
    if (Number(Emergence, TEXT("townHallLevel")) != 5 || Number(Emergence, TEXT("intermissionSeconds")) != 43200
        || Array(Emergence, TEXT("waves")).Num() != 5 || Array(Descent, TEXT("templates")).Num() != 13)
    { Error = TEXT("The original five Cavern waves and thirteen Descent camps are required."); return false; }
    InfernoTemplates.Empty();
    for (const auto& Value : Array(Descent, TEXT("templates")))
    {
        const FObject Template = Value.IsValid() && Value->Type == EJson::Object ? Value->AsObject() : FObject();
        int32 Stage = 0;
        if (!Integer(Template, TEXT("stage"), 1, 13, Stage) || InfernoTemplates.Contains(Stage)
            || Number(Template, TEXT("baseId")) != 200 + Stage || Array(Template, TEXT("buildings")).IsEmpty()
            || Array(Template, TEXT("buildings")).Num() > 1000)
        { Error = TEXT("An original Inferno Descent template is invalid."); return false; }
        TSet<FString> Ids; bool bHasHall = false;
        for (const auto& BuildingValue : Array(Template, TEXT("buildings")))
        {
            const FObject O = BuildingValue.IsValid() && BuildingValue->Type == EJson::Object ? BuildingValue->AsObject() : FObject();
            int32 Type = 0, Level = 0; const FString Id = Str(O, TEXT("id"));
            if (!Integer(O, TEXT("type"), 1, 100000, Type)) { Error = TEXT("Inferno source building type is invalid."); return false; }
            const FBuildingDef* Definition = InfernoBuildings.Find(Type);
            if (!Definition || !Integer(O, TEXT("level"), 1, Definition->Levels.Num(), Level) || Id.IsEmpty() || Ids.Contains(Id)
                || !FMath::IsFinite(Number(O, TEXT("sourceX"), ResourceLimit)) || !FMath::IsFinite(Number(O, TEXT("sourceY"), ResourceLimit))
                || FMath::Abs(Number(O, TEXT("sourceX"), ResourceLimit)) > 4000 || FMath::Abs(Number(O, TEXT("sourceY"), ResourceLimit)) > 4000)
            { Error = TEXT("An Inferno camp refers to an invalid building, level or source position."); return false; }
            Ids.Add(Id); if (Type == 14) bHasHall = true;
        }
        if (!bHasHall) { Error = TEXT("An original Descent camp is missing its Under Hall objective."); return false; }
        InfernoTemplates.Add(Stage, Template);
    }
    for (const auto& Value : Array(Emergence, TEXT("waves")))
    {
        const FObject Wave = Value->AsObject();
        for (const auto& GroupValue : Array(Wave, TEXT("groups")))
        {
            const FObject Group = GroupValue->AsObject(); const FObject Count = Child(Group, TEXT("count"));
            const FString Type = Str(Group, TEXT("monster")), Rounding = Str(Count, TEXT("round"));
            if (!Type.StartsWith(TEXT("IC")) || !Monsters.Contains(Type) || (Rounding != TEXT("ceil") && Rounding != TEXT("floor"))
                || Number(Count, TEXT("coefficient")) <= 0 || Number(Count, TEXT("coefficient")) > 100)
            { Error = TEXT("An original Cavern emergence wave is invalid."); return false; }
        }
    }
    return true;
}

FObject FBYMSimulation::FImpl::InfernoOwnerStateJSON(const FYard& Owner) const
{
    FObject O = Obj(); O->SetNumberField(TEXT("schema"), 1);
    O->SetNumberField(TEXT("portalLevel"), Owner.InfernoPortalLevel);
    O->SetNumberField(TEXT("portalNextAt"), Owner.InfernoPortalNextAt);
    O->SetNumberField(TEXT("descentCompleted"), Owner.InfernoDescentCompleted);
    return O;
}
bool FBYMSimulation::FImpl::ReadInfernoOwnerState(FYard& Owner, const FObject& Object, FString& Error)
{
    if (!Object->HasField(TEXT("infernoProgress"))) return true;
    const FObject O = Child(Object, TEXT("infernoProgress"));
    if (!O || Number(O, TEXT("schema")) != 1 || !Integer(O, TEXT("portalLevel"), 0, 5, Owner.InfernoPortalLevel)
        || !Integer(O, TEXT("descentCompleted"), 0, 13, Owner.InfernoDescentCompleted)
        || !O->TryGetNumberField(TEXT("portalNextAt"), Owner.InfernoPortalNextAt)
        || !FMath::IsFinite(Owner.InfernoPortalNextAt) || Owner.InfernoPortalNextAt < 0 || Owner.InfernoPortalNextAt > Now + 43200 + 86400
        || (Owner.InfernoDescentCompleted > 0 && Owner.InfernoPortalLevel != 5)
        || (Owner.InfernoPortalLevel == 0 && Owner.InfernoPortalNextAt != 0)
        || (Owner.bInferno && (Owner.InfernoPortalLevel || Owner.InfernoDescentCompleted || Owner.InfernoPortalNextAt)))
    { Error = TEXT("Invalid saved Inferno progression. Original save has been preserved."); return false; }
    return true;
}

FString FBYMSimulation::FImpl::InfernoEmergeReason(const FYard& Owner) const
{
    if (Owner.bInferno || !Owner.OwnerId.IsEmpty()) return TEXT("Return to your surface backyard for the Cavern emergence.");
    if (IsBeginnerRival(Owner)) return TEXT("Beginner rivals remain in their starting backyard.");
    if (AttainedLevel(Owner, 14) < 5) return TEXT("Upgrade your Town Hall to Level 5 to uncover the Cavern.");
    if (Owner.InfernoPortalLevel >= 5) return TEXT("The Cavern is open. Defeat Moloch in the Descent.");
    if (Owner.InfernoPortalNextAt > Now) return TEXT("The next Cavern emergence is not ready yet.");
    if (Busy(Owner.Id) || Busy(InfernoYardId(Owner.Id))) return TEXT("Finish the current battle before facing the Cavern emergence.");
    if (Battles.Num() >= BattleLimit()) return TEXT("All battle slots are busy. Try again shortly.");
    double Health = 0, Maximum = 0;
    for (const FBuilding& B : Owner.Buildings) { const FLevel* L = Stats(B); if (L) { Health += B.HP; Maximum += L->HP; } }
    if (Owner.InfernoPortalLevel > 0 && (Maximum <= 0 || Health / Maximum <= .1)) return TEXT("Repair your backyard above 10% health before the next Cavern emergence.");
    return FString();
}
FString FBYMSimulation::FImpl::InfernoDescentReason(const FYard& Owner, int32 Stage, bool bInvade) const
{
    if (Owner.bInferno || !Owner.OwnerId.IsEmpty()) return TEXT("Begin the Descent from your surface backyard.");
    if (Owner.InfernoPortalLevel < 5) return TEXT("Complete all five Cavern emergence stages first.");
    if (Stage < 1 || Stage > 13 || Stage != Owner.InfernoDescentCompleted + 1) return TEXT("Challenge the next undefeated Moloch camp in order.");
    if (Busy(Owner.Id) || Busy(InfernoYardId(Owner.Id))) return TEXT("Finish the current battle first.");
    if (bInvade)
    {
        if (Battles.Num() >= BattleLimit()) return TEXT("All battle slots are busy. Try again shortly.");
        if (LevelOf(Owner, 5) < 1 || (ArmyCount(Owner) < 1 && (!ActiveChampion(Owner) || ActiveChampion(Owner)->HP <= 0)))
            return TEXT("Train an army and complete or repair your Flinger before entering the Descent.");
    }
    return FString();
}
FObject FBYMSimulation::FImpl::InfernoStatusJSON(const FYard& GivenOwner) const
{
    const FYard* Main = GivenOwner.bInferno ? Yards.Find(GivenOwner.OwnerId) : &GivenOwner;
    if (!Main) return Obj(); const FYard& Owner = *Main;
    FObject O = InfernoOwnerStateJSON(Owner); const FString EmergeReason = InfernoEmergeReason(Owner);
    const bool Unlocked = InfernoUnlocked(Owner);
    O->SetBoolField(TEXT("canEmerge"), EmergeReason.IsEmpty()); O->SetStringField(TEXT("emergeReason"), EmergeReason);
    O->SetBoolField(TEXT("unlocked"), Unlocked); O->SetNumberField(TEXT("underHallLevel"), UnderHallLevel(Owner));
    O->SetStringField(TEXT("yardId"), Unlocked ? InfernoYardId(Owner.Id) : FString());
    const FYard* MapYard = OwnedInferno(Owner);
    O->SetNumberField(TEXT("shieldUntil"), MapYard ? MapYard->ShieldUntil : 0);
    const bool bBusy = Busy(Owner.Id) || Busy(InfernoYardId(Owner.Id));
    O->SetBoolField(TEXT("canEnter"), Unlocked && !bBusy);
    O->SetStringField(TEXT("enterReason"), !Unlocked ? TEXT("Defeat all thirteen Moloch camps to claim your Inferno yard.") : bBusy ? TEXT("Finish the current battle first.") : TEXT(""));
    O->SetBoolField(TEXT("canReturn"), !bBusy); O->SetBoolField(TEXT("viewingInferno"), GivenOwner.bInferno);
    O->SetStringField(TEXT("warning"), TEXT("EARTHQUAKE !")); O->SetNumberField(TEXT("warningSeconds"), 3);
    int64 Balances[4] = {0, 0, 0, 0}, Capacities[4] = {0, 0, 0, 0};
    for (int32 I = 0; I < 4; ++I) { Balances[I] = InfernoBalance(Owner, I); Capacities[I] = InfernoCapacity(Owner, I); }
    O->SetObjectField(TEXT("resources"), ResourceObject(Balances)); O->SetObjectField(TEXT("capacity"), ResourceObject(Capacities));
    FArray Names; for (const TCHAR* Name : {TEXT("Bone"), TEXT("Coal"), TEXT("Sulfur"), TEXT("Magma")}) Names.Add(MakeShared<FJsonValueString>(Name));
    O->SetArrayField(TEXT("currencyNames"), Names);
    FArray Stages;
    for (int32 Stage = 1; Stage <= 13; ++Stage)
    {
        FObject Entry = Obj(); Entry->SetNumberField(TEXT("stage"), Stage); Entry->SetNumberField(TEXT("baseId"), Stage + 200);
        Entry->SetStringField(TEXT("name"), TEXT("Moloch")); Entry->SetBoolField(TEXT("completed"), Stage <= Owner.InfernoDescentCompleted);
        Entry->SetBoolField(TEXT("available"), Owner.InfernoPortalLevel == 5 && Stage == Owner.InfernoDescentCompleted + 1);
        const FString Scout = InfernoDescentReason(Owner, Stage, false), Invade = InfernoDescentReason(Owner, Stage, true);
        Entry->SetBoolField(TEXT("canScout"), Scout.IsEmpty()); Entry->SetStringField(TEXT("scoutReason"), Scout);
        Entry->SetBoolField(TEXT("canInvade"), Invade.IsEmpty()); Entry->SetStringField(TEXT("invadeReason"), Invade);
        Entry->SetStringField(TEXT("yardId"), BYMInfernoState::SiteId(Owner.Id, Stage)); Stages.Add(MakeShared<FJsonValueObject>(Entry));
    }
    O->SetArrayField(TEXT("stages"), Stages); return O;
}

FYard FBYMSimulation::FImpl::CreateInfernoYard(const FYard& Owner)
{
    FYard Yard; Yard.Id = InfernoYardId(Owner.Id); Yard.OwnerId = Owner.Id; Yard.Name = Owner.Name;
    Yard.bInferno = true; Yard.bBot = Owner.bBot; Yard.LastEconomy = Now; Yard.MushroomLastGrowth = Now;
    const FObject Starter = Child(InfernoRules, TEXT("starter"));
    const FObject Wallet = Child(Starter, TEXT("resources"));
    for (int32 I = 0; I < 4; ++I) Yard.Resource[I] = static_cast<int64>(Number(Wallet, *FString::Printf(TEXT("r%d"), I + 1)));
    Yard.MonsterLevels.Add(TEXT("IC1"), 1);
    for (const auto& Value : Array(Starter, TEXT("buildings")))
    {
        const FObject O = Value->AsObject(); FBuilding B; B.Id = NewId(); B.bInferno = true;
        B.Type = static_cast<int32>(Number(O, TEXT("type"))); B.Level = static_cast<int32>(Number(O, TEXT("level")));
        B.TargetLevel = B.Level; B.X = 25. + Number(O, TEXT("sourceX")) / SourcePixelsPerCell;
        B.Y = 20. + Number(O, TEXT("sourceY")) / SourcePixelsPerCell;
        const FLevel* Level = Stats(B); if (Level) { B.HP = Level->HP; Yard.Buildings.Add(MoveTemp(B)); }
    }
    // QUEUE.Spawn grants the extra purchased builders only in the surface main yard.
    Yard.PurchasedWorkers = 0; SyncWorkers(Yard, Now); RefreshBaseValue(Yard);
    return Yard;
}
FYard FBYMSimulation::FImpl::CreateInfernoSite(const FYard& Owner, int32 Stage) const
{
    FYard Yard; Yard.Id = BYMInfernoState::SiteId(Owner.Id, Stage); Yard.OwnerId = Owner.Id;
    Yard.Name = TEXT("Moloch - Depth ") + FString::FromInt(Stage); Yard.bInferno = true;
    Yard.LastEconomy = Now; Yard.MushroomLastGrowth = Now;
    const FObject* Template = InfernoTemplates.Find(Stage); if (!Template) return Yard;
    double MinX = 0, MinY = 0, MaxX = 50, MaxY = 40;
    for (const auto& Value : Array(*Template, TEXT("buildings")))
    {
        const FObject O = Value->AsObject(); FBuilding B; B.Id = TEXT("source-") + Str(O, TEXT("id"));
        B.bInferno = true; B.Type = static_cast<int32>(Number(O, TEXT("type")));
        B.Level = static_cast<int32>(Number(O, TEXT("level"), 1)); B.TargetLevel = B.Level;
        B.X = 25. + Number(O, TEXT("sourceX")) / SourcePixelsPerCell; B.Y = 20. + Number(O, TEXT("sourceY")) / SourcePixelsPerCell;
        B.Fortification = FMath::Clamp(static_cast<int32>(Number(Child(O, TEXT("source")), TEXT("fort"))), 0, 4);
        const FLevel* Level = Stats(B); const FBuildingDef* D = InfernoBuildings.Find(B.Type); if (!Level || !D) continue;
        B.HP = Level->HP;
        if (B.Type >= 1 && B.Type <= 4)
            B.Stored = FMath::Clamp(Number(Child(O, TEXT("source")), TEXT("st")), 0., Level->Capacity);
        if (D->Type != TEXT("trap"))
        {
            MinX = FMath::Min(MinX, B.X - 4.); MinY = FMath::Min(MinY, B.Y - 4.);
            MaxX = FMath::Max(MaxX, B.X + D->Cells + 4.); MaxY = FMath::Max(MaxY, B.Y + D->Cells + 4.);
        }
        Yard.Buildings.Add(MoveTemp(B));
    }
    Yard.MapMinX = static_cast<int32>(std::floor(MinX)); Yard.MapMinY = static_cast<int32>(std::floor(MinY));
    Yard.MapWidth = static_cast<int32>(std::ceil(MaxX)) - Yard.MapMinX; Yard.MapHeight = static_cast<int32>(std::ceil(MaxY)) - Yard.MapMinY;
    const FObject Stock = Child(*Template, TEXT("monsters"));
    if (Stock) for (const auto& Entry : Stock->Values)
    { const FString Type(*Entry.Key); int32 Count = 0; if (Monsters.Contains(Type) && Integer(Stock, *Type, 1, 100000, Count)) { Yard.Army.Add(Type, Count); Yard.MonsterLevels.Add(Type, 1); } }
    const FObject Wallet = Child(*Template, TEXT("resources"));
    for (int32 I = 0; I < 4; ++I) Yard.Resource[I] = static_cast<int64>(Number(Wallet, *FString::Printf(TEXT("r%d"), I + 1)));
    return Yard;
}
bool FBYMSimulation::FImpl::EnsureInfernoSite(const FYard& Owner, int32 Stage, FString& Error)
{
    Error = InfernoDescentReason(Owner, Stage, false); if (!Error.IsEmpty()) return false;
    const FString Id = BYMInfernoState::SiteId(Owner.Id, Stage);
    if (!InfernoSites.Contains(Id)) { FYard Yard = CreateInfernoSite(Owner, Stage); InfernoSites.Add(Id, MoveTemp(Yard)); }
    return true;
}

bool FBYMSimulation::FImpl::ExecuteInferno(FYard& Owner, const FString& Op, const FObject& Params, FString& Result)
{
    if (Op != TEXT("inferno") && Op != TEXT("infernoStatus") && Op != TEXT("infernoEmerge")
        && Op != TEXT("infernoScout") && Op != TEXT("infernoInvade") && Op != TEXT("infernoEnter") && Op != TEXT("infernoReturn")) return false;
    if (Owner.bInferno || !Owner.OwnerId.IsEmpty()) { Result = Reply(false, TEXT("Use your authenticated surface account for the Cavern.")); return true; }
    if (Op == TEXT("inferno") || Op == TEXT("infernoStatus"))
    { FObject O = Obj(); O->SetBoolField(TEXT("ok"), true); O->SetObjectField(TEXT("inferno"), InfernoStatusJSON(Owner)); Result = Encode(O); return true; }
    if (Op == TEXT("infernoReturn") || Op == TEXT("infernoEnter"))
    {
        if (Busy(Owner.Id) || Busy(InfernoYardId(Owner.Id))) { Result = Reply(false, TEXT("Finish the current battle first.")); return true; }
        if (Op == TEXT("infernoEnter") && !InfernoUnlocked(Owner)) { Result = Reply(false, TEXT("Defeat all thirteen Moloch camps to claim your Inferno yard.")); return true; }
        if (FYard* Yard = OwnedInferno(Owner)) Advance(*Yard);
        Result = BYMInfernoState::Response(true, Op == TEXT("infernoEnter") ? TEXT("Entered your Inferno yard.") : TEXT("Returned to your surface backyard."), Op == TEXT("infernoEnter") ? InfernoYardId(Owner.Id) : Owner.Id);
        return true;
    }
    if (Op == TEXT("infernoEmerge"))
    {
        const FString Reason = InfernoEmergeReason(Owner); if (!Reason.IsEmpty()) { Result = Reply(false, Reason); return true; }
        const int32 Stage = Owner.InfernoPortalLevel + 1;
        const FObject Emergence = Child(InfernoRules, TEXT("emergence"));
        const FArray& Waves = Array(Emergence, TEXT("waves"));
        if (!Waves.IsValidIndex(Stage - 1)) { Result = Reply(false, TEXT("The original Cavern wave is unavailable.")); return true; }
        // SetupPortal reveals the first Cavern even in a ruined yard. The
        // original UpgradePortal saves that first stage, then omits the wave
        // when aggregate yard health is at most ten percent.
        if (Stage == 1)
        {
            double Health = 0, Maximum = 0;
            for (const FBuilding& B : Owner.Buildings)
                if (const FLevel* Level = Stats(B)) { Health += B.HP; Maximum += Level->HP; }
            if (Maximum <= 0 || Health / Maximum <= .1)
            {
                Owner.InfernoPortalLevel = 1; Owner.InfernoPortalNextAt = Now + 43200.;
                Result = BYMInfernoState::Response(true, TEXT("The Cavern has emerged. Repair your backyard before Moloch's next emergence."), Owner.Id);
                return true;
            }
        }
        FYard Raider; Raider.Id = BYMInfernoState::RaiderId(Owner.Id); Raider.OwnerId = Owner.Id; Raider.Name = TEXT("Moloch's emergence");
        Raider.LastEconomy = Now; Raider.MushroomLastGrowth = Now;
        FBattle Battle; Battle.Id = NewId(); Battle.Attacker = Raider.Id; Battle.Defender = Owner.Id;
        Battle.InfernoKind = 2; Battle.InfernoStage = Stage; Battle.InfernoOwner = Owner.Id;
        Battle.InitialBuildingHP = 0; Battle.StartedAt = Now + 3.; Battle.SimulatedAt = Now; Battle.EndsAt = Battle.StartedAt + BattleSeconds();
        const BYMExperience::FProgress Progress = BYMExperience::Progress(Owner.EarnedExperience, Owner.BaseValue);
        const double Scale = BYMInfernoState::WaveScale(Progress.Level);
        Battle.InfernoWaveStrength = BYMInfernoState::WaveStrength(Progress.Points);
        Battle.InfernoWaveLevel = Progress.Level; Battle.InfernoWavePoints = Progress.Points;
        for (const FBuilding& B : Owner.Buildings) if (B.HP > 0 && IsCombatObjective(B)) { Battle.InitialBuildingHP += B.HP; ++Battle.InitialBuildings; }
        int32 SpawnIndex = 0;
        const FObject Wave = Waves[Stage - 1]->AsObject();
        for (const auto& Value : Array(Wave, TEXT("groups")))
        {
            const FObject Group = Value->AsObject(), CountRule = Child(Group, TEXT("count"));
            const FString Type = Str(Group, TEXT("monster")); const FMonsterDef* Monster = Monsters.Find(Type); if (!Monster) continue;
            const double RawCount = Number(CountRule, TEXT("coefficient")) * Scale;
            const int32 Count = Str(CountRule, TEXT("round")) == TEXT("ceil") ? FMath::CeilToInt(RawCount) : static_cast<int32>(FMath::FloorToDouble(RawCount));
            Raider.MonsterLevels.Add(Type, 1);
            for (int32 I = 0; I < Count; ++I)
            {
                FTroop Troop; Troop.Id = NewId(); Troop.Type = Type; Troop.Level = 1;
                Troop.HP = MonsterStats(*Monster, 1).HP * Battle.InfernoWaveStrength;
                // The original 186-degree portal approach is at the left edge.
                // Native finite yards keep the source group fan inside the
                // playable border instead of spawning beyond camera bounds.
                Troop.Position = FVector2D(YardMinX(Owner) + .25 + (SpawnIndex % 3) * .25,
                    YardMinY(Owner) + 2. + (SpawnIndex / 3) % FMath::Max(1, YardHeight(Owner) - 4));
                Troop.SpawnPosition = Troop.Position; Troop.State = TEXT("moving"); Troop.DeployedAt = Battle.StartedAt;
                Battle.Troops.Add(MoveTemp(Troop)); ++SpawnIndex;
            }
        }
        Battle.Deployed = Battle.Troops.Num();
        if (Battle.Deployed <= 0 || Battle.Deployed > 500 || Battle.InitialBuildingHP <= 0)
        { Result = Reply(false, TEXT("The Cavern wave could not be prepared safely.")); return true; }
        InitializeChampionDefense(Battle, Owner);
        // Original UpgradePortal saves its stage before the attack starts;
        // losing a defense does not reset or award another stage.
        Owner.InfernoPortalLevel = Stage; Owner.InfernoPortalNextAt = Now + 43200.;
        const FString RaiderId = Raider.Id; InfernoRaiders.Add(RaiderId, MoveTemp(Raider));
        Battles.Add(RaiderId, MoveTemp(Battle)); ReportBattleStart(Battles.FindChecked(RaiderId));
        Result = BYMInfernoState::Response(true, TEXT("EARTHQUAKE ! Moloch's monsters are emerging from the Cavern."), Owner.Id); return true;
    }
    int32 Stage = 0;
    if (!Integer(Params, TEXT("stage"), 1, 13, Stage)) { Result = Reply(false, TEXT("Choose a valid Moloch Descent stage.")); return true; }
    const bool bInvade = Op == TEXT("infernoInvade"); const FString Reason = InfernoDescentReason(Owner, Stage, bInvade);
    if (!Reason.IsEmpty()) { Result = Reply(false, Reason); return true; }
    double Consent = 0;
    if (bInvade && !ReadShieldConsent(Owner, Params, Consent)) { Result = Reply(false, TEXT("Protection has changed. Confirm the current shield before invading.")); return true; }
    FString Error; if (!EnsureInfernoSite(Owner, Stage, Error)) { Result = Reply(false, Error); return true; }
    const FString SiteId = BYMInfernoState::SiteId(Owner.Id, Stage); FYard* Site = InfernoSites.Find(SiteId);
    if (!Site) { Result = Reply(false, TEXT("The original Moloch camp is unavailable.")); return true; }
    if (!bInvade) { Result = BYMInfernoState::Response(true, TEXT("Scouting Moloch's next Descent camp."), SiteId); return true; }
    const FBuilding* Hall = Site->Buildings.FindByPredicate([](const FBuilding& B) { return B.Type == 14; });
    if (!Hall || Hall->HP <= 0) { Result = Reply(false, TEXT("This camp's Under Hall is already destroyed.")); return true; }
    FBattle Battle; Battle.Id = NewId(); Battle.Attacker = Owner.Id; Battle.Defender = SiteId;
    Battle.InfernoKind = 1; Battle.InfernoStage = Stage; Battle.InfernoOwner = Owner.Id; Battle.bInfernoHallAliveAtStart = true;
    Battle.InitialBuildingHP = 0; Battle.ShieldConsentUntil = Consent; Battle.StartedAt = Now; Battle.SimulatedAt = Now; Battle.EndsAt = Now + BattleSeconds();
    Battle.CatapultLevel = FMath::Clamp(AttainedLevel(Owner, 51), 0, 4);
    for (const FBuilding& B : Site->Buildings) if (B.HP > 0 && IsCombatObjective(B)) { Battle.InitialBuildingHP += B.HP; ++Battle.InitialBuildings; }
    InitializeChampionDefense(Battle, *Site); Battles.Add(Owner.Id, MoveTemp(Battle)); ReportBattleStart(Battles.FindChecked(Owner.Id));
    Result = BYMInfernoState::Response(true, TEXT("Descent battle started. Destroy Moloch's Under Hall to clear this depth."), SiteId); return true;
}

bool FBYMSimulation::FImpl::FinishInfernoBattle(FBattle& Battle, FYard& Attacker, FYard& Defender, bool bContested)
{
    if (Battle.InfernoKind == 0) return false;
    FYard* Owner = Yards.Find(Battle.InfernoOwner); if (!Owner) return true;
    bool bWon = false;
    if (Battle.InfernoKind == 1)
    {
        const FBuilding* Hall = Defender.Buildings.FindByPredicate([](const FBuilding& B) { return B.Type == 14; });
        bWon = bContested && Battle.bInfernoHallAliveAtStart && Hall && Hall->HP <= 0
            && Owner->InfernoPortalLevel == 5 && Owner->InfernoDescentCompleted + 1 == Battle.InfernoStage;
        if (bWon)
        {
            ++Owner->InfernoDescentCompleted;
            if (Owner->InfernoDescentCompleted == 13 && !InfernoYards.Contains(Owner->Id))
            { FYard Yard = CreateInfernoYard(*Owner); InfernoYards.Add(Owner->Id, MoveTemp(Yard)); }
        }
        // supplied scaledInfernoTribes credits Descent loot only when an
        // Inferno save already exists. Claiming the final camp uses the exact
        // starter wallet, never a surface wallet or a fabricated reward.
    }
    else
    {
        const FBuilding* Hall = Defender.Buildings.FindByPredicate([](const FBuilding& B) { return B.Type == 14; });
        bWon = Hall && Hall->HP > 0;
        if (bContested) Defender.ShieldUntil = Now + FMath::Clamp(static_cast<double>(GetDefault<UBYMSettings>()->ShieldSeconds), 0., 31536000.);
    }
    FObject Entry = Obj(); Entry->SetStringField(TEXT("battle"), Battle.Id); Entry->SetStringField(TEXT("opponent"), TEXT("Moloch"));
    Entry->SetStringField(TEXT("role"), Battle.InfernoKind == 1 ? TEXT("attacker") : TEXT("defender"));
    Entry->SetBoolField(TEXT("won"), bWon); Entry->SetBoolField(TEXT("contested"), bContested); Entry->SetNumberField(TEXT("at"), Now);
    Entry->SetNumberField(TEXT("infernoStage"), Battle.InfernoStage); Entry->SetNumberField(TEXT("infernoKind"), Battle.InfernoKind);
    const FString Message = Battle.InfernoKind == 1 ? (bWon ? (Owner->InfernoDescentCompleted == 13 ? TEXT("You defeated Moloch! Your Inferno yard is ready.") : TEXT("Moloch's Under Hall was destroyed. The next depth is open.")) : TEXT("Moloch's Under Hall still stands. Camp damage is retained for your next attempt."))
        : TEXT("The Cavern emergence has ended. Its next stage requires twelve hours.");
    Entry->SetStringField(TEXT("reason"), Message); const int64 Loot[4] = {0, 0, 0, 0}; Entry->SetObjectField(TEXT("loot"), ResourceObject(Loot));
    Owner->Log.Insert(Entry, 0); if (Owner->Log.Num() > 20) Owner->Log.SetNum(20);
    ReportActivity(*Owner, Message, TEXT("Inferno battles")); return true;
}
void FBYMSimulation::FImpl::CleanupInfernoBattle(const FBattle& Battle)
{
    if (Battle.InfernoKind == 2) InfernoRaiders.Remove(Battle.Attacker);
    if (Battle.InfernoKind == 1)
    {
        const FYard* Owner = Yards.Find(Battle.InfernoOwner);
        if (Owner && Owner->InfernoDescentCompleted >= Battle.InfernoStage) InfernoSites.Remove(Battle.Defender);
    }
}
void FBYMSimulation::FImpl::TickInferno(FYard& Owner)
{
    if (Owner.bInferno || !Owner.OwnerId.IsEmpty()) return;
    if (FYard* Yard = OwnedInferno(Owner)) if (!Busy(Yard->Id)) Advance(*Yard);
}

#include "BYMSimulationInfernoBots.inl"
