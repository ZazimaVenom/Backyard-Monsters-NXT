// Original SiegeBuilding / SiegeWeapon rules. These costs are Inferno resources.
namespace BYMChaosEconomy
{
    const TCHAR* ResourceNames[4] = {TEXT("bones"), TEXT("coal"), TEXT("sulfur"), TEXT("magma")};
    const TCHAR* WeaponIds[3] = {TEXT("decoy"), TEXT("jars"), TEXT("vacuum")};
    FObject Wallet(const int64* Values)
    {
        FObject O = Obj();
        for (int32 I = 0; I < 4; ++I) O->SetNumberField(ResourceNames[I], static_cast<double>(Values[I]));
        return O;
    }
    FObject RawWallet(const double* Values)
    {
        FObject O = Obj();
        for (int32 I = 0; I < 4; ++I) O->SetNumberField(ResourceNames[I], Values[I]);
        return O;
    }
    bool WalletQuote(const FObject& O, int64* Values)
    {
        if (!O || O->Values.Num() != 4) return false;
        for (int32 I = 0; I < 4; ++I)
        {
            int32 V = 0;
            if (!Integer(O, ResourceNames[I], 0, 1000000000, V)) return false;
            Values[I] = V;
        }
        return true;
    }
}

bool FBYMSimulation::FImpl::LoadChaosRules(FString& Error)
{
    const auto Plugin = IPluginManager::Get().FindPlugin(TEXT("BackyardMMO"));
    FString Text; FObject Root;
    auto Fail = [&](const TCHAR* Why) { Error = FString(TEXT("Invalid original Chaos rules: ")) + Why; return false; };
    if (!Plugin || !FFileHelper::LoadFileToString(Text, *FPaths::Combine(Plugin->GetContentDir(), TEXT("Data/chaos-rules.json")))
        || !Decode(Text, Root)) return Fail(TEXT("missing data"));
    int32 Schema = 0;
    const FObject Weapons = Child(Root, TEXT("weapons")), BuildingsData = Child(Root, TEXT("buildings"));
    if (!Integer(Root, TEXT("schema"), 1, 1, Schema) || Str(Root, TEXT("resourceDomain")) != TEXT("inferno")
        || !Weapons || Weapons->Values.Num() != 3 || !BuildingsData || BuildingsData->Values.Num() != 2)
        return Fail(TEXT("schema, Inferno wallet or source identities"));
    auto ReadCost = [&](const FObject& O, FChaosCost& C)
    {
        const FObject Raw = Child(O, TEXT("rawCost")), Paid = Child(O, TEXT("cost"));
        if (!Integer(O, TEXT("seconds"), 1, 31536000, C.Seconds) || !Raw || Raw->Values.Num() != 4
            || !BYMChaosEconomy::WalletQuote(Paid, C.Cost)) return false;
        for (int32 I = 0; I < 4; ++I)
            if (!Raw->TryGetNumberField(BYMChaosEconomy::ResourceNames[I], C.RawCost[I]) || !FMath::IsFinite(C.RawCost[I])
                || C.RawCost[I] < 0 || C.RawCost[I] > ResourceLimit || std::floor(C.RawCost[I]) != static_cast<double>(C.Cost[I])) return false;
        return C.Cost[3] == 0;
    };
    TArray<FChaosDefinition> Loaded;
    for (const TCHAR* Id : BYMChaosEconomy::WeaponIds)
    {
        const FObject W = Child(Weapons, Id); const FArray& Levels = Array(W, TEXT("levels"));
        FChaosDefinition D; D.Id = Id; D.Name = Str(W, TEXT("name")); D.Description = Str(W, TEXT("description")); D.Tooltip = Str(W, TEXT("tooltip"));
        D.Image = FString(TEXT("siegebuttons/")) + Id + TEXT(".png"); D.Icon = FString(TEXT("popups/siege_icon_")) + Id + TEXT(".png");
        int32 Maximum = 0;
        if (Str(W, TEXT("id")) != Id || D.Name.IsEmpty() || D.Name.Len() > 128 || D.Description.Len() > 4096
            || !Integer(W, TEXT("maxLevel"), 10, 10, Maximum) || Levels.Num() != 10) return Fail(TEXT("weapon definition"));
        for (int32 Index = 0; Index < 10; ++Index)
        {
            if (!Levels[Index] || Levels[Index]->Type != EJson::Object) return Fail(TEXT("level object"));
            const FObject L = Levels[Index]->AsObject(); FChaosLevel& S = D.Levels[Index]; int32 Level = 0;
            if (!Integer(L, TEXT("level"), Index + 1, Index + 1, Level) || !ReadCost(Child(L, TEXT("research")), S.Research)
                || !ReadCost(Child(L, TEXT("production")), S.Production)) return Fail(TEXT("level order or original costs"));
            auto ReadStat = [&](const TCHAR* Key, double& Value, bool Required)
            {
                if (!L->HasField(Key)) return !Required;
                return L->TryGetNumberField(Key, Value) && FMath::IsFinite(Value) && Value >= 0 && Value <= ResourceLimit;
            };
            if (!ReadStat(TEXT("range"), S.Range, true) || !ReadStat(TEXT("duration"), S.Duration, true)
                || !ReadStat(TEXT("damage"), S.Damage, D.Id == TEXT("decoy"))
                || !ReadStat(TEXT("durability"), S.Durability, D.Id != TEXT("decoy"))
                || !ReadStat(TEXT("lootRate"), S.LootRate, D.Id == TEXT("vacuum"))) return Fail(TEXT("weapon stats"));
        }
        Loaded.Add(MoveTemp(D));
    }
    // The source extraction and runtime catalog must agree. The catalog uses
    // legacy field names for its four prices, but these are NEVER surface costs.
    for (int32 Type : {133, 134})
    {
        const FObject B = Child(BuildingsData, Type == 133 ? TEXT("133") : TEXT("134"));
        const FArray& Levels = Array(B, TEXT("levels")); FBuildingDef* D = Buildings.Find(Type);
        if (!D || Levels.Num() != (Type == 133 ? 1 : 10) || D->Levels.Num() != Levels.Num()) return Fail(TEXT("Chaos building catalog"));
        D->bInfernoCost = true;
        D->SourceSize = 90.; D->Cells = 5;
        D->CombatRects.Empty(); FCombatRect Footprint; Footprint.Max = FVector2D(5., 5.); D->CombatRects.Add(Footprint);
        for (int32 Index = 0; Index < Levels.Num(); ++Index)
        {
            if (!Levels[Index] || Levels[Index]->Type != EJson::Object) return Fail(TEXT("building level object"));
            const FObject L = Levels[Index]->AsObject(); FChaosCost C;
            if (!ReadCost(L, C) || Number(L, TEXT("hp"), -1) != D->Levels[Index].HP
                || Number(L, TEXT("repairSeconds"), -1) != D->Levels[Index].RepairSeconds
                || C.Seconds != D->Levels[Index].SourceSeconds) return Fail(TEXT("building source values"));
            for (int32 I = 0; I < 4; ++I) if (C.Cost[I] != D->Levels[Index].Cost[I]) return Fail(TEXT("building Inferno prices"));
            const FArray& Requirements = Array(L, TEXT("requirements"));
            if (Requirements.Num() != (Type == 133 ? 2 : 1)) return Fail(TEXT("building Under Hall prerequisite"));
            TArray<FRequirement> Required;
            for (int32 R = 0; R < Requirements.Num(); ++R)
            {
                if (!Requirements[R] || Requirements[R]->Type != EJson::Array) return Fail(TEXT("building prerequisite row"));
                const FArray& Fields = Requirements[R]->AsArray();
                const int32 RequiredType = R == 0 ? 999 : 134;
                if (Fields.Num() != 3 || !Fields[0] || !Fields[1] || !Fields[2]
                    || Fields[0]->Type != EJson::Number || Fields[1]->Type != EJson::Number || Fields[2]->Type != EJson::Number
                    || Fields[0]->AsNumber() != RequiredType || Fields[1]->AsNumber() != 1 || Fields[2]->AsNumber() != 1)
                    return Fail(TEXT("building original prerequisites"));
                FRequirement Requirement; Requirement.Type = RequiredType; Requirement.Count = 1; Requirement.Level = 1; Required.Add(Requirement);
            }
            D->Levels[Index].Requirements = MoveTemp(Required); D->Levels[Index].bInfernoCost = true;
        }
    }
    ChaosWeapons = MoveTemp(Loaded); return true;
}

const FBYMSimulation::FImpl::FChaosDefinition* FBYMSimulation::FImpl::ChaosWeapon(const FString& Type) const
{ return ChaosWeapons.FindByPredicate([&Type](const FChaosDefinition& D) { return D.Id == Type; }); }

int32 FBYMSimulation::FImpl::ChaosLevel(const FYard& Y, const FString& Type) const
{ return FMath::Clamp(Y.ChaosLevels.FindRef(Type), 0, 10); }

const FBuilding* FBYMSimulation::FImpl::ChaosBuilding(const FYard& Y, bool bResearch) const
{ return Y.Buildings.FindByPredicate([bResearch](const FBuilding& B) { return B.Type == (bResearch ? 134 : 133) && B.Level > 0; }); }

FString FBYMSimulation::FImpl::ChaosAccessReason(const FYard& Y, bool bResearch) const
{
    if (Y.bInferno || IsMapSite(Y.Id)) return TEXT("Use Chaos buildings in your own surface backyard.");
    if (IsBeginnerRival(Y)) return TEXT("Beginner rivals do not progress into Chaos weapons.");
    if (!InfernoUnlocked(Y) || UnderHallLevel(Y) < 1) return TEXT("Complete the Inferno descent and establish an Under Hall first.");
    if (Busy(Y.Id)) return TEXT("Manage Chaos weapons after the current battle.");
    const FBuilding* B = ChaosBuilding(Y, bResearch);
    if (!B) return bResearch ? TEXT("Complete a Chaos Lab first.") : TEXT("Complete a Chaos Factory first.");
    if (HasWork(*B)) return bResearch ? TEXT("Wait for the Chaos Lab upgrade to finish.") : TEXT("Wait for the Chaos Factory upgrade to finish.");
    const FLevel* L = Stats(*B);
    if (!L || B->HP < L->HP * .5) return TEXT("Repair this Chaos building to at least half health first.");
    if (Y.ChaosRevision >= 1000000000) return TEXT("This yard cannot accept another Chaos action.");
    return FString();
}

FString FBYMSimulation::FImpl::ChaosBuildingBusyReason(const FYard& Y, const FBuilding& B) const
{
    if (B.Type == 134 && !Y.ChaosResearch.Type.IsEmpty()) return TEXT("Finish or cancel Chaos research before changing this Lab.");
    if (B.Type == 133 && !Y.ChaosProduction.Type.IsEmpty()) return TEXT("Finish or cancel the Chaos weapon before changing this Factory.");
    if (B.Type == 133 && !Y.ChaosStock.IsEmpty()) return TEXT("Deploy the stocked Chaos weapon before changing this Factory.");
    return FString();
}

bool FBYMSimulation::FImpl::ChaosJobRunning(const FYard& Y, const FYard::FChaosJob& J) const
{
    const FBuilding* B = FindBuilding(Y, J.Building);
    // SiegeBuilding.Tick checks only !_destroyed. Repair clears that flag as
    // soon as it begins, even at zero HP; half-health is an access rule only.
    return !J.Type.IsEmpty() && B && B->Level > 0 && !HasWork(*B) && (B->HP > 0 || B->bRepairing);
}

int32 FBYMSimulation::FImpl::ChaosTimePrice(double Seconds) const
{
    const double Whole = std::floor(FMath::Max(0., Seconds));
    return Whole <= 300. ? 0 : static_cast<int32>(FMath::Min(std::ceil(Whole * 20. / 3600.), std::floor(std::sqrt(Whole * .8))));
}

int32 FBYMSimulation::FImpl::ChaosResourcePrice(const double* Costs) const
{
    double Total = 0.; for (int32 I = 0; I < 4; ++I) Total += Costs[I];
    return static_cast<int32>(std::ceil(std::pow(std::sqrt(FMath::Max(0., Total) / 2.), .75)));
}

int32 FBYMSimulation::FImpl::ChaosInstantPrice(const FChaosCost& C) const
{ return ChaosResourcePrice(C.RawCost) + ChaosTimePrice(C.Seconds); }

int32 FBYMSimulation::FImpl::ChaosMissingPrice(const FYard& Y, const FChaosCost& C) const
{
    double Missing[4] = {0, 0, 0, 0}; bool bMissing = false;
    for (int32 I = 0; I < 4; ++I)
    {
        const int64 Balance = InfernoBalance(Y, I);
        Missing[I] = FMath::Max(0., C.RawCost[I] - static_cast<double>(Balance));
        bMissing = bMissing || Balance < C.Cost[I];
    }
    return bMissing ? ChaosResourcePrice(Missing) : 0;
}

int64 FBYMSimulation::FImpl::ChaosRefund(const FYard& Y, const FYard::FChaosJob& J, int32 Resource) const
{ return FMath::Min(J.Paid[Resource], FMath::Max<int64>(0, InfernoCapacity(Y, Resource) - InfernoBalance(Y, Resource))); }

FString FBYMSimulation::FImpl::ChaosActionReason(const FYard& Y, const FChaosDefinition& D, int32 Target, bool bResearch, int32 Mode) const
{
    const FString Access = ChaosAccessReason(Y, bResearch); if (!Access.IsEmpty()) return Access;
    const int32 Current = ChaosLevel(Y, D.Id);
    if (Target < 1 || Target > 10 || (bResearch ? Target != Current + 1 : Target != Current))
        return bResearch && Current >= 10 ? TEXT("This Chaos weapon is fully researched.") : TEXT("Review the current Chaos weapon level.");
    if (bResearch)
    {
        if (!Y.ChaosResearch.Type.IsEmpty()) return TEXT("The Chaos Lab can only upgrade or unlock one weapon at a time.");
        const FBuilding* Lab = ChaosBuilding(Y, true);
        if (!Lab || Lab->Level < Target) return TEXT("Upgrade the Chaos Lab to the weapon's next level first.");
    }
    else if (!Y.ChaosProduction.Type.IsEmpty() || !Y.ChaosStock.IsEmpty())
        return TEXT("The Chaos Factory can only build or hold one weapon at a time.");
    const FChaosCost& C = bResearch ? D.Levels[Target - 1].Research : D.Levels[Target - 1].Production;
    if (Mode == 1)
    { if (Y.Shiny < ChaosInstantPrice(C)) return TEXT("Not enough Shiny."); }
    else if (Mode == 2)
    {
        bool bMissing = false;
        for (int32 I = 0; I < 4; ++I)
        {
            if (static_cast<double>(InfernoCapacity(Y, I)) < C.RawCost[I]) return TEXT("Increase Inferno storage capacity for the full resource cost first.");
            bMissing = bMissing || InfernoBalance(Y, I) < C.Cost[I];
        }
        if (!bMissing) return TEXT("You already have the required Inferno resources. Start normally.");
        if (Y.Shiny < ChaosMissingPrice(Y, C)) return TEXT("Not enough Shiny to buy the missing Inferno resources.");
    }
    else
        for (int32 I = 0; I < 4; ++I) if (InfernoBalance(Y, I) < C.Cost[I]) return TEXT("Not enough Inferno resources.");
    return FString();
}
