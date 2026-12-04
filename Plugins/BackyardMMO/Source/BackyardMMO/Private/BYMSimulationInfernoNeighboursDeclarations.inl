bool InfernoNeighbourPairHidden(const FString& OwnerId, const FString& OtherId) const;
bool InfernoNeighbourRecentOpponent(const FString& OwnerId, const FString& OtherId) const;
bool InfernoNeighbourKeep(const FYard& Owner, const FYard& Other) const;
double InfernoNeighbourActivityAt(const FYard& Owner) const;
void TouchInfernoNeighbourActivity(const FYard& Owner);
void RefreshInfernoNeighbourLinks(const FYard& Owner);
void RecordInfernoNeighbourAttack(const FYard& AttackerOwner, const FYard& DefenderOwner, bool bRetaliation);
