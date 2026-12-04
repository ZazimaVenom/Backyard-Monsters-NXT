const FYard* StoreCombatOwner(const FBattle& B, bool bDefending) const;
int32 StoreCombatMask(const FYard& Owner, double At) const;
void RefreshStoreCombatTroop(FTroop& T, const FBattle& B, bool bDefending) const;
void RefreshStoreCombat(FBattle& B) const;
double StoreMonsterDamage(const FTroop& T, double At) const;
double StoreMonsterSpeed(const FTroop& T, double At) const;
double StoreMonsterArmor(const FTroop& T, double At) const;
double StoreTowerDamage(const FBattle& B, int32 BuildingType, double At) const;
void WriteStoreCombatView(const FBattle& B, const FObject& Out, double At) const;
