struct FMissionDefinition
{
    FString Id, Unlock, MonsterType, WeaponType;
    int32 Order=0, MonsterCount=0, WeaponLevel=0;
    bool bInferno=false;
    TArray<FString> Prerequisites;
    TMap<FString,int64> Rules;
    int64 Reward[4]={0,0,0,0};
};
TArray<FMissionDefinition> Missions;
TMap<FString,int32> MissionIndices;
TSet<FString> MissionStatKeys;
bool LoadMissionRules(FString& Error);
void RefreshMissions(FYard& Y) const;
bool MissionRequirementsMet(const FYard& Y,const FMissionDefinition& D) const;
bool MissionVisible(const FYard& Y,const FMissionDefinition& D) const;
FObject MissionQuote(const FYard& Y,const FMissionDefinition& D) const;
FString MissionWeaponReason(const FYard& Y,const FMissionDefinition& D) const;
FObject MissionsJSON(const FYard& Y) const;
void WriteMissions(const FYard& Y,const FObject& O) const;
bool ReadMissions(FYard& Y,const FObject& O,FString& Error) const;
bool ValidateMissions(FYard& Y,FString& Error) const;
bool ValidateMissionGiftStock(FString& Error) const;
int32 OwnedMonsterLevel(const FYard& Y,const FString& Type) const;
void RecordMissionBank(FYard& Y,double Attempted) const;
void RecordMissionJuice(FYard& Y,const TMap<FString,int32>& Counts) const;
FString ClaimMission(FYard& Y,const FObject& P);
bool ClaimBotMission(FYard& Y);
