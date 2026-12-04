// Optional schema-5 extension. Readiness is latched; rewards are host-only.
TMap<FString,int32> MissionStates; // 1 ready, 2 claimed; absent means pending.
TMap<FString,int64> MissionStats;
TMap<FString,int32> MissionGrants; // Actual accepted monster count, keyed by claimed mission.
TMap<FString,int32> MissionGiftTotals; // Derived accepted-grant proof; never unlocks Locker.
bool bMissionsDirty = true;
