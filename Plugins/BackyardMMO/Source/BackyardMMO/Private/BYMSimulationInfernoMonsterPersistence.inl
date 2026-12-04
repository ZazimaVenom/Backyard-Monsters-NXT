void FBYMSimulation::FImpl::WriteInfernoMonster(const FTroop& T,const FObject& Out,bool bSave,double Clock) const
{
    if(!BYMInfernoMonsterRules::IsInfernoMonster(T.Type)&&T.InfernoFrame==0&&T.InfernoClock==0)return;
    FObject O=Obj();O->SetNumberField(TEXT("version"),1);O->SetNumberField(TEXT("sourceFrame"),T.InfernoFrame);
    O->SetBoolField(TEXT("burrowed"),T.bInfernoBurrowed);O->SetBoolField(TEXT("lowFlight"),T.bInfernoLowFlight);
    O->SetNumberField(TEXT("altitudePixels"),T.Type==TEXT("IC5")?T.InfernoFlightLift:0.);
    O->SetNumberField(TEXT("sourceAltitudePixels"),T.Type==TEXT("IC5")?T.InfernoFlightAltitude:0.);
    if(bSave)
    {
        O->SetNumberField(TEXT("accumulator"),T.InfernoClock);O->SetNumberField(TEXT("searchTicks"),T.InfernoSearchTicks);
        O->SetNumberField(TEXT("targetGroup"),T.InfernoTargetGroup);O->SetBoolField(TEXT("deathHandled"),T.bInfernoDeathHandled);
        O->SetBoolField(TEXT("defenseBurrow"),T.bInfernoDefenseBurrow);O->SetNumberField(TEXT("jumpRemaining"),T.InfernoJumpRemaining);
        O->SetNumberField(TEXT("emergeRemaining"),T.InfernoEmergeRemaining);O->SetNumberField(TEXT("kingWait"),FMath::Max(0.,T.InfernoKingWait-Clock));
        O->SetStringField(TEXT("kingTarget"),T.InfernoKingTarget);
        O->SetStringField(TEXT("waypointTarget"),T.InfernoWaypointTarget);O->SetNumberField(TEXT("waypointX"),T.InfernoWaypoint.X);O->SetNumberField(TEXT("waypointY"),T.InfernoWaypoint.Y);
    }
    else
    {
        FString Phase=T.HP<=0?TEXT("dead"):(T.bInfernoBurrowed?TEXT("burrowed"):(T.InfernoJumpRemaining>0?TEXT("jumping"):(T.InfernoEmergeRemaining>0?TEXT("emerging"):(T.Type==TEXT("IC5")?(T.bInfernoLowFlight?TEXT("lowFlight"):TEXT("flying")):(T.State==TEXT("moving")?TEXT("walking"):TEXT("idle"))))));
        O->SetStringField(TEXT("phase"),Phase);O->SetNumberField(TEXT("phaseStartedAt"),Clock);
        if(T.InfernoJumpRemaining>0){O->SetNumberField(TEXT("jumpStartedAt"),Clock-(.8-T.InfernoJumpRemaining));O->SetNumberField(TEXT("jumpDuration"),.8);O->SetNumberField(TEXT("jumpHeightPixels"),60.);}
        if(T.InfernoEmergeRemaining>0){O->SetNumberField(TEXT("emergeStartedAt"),Clock-(.9-T.InfernoEmergeRemaining));O->SetNumberField(TEXT("emergeDuration"),.9);O->SetNumberField(TEXT("emergeHeightPixels"),15.);}
    }
    Out->SetObjectField(TEXT("inferno"),O);
}
bool FBYMSimulation::FImpl::ReadInfernoMonsters(FBattle& B,const FObject& In,FString& Error) const
{
    auto Fail=[&](){Error=TEXT("Invalid saved Inferno monster movement or ability clock. Original save preserved.");return false;};
    if(In->HasField(TEXT("infernoLootExhausted")))
    {
        const FYard* Yard=FindYard(B.Defender);const FArray* Empty=nullptr;
        if(!Yard||!In->TryGetArrayField(TEXT("infernoLootExhausted"),Empty)||!Empty||Empty->Num()>Yard->Buildings.Num())return Fail();
        for(const auto& V:*Empty)
        {
            if(!V||V->Type!=EJson::String)return Fail();const FString Id=V->AsString();const FBuilding* C=FindBuilding(*Yard,Id);
            if(!C||!C->bInferno||C->Type<1||C->Type>4||C->Stored>0||B.InfernoMapKind==0||B.InfernoLootExhausted.Contains(Id))return Fail();
            B.InfernoLootExhausted.Add(Id);
        }
    }
    auto Read=[&](FTroop& T,const FObject& O,bool bDefending)
    {
        if(!O->HasField(TEXT("inferno")))return true;
        const FObject S=Child(O,TEXT("inferno"));int32 Version=0;
        if(!S||!Integer(S,TEXT("version"),1,1,Version)||!Integer(S,TEXT("sourceFrame"),0,999999,T.InfernoFrame)
            ||!Integer(S,TEXT("searchTicks"),0,150,T.InfernoSearchTicks)||!Integer(S,TEXT("targetGroup"),0,6,T.InfernoTargetGroup)
            ||!S->TryGetBoolField(TEXT("burrowed"),T.bInfernoBurrowed)||!S->TryGetBoolField(TEXT("lowFlight"),T.bInfernoLowFlight)
            ||!S->TryGetBoolField(TEXT("deathHandled"),T.bInfernoDeathHandled)||!S->TryGetBoolField(TEXT("defenseBurrow"),T.bInfernoDefenseBurrow))return false;
        T.InfernoClock=Number(S,TEXT("accumulator"),-1);T.InfernoJumpRemaining=Number(S,TEXT("jumpRemaining"),-1);
        T.InfernoEmergeRemaining=Number(S,TEXT("emergeRemaining"),-1);T.InfernoKingWait=Number(S,TEXT("kingWait"),-1);
        T.InfernoKingTarget=Str(S,TEXT("kingTarget"));T.InfernoFlightLift=Number(S,TEXT("altitudePixels"),-1);T.InfernoFlightAltitude=Number(S,TEXT("sourceAltitudePixels"),-1);
        T.InfernoWaypointTarget=Str(S,TEXT("waypointTarget"));T.InfernoWaypoint=FVector2D(Number(S,TEXT("waypointX"),0),Number(S,TEXT("waypointY"),0));
        if(!T.InfernoWaypointTarget.IsEmpty()&&(!S->TryGetNumberField(TEXT("waypointX"),T.InfernoWaypoint.X)
            ||!S->TryGetNumberField(TEXT("waypointY"),T.InfernoWaypoint.Y)
            ||!FMath::IsFinite(T.InfernoWaypoint.X)||!FMath::IsFinite(T.InfernoWaypoint.Y)))return false;
        const bool Inferno=BYMInfernoMonsterRules::IsInfernoMonster(T.Type);
        const FYard* Yard=FindYard(B.Defender);
        if(!Yard||(!Inferno&&(!Yard->bInferno||bDefending||IsChampionTroop(T)))
            ||T.InfernoClock<0||T.InfernoClock>=1./72.+1e-8||T.InfernoJumpRemaining<0||T.InfernoJumpRemaining>.800001
            ||T.InfernoEmergeRemaining<0||T.InfernoEmergeRemaining>.900001||T.InfernoKingWait<0||T.InfernoKingWait>1.000001
            ||T.InfernoKingTarget.Len()>80||(T.InfernoJumpRemaining>0&&(!BYMInfernoMonsterRules::IsJumper(T.Type)||T.HP<=0))
            ||((T.bInfernoBurrowed||T.InfernoEmergeRemaining>0)&&(!BYMInfernoMonsterRules::IsBurrower(T.Type)||T.HP<=0))
            ||(T.bInfernoLowFlight&&(T.Type!=TEXT("IC5")||T.HP<=0))||(T.bInfernoDeathHandled&&(!Inferno||T.HP>0))
            ||((!T.InfernoKingTarget.IsEmpty()||T.InfernoKingWait>0)&&(T.Type!=TEXT("IC8")||B.bSourceMapRoom3||bDefending))
            ||(!T.InfernoKingTarget.IsEmpty()&&!FindBuilding(*Yard,T.InfernoKingTarget)))return false;
        const FMonsterDef* D=Monsters.Find(T.Type);
        if(T.InfernoTargetGroup!=0&&T.InfernoTargetGroup!=1&&(!Inferno||!D||T.InfernoTargetGroup!=MonsterStats(*D,T.Level).TargetGroup))return false;
        if(T.Type==TEXT("IC5")){if(T.InfernoFlightLift<66.||T.InfernoFlightLift>86.||T.InfernoFlightAltitude<35.||T.InfernoFlightAltitude>45.)return false;}
        else if(T.InfernoFlightLift!=0||T.InfernoFlightAltitude!=0)return false;
        if(!T.InfernoWaypointTarget.IsEmpty()&&(!FindBuilding(*Yard,T.InfernoWaypointTarget)||T.InfernoWaypointTarget.Len()>80
            ||(!BYMInfernoMonsterRules::IsBurrower(T.Type)&&T.Type!=TEXT("IC5"))||T.InfernoWaypoint.X<YardMinX(*Yard)||T.InfernoWaypoint.Y<YardMinY(*Yard)
            ||T.InfernoWaypoint.X>YardMinX(*Yard)+YardWidth(*Yard)||T.InfernoWaypoint.Y>YardMinY(*Yard)+YardHeight(*Yard)))return false;
        if(!T.InfernoWaypointTarget.IsEmpty()&&BYMInfernoMonsterRules::IsBurrower(T.Type)
            &&!IsInfernoBurrowWaypoint(*Yard,*FindBuilding(*Yard,T.InfernoWaypointTarget),T.InfernoWaypoint))return false;
        T.InfernoKingWait=T.InfernoKingWait>0?Now+T.InfernoKingWait:0.;
        return true;
    };
    const FArray& Troops=Array(In,TEXT("troops"));const FArray& Defenders=Array(In,TEXT("defenders"));
    for(int32 I=0;I<B.Troops.Num();++I)if(!Read(B.Troops[I],Troops[I]->AsObject(),false))return Fail();
    for(int32 I=0;I<B.Defenders.Num();++I)if(!Read(B.Defenders[I],Defenders[I]->AsObject(),true))return Fail();
    return true;
}
