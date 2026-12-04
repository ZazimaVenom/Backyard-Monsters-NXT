// Original main-yard STORE products. Values are host constants; cosmetic data
// supplies labels/art only. See Docs/STORE_WARFARE_SOURCE_AUDIT.md.
bool FBYMSimulation::FImpl::StoreBoostActive(const FYard& Y, const FString& Code, double At) const
{ return StoreBoostExpiry(Y,Code) > At; }
double FBYMSimulation::FImpl::StoreBoostExpiry(const FYard& Y, const FString& Code) const
{
    // The two source product codes share a native effect slot, but an Inferno
    // purchase never borrows a surface owner's timer or exposes the wrong code.
    if (Code == TEXT("TODI")) return Y.bInferno ? Y.StoreBoostExpires[6] : 0.;
    if (Code == TEXT("TOD") && Y.bInferno) return 0.;
    const int32 I=BYMStoreBoostRules::Index(Code); return I == INDEX_NONE ? 0. : Y.StoreBoostExpires[I];
}
double FBYMSimulation::FImpl::StoreBuildDuration(const FYard& Y, double Seconds) const
{
    // A head start at job creation, never a running work-rate change.
    return BYMStoreBoostTiming::NewJobSeconds(Seconds,ConstructionMultiplier(),StoreBoostActive(Y,TEXT("BST"),Now));
}
FString FBYMSimulation::FImpl::StoreBoostReason(const FYard& Y, int32 I) const
{
    if (I < 0 || I >= 8) return TEXT("That store product is unavailable.");
    if (Y.bInferno && I >= 3 && I != 6) return TEXT("That boost is not an Inferno shop product.");
    const FString Error=StoreReason(Y); if (!Error.IsEmpty()) return Error;
    if (IsBeginnerRival(Y)) return TEXT("Beginner rivals keep their original low-level strength.");
    if (Y.StorePurchaseRevision >= 1000000000) return TEXT("This yard cannot accept another store purchase.");
    if (Y.StoreBoostExpires[I] > Now) return TEXT("This product is already active. Wait for it to expire before buying it again.");
    if (I < 3 && FMath::Max(Now,Y.ShieldUntil)+BYMStoreBoostRules::Durations[I] > Now+31536000.) return TEXT("This purchase would exceed the protection duration limit.");
    if (Y.Shiny < BYMStoreBoostRules::Prices[I]) return TEXT("Not enough Shiny.");
    return FString();
}
FObject FBYMSimulation::FImpl::StoreBoostProduct(const FYard& Y, int32 I) const
{
    FObject P=Obj(); const FString Error=StoreBoostReason(Y,I);
    P->SetStringField(TEXT("code"),Y.bInferno && I==6 ? TEXT("TODI") : BYMStoreBoostRules::Codes[I]); P->SetStringField(TEXT("kind"),I<3?TEXT("protection"):(I==7?TEXT("tools"):TEXT("combat")));
    P->SetNumberField(TEXT("price"),BYMStoreBoostRules::Prices[I]); P->SetNumberField(TEXT("revision"),Y.StorePurchaseRevision);
    P->SetNumberField(TEXT("durationSeconds"),BYMStoreBoostRules::Durations[I]); P->SetNumberField(TEXT("multiplier"),BYMStoreBoostRules::Multipliers[I]);
    P->SetNumberField(TEXT("expiresAt"),Y.StoreBoostExpires[I]); P->SetBoolField(TEXT("active"),Y.StoreBoostExpires[I]>Now);
    if (I<3) P->SetNumberField(TEXT("expectedShieldUntil"),Y.ShieldUntil);
    P->SetBoolField(TEXT("canBuy"),Error.IsEmpty()); P->SetStringField(TEXT("reason"),Error); return P;
}
FString FBYMSimulation::FImpl::BuyStoreBoost(FYard& Y, const FObject& P)
{
    const FString Code=Str(P,TEXT("code")); const int32 I=Code==TEXT("TODI") ? 6 : BYMStoreBoostRules::Index(Code);
    if (I==INDEX_NONE || (I==6 && ((Code==TEXT("TODI"))!=Y.bInferno))) return Reply(false,TEXT("Choose the Tower Overdrive for this yard."));
    int32 Revision=-1,MaxPrice=-1; double Expiry=-1,Shield=-1;
    if (!Integer(P,TEXT("revision"),0,1000000000,Revision) || Revision!=Y.StorePurchaseRevision || !Integer(P,TEXT("maxPrice"),0,1000000000,MaxPrice)
        || !P->TryGetNumberField(TEXT("expiresAt"),Expiry) || !FMath::IsFinite(Expiry) || Expiry!=Y.StoreBoostExpires[I]
        || (I<3 && (!P->TryGetNumberField(TEXT("expectedShieldUntil"),Shield) || !FMath::IsFinite(Shield) || Shield!=Y.ShieldUntil))) return Reply(false,TEXT("That store quote has changed. Review it before purchasing."));
    const FString Error=StoreBoostReason(Y,I); if (!Error.IsEmpty()) return Reply(false,Error);
    if (MaxPrice<BYMStoreBoostRules::Prices[I]) return Reply(false,TEXT("The current price exceeds your displayed quote. Review it before purchasing."));
    Y.Shiny-=BYMStoreBoostRules::Prices[I]; ++Y.StorePurchaseRevision; Y.StoreBoostExpires[I]=Now+BYMStoreBoostRules::Durations[I];
    if (I<3)
    {
        Y.ShieldUntil=FMath::Max(Now,Y.ShieldUntil)+BYMStoreBoostRules::Durations[I];
        if (const FMapPlayer* Player=MapPlayers.Find(Y.Id)) if (FMapCell* Cell=MapCells.Find(Player->HomeCell))
            if (Cell->Kind==101 && Cell->Owner==Y.Id && Cell->YardId==Y.Id) { Cell->ShieldUntil=Y.ShieldUntil; }
    }
    return Reply(true,I<3?TEXT("Protection extended. A successful hostile action ends all remaining protection."):(I==7?TEXT("Sharper Tools activated. New construction and upgrades receive a 20% head start."):TEXT("Combat boost activated.")));
}
void FBYMSimulation::FImpl::AppendStoreBoostSnapshot(const FYard& Y, const FObject& Shop, FArray& Products) const
{
    for (int32 I=0; I<8; ++I) if (!Y.bInferno || I<3 || I==6) Products.Add(MakeShared<FJsonValueObject>(StoreBoostProduct(Y,I)));
    FObject Combat=Obj(); const TCHAR* Fields[]={TEXT("damageMultiplier"),TEXT("damageTakenMultiplier"),TEXT("moveMultiplier"),TEXT("towerMultiplier")};
    for (int32 I=3; I<=6; ++I) { Combat->SetNumberField(Fields[I-3],Y.StoreBoostExpires[I]>Now?BYMStoreBoostRules::Multipliers[I]:1.); Combat->SetNumberField(FString(BYMStoreBoostRules::Codes[I])+TEXT("ExpiresAt"),Y.StoreBoostExpires[I]); }
    Combat->SetNumberField(TEXT("attackRateMultiplier"),Y.StoreBoostExpires[5]>Now?1.5:1.); Shop->SetObjectField(TEXT("combatBoosts"),Combat);
    FObject Tools=Obj(); Tools->SetBoolField(TEXT("active"),Y.StoreBoostExpires[7]>Now); Tools->SetNumberField(TEXT("expiresAt"),Y.StoreBoostExpires[7]); Tools->SetNumberField(TEXT("multiplier"),Y.StoreBoostExpires[7]>Now?.8:1.); Shop->SetObjectField(TEXT("tools"),Tools);
    FObject Protection=Obj(); Protection->SetNumberField(TEXT("shieldUntil"),Y.ShieldUntil); Protection->SetBoolField(TEXT("paidActive"),Y.ShieldUntil>Now&&(Y.StoreBoostExpires[0]>Now||Y.StoreBoostExpires[1]>Now||Y.StoreBoostExpires[2]>Now)); Shop->SetObjectField(TEXT("protection"),Protection);
}
bool FBYMSimulation::FImpl::ReadShieldConsent(const FYard& Y, const FObject& P, double& Accepted) const
{
    Accepted=0.;
    // Scout without consent is harmless; hostile commands still require it.
    if (!P->HasField(TEXT("acceptedShieldUntil"))) return true;
    double Value=-1;
    if (!P->TryGetNumberField(TEXT("acceptedShieldUntil"),Value) || !FMath::IsFinite(Value) || Value<0 || (Y.ShieldUntil>Now && Value!=Y.ShieldUntil)) return false;
    if (Y.ShieldUntil>Now) Accepted=Value;
    return true;
}
FString FBYMSimulation::FImpl::ShieldConsentReason(const FYard& Y, const FBattle& Battle, const FObject& P) const
{
    if (Y.ShieldUntil<=Now || Battle.ShieldConsentUntil==Y.ShieldUntil) return FString();
    double Accepted=0.; if (ReadShieldConsent(Y,P,Accepted) && Accepted==Y.ShieldUntil) return FString();
    return TEXT("Protection has changed. Confirm ending your current shield before attacking.");
}
void FBYMSimulation::FImpl::BreakAttackProtection(FYard& Y, FBattle& Battle)
{
    Y.ShieldUntil=0.; Battle.ShieldConsentUntil=0.; for (int32 I=0; I<3; ++I) Y.StoreBoostExpires[I]=0.;
    // Home cells cache post-invasion protection. Clearing only the yard would
    // leave a phantom shield on MR3. Outpost and stronghold shields are separate.
    if (const FMapPlayer* Player=MapPlayers.Find(Y.Id)) if (FMapCell* Cell=MapCells.Find(Player->HomeCell))
        if (Cell->Kind==101 && Cell->Owner==Y.Id && Cell->YardId==Y.Id) { Cell->ShieldUntil=0.; }
}
void FBYMSimulation::FImpl::BotStoreBoosts(FYard& Y)
{
    if (IsBeginnerRival(Y) || !StoreReason(Y).IsEmpty() || Y.Shiny<282) return;
    int32 I=INDEX_NONE; const uint32 Seed=GetTypeHash(Y.Id);
    // A small stable cohort buys only one-day shields after a loss; never
    // extend existing protection. Others remain available for invasions.
    if ((Seed%20U)==0U && Y.Losses>0 && Y.Decisions%997==static_cast<int32>(Seed%997U) && Y.ShieldUntil<=Now) I=0;
    else if (Y.Decisions%149==static_cast<int32>(Seed%149U) && AvailableWorkers(Y)>0) I=7;
    else if (Y.Decisions%211==static_cast<int32>(Seed%211U) && ArmyCount(Y)>0) I=3+static_cast<int32>(Seed%4U);
    if (I==INDEX_NONE || Y.Shiny<BYMStoreBoostRules::Prices[I]+250 || !StoreBoostReason(Y,I).IsEmpty()) return;
    FObject P=Obj(); P->SetStringField(TEXT("code"),BYMStoreBoostRules::Codes[I]); P->SetNumberField(TEXT("revision"),Y.StorePurchaseRevision); P->SetNumberField(TEXT("maxPrice"),BYMStoreBoostRules::Prices[I]); P->SetNumberField(TEXT("expiresAt"),Y.StoreBoostExpires[I]);
    if (I<3) P->SetNumberField(TEXT("expectedShieldUntil"),Y.ShieldUntil); Execute(Y.Id,TEXT("shopBuy"),P);
}
