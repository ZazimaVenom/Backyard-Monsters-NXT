// Included inside FBYMSimulation::FImpl. These are selected-building Store
// shortcuts, independent of the ordinary General Store purchase gate.
const FMonsterJob* SelectMonsterSpeedupJob(const FYard& Y, const FBuilding& B, const FString& Kind) const;
FString MonsterSpeedupReason(const FYard& Y, const FBuilding& B, const FString& Kind, const FString& Code) const;
FObject MonsterSpeedupOptions(const FYard& Y, const FBuilding& B) const;
FString BuyMonsterSpeedup(FYard& Y, const FObject& Params);
void CompleteMonsterJobs(FYard& Y, double At);
