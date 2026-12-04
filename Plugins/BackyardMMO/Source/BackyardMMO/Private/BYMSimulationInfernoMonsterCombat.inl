// Active CREATURELOCKER branch, CreepBase and MonsterBase; no rebalance classes.
bool FBYMSimulation::FImpl::UnitGroundTarget(const FTroop& T) const
{return !UnitFlying(T)||BYMInfernoMonsterRules::IsDualLayerTarget(T.Type);}
bool FBYMSimulation::FImpl::UnitAirTarget(const FTroop& T) const
{return UnitFlying(T)||BYMInfernoMonsterRules::IsDualLayerTarget(T.Type);}
double FBYMSimulation::FImpl::UnitAltitude(const FTroop& T) const
{return T.Type==TEXT("IC5")?(T.bInfernoLowFlight?0.:T.InfernoFlightAltitude):(UnitFlying(T)?108.-std::sin(T.HealFrame/50.)*5.:0.);}
bool FBYMSimulation::FImpl::ClearTroopSegment(const FYard& Y,const FTroop& T,const FVector2D& Start,const FVector2D& End,const FString& Ignore) const
{
    if(BYMInfernoMonsterRules::IsBurrower(T.Type))return true;
    if(!BYMInfernoMonsterRules::IsJumper(T.Type))return ClearSegment(Y,Start,End,Ignore);
    for(const FBuilding& Building:Y.Buildings)if(Building.HP>0&&Building.Id!=Ignore)
    {
        const FBuildingDef* D=this->Definition(Building);if(!D||D->Type==TEXT("wall")||D->Type==TEXT("decoration")||D->Type==TEXT("trap"))continue;
        for(const FCombatRect& R:D->CombatRects)
            if(SegmentHitsRect(Start,End,FVector2D(Building.X,Building.Y)+R.Min,FVector2D(Building.X,Building.Y)+R.Max))return false;
    }
    return true;
}
bool FBYMSimulation::FImpl::CanTroopAttack(const FYard& Y,const FBuilding& Building,const FTroop& T,double Range) const
{
    // Burrowers attack on arrival at their selected side, including the source
    // quarter-footprint offsets outside ordinary melee range. CreepBase.move
    // consumes the final waypoint within ten pixels and sets _atTarget.
    if(BYMInfernoMonsterRules::IsBurrower(T.Type)&&T.Target==Building.Id&&T.InfernoWaypointTarget==Building.Id
        &&ProjectedLength(T.InfernoWaypoint-T.Position)*20.<=10.+1e-8)return true;
    if(T.Type==TEXT("IC5"))return ProjectedLength(FVector2D(Building.X,Building.Y)-T.Position)*20.<50.;
    if(T.Type==TEXT("IC7"))return ProjectedLength(FVector2D(Building.X,Building.Y)-T.Position)<=Range&&ClearTroopSegment(Y,T,T.Position,FVector2D(Building.X,Building.Y),Building.Id);
    return CombatDistance(Building,T.Position)<=Range+.0001&&ClearTroopSegment(Y,T,T.Position,CombatPoint(Building,T.Position),Building.Id);
}
double FBYMSimulation::FImpl::InfernoMoveMultiplier(const FTroop& T) const
{return T.InfernoJumpRemaining>0?(T.InfernoJumpRemaining>.4?3.:2.):1.;}
void FBYMSimulation::FImpl::InfernoJumpAtWaypoint(FTroop& T,const FYard& Y,const FVector2D& Destination)
{
    if(!BYMInfernoMonsterRules::IsJumper(T.Type)||T.InfernoJumpRemaining>0)return;
    // PATHING's ignoreWalls admits wall nodes; the hop starts on approach to
    // the next living building node and does not make the monster airborne.
    for(const FBuilding& Building:Y.Buildings)if(Building.HP>0&&InsideCombat(Building,Destination)&&this->Definition(Building)&&this->Definition(Building)->Type==TEXT("wall"))
    {
        if(ProjectedLength(Destination-T.Position)*20.<=10.)T.InfernoJumpRemaining=.8;
        return;
    }
}
double FBYMSimulation::FImpl::InfernoLootMultiplier(const FTroop& Source) const
{const FMonsterDef* D=Monsters.Find(Source.Type);return D&&MonsterStats(*D,Source.Level).TargetGroup==3?4.:1.;}
void FBYMSimulation::FImpl::InfernoAfterAttack(FBattle& B,FYard& Yard,FTroop& Source,bool bDefending,const FString& Target,bool bBuilding,double Applied)
{
    // KingWormzer has no monster splash. MR3 explicitly removes this component.
    if(!BYMInfernoMonsterRules::KingBurstEnabled(Source.Type,B.bSourceMapRoom3)||bDefending||!bBuilding||Applied<=0
        ||Source.InfernoKingTarget==Target||B.SimulatedAt<Source.InfernoKingWait)return;
    Source.InfernoKingTarget=Target;Source.InfernoKingWait=std::floor(B.SimulatedAt)+1.;
    const FTroop Copy=Source;const double Damage=std::trunc(Applied)*4.;
    TArray<FString> Victims;for(const FBuilding& Building:Yard.Buildings)
        if(Building.HP>0&&IsCombatObjective(Building)&&!ChaosBuildingImmune(B,Building.Id))
        {
            const double Distance=(BYMLabCombat::Screen(Copy.Position)-BYMLabCombat::Screen(FVector2D(Building.X,Building.Y))).Size();
            if(Distance<100.)Victims.Add(Building.Id);
        }
    for(const FString& Id:Victims)if(const FBuilding* Building=FindBuilding(Yard,Id))
    {
        const double Distance=(BYMLabCombat::Screen(Copy.Position)-BYMLabCombat::Screen(FVector2D(Building->X,Building->Y))).Size();
        LabDamageBuilding(B,Yard,Id,Copy,LabBuildingDamage(B,*Building,BYMLabCombat::Linear(Damage,Distance,100.,0.)),TEXT("infernoKingHit"));
    }
    FBuilding Empty;CombatEvent(B,TEXT("infernoKingBurst"),Copy.Id,Target,Copy.Position,Copy.Position,Copy.Type,Empty,false,Damage);
    if(!B.Events.IsEmpty())B.Events.Last()->SetNumberField(TEXT("radiusPixels"),100.);
}
void FBYMSimulation::FImpl::TickInfernoMonsters(FBattle& B,FYard& Yard,double Step)
{
    auto Tick=[&](FTroop& T,bool bDefending)
    {
        const bool Inferno=BYMInfernoMonsterRules::IsInfernoMonster(T.Type);
        if(!Inferno&&(!Yard.bInferno||bDefending||IsChampionTroop(T)))return;
        if(T.HP<=0)
        {
            T.bInfernoBurrowed=false;T.bInfernoLowFlight=false;T.InfernoJumpRemaining=0;T.InfernoEmergeRemaining=0;
            if(Inferno&&!T.bInfernoDeathHandled)
            {T.bInfernoDeathHandled=true;if(T.Type==TEXT("IC1")){FBuilding Empty;CombatEvent(B,TEXT("infernoBurn"),T.Id,T.Id,T.Position,T.Position,T.Type,Empty,false,0);}}
            return;
        }
        T.InfernoClock+=Step;
        while(T.InfernoClock+1e-9>=1./72.)
        {
            T.InfernoClock=FMath::Max(0.,T.InfernoClock-1./72.);T.InfernoFrame=(T.InfernoFrame+1)%1000000;
            T.InfernoSearchTicks=FMath::Min(150,T.InfernoSearchTicks+1);
            if(!Inferno&&Yard.bInferno&&!bDefending&&T.InfernoFrame%60==0)
            {
                const double Applied=FMath::Min(T.HP,10.);T.HP-=Applied;FBuilding Empty;
                CombatEvent(B,TEXT("infernoVenom"),T.Id,T.Id,T.Position,T.Position,T.Type,Empty,false,Applied);
                if(T.HP<=0){T.State=TEXT("dead");CombatEvent(B,TEXT("troopDied"),T.Id,T.Id,T.Position,T.Position,T.Type,Empty,false,Applied);break;}
            }
        }
        if(!Inferno)return;
        T.InfernoJumpRemaining=FMath::Max(0.,T.InfernoJumpRemaining-Step);
        T.InfernoEmergeRemaining=FMath::Max(0.,T.InfernoEmergeRemaining-Step);
        // Absolute source integer-second recharge never advances early on the strike tick.
        bool Burrow=BYMInfernoMonsterRules::IsBurrower(T.Type)&&T.State==TEXT("moving")&&(!bDefending||T.bInfernoDefenseBurrow);
        if(T.bInfernoBurrowed!=Burrow)
        {
            T.bInfernoBurrowed=Burrow;if(!Burrow)T.InfernoEmergeRemaining=.9;
            FBuilding Empty;CombatEvent(B,Burrow?TEXT("infernoBurrow"):TEXT("infernoEmerge"),T.Id,T.Target,T.Position,T.Position,T.Type,Empty,false,0);
        }
        if(T.Type==TEXT("IC5"))
        {
            const FTroop* Victim=FindLabUnit(B,bDefending?T.Target:T.TargetCreep);
            T.bInfernoLowFlight=T.State==TEXT("attacking")&&(!Victim||!UnitFlying(*Victim));
            if(!T.bInfernoLowFlight){T.InfernoFlightAltitude=40.-std::sin(T.InfernoFrame/50.)*5.;T.InfernoFlightLift=76.-std::sin(T.InfernoFrame/50.)*10.;}
        }
    };
    for(FTroop& T:B.Troops)Tick(T,false);
    for(FBunkerDefender& T:B.Defenders)if(!T.bReturned)Tick(T,true);
}

bool FBYMSimulation::FImpl::IsInfernoBurrowWaypoint(const FYard& Yard,const FBuilding& Building,const FVector2D& Point) const
{
    if(!FMath::IsFinite(Point.X)||!FMath::IsFinite(Point.Y))return false;
    const FBuildingDef* D=this->Definition(Building);
    const FVector2D Size=D&&!D->CombatRects.IsEmpty()?D->CombatRects[0].Max-D->CombatRects[0].Min:FVector2D(1,1);
    const FVector2D Origin(Building.X,Building.Y);
    auto Clamp=[&](FVector2D P)
    {
        P.X=FMath::Clamp(P.X,static_cast<double>(YardMinX(Yard))+.001,static_cast<double>(YardMinX(Yard)+YardWidth(Yard))-.001);
        P.Y=FMath::Clamp(P.Y,static_cast<double>(YardMinY(Yard))+.001,static_cast<double>(YardMinY(Yard)+YardHeight(Yard))-.001);return P;
    };
    // All four source choices lie on these three axis-aligned segments: the
    // fixed bottom-right corner is also the first segment's endpoint. Validate
    // geometry rather than replaying a hash whose attack sequence has advanced.
    const FVector2D Starts[3]={FVector2D(0,Size.X),FVector2D(Size.Y*.5,-Size.X*.25),FVector2D(-Size.Y*.25,Size.X*.5)};
    const FVector2D Ends[3]={FVector2D(Size.Y,Size.X),FVector2D(Size.Y,-Size.X*.25),FVector2D(-Size.Y*.25,Size.X)};
    for(int32 I=0;I<3;++I)
    {
        const FVector2D A=Clamp(Origin+Starts[I]),B=Clamp(Origin+Ends[I]);
        if(Point.X>=FMath::Min(A.X,B.X)-1e-6&&Point.X<=FMath::Max(A.X,B.X)+1e-6
            &&Point.Y>=FMath::Min(A.Y,B.Y)-1e-6&&Point.Y<=FMath::Max(A.Y,B.Y)+1e-6)return true;
    }
    return false;
}

FVector2D FBYMSimulation::FImpl::InfernoApproachPoint(FTroop& T,const FYard& Yard,const FBuilding& Building)
{
    if(!BYMInfernoMonsterRules::IsBurrower(T.Type)&&T.Type!=TEXT("IC5"))return CombatPoint(Building,T.Position);
    if(T.InfernoWaypointTarget==Building.Id)return T.InfernoWaypoint;
    const uint32 Seed=GetTypeHash(T.Id+Building.Id+FString::FromInt(T.AttackSequence));
    const double U=static_cast<double>((Seed>>4)&65535)/65536.;
    FVector2D Destination;
    if(BYMInfernoMonsterRules::IsBurrower(T.Type))
    {
        const FBuildingDef* D=this->Definition(Building);
        const FVector2D Size=D&&!D->CombatRects.IsEmpty()?D->CombatRects[0].Max-D->CombatRects[0].Min:FVector2D(1,1);
        Destination=FVector2D(Building.X,Building.Y);
        switch(Seed%4)
        {
            case 0:Destination+=FVector2D(U*Size.Y,Size.X);break;
            case 1:Destination+=FVector2D(Size.Y,Size.X);break;
            case 2:Destination+=FVector2D(Size.Y-U*Size.Y*.5,-Size.X*.25);break;
            default:Destination+=FVector2D(-Size.Y*.25,Size.X-U*Size.X*.5);break;
        }
    }
    else
    {
        const FVector2D Center=BYMLabCombat::Screen(FVector2D(Building.X,Building.Y)),From=BYMLabCombat::Screen(T.Position);
        const double Angle=std::atan2(From.Y-Center.Y,From.X-Center.X)+(U*40.-20.)*3.14159265358979323846/180.;
        const double Radius=30.+static_cast<double>((Seed>>20)&1023)/1024.*10.;
        Destination=BYMLabCombat::Grid(Center+FVector2D(std::cos(Angle),std::sin(Angle))*Radius);
    }
    Destination.X=FMath::Clamp(Destination.X,static_cast<double>(YardMinX(Yard))+.001,static_cast<double>(YardMinX(Yard)+YardWidth(Yard))-.001);
    Destination.Y=FMath::Clamp(Destination.Y,static_cast<double>(YardMinY(Yard))+.001,static_cast<double>(YardMinY(Yard)+YardHeight(Yard))-.001);
    T.InfernoWaypointTarget=Building.Id;T.InfernoWaypoint=Destination;return Destination;
}
