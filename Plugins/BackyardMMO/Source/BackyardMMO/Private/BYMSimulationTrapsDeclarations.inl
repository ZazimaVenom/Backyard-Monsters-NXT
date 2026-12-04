    struct FTrapDefinition
    {
        int32 Type = 0;
        double Damage = 0, TriggerRadius = 0, BlastRadius = 0, AirDamageScale = 0;
        TArray<FString> TriggerTypes;
    };
    TMap<int32, FTrapDefinition> Traps;
    bool LoadTrapRules(FString& Error);
    FObject TrapJSON(int32 Type, const TCHAR* State) const;
    void TickTraps(FBattle& Battle, FYard& Yard, double Step);
    bool BotTrapAction(FYard& Yard);
    void WriteTraps(const FBattle& Battle, const FObject& Out, bool bSave) const;
    bool ReadTraps(FBattle& Battle, const FObject& In, FString& Error) const;
    FString TrapRecycleReason(const FYard& Yard, const FBuilding& Building) const;
    void TrapRecycleRefund(const FYard& Yard, const FBuilding& Building, int64 (&Actual)[4], int64 (&Nominal)[4]) const;
    FObject PlacedTrapJSON(const FYard& Yard, const FBuilding& Building) const;
    FString ExecuteRecycleTrap(FYard& Yard, const FObject& Params);
