// MonsterBase.updateBuffs and its MonsterDust/BeastMode/HyperSpeed modifiers.
// Owner expiries are authoritative; transient copies avoid per-creature Store
// lookups in every source-clock movement/armor operation. A captured outpost or
// Stronghold uses the real account that owns it, never its synthetic yard ID.
const FYard* FBYMSimulation::FImpl::StoreCombatOwner(const FBattle& B, bool bDefending) const
{
    if (!bDefending) return FindYard(B.Attacker);
    if (const FMapCell* Cell = MapCells.Find(B.MapCellId))
        if (Cell->Kind != 101) return Yards.Find(Cell->Owner);
    return FindYard(B.Defender);
}

int32 FBYMSimulation::FImpl::StoreCombatMask(const FYard& Owner, double At) const
{
    if (Owner.bInferno) return 0;
    return (StoreBoostActive(Owner, TEXT("MOD"), At) ? 1 : 0)
        | (StoreBoostActive(Owner, TEXT("MDOD"), At) ? 2 : 0)
        | (StoreBoostActive(Owner, TEXT("MSOD"), At) ? 4 : 0);
}

void FBYMSimulation::FImpl::RefreshStoreCombatTroop(FTroop& T, const FBattle& B, bool bDefending) const
{
    const FYard* Owner = StoreCombatOwner(B, bDefending);
    if (Owner && Owner->bInferno) Owner = nullptr; // No Inferno MOD/MDOD/MSOD products.
    T.StoreDamageUntil = Owner ? StoreBoostExpiry(*Owner, TEXT("MOD")) : 0;
    T.StoreArmorUntil = Owner ? StoreBoostExpiry(*Owner, TEXT("MDOD")) : 0;
    T.StoreSpeedUntil = Owner ? StoreBoostExpiry(*Owner, TEXT("MSOD")) : 0;
}

void FBYMSimulation::FImpl::RefreshStoreCombat(FBattle& B) const
{
    for (FTroop& T : B.Troops) RefreshStoreCombatTroop(T, B, false);
    for (FBunkerDefender& T : B.Defenders) RefreshStoreCombatTroop(T, B, true);
}

double FBYMSimulation::FImpl::StoreMonsterDamage(const FTroop& T, double At) const
{ return T.StoreDamageUntil > At ? 1.25 : 1.; }

double FBYMSimulation::FImpl::StoreMonsterSpeed(const FTroop& T, double At) const
{ return T.StoreSpeedUntil > At ? 1.5 : 1.; }

double FBYMSimulation::FImpl::StoreMonsterArmor(const FTroop& T, double At) const
{ return T.StoreArmorUntil > At ? .3 : 0.; }

double FBYMSimulation::FImpl::StoreTowerDamage(const FBattle& B, int32 BuildingType, double At) const
{
    // These original Fire implementations explicitly read _towerOverdrive.
    // Bunkers22/128, BoobyTrap24, HeavyTrap117 and map cores138/139/140 do not.
    // BlackSpurtz137 inherits Spurtz136's Fire. This does not add or change
    // the existing native implementation of those specialist tower families.
    if (BuildingType != 20 && BuildingType != 21 && BuildingType != 23 && BuildingType != 25
        && BuildingType != 115 && BuildingType != 118 && BuildingType != 129 && BuildingType != 130
        && BuildingType != 132 && BuildingType != 136 && BuildingType != 137) return 1.;
    const FYard* Owner = StoreCombatOwner(B, true);
    return Owner && StoreBoostActive(*Owner, Owner->bInferno ? TEXT("TODI") : TEXT("TOD"), At) ? 1.25 : 1.;
}

void FBYMSimulation::FImpl::WriteStoreCombatView(const FBattle& B, const FObject& Out, double At) const
{
    const FYard* Attacker = StoreCombatOwner(B, false);
    const FYard* Defender = StoreCombatOwner(B, true);
    Out->SetNumberField(TEXT("attackerStoreCombatMask"), Attacker ? StoreCombatMask(*Attacker, At) : 0);
    Out->SetNumberField(TEXT("defenderStoreCombatMask"), Defender ? StoreCombatMask(*Defender, At) : 0);
    Out->SetBoolField(TEXT("defenderTowerBoost"), Defender && StoreBoostActive(*Defender, Defender->bInferno ? TEXT("TODI") : TEXT("TOD"), At));
}
