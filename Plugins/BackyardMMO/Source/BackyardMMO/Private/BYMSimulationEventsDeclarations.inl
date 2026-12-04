// Personal calendar-event progress is host owned and never stored in an account file.
struct FCarnageCamp
{
    int32 Generation = 1;
    double FirstAttackAt = 0.;
    FObject Mutable;
};
struct FCarnageProgress
{
    double RunStart = 0., RunEnd = 0.;
    int32 Completed = 0;
    bool bClosed = false, bEverStarted = false, bEnrolled = false, bVorgUnblocked = false, bVorgUnlocked = false;
    TMap<int32, FCarnageCamp> Camps;
};
TMap<FString, FCarnageProgress> CarnageProgress;
TMap<FString, FYard> CarnageYards;
TMap<int32, FObject> CarnageTemplates;
TMap<FString, uint64> CarnagePreviewOrder;
uint64 CarnagePreviewSerial = 0;
bool LoadCarnageRules(FString& Error);
void RefreshCarnage(FYard& Owner);
bool CarnageVorgAvailable(const FYard& Owner) const;
bool IsCarnageYard(const FString& Id) const;
FString CarnageYardId(const FString& Owner, double Run, int32 Stage) const;
FYard CreateCarnageYard(const FYard& Owner, double Run, int32 Stage) const;
bool EnsureCarnageYard(const FYard& Owner, int32 Stage, FString& Error);
bool ResolveCarnageView(const FYard& Owner, FString& View, FString& Error);
void TrimCarnagePreviews(const FString& Protected);
FString CarnageGate(const FYard& Owner) const;
FString CarnageScoutReason(const FYard& Owner, int32 Stage) const;
FString CarnageAttackReason(const FYard& Owner, int32 Stage) const;
FObject CarnageEventsJSON(const FYard& Owner) const;
bool ExecuteCarnage(FYard& Owner, const FString& Op, const FObject& P, FString& Result);
bool CarnageBattleActive(const FBattle& Battle) const;
bool FinishCarnageBattle(FBattle& Battle, FYard& Attacker, FYard& Defender, bool bContested, const FString& Reason);
void CarnageLootBuilding(FBattle& Battle, FYard& Defender, FBuilding& Building, double PreviousHP, double LootMultiplier = 1.);
bool BotCarnageAction(FYard& Owner);
FObject CarnageMutableJSON(const FYard& Yard) const;
bool ReadCarnageMutable(FYard& Yard, const FObject& State, FString& Error) const;
FObject CarnageSaveJSON() const;
bool ReadCarnageSave(const FObject& Saved, FString& Error);
void WriteCarnageBattle(const FBattle& Battle, const FObject& Saved) const;
bool ReadCarnageBattle(FBattle& Battle, const FObject& Saved, FString& Error) const;
bool ValidateCarnageBattle(const FBattle& Battle, FString& Error) const;
bool ValidateCarnageAssociations(FString& Error) const;
void ResetCarnageOwner(const FString& Owner);
