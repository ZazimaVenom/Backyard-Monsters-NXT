// Optional schema-5 state, owned by the authenticated home yard.
struct FLabJob
{
    FString Id, Type, Building;
    int32 TargetLevel = 0;
    int64 PuttyPaid = 0;
    double StartedAt = 0, ReadyAt = 0;
};
TMap<FString, int32> MonsterPowers;
FLabJob LabResearch;
int32 LabRevision = 0;
