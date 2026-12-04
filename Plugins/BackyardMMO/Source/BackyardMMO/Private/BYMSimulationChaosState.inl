// Account-owned Chaos progression; absent on older .sav worlds means locked.
// Research and production have independent slots; the Factory holds one weapon.
struct FChaosJob
{
    FString Id, Type, Building;
    int32 TargetLevel = 0;
    int64 Paid[4] = {0, 0, 0, 0};
    double Remaining = 0, Seconds = 0, StartedAt = 0;
};
TMap<FString, int32> ChaosLevels;
FString ChaosStock, ChaosStockId;
FChaosJob ChaosResearch, ChaosProduction;
int32 ChaosRevision = 0;
