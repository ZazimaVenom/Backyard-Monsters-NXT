// Original POD shop purchase and effect. Included once after the shared store rules.
int32 FBYMSimulation::FImpl::ProductionMultiplierAt(const FYard& Y, double At) const
{
    return Y.ProductionOverdriveExpires > At ? 2 : 1;
}

FString FBYMSimulation::FImpl::ProductionOverdriveReason(const FYard& Y) const
{
    if (Y.bInferno) return TEXT("Production Overdrive is not an Inferno shop product.");
    const FString StoreError = StoreReason(Y);
    if (!StoreError.IsEmpty()) return StoreError;
    if (Y.StorePurchaseRevision >= 1000000000) return TEXT("This yard cannot accept another store purchase.");
    if (ProductionMultiplierAt(Y, Now) > 1) return TEXT("Production Overdrive is already active.");
    if (Y.Shiny < BYMStoreRules::ProductionOverdrivePrice) return TEXT("Not enough Shiny.");
    return FString();
}

FObject FBYMSimulation::FImpl::ProductionOverdriveProduct(const FYard& Y) const
{
    FObject Product = Obj(); const FString Reason = ProductionOverdriveReason(Y);
    Product->SetStringField(TEXT("code"), TEXT("POD")); Product->SetStringField(TEXT("kind"), TEXT("production"));
    Product->SetNumberField(TEXT("price"), BYMStoreRules::ProductionOverdrivePrice);
    Product->SetNumberField(TEXT("revision"), Y.StorePurchaseRevision);
    Product->SetNumberField(TEXT("multiplier"), 2); Product->SetNumberField(TEXT("durationSeconds"), BYMStoreRules::ProductionOverdriveDuration);
    Product->SetNumberField(TEXT("expiresAt"), Y.ProductionOverdriveExpires);
    Product->SetBoolField(TEXT("active"), ProductionMultiplierAt(Y, Now) > 1);
    Product->SetBoolField(TEXT("canBuy"), Reason.IsEmpty()); Product->SetStringField(TEXT("reason"), Reason);
    return Product;
}

FString FBYMSimulation::FImpl::BuyProductionOverdrive(FYard& Y, const FObject& Params)
{
    int32 Revision = -1, MaxPrice = -1;
    if (!Integer(Params, TEXT("revision"), 0, 1000000000, Revision) || Revision != Y.StorePurchaseRevision
        || !Integer(Params, TEXT("maxPrice"), 0, 1000000000, MaxPrice))
        return Reply(false, TEXT("That store quote has changed. Review it before purchasing."));
    const FString Reason = ProductionOverdriveReason(Y);
    if (!Reason.IsEmpty()) return Reply(false, Reason);
    if (MaxPrice < BYMStoreRules::ProductionOverdrivePrice)
        return Reply(false, TEXT("The current price exceeds your displayed quote. Review it before purchasing."));
    // Execute has already settled collector and map income through Now. The
    // new expiry can never boost the time preceding this accepted purchase.
    Y.Shiny -= BYMStoreRules::ProductionOverdrivePrice; ++Y.StorePurchaseRevision;
    Y.ProductionOverdriveExpires = Now + BYMStoreRules::ProductionOverdriveDuration;
    return Reply(true, TEXT("Production Overdrive activated for twelve hours."));
}
