// Host-owned timed store purchases. Cosmetic definitions cannot set effects.
bool StoreBoostActive(const FYard& Y, const FString& Code, double At) const;
double StoreBoostExpiry(const FYard& Y, const FString& Code) const;
double StoreBuildDuration(const FYard& Y, double Seconds) const;
FString StoreBoostReason(const FYard& Y, int32 Index) const;
FObject StoreBoostProduct(const FYard& Y, int32 Index) const;
FString BuyStoreBoost(FYard& Y, const FObject& Params);
void AppendStoreBoostSnapshot(const FYard& Y, const FObject& Shop, FArray& Products) const;
FString ShieldConsentReason(const FYard& Y, const FBattle& Battle, const FObject& Params) const;
bool ReadShieldConsent(const FYard& Y, const FObject& Params, double& Accepted) const;
void BreakAttackProtection(FYard& Y, FBattle& Battle);
void BotStoreBoosts(FYard& Y);
