    FString BuildingRecycleReason(const FYard& Yard, const FBuilding& Building) const;
    int64 BuildingRecycleStorageAfter(const FYard& Yard, const FBuilding& Building) const;
    int32 BuildingRecycleHousingAfter(const FYard& Yard, const FBuilding& Building) const;
    // Lifetime is one immutable yard projection. Commit still recomputes the
    // quote and all capacities directly from the live yard.
    struct FRecycleViewLimits
    {
        int64 Storage = 0;
        int32 Housing = 0;
        int64 Inferno[4] = {};
    };
    FObject BuildingRecycleQuote(const FYard& Yard, const FBuilding& Building, const FRecycleViewLimits* Limits = nullptr) const;
    FObject BuildingRecycleJSON(const FYard& Yard, const FBuilding& Building, const FRecycleViewLimits& Limits) const;
    FString ExecuteRecycleBuilding(FYard& Yard, const FObject& Params);
