struct FChampion
{
    FString Id, Type, Name;
    int32 Level = 1, Feeds = 0, Bonus = 0;
    double HP = 1, FeedReadyAt = 0, LastAdvance = 0, HealAccumulator = 0;
    bool bFrozen = false;
};
