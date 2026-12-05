// NXT rival policy. Every action uses the same owned Inferno command path,
// source prerequisites, paid resources, real timers and trained stock as players.
void FBYMSimulation::FImpl::BotInfernoDeploy(FYard& Owner)
{
    if (!Owner.bBot || IsBeginnerRival(Owner)) return;
    FYard* Yard = OwnedInferno(Owner);
    FBattle* Battle = Yard ? Battles.Find(Yard->Id) : nullptr;
    const FYard* Target = Battle ? FindYard(Battle->Defender) : nullptr;
    if (!Yard || !Battle || !Target || Battle->Attacker != Yard->Id) return;
    int64 Capacity = 0;
    for (const FBuilding& Building : Yard->Buildings)
        if (Building.Type == 5 && Building.HP > 0 && !HasWork(Building) && !Building.bRepairing)
            if (const FLevel* Level = Stats(Building)) Capacity = FMath::Max(Capacity, static_cast<int64>(Level->Capacity));
    TArray<FString> Types;
    for (const auto& Entry : Yard->Army) if (Entry.Value > 0 && MonsterInYard(*Yard, Entry.Key)) Types.Add(Entry.Key);
    Types.Sort();
    if (Types.IsEmpty() || Capacity <= FlingerUsed(*Battle)) return;
    const int32 Offset = static_cast<int32>((GetTypeHash(Owner.Id) + static_cast<uint32>(Owner.Decisions / 12)) % static_cast<uint32>(Types.Num()));
    // One of each available species per pass keeps a large Spurtz stack from
    // consuming the whole Flinger before its owner's other paid monsters deploy.
    for (int32 Pass = 0; Pass < 50 && Battle->Deployed < TroopLimit(); ++Pass)
    {
        bool bDeployed = false;
        for (int32 Index = 0; Index < Types.Num(); ++Index)
        {
            const FString& Type = Types[(Offset + Index) % Types.Num()];
            const FMonsterDef* Monster = Monsters.Find(Type);
            if (!Monster || Yard->Army.FindRef(Type) < 1 || !IsOperationalMonster(Type)
                || FlingerUsed(*Battle) + MonsterStats(*Yard, *Monster).Housing > Capacity) continue;
            // Try a bounded set of ordinary perimeter cells. Invalid ground is
            // rejected by Execute exactly as it is for a human placement click.
            const int32 StartEdge = static_cast<int32>((GetTypeHash(Owner.Id) + Owner.Decisions) % 4U);
            for (int32 Position = 0; Position < 16; ++Position)
            {
                const int32 Edge = (StartEdge + Position / 4) % 4;
                const double Along = static_cast<double>(Position % 4 + 1) / 5.;
                const double X = YardMinX(*Target) + (Edge == 0 ? 1. : Edge == 1 ? YardWidth(*Target) - 2. : 1. + Along * (YardWidth(*Target) - 3.));
                const double PosY = YardMinY(*Target) + (Edge == 2 ? 1. : Edge == 3 ? YardHeight(*Target) - 2. : 1. + Along * (YardHeight(*Target) - 3.));
                FObject Params = Obj(); Params->SetStringField(TEXT("yard"), Yard->Id);
                Params->SetStringField(TEXT("type"), Type); Params->SetNumberField(TEXT("count"), 1);
                Params->SetNumberField(TEXT("x"), FMath::FloorToInt(X)); Params->SetNumberField(TEXT("y"), FMath::FloorToInt(PosY));
                Params->SetNumberField(TEXT("acceptedShieldUntil"), Yard->ShieldUntil);
                FObject Response;
                if (Decode(Execute(Owner.Id, TEXT("deploy"), Params), Response) && Flag(Response, TEXT("ok")))
                { bDeployed = true; break; }
            }
        }
        if (!bDeployed) break;
    }
}

bool FBYMSimulation::FImpl::BotInfernoAction(FYard& Owner)
{
    if (!Owner.bBot || IsBeginnerRival(Owner) || Busy(Owner.Id) || Busy(InfernoYardId(Owner.Id))) return false;
    FString Response;
    if ((Owner.InfernoPortalLevel < 5 || Owner.InfernoDescentCompleted < 13) && !RivalBattleAvailable()) return false;
    if (Owner.InfernoPortalLevel < 5)
    { if (!InfernoEmergeReason(Owner).IsEmpty()) return false; return ExecuteInferno(Owner, TEXT("infernoEmerge"), Obj(), Response); }
    if (Owner.InfernoDescentCompleted < 13)
    {
        const int32 Stage = Owner.InfernoDescentCompleted + 1;
        if (!InfernoDescentReason(Owner, Stage, true).IsEmpty()) return false;
        FObject Params = Obj(); Params->SetNumberField(TEXT("stage"), Stage); Params->SetNumberField(TEXT("acceptedShieldUntil"), Owner.ShieldUntil);
        return ExecuteInferno(Owner, TEXT("infernoInvade"), Params, Response);
    }
    FYard* Yard = OwnedInferno(Owner); if (!Yard || Owner.Decisions % 3 != 0) return false;
    Advance(*Yard);
    // Use the same host claim rules and storage/Housing quotes as players.
    // Keep rewards within the existing bounded rival decision budget.
    if (Owner.Decisions % 7 == 0 && ClaimBotMission(*Yard)) return true;
    auto Run = [&](const TCHAR* Operation, const FObject& Params)
    {
        Params->SetStringField(TEXT("yard"), Yard->Id);
        FObject ReplyObject; return Decode(Execute(Owner.Id, Operation, Params), ReplyObject) && Flag(ReplyObject, TEXT("ok"));
    };
    bool bBanked = false;
    for (const FBuilding& Building : Yard->Buildings)
        if (Building.Type >= 1 && Building.Type <= 4 && Building.Stored >= 1 && Yard->Resource[Building.Type - 1] < Storage(*Yard))
        { bBanked = Run(TEXT("collect"), Obj()); break; }
    for (const FBuilding& Building : Yard->Buildings)
        if (const FLevel* Level = Stats(Building))
            if (Building.HP < Level->HP && RepairReason(*Yard, Building).IsEmpty())
            {
                FObject Params = Obj(); Params->SetStringField(TEXT("building"), Building.Id);
                if (Run(TEXT("repair"), Params)) return true;
            }
    TArray<FString> Types;
    for (const auto& Entry : Monsters) if (MonsterInYard(*Yard, Entry.Key) && IsOperationalMonster(Entry.Key)) Types.Add(Entry.Key);
    Types.Sort([this](const FString& A, const FString& B)
    {
        const FMonsterDef& First = Monsters.FindChecked(A); const FMonsterDef& Second = Monsters.FindChecked(B);
        return First.UnlockPutty == Second.UnlockPutty ? A < B : First.UnlockPutty < Second.UnlockPutty;
    });
    auto ProgressMonsters = [&]()
    {
        // Unlock before repeated research so new species are not permanently
        // starved by raising the original Spurtz through every Academy tier.
        for (const FString& Type : Types)
        {
            const FMonsterDef& Monster = Monsters.FindChecked(Type);
            if (!UnlockReason(*Yard, Monster).IsEmpty()) continue;
            FObject Params = Obj(); Params->SetStringField(TEXT("type"), Type);
            if (Run(TEXT("unlock"), Params)) return true;
        }
        for (int32 Level = 1; Level <= 6; ++Level) for (const FString& Type : Types)
        {
            const FMonsterDef& Monster = Monsters.FindChecked(Type);
            if (MonsterLevel(*Yard, Type) != Level || !ResearchReason(*Yard, Monster).IsEmpty()) continue;
            FObject Params = Obj(); Params->SetStringField(TEXT("type"), Type);
            if (Run(TEXT("research"), Params)) return true;
        }
        return false;
    };
    const int32 Phase = (Owner.Decisions / 3) % 4;
    if ((Phase == 0 || Phase == 2) && ProgressMonsters()) return true;
    // Fights consume actual trained stock and use the same shield, level,
    // ownership and personal-camp checks as a player. No free AI raids.
    int64 ReadyHousing = 0;
    for (const auto& Entry : Yard->Army)
        if (const FMonsterDef* Monster = Monsters.Find(Entry.Key)) ReadyHousing += static_cast<int64>(Entry.Value) * MonsterStats(*Yard, *Monster).Housing;
    if (Phase == 3 && ReadyHousing >= 100 && RivalBattleAvailable())
    {
        const FString Target = InfernoBotRaidTarget(Owner);
        if (!Target.IsEmpty())
        {
            FObject Params = Obj(); Params->SetStringField(TEXT("target"), Target); Params->SetNumberField(TEXT("acceptedShieldUntil"), Yard->ShieldUntil);
            FString Text; FObject ReplyObject;
            if (ExecuteInfernoMap(Owner, TEXT("infernoMapInvade"), Params, Text) && Decode(Text, ReplyObject) && Flag(ReplyObject, TEXT("ok")))
            { BotInfernoDeploy(Owner); return true; }
        }
    }
    const int32 BuildPriorities[] = {3, 4, 128, 13, 8, 5, 26, 11, 21, 130, 6, 1, 2, 129, 132};
    auto Construct = [&]()
    {
        for (const int32 Type : BuildPriorities)
        {
            const FBuildingDef* Definition = InfernoBuildings.Find(Type);
            if (!Definition || !BuildReason(*Yard, *Definition).IsEmpty()) continue;
            int32 X = 0, PosY = 0; if (!FreeSpot(*Yard, Definition->Cells, X, PosY, Type)) continue;
            FObject Params = Obj(); Params->SetNumberField(TEXT("type"), Type); Params->SetNumberField(TEXT("x"), X); Params->SetNumberField(TEXT("y"), PosY);
            if (Run(TEXT("build"), Params)) return true;
        }
        return false;
    };
    auto Upgrade = [&]()
    {
        const int32 Priorities[] = {14, 8, 26, 128, 13, 5, 3, 4, 6, 1, 2, 11, 21, 130, 129, 132};
        const int32 Offset = static_cast<int32>((GetTypeHash(Owner.Id) + static_cast<uint32>(Owner.Decisions / 3)) % UE_ARRAY_COUNT(Priorities));
        for (int32 Index = 0; Index < UE_ARRAY_COUNT(Priorities); ++Index)
            for (const FBuilding& Building : Yard->Buildings)
                if (Building.Type == Priorities[(Offset + Index) % UE_ARRAY_COUNT(Priorities)] && UpgradeReason(*Yard, Building).IsEmpty())
                {
                    FObject Params = Obj(); Params->SetStringField(TEXT("building"), Building.Id);
                    if (Run(TEXT("upgrade"), Params)) return true;
                }
        return false;
    };
    // Rotate construction/upgrade priority. Training cannot forever consume the
    // turn that would have raised a Strongbox, Academy or Under Hall prerequisite.
    if (Phase == 1 && (Construct() || Upgrade())) return true;
    if (Phase == 2 && (Upgrade() || Construct())) return true;
    TMap<FString, int64> CommittedHousing;
    int64 QueuedHousing = 0;
    for (const FString& Type : Types)
        CommittedHousing.Add(Type, static_cast<int64>(Yard->Army.FindRef(Type)) * MonsterStats(*Yard, Monsters.FindChecked(Type)).Housing);
    for (const FTraining& Training : Yard->Queue)
        if (const FMonsterDef* Monster = Monsters.Find(Training.Type))
        {
            const int64 HousingAmount = static_cast<int64>(Training.Count) * MonsterStats(*Yard, *Monster).Housing;
            QueuedHousing += HousingAmount; CommittedHousing.FindOrAdd(Training.Type) += HousingAmount;
        }
    const int64 FreeHousing = FMath::Max<int64>(0, static_cast<int64>(Housing(*Yard)) - UsedHousing(*Yard) - QueuedHousing);
    const uint32 Seed = GetTypeHash(Owner.Id) + static_cast<uint32>(Owner.Decisions / 3);
    Types.Sort([&CommittedHousing, Seed](const FString& A, const FString& B)
    {
        const int64 First = CommittedHousing.FindRef(A), Second = CommittedHousing.FindRef(B);
        if (First != Second) return First < Second;
        const uint32 FirstOrder = GetTypeHash(A) ^ Seed, SecondOrder = GetTypeHash(B) ^ Seed;
        return FirstOrder == SecondOrder ? A < B : FirstOrder < SecondOrder;
    });
    for (const FString& Type : Types)
    {
        const FMonsterDef& Monster = Monsters.FindChecked(Type);
        const int32 UnitHousing = FMath::Max(1, MonsterStats(*Yard, Monster).Housing);
        const int32 Count = FMath::Min3(3, MaxTrainCount(*Yard, Monster), static_cast<int32>(FMath::Min<int64>(3, FreeHousing / UnitHousing)));
        if (Count <= 0) continue;
        FObject Params = Obj(); Params->SetStringField(TEXT("type"), Type); Params->SetNumberField(TEXT("count"), Count);
        if (Run(TEXT("train"), Params)) return true;
    }
    if (Construct() || Upgrade() || ProgressMonsters()) return true;
    return bBanked;
}
