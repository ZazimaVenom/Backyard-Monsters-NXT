// Optional schema-5 extension. Reserved creatures are no longer in Army/Garrison.
struct FJuicerJourney
{
    FString Id, Type, Building;
    int32 Level = 1;
    double StartedAt = 0, ArrivalAt = 0;
    TArray<BYMWorkerMovement::FRoutePoint> Route;
};
struct FJuicerActivity
{
    BYMBuildingAnimation::FJuicerClock Clock;
    double LastArrivalAt = 0;
    int32 Sequence = 0;
};
TArray<FJuicerJourney> JuicerJourneys;
TArray<FObject> JuicerEffects;
TMap<FString, FJuicerActivity> JuicerActivity;
