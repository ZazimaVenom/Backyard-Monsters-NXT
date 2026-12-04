    FVector2D CatapultBuildingCenter(const FBuilding& B) const;
    double CatapultSpeed(const FTroop& T, double At) const { return (T.PuttyUntil>At?T.PuttySpeed:1.)*T.ChampionAuraSpeed*StoreMonsterSpeed(T,At); }
    double CatapultDamage(const FTroop& T,double Damage,double Clock) const { return Damage*(T.PuttyUntil>Clock?1.-T.PuttyArmor:1.)*(1.-T.ChampionAuraArmor)*(1.-StoreMonsterArmor(T,Clock)); }
    double CatapultBuildingDamage(const FBuilding& B,const BYMCatapultRules::FAmmo& Ammo,double Multiplier) const;
    void CatapultOrder(FCatapultSalvo& S) const;
    FObject CatapultJSON(const FBattle& B) const;
    FString ExecuteCatapult(FYard& Actor,const FString& Op,const FObject& Params);
    void TickCatapult(FBattle& B,FYard& Yard);
    bool CatapultPending(const FBattle& B) const;
    bool CatapultKeepsBattle(const FBattle& B) const;
    void BotCatapult(FYard& Y,FBattle& B);
    void WriteCatapultTroop(const FTroop& T,const FObject& Out,double Clock) const;
    void WriteCatapult(const FBattle& B,const FObject& Out,bool bSave) const;
    bool ReadCatapult(FBattle& B,const FObject& In,FString& Error) const;
