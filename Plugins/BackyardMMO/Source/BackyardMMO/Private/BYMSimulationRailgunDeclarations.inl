    bool LoadRailgunRules(FString& Error);
    FObject RailgunJSON(int32 Level, double HP = -1.) const;
    bool TickRailgun(FBattle& Battle, FYard& Yard, FBuilding& Building, double Step);
    void FireRailgun(FBattle& Battle, FBuilding& Building, FTroop& Target);
    bool BotRailgunAction(FYard& Yard);
    void WriteRailguns(const FBattle& Battle, const FObject& Out) const;
    bool ReadRailguns(FBattle& Battle, const FObject& In, FString& Error) const;
