// Original pre-MR3 wmattack loot for personal Creature Carnage yards.
// Uses shared source percentage/bonus rules; stock remains depleted across attempts.
void FBYMSimulation::FImpl::CarnageLootBuilding(FBattle& Battle, FYard& Defender,
    FBuilding& Target, double PreviousHP, double LootMultiplier)
{
    if ((!Battle.CarnageStage || !CarnageBattleActive(Battle))
        || Defender.bInferno || Target.bInferno || Battle.Defender != Defender.Id
        || FindBuilding(Defender, Target.Id) != &Target || !FMath::IsFinite(PreviousHP)
        || !FMath::IsFinite(Target.HP) || PreviousHP <= 0 || Target.HP < 0 || Target.HP >= PreviousHP
        || !FMath::IsFinite(LootMultiplier) || LootMultiplier <= 0) return;
    FYard* Attacker = FindYard(Battle.Attacker);
    if (!Attacker || Attacker->bInferno || !Attacker->OwnerId.IsEmpty()
        || Defender.OwnerId != Attacker->Id || Attacker == &Defender) return;
    const bool bCollector = Target.Type >= 1 && Target.Type <= 4;
    const bool bStorage = Target.Type == 6 || Target.Type == 14;
    if (!bCollector && !bStorage) return;

    auto Credit = [&](int32 Resource, int64 Amount)
    {
        if (Amount <= 0) return;
        const int64 BonusAmount = BYMInfernoMapLoot::Bonus(Amount, Battle.CarnageLootLevel);
        const int64 Room = FMath::Max<int64>(0, Storage(*Attacker) - Attacker->Resource[Resource]);
        const int64 Accepted = FMath::Min(BonusAmount, Room);
        if (Accepted <= 0) return;
        Attacker->Resource[Resource] += Accepted;
        Battle.CarnageLoot[Resource] += Accepted;
        // Settle actual-loot XP once when this personal event battle ends.
    };

    if (Target.HP <= 0)
    {
        if (Battle.CarnageLootDestroyed.Contains(Target.Id)) return;
        Battle.CarnageLootDestroyed.Add(Target.Id);
        // BFOUNDATION invokes Destroyed before its surviving-hit Loot branch.
        // A fatal hit must never earn both a strike and destruction payout.
        if (bCollector)
        {
            const int64 Debit = static_cast<int64>(FMath::Clamp(std::floor(Target.Stored), 0., ResourceLimit));
            Target.Stored = FMath::Max(0., Target.Stored - static_cast<double>(Debit));
        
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
        
        // Authored event collectors own their stored stock separately.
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
        Battle.CarnageLootSeed = Battle.CarnageLootSeed * 1664525u + 1013904223u;
        const int32 Resource = Available[static_cast<int32>(Battle.CarnageLootSeed % static_cast<uint32>(Available.Num()))];
        const int64 Debit = FMath::Min(Pressure, Defender.Resource[Resource]);
        Defender.Resource[Resource] -= Debit;
        // Debit is independent of accepted credit, as in BSTORAGE followed by
        // ATTACK.Loot. Full attacker storage does not protect the defender bank.
        Credit(Resource, BYMInfernoMapLoot::StorageStrikeCredit(Debit, true));
    }
}
