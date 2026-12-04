// Included inside FBYMSimulation::FImpl.
struct FDecorationProduct
{
    int32 Type = 0, Price = 0, Limit = 0;
    FString Name, Texture, MenuTexture, Category;
};
TArray<FDecorationProduct> DecorationProducts;
bool LoadEconomyRules(FString& Error);
void InitializeEconomy(FYard& Y, bool bLegacy);
bool ReadEconomy(FYard& Y, const FObject& Source, FString& Error);
void WriteEconomy(const FYard& Y, const FObject& Object) const;
FObject EconomySnapshot(const FYard& Y, bool bPrivate) const;
void AdvanceEconomy(FYard& Y, double End);
double EconomyNextBoundary(const FYard& Y, double Cursor, double End) const;
bool HandlesEconomyCommand(const FString& Op) const;
FString ExecuteEconomy(FYard& Y, const FString& Op, const FObject& Params);
bool HasMushroomTask(const FYard& Y, const FString& Id) const;
int32 YardWidth(const FYard& Y) const;
int32 YardHeight(const FYard& Y) const;
int32 YardMinX(const FYard& Y) const;
int32 YardMinY(const FYard& Y) const;
bool EconomyFits(const FYard& Y, double X, double PosY, double Size, const FString& Ignore = FString()) const;
bool SpawnMushroom(FYard& Y, bool bInitial);
FString StoreReason(const FYard& Y) const;
FString MushroomClearReason(const FYard& Y) const;
FString BuildingSpeedupReason(const FYard& Y, const FBuilding& B, const FString& Code) const;
FObject BuildingSpeedupOptions(const FYard& Y, const FBuilding& B) const;


struct FConsumableQuote
{
    FString Code, Reason;
    int32 Resource = -1, Tier = -1, Price = 0;
    int64 Quantity = 0, Experience = 0, Capacity = 0;
};
bool ConsumableQuote(const FYard& Y, const FString& Code, FConsumableQuote& Quote) const;
FObject ConsumableProduct(const FYard& Y, const FConsumableQuote& Quote) const;
int32 HatcheryRateAt(const FYard& Y, double At) const;
double HatcheryRateExpiry(const FYard& Y, double At) const;
double HatcheryWallSeconds(const FYard& Y, double Work, double From) const;

struct FInstantRepairQuote
{
    FString Reason, Key;
    int32 Price = 0, RepairCount = 0, DamagedCount = 0, LongRepairCount = 0;
    double Remaining = 0, BillableSeconds = 0, MissingHealth = 0;
};
FInstantRepairQuote InstantRepairQuote(const FYard& Y) const;
FObject InstantRepairProduct(const FYard& Y) const;
FString BuyInstantRepair(FYard& Y, const FObject& Params);
FString StartAllRepairsReason(const FYard& Y) const;
FString StartAllRepairs(FYard& Y);
int32 ProductionMultiplierAt(const FYard& Y, double At) const;
FString ProductionOverdriveReason(const FYard& Y) const;
FObject ProductionOverdriveProduct(const FYard& Y) const;
FString BuyProductionOverdrive(FYard& Y, const FObject& Params);

#include "BYMSimulationStoreBoostDeclarations.inl"
#include "BYMSimulationMonsterSpeedupDeclarations.inl"
