// Included inside FImpl. Secondary yards are deliberately outside Yards.
TMap<int32, FBuildingDef> InfernoBuildings;
TMap<FString, FYard> InfernoYards; // Key: authenticated surface owner.
TMap<FString, FYard> InfernoSites; // One current, persistent Descent camp per owner.
TMap<FString, FYard> InfernoRaiders; // Synthetic attackers of actual emergence battles.
TMap<int32, FObject> InfernoTemplates;
FObject InfernoRules;
FString InfernoYardId(const FString& OwnerId) const;
const FYard* OwnedInferno(const FYard& Owner) const;
FYard* OwnedInferno(FYard& Owner);
int64 InfernoBalance(const FYard& Owner, int32 Resource) const;
int64 InfernoCapacity(const FYard& Owner, int32 Resource) const;
bool InfernoUnlocked(const FYard& Owner) const;
int32 UnderHallLevel(const FYard& Owner) const;
void AddInfernoResource(FYard& Owner, int32 Resource, int64 Delta);
bool LoadInfernoRules(FString& Error);
FObject InfernoOwnerStateJSON(const FYard& Owner) const;
bool ReadInfernoOwnerState(FYard& Owner, const FObject& Object, FString& Error);
FObject InfernoStatusJSON(const FYard& Owner) const;
FString InfernoEmergeReason(const FYard& Owner) const;
FString InfernoDescentReason(const FYard& Owner, int32 Stage, bool bInvade) const;
FYard CreateInfernoYard(const FYard& Owner);
FYard CreateInfernoSite(const FYard& Owner, int32 Stage) const;
bool EnsureInfernoSite(const FYard& Owner, int32 Stage, FString& Error);
bool ExecuteInferno(FYard& Owner, const FString& Op, const FObject& Params, FString& Result);
void TickInferno(FYard& Owner);
bool BotInfernoAction(FYard& Owner);
void BotInfernoDeploy(FYard& Owner);
bool FinishInfernoBattle(FBattle& Battle, FYard& Attacker, FYard& Defender, bool bContested);
void CleanupInfernoBattle(const FBattle& Battle);
FObject InfernoSaveJSON() const;
bool ReadInfernoSave(const FObject& Saved, FString& Error);
bool ValidateInfernoSaveAssociations(FString& Error) const;
void WriteInfernoBattle(const FBattle& Battle, const FObject& Object) const;
bool ReadInfernoBattle(FBattle& Battle, const FObject& Object, FString& Error) const;
bool ValidateInfernoBattle(const FBattle& Battle, FString& Error) const;
void TickInfernoHousing(FBattle& Battle, FYard& Yard, double Step);
void InitializeInfernoHousing(FBattle& Battle, const FYard& Yard);
void CleanupInfernoHousingResidents(FBattle& Battle, FYard& Yard);
void RemoveInfernoHousingDefender(FBattle& Battle, FYard& Yard, FBunkerDefender& Unit);
bool ReadInfernoHousingDefender(const FObject& Object, FBattle& Battle, const FYard& Yard, TSet<FString>& TroopIds, FString& Error);
void WriteInfernoHousing(const FBattle& Battle, const FObject& Object, bool bSave) const;
bool ReadInfernoHousing(FBattle& Battle, const FObject& Object, FString& Error) const;
