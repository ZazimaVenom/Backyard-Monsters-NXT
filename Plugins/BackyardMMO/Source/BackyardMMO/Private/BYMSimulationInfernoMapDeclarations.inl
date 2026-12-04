// Post-Descent neighbour map. Personal wild camps never become owned territory.
struct FInfernoWildState
{
    FString Owner;
    int32 TemplateId = 0, Generation = 1;
    double DestroyedAt = 0;
    uint64 LastPreviewOrder = 0; // Transient actual scout/snapshot use; never saved.
    FObject Mutable;
};
struct FInfernoNeighbourState
{
    TSet<FString> Neighbours;
    TMap<FString, int32> AttacksTo, Retaliations, AttacksToday;
    TMap<FString, double> LastAttackAt, LinkedAt;
    double NextRefresh = 0, LastRefreshAt = 0, LastActiveAt = 0;
    bool bActivityKnown = false; // Migration grace is not a historical last-seen observation.
};
TMap<FString, FYard> InfernoWildYards; // At most one idle preview per owner; active battles are pinned.
TMap<FString, FInfernoWildState> InfernoWildStates; // Sparse damage and remaining stock, at most 21 per owner.
TMap<FString, FInfernoNeighbourState> InfernoNeighbourStates;
TMap<int32, FObject> InfernoWildTemplates;
FObject InfernoMapRules;
bool LoadInfernoMapRules(FString& Error);
int32 InfernoMapLevel(const FYard& Owner) const;
int32 InfernoMapBand(const FYard& Owner) const;
FString InfernoWildId(const FString& Owner, int32 TemplateId) const;
FYard CreateInfernoWild(const FYard& Owner, int32 TemplateId) const;
FObject InfernoWildMutableJSON(const FYard& Yard) const;
bool ReadInfernoWildMutable(FYard& Yard, const FObject& Mutable, FString& Error) const;
bool EnsureInfernoWild(const FYard& Owner, const FString& Id, FString& Error);
void RefreshInfernoNeighbours(const FYard& Owner);
bool InfernoMapNeighbourEligible(const FYard& Owner, const FYard& Other) const;
FString InfernoMapGate(const FYard& Owner) const;
FString InfernoMapScoutReason(const FYard& Owner, const FString& Target) const;
FString InfernoMapAttackReason(const FYard& Owner, const FString& Target) const;
FObject InfernoMapJSON(const FYard& Owner);
bool ExecuteInfernoMap(FYard& Owner, const FString& Op, const FObject& Params, FString& Result);
FString InfernoBotRaidTarget(const FYard& Owner);
bool FinishInfernoMapBattle(FBattle& Battle, FYard& Attacker, FYard& Defender, bool bContested, bool bWon, const FString& Reason);
void InfernoMapLootBuilding(FBattle& Battle, FYard& Defender, FBuilding& Target, double PreviousHP, double LootMultiplier = 1.);
FObject InfernoMapSaveJSON() const;
bool ReadInfernoMapSave(const FObject& Saved, FString& Error);
void WriteInfernoMapBattle(const FBattle& Battle, const FObject& Object) const;
bool ReadInfernoMapBattle(FBattle& Battle, const FObject& Object, FString& Error) const;
bool ValidateInfernoMapBattle(const FBattle& Battle, FString& Error) const;

void ResetInfernoMapOwner(const FString& OwnerId);
bool InfernoAccountBusy(const FString& OwnerId) const;
bool ValidateInfernoMapAssociations(FString& Error) const;

#include "BYMSimulationInfernoNeighboursDeclarations.inl"

uint64 InfernoPreviewOrder = 0;
void TouchInfernoWildPreview(const FString& Id);
void TrimInfernoWildCache(const FString& ProtectedId);
