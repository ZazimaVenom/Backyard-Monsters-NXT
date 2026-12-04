    struct FRailgunState
    {
        int32 Level = 1, FireTicks = BYMRailgunRules::RateTicks, AimFrame = 0;
        double Accumulator = 0;
        FString Target;
        bool bHasTargets = false;
    };
