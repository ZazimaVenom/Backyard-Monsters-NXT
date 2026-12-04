bool ABYMPlayerController::ChaosSelectionCurrent() const
{
    if(!bAuthenticated||!SelectedChaosQuote)return false;
    const auto Snapshot=CatapultSnapshotCache?CatapultSnapshotCache:ReadJson(LastSnapshot),Battle=ObjectField(Snapshot,TEXT("battle"));
    const auto Current=ObjectField(Battle,TEXT("chaosLaunch"));
    if(!Battle||!CatapultFlag(Current,TEXT("available"))
        ||StringField(Current,TEXT("battle"))!=StringField(Battle,TEXT("id"))
        ||StringField(Battle,TEXT("attacker"))!=StringField(Snapshot,TEXT("selfId"))
        ||StringField(ObjectField(Snapshot,TEXT("yard")),TEXT("id"))!=StringField(Battle,TEXT("defender")))return false;
    for(const TCHAR* Key:{TEXT("battle"),TEXT("type"),TEXT("stockId")})
        if(StringField(Current,Key).IsEmpty()||StringField(Current,Key)!=StringField(SelectedChaosQuote,Key))return false;
    return CatapultNumber(Current,TEXT("level"))==CatapultNumber(SelectedChaosQuote,TEXT("level"))
        &&CatapultNumber(Current,TEXT("revision"))==CatapultNumber(SelectedChaosQuote,TEXT("revision"));
}

bool ABYMPlayerController::SelectChaosWeapon(const FString& Type)
{
    if(!bAuthenticated||IsCommandPending()||bHostAdminOpen||bChampionNameOpen||!PendingProtectionOperation.IsEmpty()
        ||(Type!=TEXT("decoy")&&Type!=TEXT("jars")&&Type!=TEXT("vacuum")))return false;
    const auto Snapshot=ReadJson(LastSnapshot),Battle=ObjectField(Snapshot,TEXT("battle"));
    const auto Quote=ObjectField(Battle,TEXT("chaosLaunch"));
    if(!Quote||Type!=StringField(Quote,TEXT("type"))||!CatapultFlag(Quote,TEXT("available"))
        ||StringField(Battle,TEXT("attacker"))!=StringField(Snapshot,TEXT("selfId")))return false;
    CancelPlacement();if(IsCommandPending()||HasCatapultSelection())return false;
    SelectedChaosQuote=Quote;
    if(!ChaosSelectionCurrent()){ClearChaosSelection();return false;}
    SelectedBuilding.Empty();PlacementMode=TEXT("deployChaos");
    if(Type==TEXT("vacuum"))
    {
        const auto Request=MakeShared<FJsonObject>();
        for(const TCHAR* Key:{TEXT("battle"),TEXT("type"),TEXT("stockId")})Request->SetStringField(Key,StringField(Quote,Key));
        for(const TCHAR* Key:{TEXT("level"),TEXT("revision")})Request->SetNumberField(Key,CatapultNumber(Quote,Key));
        if(!SendCommand(TEXT("chaosDeploy"),WriteJson(Request))){ClearChaosSelection();return false;}
    }
    else StatusMessage=ChaosTargetStatus();
    return true;
}

bool ABYMPlayerController::IsChaosDeploymentSelected() const
{return PlacementMode==TEXT("deployChaos")&&SelectedChaosQuote.IsValid()&&StringField(SelectedChaosQuote,TEXT("type"))!=TEXT("vacuum");}

void ABYMPlayerController::ClearChaosSelection()
{
    SelectedChaosQuote.Reset();
    if(PlacementMode==TEXT("deployChaos")){PlacementMode.Empty();if(Board.IsValid())Board->ClearHover();}
}

void ABYMPlayerController::ReconcileChaosSelection()
{if(SelectedChaosQuote&&(PlacementMode!=TEXT("deployChaos")||!ChaosSelectionCurrent()))ClearChaosSelection();}

double ABYMPlayerController::ChaosTargetRadius() const
{
    // Source RANGE is a projected-pixel ellipse diameter. The Board converts
    // this native-cell measure through the same isometric preview as Catapult.
    return CatapultNumber(SelectedChaosQuote,TEXT("rangePixels"))/20.;
}

FString ABYMPlayerController::ChaosTargetStatus() const
{
    if(!SelectedChaosQuote)return FString();
    return StringField(SelectedChaosQuote,TEXT("type"))==TEXT("jars")
        ?TEXT("Place Candy Jars over enemy defensive towers. Escape cancels; the weapon is consumed only when launched.")
        :TEXT("Place Marilyn Monstroe on clear ground near defending monsters. Escape cancels; the weapon is consumed only when launched.");
}

bool ABYMPlayerController::CanTargetChaos(const FVector2D& GridPoint) const
{
    if(!IsChaosDeploymentSelected()||IsCommandPending()||!ChaosSelectionCurrent()||!FMath::IsFinite(GridPoint.X)||!FMath::IsFinite(GridPoint.Y))return false;
    const auto Snapshot=CatapultSnapshotCache?CatapultSnapshotCache:ReadJson(LastSnapshot),Yard=ObjectField(Snapshot,TEXT("yard"));
    const auto Bounds=Yard&&Yard->HasField(TEXT("minX"))?Yard:ObjectField(Yard,TEXT("economy"));
    const double MinX=CatapultNumber(Bounds,TEXT("minX")),MinY=CatapultNumber(Bounds,TEXT("minY"));
    if(GridPoint.X<MinX||GridPoint.Y<MinY||GridPoint.X>=MinX+CatapultNumber(Bounds,TEXT("width"))||GridPoint.Y>=MinY+CatapultNumber(Bounds,TEXT("height")))return false;
    const bool Jars=StringField(SelectedChaosQuote,TEXT("type"))==TEXT("jars");
    bool HasTower=false;const TArray<TSharedPtr<FJsonValue>>* Buildings=nullptr;
    if(Yard&&Yard->TryGetArrayField(TEXT("buildings"),Buildings)&&Buildings)
        for(const auto& Value:*Buildings)if(Value&&Value->Type==EJson::Object)
        {
            const auto Building=Value->AsObject();if(CatapultNumber(Building,TEXT("hp"))<=0)continue;
            const double Size=CatapultNumber(Building,TEXT("catapultSize"));if(Size<=0)continue;
            const FVector2D Center(CatapultNumber(Building,TEXT("x"))+CatapultNumber(Building,TEXT("catapultOffsetX")),CatapultNumber(Building,TEXT("y"))+CatapultNumber(Building,TEXT("catapultOffsetY")));
            const int32 Type=static_cast<int32>(CatapultNumber(Building,TEXT("type")));
            if(Jars)
            {
                if(BYMChaosCombatRules::Jarable(Type)&&BYMCatapultRules::BuildingAdmission(GridPoint,Center,CatapultNumber(SelectedChaosQuote,TEXT("rangePixels")),Size))HasTower=true;
            }
            else if(StringField(Building,TEXT("plannerClass"))!=TEXT("trap")&&StringField(Building,TEXT("plannerClass"))!=TEXT("decoration")
                &&BYMCatapultRules::BuildingAdmission(GridPoint,Center,30.,Size))return false;
        }
    return Jars?HasTower:true;
}

void ABYMPlayerController::HandleChaosTargetClick(const FVector2D& GridPoint)
{
    if(bHostAdminOpen||bChampionNameOpen||!PendingProtectionOperation.IsEmpty())return;
    if(!CanTargetChaos(GridPoint)){StatusMessage=ChaosTargetStatus()+TEXT(" Choose a valid target inside this yard.");return;}
    const auto Request=MakeShared<FJsonObject>();
    for(const TCHAR* Key:{TEXT("battle"),TEXT("type"),TEXT("stockId")})Request->SetStringField(Key,StringField(SelectedChaosQuote,Key));
    for(const TCHAR* Key:{TEXT("level"),TEXT("revision")})Request->SetNumberField(Key,CatapultNumber(SelectedChaosQuote,Key));
    Request->SetNumberField(TEXT("x"),GridPoint.X);Request->SetNumberField(TEXT("y"),GridPoint.Y);
    SendCommand(TEXT("chaosDeploy"),WriteJson(Request));
}
