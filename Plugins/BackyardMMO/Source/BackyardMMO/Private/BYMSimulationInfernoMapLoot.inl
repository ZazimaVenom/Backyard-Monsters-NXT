// Original BFOUNDATION/BRESOURCE/BSTORAGE/ATTACK loot, restricted to the
// post-Descent Inferno Map. The battle ledger contains actual credited loot;
// it is history and XP evidence, never an additional end-of-battle payout.
namespace BYMInfernoMapLoot
{
    int64 Bonus(int64 Amount, int32 AttackerLevel)
    {
        // ATTACK.Loot adds 3% for each level below 20, then stores an int.
        // LOGIN._playerLevel is fixed during an attack, so use the level
        // captured in the durable battle rather than the live XP total.
        const int32 Percent = 100 + 3 * FMath::Max(0, 20 - FMath::Clamp(AttackerLevel, 0, 99));
        return FMath::Max<int64>(0, Amount) * Percent / 100;
    }

    int64 StorageStrikeCredit(int64 Debit, bool bWild)
    {
        // BSTORAGE.Loot truncates the 90% amount first. GLOBAL.Setup converts
        // iwmattack to wmattack, whose storage-strike branch then divides by 5.
        const int64 AfterLoss = FMath::Max<int64>(0, Debit) * 9 / 10;
        return bWild ? AfterLoss / 5 : AfterLoss;
    }

    int64 StorageDestroyedDebit(int32 Type, int32 Resource, int64 Balance, bool bSourceMapRoom3)
    {
        const int64 SafeBalance = FMath::Max<int64>(0, Balance);
        int64 Debit = Type == 14 ? FMath::Min<int64>(SafeBalance / 10, 10000000)
            : FMath::Min<int64>(SafeBalance * 4 / 100, 4000000);
        // MapRoomManager can retain MR3 while the account visits Inferno.
        // Use the source mode captured for this battle, not the displayed map.
        // In other modes the Magma limiter rounds up after the percentage cap.
        if (Resource == 3 && !bSourceMapRoom3) Debit = Debit / 2 + Debit % 2;
        return Debit;
    }
}

void FBYMSimulation::FImpl::InfernoMapLootBuilding(FBattle& Battle, FYard& Defender,
    FBuilding& Target, double PreviousHP, double LootMultiplier)
{
    CarnageLootBuilding(Battle, Defender, Target, PreviousHP, LootMultiplier);
    if ((Battle.InfernoMapKind != 1 && Battle.InfernoMapKind != 2)
        || !Defender.bInferno || !Target.bInferno || Battle.Defender != Defender.Id
        || FindBuilding(Defender, Target.Id) != &Target || !FMath::IsFinite(PreviousHP)
        || !FMath::IsFinite(Target.HP) || PreviousHP <= 0 || Target.HP < 0 || Target.HP >= PreviousHP
        || !FMath::IsFinite(LootMultiplier) || LootMultiplier <= 0) return;
    FYard* Attacker = FindYard(Battle.Attacker);
    if (!Attacker || !Attacker->bInferno || Attacker->OwnerId.IsEmpty()
        || OwnedInferno(*Attacker) != Attacker || Attacker == &Defender) return;
    const bool bCollector = Target.Type >= 1 && Target.Type <= 4;
    const bool bStorage = Target.Type == 6 || Target.Type == 14;
    if (!bCollector && !bStorage) return;

    auto Credit = [&](int32 Resource, int64 Amount)
    {
        if (Amount <= 0) return;
        const int64 BonusAmount = BYMInfernoMapLoot::Bonus(Amount, Battle.InfernoLootAttackerLevel);
        const int64 Room = FMath::Max<int64>(0, InfernoCapacity(*Attacker, Resource) - Attacker->Resource[Resource]);
        const int64 Accepted = FMath::Min(BonusAmount, Room);
        if (Accepted <= 0) return;
        Attacker->Resource[Resource] += Accepted;
        Battle.InfernoMapLoot[Resource] += Accepted;
        // XP is settled once by FinishInfernoMapBattle, matching the source's
        // BASE.Process return-home award. No primary-account wallet/RP/XP here.
    };

    if (Target.HP <= 0)
    {
        if (Battle.InfernoLootDestroyed.Contains(Target.Id)) return;
        Battle.InfernoLootDestroyed.Add(Target.Id);
        // BFOUNDATION invokes Destroyed before its surviving-hit Loot branch.
        // A fatal hit must never earn both a strike and destruction payout.
        if (bCollector)
        {
            const int64 Debit = static_cast<int64>(FMath::Clamp(std::floor(Target.Stored), 0., ResourceLimit));
            Target.Stored = FMath::Max(0., Target.Stored - static_cast<double>(Debit));
        if(Target.Stored<=0)Battle.InfernoLootExhausted.Add(Target.Id);
            Credit(Target.Type - 1, Debit);
        }
        else
        {
            for (int32 Resource = 0; Resource < 4; ++Resource)
            {
                const int64 Debit = BYMInfernoMapLoot::StorageDestroyedDebit(Target.Type, Resource, Defender.Resource[Resource], Battle.bSourceMapRoom3);
                Defender.Resource[Resource] -= Debit;
                // Destruction calls ATTACK.Loot directly: no 90% conversion
                // and no wmattack /5 penalty on this separate award.
                Credit(Resource, Debit);
            }
        }
        return;
    }

    // The caller supplies a relative creature multiplier: ordinary=1,
    // targetGroup3=4. MonsterBase starts at .5 and CreepBase adds 1.5 for
    // resource hunters. A non-monster DummyTarget impact supplies relative2.
    const int64 Pressure = static_cast<int64>(FMath::Clamp(
        std::floor((PreviousHP - Target.HP) * .5 * LootMultiplier), 0., ResourceLimit));
    if (Pressure <= 0) return;
    if (bCollector)
    {
        const int64 Debit = FMath::Min(Pressure, static_cast<int64>(FMath::Clamp(std::floor(Target.Stored), 0., ResourceLimit)));
        Target.Stored = FMath::Max(0., Target.Stored - static_cast<double>(Debit));
        if(Target.Stored<=0)Battle.InfernoLootExhausted.Add(Target.Id);
        // A main Inferno collector owns its stored resource separately. Only
        // outpost collectors also debit the bank; this map has no outposts.
        Credit(Target.Type - 1, Debit);
    }
    else
    {
        TArray<int32> Available;
        // Original random selection considers every positive defender bank,
        // even if that resource cannot fit in the attacker's storage.
        for (int32 Resource = 0; Resource < 4; ++Resource)
            if (Defender.Resource[Resource] > 0) Available.Add(Resource);
        if (Available.IsEmpty()) return;
        Battle.InfernoLootSeed = Battle.InfernoLootSeed * 1664525u + 1013904223u;
        const int32 Resource = Available[static_cast<int32>(Battle.InfernoLootSeed % static_cast<uint32>(Available.Num()))];
        const int64 Debit = FMath::Min(Pressure, Defender.Resource[Resource]);
        Defender.Resource[Resource] -= Debit;
        // Debit is independent of accepted credit, as in BSTORAGE followed by
        // ATTACK.Loot. Full attacker storage does not protect the defender bank.
        Credit(Resource, BYMInfernoMapLoot::StorageStrikeCredit(Debit, Battle.InfernoMapKind == 1));
    }
}
