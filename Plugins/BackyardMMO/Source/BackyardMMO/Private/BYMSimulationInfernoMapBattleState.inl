int32 InfernoMapKind = 0; // 1 recurring personal wild camp; 2 owned-Inferno PvP.
int32 InfernoWildTemplate = 0, InfernoWildGeneration = 0;
FString InfernoAttackerOwner, InfernoDefenderOwner;
bool bInfernoRetaliation = false;
int64 InfernoMapLoot[4] = {0, 0, 0, 0};
uint32 InfernoLootSeed = 1;
int32 InfernoLootAttackerLevel = 0;
TSet<FString> InfernoLootDestroyed;
