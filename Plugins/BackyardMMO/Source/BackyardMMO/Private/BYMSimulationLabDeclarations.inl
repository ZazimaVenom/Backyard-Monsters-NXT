struct FLabPowerDefinition
{
    FString Type;
    int32 Order = 0;
    int32 Putty[3] = {0, 0, 0};
    int32 Seconds[3] = {0, 0, 0};
};
TArray<FLabPowerDefinition> LabPowers;
bool LoadLabRules(FString& Error);
const FLabPowerDefinition* LabPower(const FString& Type) const;
const FBuilding* MonsterLab(const FYard& Y) const;
FString LabAccessReason(const FYard& Y) const;
FString LabResearchReason(const FYard& Y, const FLabPowerDefinition& D, int32 Target, bool bInstant) const;
int32 LabInstantPrice(const FLabPowerDefinition& D, int32 Target) const;
int32 LabFinishPrice(const FYard& Y) const;
int64 LabRefund(const FYard& Y) const;
FObject LabJSON(const FYard& Y) const;
FString ExecuteLab(FYard& Y, const FString& Op, const FObject& P);
void AdvanceLab(FYard& Y, double At) const;
bool LabBotDecision(FYard& Y);
void WriteLab(const FYard& Y, const FObject& O) const;
bool ReadLab(FYard& Y, const FObject& O, FString& Error) const;
