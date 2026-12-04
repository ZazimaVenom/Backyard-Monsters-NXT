    FString BuildingRecycleReason(const FYard& Yard, const FBuilding& Building) const;
    int64 BuildingRecycleStorageAfter(const FYard& Yard, const FBuilding& Building) const;
    int32 BuildingRecycleHousingAfter(const FYard& Yard, const FBuilding& Building) const;
    FObject BuildingRecycleQuote(const FYard& Yard, const FBuilding& Building) const;
    FObject BuildingRecycleJSON(const FYard& Yard, const FBuilding& Building) const;
    FString ExecuteRecycleBuilding(FYard& Yard, const FObject& Params);
