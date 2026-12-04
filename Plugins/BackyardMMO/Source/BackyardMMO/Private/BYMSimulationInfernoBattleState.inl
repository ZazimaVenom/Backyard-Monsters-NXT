// Included inside FBattle. Zero is an existing ordinary/World Map battle.
int32 InfernoKind = 0; // 1: Moloch Descent; 2: Cavern emergence defense.
int32 InfernoStage = 0;
FString InfernoOwner;
bool bInfernoHallAliveAtStart = false;
double InfernoWaveStrength = 1.;
int32 InfernoWaveLevel = 0;
int64 InfernoWavePoints = 0;
struct FInfernoHousingState
{
    double ReleaseRemaining = 30. / 40.;
    double TargetRefreshRemaining = 10. / 40.;
    TArray<FString> Targets, AirTargets;
    TMap<FString, int32> Residents;
};
TMap<FString, FInfernoHousingState> InfernoHousing;
