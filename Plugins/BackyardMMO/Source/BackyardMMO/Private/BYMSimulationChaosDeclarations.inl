struct FChaosCost
{
    double RawCost[4] = {0, 0, 0, 0};
    int64 Cost[4] = {0, 0, 0, 0};
    int32 Seconds = 0;
};
struct FChaosLevel
{
    double Range = 0, Duration = 0, Damage = 0, Durability = 0, LootRate = 0;
    FChaosCost Research, Production;
};
struct FChaosDefinition
{
    FString Id, Name, Description, Tooltip, Image, Icon;
    FChaosLevel Levels[10];
};
TArray<FChaosDefinition> ChaosWeapons;
bool LoadChaosRules(FString& Error);
const FChaosDefinition* ChaosWeapon(const FString& Type) const;
int32 ChaosLevel(const FYard& Y, const FString& Type) const;
const FBuilding* ChaosBuilding(const FYard& Y, bool bResearch) const;
FString ChaosAccessReason(const FYard& Y, bool bResearch) const;
FString ChaosActionReason(const FYard& Y, const FChaosDefinition& D, int32 Target, bool bResearch, int32 Mode) const;
FString ChaosBuildingBusyReason(const FYard& Y, const FBuilding& B) const;
bool ChaosJobRunning(const FYard& Y, const FYard::FChaosJob& J) const;
int32 ChaosTimePrice(double Seconds) const;
int32 ChaosResourcePrice(const double* Costs) const;
int32 ChaosInstantPrice(const FChaosCost& C) const;
int32 ChaosMissingPrice(const FYard& Y, const FChaosCost& C) const;
int64 ChaosRefund(const FYard& Y, const FYard::FChaosJob& J, int32 Resource) const;
FObject ChaosJSON(const FYard& Y) const;
FObject ChaosJobJSON(const FYard& Y, bool bResearch) const;
FString ExecuteChaos(FYard& Y, const FString& Op, const FObject& P);
void CompleteChaosJob(FYard& Y, bool bResearch) const;
void AdvanceChaos(FYard& Y, double Elapsed) const;
double ChaosNextCompletion(const FYard& Y) const;
bool ChaosBotDecision(FYard& Y);
void WriteChaos(const FYard& Y, const FObject& O) const;
bool ReadChaos(FYard& Y, const FObject& O, FString& Error) const;
bool ValidateChaosAfterLoad(FString& Error) const;
