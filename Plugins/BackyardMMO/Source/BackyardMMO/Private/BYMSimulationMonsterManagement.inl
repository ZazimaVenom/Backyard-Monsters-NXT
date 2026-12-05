// Source: BUILDING16/HATCHERYCCPOPUP, BUILDING9/HOUSINGPOPUP/CreepBase.
const FBuilding* FBYMSimulation::FImpl::ControlCenter(const FYard& Y) const
{
    return Y.Buildings.FindByPredicate([](const FBuilding& B) { return B.Type == 16 && B.Level > 0; });
}
const FBuilding* FBYMSimulation::FImpl::Juicer(const FYard& Y) const
{
    return Y.Buildings.FindByPredicate([](const FBuilding& B) { return B.Type == 9 && B.Level > 0; });
}
FString FBYMSimulation::FImpl::ControlCenterReason(const FYard& Y) const
{
    const FBuilding* Center = ControlCenter(Y);
    if (!Center) return TEXT("Complete a Hatchery Control Center first.");
    if (Busy(Y.Id)) return TEXT("Manage training after the current battle.");
    if (Center->HP <= 10 || HasWork(*Center)) return TEXT("Repair the Hatchery Control Center to resume its queue.");
    return FString();
}
FString FBYMSimulation::FImpl::JuicerReason(const FYard& Y) const
{
    const FBuilding* Building = Juicer(Y);
    if (!Building) return TEXT("Complete a Monster Juicer first.");
    if (Busy(Y.Id)) return TEXT("Juice monsters after the current battle.");
    if (HasWork(*Building)) return TEXT("Wait for the Monster Juicer upgrade to finish.");
    const FLevel* L = Stats(*Building);
    if (!L || Building->HP <= L->HP * .5) return TEXT("Repair the Monster Juicer above half health.");
    if (Y.JuicerJourneys.Num() >= 1000) return TEXT("Wait for monsters already travelling to the Juicer.");
    return FString();
}
int32 FBYMSimulation::FImpl::ControlCenterSpace(const FYard& Y, const FString& Type) const
{
    const FBuilding* Center = ControlCenter(Y);
    if (!Center || !ControlCenterReason(Y).IsEmpty()) return 0;
    int32 Groups = 0; const FTraining* Last = nullptr;
    for (const FTraining& T : Y.Queue) if (T.Building == Center->Id && !T.bActive) { ++Groups; Last = &T; }
    const int32 Tail = Last && Last->Type == Type && Last->PriceScale == TrainingScale(Y) ? FMath::Max(0,20-Last->Count) : 0;
    return FMath::Max(0,7-Groups)*20 + Tail;
}
void FBYMSimulation::FImpl::ActivateControlCenter(FYard& Y)
{
    int64 Refund = 0;
    for (int32 Index=Y.Queue.Num()-1;Index>=0;--Index)
    {
        const FTraining& T=Y.Queue[Index]; const FBuilding* B=FindBuilding(Y,T.Building);
        if (!T.bActive && B && B->Type==13)
        {
            const FMonsterDef* M=Monsters.Find(T.Type);
            if (M) Refund += MonsterStats(Y,*M).Goo*T.PriceScale*T.Count;
            Y.Queue.RemoveAt(Index);
        }
    }
    Y.Resource[3] += FMath::Min<int64>(Refund,FMath::Max<int64>(0,Storage(Y)-Y.Resource[3]));
}
FObject FBYMSimulation::FImpl::ControlCenterFinish(const FYard& Y, TMap<FString,int32>& Entries) const
{
    Entries.Reset(); FObject O=Obj(); const FBuilding* Center=ControlCenter(Y);
    FString Reason=ControlCenterReason(Y), Token=Center?Center->Id:FString();
    int64 Space=FMath::Max<int64>(0,Housing(Y)-UsedHousing(Y)), HousingCost=0;
    int32 Count=0, Functional=0; double Seconds=0.;
    auto Add=[&](const FTraining& T,int32 NumberToFinish,double PerUnitSeconds)
    {
        const FMonsterDef* M=Monsters.Find(T.Type); if(!M||NumberToFinish<=0)return;
        const int64 Required=static_cast<int64>(MonsterStats(Y,*M).Housing)*NumberToFinish;
        Space-=Required;HousingCost+=Required;Count+=NumberToFinish;Seconds+=PerUnitSeconds*NumberToFinish;
        Entries.Add(T.Id,NumberToFinish);
        Token+=TEXT("|")+T.Id+TEXT(":")+FString::FromInt(T.Count)+TEXT(":")+FString::FromInt(NumberToFinish)+TEXT(":")+FString::FromInt(MonsterLevel(Y,T.Type));
    };
    for(const FBuilding& B:Y.Buildings)if(B.Type==13&&HatcheryPauseReason(B).IsEmpty())
    {
        ++Functional;
        const FTraining* T=Y.Queue.FindByPredicate([&](const FTraining& E){return E.Building==B.Id&&E.bActive;});
        if(T) {const FMonsterDef* M=Monsters.Find(T->Type);if(M&&MonsterStats(Y,*M).Housing<=Space)Add(*T,1,T->Remaining);}
    }
    if(Center&&Functional>0)for(const FTraining& T:Y.Queue)if(T.Building==Center->Id&&!T.bActive)
    {
        const FMonsterDef* M=Monsters.Find(T.Type);if(!M)break;
        const FMonsterStats& S=MonsterStats(Y,*M);
        const int32 Fit=static_cast<int32>(FMath::Min<int64>(T.Count,Space/S.Housing));
        Add(T,Fit,FMath::Clamp(S.Seconds*TrainingMultiplier()*T.PriceScale,1.,86400.));
        if(Fit<T.Count)break; // Never skip a large FIFO head to finish a cheaper later species.
    }
    const double SourceSeconds=std::floor(Seconds);
    const int64 Cost=static_cast<int64>(FMath::Min(std::ceil(SourceSeconds*20./3600.),std::floor(std::sqrt(SourceSeconds*.8))))*4;
    if(Reason.IsEmpty()&&Functional==0)Reason=TEXT("Repair or complete a Hatchery before finishing its queue.");
    if(Reason.IsEmpty()&&(Count==0||Cost<=0))Reason=TEXT("No timed monsters currently fit the available housing.");
    if(Reason.IsEmpty()&&Y.Shiny<Cost)Reason=TEXT("Not enough Shiny to finish these monsters.");
    O->SetStringField(TEXT("finishToken"),Token);O->SetNumberField(TEXT("finishCost"),static_cast<double>(Cost));
    O->SetNumberField(TEXT("finishCount"),Count);O->SetNumberField(TEXT("finishHousing"),static_cast<double>(HousingCost));
    O->SetBoolField(TEXT("canFinish"),Reason.IsEmpty());O->SetStringField(TEXT("finishReason"),Reason);
    return O;
}
FObject FBYMSimulation::FImpl::ControlCenterJSON(const FYard& Y) const
{
    const FBuilding* Center=ControlCenter(Y);if(!Center)return Obj();
    TMap<FString,int32> Finish;FObject O=ControlCenterFinish(Y,Finish);const FString Reason=ControlCenterReason(Y);
    O->SetBoolField(TEXT("present"),true);O->SetStringField(TEXT("building"),Center->Id);
    O->SetBoolField(TEXT("canManage"),Reason.IsEmpty());O->SetBoolField(TEXT("canQueue"),Reason.IsEmpty());O->SetStringField(TEXT("reason"),Reason);
    O->SetNumberField(TEXT("queueCapacity"),7);O->SetNumberField(TEXT("groupCapacity"),20);
    FArray Queue;int32 Count=0;
    for(const FTraining& T:Y.Queue)if(T.Building==Center->Id)
    {
        FObject E=Obj();E->SetStringField(TEXT("id"),T.Id);E->SetStringField(TEXT("type"),T.Type);E->SetNumberField(TEXT("count"),T.Count);
        const FMonsterDef* M=Monsters.Find(T.Type);E->SetNumberField(TEXT("refundGoo"),M?static_cast<double>(MonsterStats(Y,*M).Goo*T.PriceScale):0);
        E->SetBoolField(TEXT("canCancel"),!Busy(Y.Id));Queue.Add(MakeShared<FJsonValueObject>(E));Count+=T.Count;
    }
    O->SetArrayField(TEXT("queue"),Queue);O->SetNumberField(TEXT("queuedCount"),Count);
    FObject Options=Obj();for(const auto& Pair:Monsters)if(IsOperationalMonster(Pair.Key))
    {
        FObject Choice=Obj();const FString Error=TrainReason(Y,Pair.Value,Center->Id);
        Choice->SetBoolField(TEXT("canTrain"),Error.IsEmpty());Choice->SetStringField(TEXT("reason"),Error);
        Choice->SetNumberField(TEXT("maxTrainCount"),MaxTrainCount(Y,Pair.Value,Center->Id));
        Choice->SetNumberField(TEXT("goo"),static_cast<double>(MonsterStats(Y,Pair.Value).Goo*TrainingScale(Y)));Options->SetObjectField(Pair.Key,Choice);
    }
    O->SetObjectField(TEXT("trainOptions"),Options);return O;
}
FObject FBYMSimulation::FImpl::JuicerJSON(const FYard& Y) const
{
    const FBuilding* B=Juicer(Y);if(!B)return Obj();FObject O=Obj();const FString Reason=JuicerReason(Y);
    const int32 Percent=40+20*FMath::Clamp(B->Level,1,3);
    O->SetStringField(TEXT("building"),B->Id);O->SetNumberField(TEXT("level"),B->Level);O->SetNumberField(TEXT("percent"),Percent);
    O->SetBoolField(TEXT("canManage"),Reason.IsEmpty());O->SetStringField(TEXT("reason"),Reason);
    FArray Options;TArray<FString> Types;Monsters.GetKeys(Types);Types.Sort();
    for(const FString& Type:Types)if(IsOperationalMonster(Type)&&OwnedMonsterLevel(Y,Type)>0)
    {
        const FMonsterStats& S=MonsterStats(Y,Monsters.FindChecked(Type));FObject E=Obj();E->SetStringField(TEXT("type"),Type);
        E->SetNumberField(TEXT("ready"),Y.Army.FindRef(Type));E->SetNumberField(TEXT("housing"),S.Housing);
        const int32 Maximum = Reason.IsEmpty() ? FMath::Min(Y.Army.FindRef(Type), 1000-Y.JuicerJourneys.Num()) : 0;
        E->SetNumberField(TEXT("maxJuiceCount"),Maximum);E->SetBoolField(TEXT("canJuice"),Maximum>0);
        E->SetStringField(TEXT("juiceReason"),Reason.IsEmpty()&&Maximum==0?FString(TEXT("No ready monsters of this species.")):Reason);
        E->SetNumberField(TEXT("sourceGoo"),static_cast<double>(S.Goo));E->SetNumberField(TEXT("gooPerMonster"),static_cast<double>((S.Goo*Percent+99)/100));
        Options.Add(MakeShared<FJsonValueObject>(E));
    }
    int64 PendingGoo=0;for(const FYard::FJuicerJourney& J:Y.JuicerJourneys)
    {const FMonsterDef* M=Monsters.Find(J.Type);if(M)PendingGoo+=(MonsterStats(Y,*M).Goo*Percent+99)/100;}
    O->SetArrayField(TEXT("options"),Options);O->SetNumberField(TEXT("pendingCount"),Y.JuicerJourneys.Num());
    O->SetNumberField(TEXT("pendingCapacity"),1000);O->SetNumberField(TEXT("freePendingSlots"),1000-Y.JuicerJourneys.Num());
    O->SetNumberField(TEXT("pendingGoo"),static_cast<double>(PendingGoo));return O;
}
FString FBYMSimulation::FImpl::ExecuteMonsterManagement(FYard& Y,const FString& Op,const FObject& P)
{
    if(Op==TEXT("hccFinish"))
    {
        const FBuilding* Center=ControlCenter(Y);int32 MaxCost=0;TMap<FString,int32> Entries;
        FObject Quote=ControlCenterFinish(Y,Entries);
        if(!Center||Str(P,TEXT("building"))!=Center->Id||!Integer(P,TEXT("maxCost"),0,1000000000,MaxCost)
            ||Str(P,TEXT("token"))!=Str(Quote,TEXT("finishToken")))return Reply(false,TEXT("The Control Center queue changed. Review the current Finish Now offer."));
        if(!Flag(Quote,TEXT("canFinish")))return Reply(false,Str(Quote,TEXT("finishReason")));
        const int64 Cost=static_cast<int64>(Number(Quote,TEXT("finishCost")));
        if(Cost>MaxCost)return Reply(false,TEXT("The Finish Now price changed. Review the new offer."));
        for(int32 Index=Y.Queue.Num()-1;Index>=0;--Index)
        {
            FTraining& T=Y.Queue[Index];const int32 Count=Entries.FindRef(T.Id);if(Count<=0)continue;
            Y.Army.FindOrAdd(T.Type)+=Count;T.Count-=Count;if(T.Count<=0)Y.Queue.RemoveAt(Index);
        }
        Y.Shiny-=Cost;AdvanceHatcheries(Y,0);return Reply(true,TEXT("Monsters finished and placed in Housing. Any overflow remains queued."));
    }
    const FString Reason=JuicerReason(Y);if(!Reason.IsEmpty())return Reply(false,Reason);
    const FBuilding* Machine=Juicer(Y);if(!Machine)return Reply(false,TEXT("Complete a Monster Juicer first."));
    int32 ExpectedLevel=0;
    if(Str(P,TEXT("building"))!=Machine->Id||!Integer(P,TEXT("expectedLevel"),1,3,ExpectedLevel)||ExpectedLevel!=Machine->Level)
        return Reply(false,TEXT("The Juicer changed. Review its current conversion rate."));
    FBuilding* Bunker=nullptr;
    if(Op==TEXT("bunkerJuice"))
    {
        Bunker=FindBuilding(Y,Str(P,TEXT("bunker")));
        if(!Bunker||Bunker->Type!=22)return Reply(false,TEXT("Choose a Monster Bunker in your yard."));
        const FString BunkerError=BunkerManageReason(Y,*Bunker);if(!BunkerError.IsEmpty())return Reply(false,BunkerError);
    }
    const FObject Selection=Child(P,TEXT("selection")),Expected=Child(P,TEXT("expected"));
    if(!Selection||!Expected||Selection->Values.IsEmpty()||Selection->Values.Num()>100||Expected->Values.Num()!=Selection->Values.Num())
        return Reply(false,TEXT("Select owned monsters and review the current roster."));
    TMap<FString,int32> Counts;int32 Total=0;
    for(const TPair<FString,TSharedPtr<FJsonValue>>& Pair:Selection->Values)
    {
        int32 Count=0,Ready=0;const FMonsterDef* M=Monsters.Find(Pair.Key);
        if(!M||!IsOperationalMonster(Pair.Key)||!Integer(Selection,*Pair.Key,1,1000,Count)||!Integer(Expected,*Pair.Key,1,100000,Ready)
            ||Ready!=(Bunker?Bunker->Garrison.FindRef(Pair.Key):Y.Army.FindRef(Pair.Key))||Count>Ready)
            return Reply(false,TEXT("The selected roster changed. Review it before juicing monsters."));
        Counts.Add(Pair.Key,Count);Total+=Count;
    }
    if(Total>1000||Y.JuicerJourneys.Num()+Total>1000)return Reply(false,TEXT("Wait for pending journeys to finish; at most 1,000 monsters can travel to the Juicer at once."));
    const FBuilding* Home=Bunker?Bunker:Y.Buildings.FindByPredicate([](const FBuilding& B){return B.Type==15&&B.Level>0;});
    if(!Home)return Reply(false,TEXT("Complete Housing before sending monsters to the Juicer."));
    const FVector2D Start=CombatCenter(*Home),Target=CombatCenter(*Machine);
    TArray<FIntRect> Occupied;
    for(const FBuilding& B:Y.Buildings)
    {
        const FBuildingDef* D=Buildings.Find(B.Type);if(!D||B.HP<=0)continue;
        for(const FCombatRect& R:D->CombatRects)Occupied.Add(FIntRect(FMath::FloorToInt(B.X+R.Min.X),FMath::FloorToInt(B.Y+R.Min.Y),FMath::CeilToInt(B.X+R.Max.X),FMath::CeilToInt(B.Y+R.Max.Y)));
    }
    TArray<BYMWorkerMovement::FRoutePoint> GroundRoute;double IgnoredDuration=0;
    const FIntRect Bounds(YardMinX(Y),YardMinY(Y),YardMinX(Y)+YardWidth(Y),YardMinY(Y)+YardHeight(Y));
    if(!BYMWorkerMovement::PlanRoute(Start,Target,Bounds,Occupied,GroundRoute,IgnoredDuration)||GroundRoute.Num()<1)
        return Reply(false,TEXT("A route to the Monster Juicer could not be found."));
    TArray<FYard::FJuicerJourney> Added;TArray<FString> Types;Counts.GetKeys(Types);Types.Sort();
    const FBuildingDef* HomeDefinition=Buildings.Find(Home->Type);
    const double HomeSpan=FMath::Max(1.,static_cast<double>(HomeDefinition?HomeDefinition->Cells:1)-1.);
    const uint32 BatchSeed=GetTypeHash(NewId());
    for(const FString& Type:Types)
    {
        const FMonsterDef& M=Monsters.FindChecked(Type);const FMonsterStats& S=MonsterStats(Y,M);
        for(int32 Unit=0;Unit<Counts.FindChecked(Type);++Unit)
        {
            FYard::FJuicerJourney J;J.Id=NewId();J.Type=Type;J.Building=Machine->Id;J.Level=OwnedMonsterLevel(Y,Type);
            // The count-based roster has no persistent idle actor positions.
            // Distribute reserved residents inside their own Housing/Bunker;
            // each follows its real saved path at source speed, with no timer stagger.
            const double XPhase=(BatchSeed&65535U)/65536.+Added.Num()*.6180339887498948;
            const double YPhase=(BatchSeed>>16)/65536.+Added.Num()*.4142135623730950;
            const FVector2D ResidentStart(Home->X+.5+(XPhase-std::floor(XPhase))*HomeSpan,
                Home->Y+.5+(YPhase-std::floor(YPhase))*HomeSpan);
            BYMWorkerMovement::FRoutePoint First;First.Position=ResidentStart;J.Route.Add(First);
            if(M.bFlying){First.Position=Target;J.Route.Add(First);}
            else for(const BYMWorkerMovement::FRoutePoint& Point:GroundRoute)J.Route.Add(Point);
            double Duration=0;
            for(int32 Index=0;Index<J.Route.Num();++Index)
            {
                if(Index>0)Duration+=ProjectedLength(J.Route[Index].Position-J.Route[Index-1].Position)/FMath::Max(.001,S.Speed*MovementMultiplier());
                J.Route[Index].AtSeconds=Duration;J.Route[Index].bHop=false;
            }
            // Flyers descend into the machine in the original .4 second tween.
            if(M.bFlying){BYMWorkerMovement::FRoutePoint Landing=J.Route.Last();Duration+=.4;Landing.AtSeconds=Duration;J.Route.Add(Landing);}
            if(Duration<.05){BYMWorkerMovement::FRoutePoint End=J.Route.Last();Duration=.05;End.AtSeconds=Duration;J.Route.Add(End);}
            J.StartedAt=Now;J.ArrivalAt=Now+Duration;Added.Add(MoveTemp(J));
        }
    }
    // Validate and plan every species before consuming any owned creature.
    for(const auto& Pair:Counts)
    {
        if(Bunker){Bunker->Garrison.FindChecked(Pair.Key)-=Pair.Value;if(Bunker->Garrison.FindRef(Pair.Key)==0)Bunker->Garrison.Remove(Pair.Key);}
        else Y.Army.FindChecked(Pair.Key)-=Pair.Value;
    }
    for(FYard::FJuicerJourney& J:Added)Y.JuicerJourneys.Add(MoveTemp(J));
    RecordMissionJuice(Y, Counts); // BUILDING9.Prep: dispatch, not the later Goo payout.
    Y.JuicerJourneys.StableSort([](const FYard::FJuicerJourney& A,const FYard::FJuicerJourney& B){return A.ArrivalAt<B.ArrivalAt;});
    return Reply(true,TEXT("Selected monsters are travelling to the Juicer. Goo is credited when each arrives, within available storage."));
}
void FBYMSimulation::FImpl::AdvanceJuicer(FYard& Y,double At)
{
    // Process in arrival order, including after restart. Removal and payout are
    // one host mutation; already consumed journeys never remain in a save.
    for(int32 Index=0;Index<Y.JuicerJourneys.Num();)
    {
        const FYard::FJuicerJourney& J=Y.JuicerJourneys[Index];if(J.ArrivalAt>At)break;
        const FBuilding* B=FindBuilding(Y,J.Building);const FMonsterDef* M=Monsters.Find(J.Type);
        if(B&&M)
        {
            const int32 Percent=40+20*FMath::Clamp(B->Level,1,3);const int64 Goo=MonsterStats(Y,*M).Goo;
            const int64 Credit=(Goo*Percent+99)/100;
            Y.Resource[3]+=FMath::Min<int64>(Credit,FMath::Max<int64>(0,Storage(Y)-Y.Resource[3]));
            FYard::FJuicerActivity& A=Y.JuicerActivity.FindOrAdd(B->Id);
            BYMBuildingAnimation::QueueJuicer(A.Clock,J.ArrivalAt,static_cast<int32>(FMath::Min<int64>(70,(Goo+399)/400)));
            A.LastArrivalAt=J.ArrivalAt;A.Sequence=A.Sequence==MAX_int32?1:A.Sequence+1;
            FObject Effect=Obj();Effect->SetStringField(TEXT("id"),J.Id);Effect->SetStringField(TEXT("building"),J.Building);
            Effect->SetStringField(TEXT("type"),J.Type);Effect->SetNumberField(TEXT("at"),J.ArrivalAt);Y.JuicerEffects.Add(Effect);
        }
        Y.JuicerJourneys.RemoveAt(Index);
    }
    Y.JuicerEffects.RemoveAll([At](const FObject& E){return Number(E,TEXT("at"))<At-10.;});
    if(Y.JuicerEffects.Num()>1000)Y.JuicerEffects.RemoveAt(0,Y.JuicerEffects.Num()-1000);
    for(auto& Pair:Y.JuicerActivity)BYMBuildingAnimation::AdvanceJuicer(Pair.Value.Clock,At);
}
void FBYMSimulation::FImpl::WriteMonsterManagement(const FYard& Y,const FObject& O,bool bSave,bool bHomeSummary) const
{
    // Only home owns the controls. Public actors belong to the visible yard.
    if (bHomeSummary)
    {
        O->SetObjectField(TEXT("hcc"), ControlCenterJSON(Y));
        O->SetObjectField(TEXT("juicer"), JuicerJSON(Y));
        return;
    }
    FObject Save=Obj();FArray Waiting;
    if(bSave)
    {
        Save->SetNumberField(TEXT("version"),1);
        for(const FTraining& T:Y.Queue)
        {
            const FBuilding* B=FindBuilding(Y,T.Building);if(!B||B->Type!=16)continue;
            FObject E=Obj();E->SetStringField(TEXT("id"),T.Id);E->SetStringField(TEXT("building"),T.Building);E->SetStringField(TEXT("type"),T.Type);
            E->SetNumberField(TEXT("count"),T.Count);E->SetNumberField(TEXT("priceScale"),T.PriceScale);Waiting.Add(MakeShared<FJsonValueObject>(E));
        }
        Save->SetArrayField(TEXT("hccQueue"),Waiting);
    }
    FArray Journeys;
    for(const FYard::FJuicerJourney& J:Y.JuicerJourneys)
    {
        // This is the viewed yard's public actor subset, never the requesting
        // player's private army. Large reserved batches still process in full.
        if(!bSave&&Journeys.Num()>=50)break;
        FObject E=Obj();E->SetStringField(TEXT("id"),J.Id);E->SetStringField(TEXT("type"),J.Type);E->SetStringField(TEXT("building"),J.Building);
        E->SetNumberField(TEXT("level"),J.Level);E->SetNumberField(TEXT("startedAt"),J.StartedAt);E->SetNumberField(TEXT("arrivalAt"),J.ArrivalAt);
        const FMonsterDef* M=Monsters.Find(J.Type);
        if(!bSave){E->SetBoolField(TEXT("flying"),M&&M->bFlying);E->SetNumberField(TEXT("blendAmount"),M?static_cast<double>(FMath::Min<int64>(70,(MonsterStats(Y,*M).Goo+399)/400)):1);}
        FArray Route;for(const BYMWorkerMovement::FRoutePoint& Point:J.Route)
        {
            FObject R=Obj();R->SetNumberField(TEXT("x"),Point.Position.X);R->SetNumberField(TEXT("y"),Point.Position.Y);
            R->SetNumberField(TEXT("seconds"),Point.AtSeconds);Route.Add(MakeShared<FJsonValueObject>(R));
        }
        E->SetArrayField(TEXT("route"),Route);Journeys.Add(MakeShared<FJsonValueObject>(E));
    }
    FArray Activity;TArray<FString> BuildingsWithActivity;Y.JuicerActivity.GetKeys(BuildingsWithActivity);BuildingsWithActivity.Sort();
    for(const FString& BuildingId:BuildingsWithActivity)
    {
        const FYard::FJuicerActivity& A=Y.JuicerActivity.FindChecked(BuildingId);BYMBuildingAnimation::FJuicerClock Clock=A.Clock;
        if(!bSave)BYMBuildingAnimation::AdvanceJuicer(Clock,Now);
        FObject E=Obj();E->SetStringField(TEXT("building"),BuildingId);E->SetNumberField(TEXT("lastArrivalAt"),A.LastArrivalAt);E->SetNumberField(TEXT("sequence"),A.Sequence);
        E->SetNumberField(TEXT("clockAt"),Now);E->SetNumberField(TEXT("displayTick"),static_cast<double>(Clock.DisplayTick));
        E->SetNumberField(TEXT("nextFrame"),Clock.NextFrame);E->SetNumberField(TEXT("displayedFrame"),Clock.DisplayedFrame);E->SetNumberField(TEXT("pendingBlend"),Clock.PendingBlend);
        E->SetNumberField(TEXT("soundSequence"),static_cast<double>(Clock.SoundSequence));E->SetNumberField(TEXT("gibSequence"),static_cast<double>(Clock.GibSequence));E->SetNumberField(TEXT("lastGibCount"),Clock.LastGibCount);
        Activity.Add(MakeShared<FJsonValueObject>(E));
    }
    FArray Effects;
    for(int32 Index=bSave?0:FMath::Max(0,Y.JuicerEffects.Num()-50);Index<Y.JuicerEffects.Num();++Index)
        Effects.Add(MakeShared<FJsonValueObject>(bSave ? Y.JuicerEffects[Index] : CopySnapshotRecord(Y.JuicerEffects[Index])));
    if(bSave)
    {
        Save->SetArrayField(TEXT("journeys"),Journeys);Save->SetArrayField(TEXT("effects"),Effects);Save->SetArrayField(TEXT("activity"),Activity);
        O->SetObjectField(TEXT("monsterManagement"),Save);
    }
    else
    {
        O->SetArrayField(TEXT("juicerJourneys"),Journeys);O->SetArrayField(TEXT("juicerEffects"),Effects);O->SetArrayField(TEXT("juicerActivity"),Activity);
    }
}
bool FBYMSimulation::FImpl::ReadMonsterManagement(FYard& Y,const FObject& O,FString& Error)
{
    if(!O->HasField(TEXT("monsterManagement")))return true; // Existing schemas 1-5 retain all paid Hatchery entries.
    const FObject State=Child(O,TEXT("monsterManagement"));int32 Version=0;
    auto Fail=[&](const TCHAR* Detail){Error=FString(TEXT("Invalid monster-management save: "))+Detail;return false;};
    if(!State||!Integer(State,TEXT("version"),1,1,Version))return Fail(TEXT("version"));
    const FArray* Queue=nullptr;const FArray* Journeys=nullptr;const FArray* Effects=nullptr;const FArray* Activity=nullptr;
    if(!State->TryGetArrayField(TEXT("hccQueue"),Queue)||!Queue||Queue->Num()>7
        ||!State->TryGetArrayField(TEXT("journeys"),Journeys)||!Journeys||Journeys->Num()>1000
        ||!State->TryGetArrayField(TEXT("effects"),Effects)||!Effects||Effects->Num()>1000
        ||!State->TryGetArrayField(TEXT("activity"),Activity)||!Activity||Activity->Num()>1000)return Fail(TEXT("bounded arrays"));
    TSet<FString> Ids;
    for(const FTraining& T:Y.Queue)Ids.Add(T.Id);
    for(const auto& V:*Queue)
    {
        if(!V||V->Type!=EJson::Object)return Fail(TEXT("HCC entry"));const FObject E=V->AsObject();FTraining T;
        T.Id=Str(E,TEXT("id"));T.Type=Str(E,TEXT("type"));T.Building=Str(E,TEXT("building"));const FBuilding* B=FindBuilding(Y,T.Building);
        if(T.Id.IsEmpty()||T.Id.Len()>80||Ids.Contains(T.Id)||!B||B->Type!=16||B->Level<1||B->HP<=0
            ||!Monsters.Contains(T.Type)||MonsterLevel(Y,T.Type)<1||!Integer(E,TEXT("count"),1,20,T.Count)
            ||!Integer(E,TEXT("priceScale"),1,3,T.PriceScale)||T.PriceScale==2)return Fail(TEXT("HCC ownership, species, or count"));
        Ids.Add(T.Id);Y.Queue.Add(MoveTemp(T));
    }
    for(const auto& V:*Journeys)
    {
        if(!V||V->Type!=EJson::Object)return Fail(TEXT("journey object"));const FObject E=V->AsObject();FYard::FJuicerJourney J;
        J.Id=Str(E,TEXT("id"));J.Type=Str(E,TEXT("type"));J.Building=Str(E,TEXT("building"));const FMonsterDef* M=Monsters.Find(J.Type);const FBuilding* B=FindBuilding(Y,J.Building);
        J.StartedAt=Number(E,TEXT("startedAt"),-1);J.ArrivalAt=Number(E,TEXT("arrivalAt"),-1);
        if(J.Id.IsEmpty()||J.Id.Len()>80||Ids.Contains(J.Id)||!M||!IsOperationalMonster(J.Type)||!B||B->Type!=9||B->Level<1
            ||OwnedMonsterLevel(Y,J.Type)<1||!Integer(E,TEXT("level"),1,OwnedMonsterLevel(Y,J.Type),J.Level)
            ||J.StartedAt<0||J.StartedAt>Now+86400||J.ArrivalAt<=J.StartedAt||J.ArrivalAt-J.StartedAt>86400)return Fail(TEXT("journey ownership or clock"));
        const FArray* Route=nullptr;if(!E->TryGetArrayField(TEXT("route"),Route)||!Route||Route->Num()<2||Route->Num()>2048)return Fail(TEXT("journey route"));
        double Previous=-1;
        for(const auto& RV:*Route)
        {
            if(!RV||RV->Type!=EJson::Object)return Fail(TEXT("route point"));const FObject R=RV->AsObject();BYMWorkerMovement::FRoutePoint Point;
            Point.Position=FVector2D(Number(R,TEXT("x"),-10000),Number(R,TEXT("y"),-10000));Point.AtSeconds=Number(R,TEXT("seconds"),-1);
            if(Point.Position.X<YardMinX(Y)-2||Point.Position.Y<YardMinY(Y)-2||Point.Position.X>YardMinX(Y)+YardWidth(Y)+2||Point.Position.Y>YardMinY(Y)+YardHeight(Y)+2
                ||Point.AtSeconds<0||Point.AtSeconds<Previous||Point.AtSeconds>86400)return Fail(TEXT("route bounds"));
            Previous=Point.AtSeconds;J.Route.Add(Point);
        }
        if(J.Route[0].AtSeconds!=0||FMath::Abs(J.Route.Last().AtSeconds-(J.ArrivalAt-J.StartedAt))>.001
            ||(J.Route.Last().Position-CombatCenter(*B)).Size()>.001)return Fail(TEXT("route arrival"));
        Ids.Add(J.Id);Y.JuicerJourneys.Add(MoveTemp(J));
    }
    Y.JuicerJourneys.StableSort([](const FYard::FJuicerJourney& A,const FYard::FJuicerJourney& B){return A.ArrivalAt<B.ArrivalAt;});
    TSet<FString> EffectIds;
    for(const auto& V:*Effects)
    {
        if(!V||V->Type!=EJson::Object)return Fail(TEXT("effect object"));const FObject E=V->AsObject();const FString Id=Str(E,TEXT("id"));
        const FBuilding* B=FindBuilding(Y,Str(E,TEXT("building")));const double At=Number(E,TEXT("at"),-1);
        if(Id.IsEmpty()||Id.Len()>80||Ids.Contains(Id)||EffectIds.Contains(Id)||!B||B->Type!=9||!Monsters.Contains(Str(E,TEXT("type")))||At<0||At>Now+86400)return Fail(TEXT("effect identity or clock"));
        EffectIds.Add(Id);Y.JuicerEffects.Add(E);
    }
    for(const auto& V:*Activity)
    {
        if(!V||V->Type!=EJson::Object)return Fail(TEXT("activity object"));const FObject E=V->AsObject();const FString Id=Str(E,TEXT("building"));const FBuilding* B=FindBuilding(Y,Id);
        FYard::FJuicerActivity A;A.LastArrivalAt=Number(E,TEXT("lastArrivalAt"),-1);const double Tick=Number(E,TEXT("displayTick"),-2),Sound=Number(E,TEXT("soundSequence"),-1),Gibs=Number(E,TEXT("gibSequence"),-1);
        if(!B||B->Type!=9||Y.JuicerActivity.Contains(Id)||A.LastArrivalAt<0||A.LastArrivalAt>Now+86400
            ||!Integer(E,TEXT("sequence"),0,MAX_int32,A.Sequence)||Tick< -1||Tick>1.e12||std::floor(Tick)!=Tick
            ||Tick>std::floor((Now+86400)*20)||Sound<0||Sound>1.e12||std::floor(Sound)!=Sound||Gibs<0||Gibs>1.e12||std::floor(Gibs)!=Gibs
            ||!Integer(E,TEXT("nextFrame"),0,51,A.Clock.NextFrame)||!Integer(E,TEXT("displayedFrame"),0,51,A.Clock.DisplayedFrame)
            ||!Integer(E,TEXT("pendingBlend"),0,70,A.Clock.PendingBlend)||!Integer(E,TEXT("lastGibCount"),0,70,A.Clock.LastGibCount))return Fail(TEXT("activity clock"));
        A.Clock.DisplayTick=static_cast<int64>(Tick);A.Clock.SoundSequence=static_cast<int64>(Sound);A.Clock.GibSequence=static_cast<int64>(Gibs);Y.JuicerActivity.Add(Id,A);
    }
    return true;
}
