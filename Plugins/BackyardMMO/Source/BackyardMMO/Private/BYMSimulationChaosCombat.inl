// Original Decoy/Jars/Vacuum. All mutations and clocks belong to the host.
FObject FBYMSimulation::FImpl::ChaosLaunchJSON(const FBattle& B) const
{
    FObject O=Obj();const FYard* Y=FindYard(B.Attacker);FString Reason;
    O->SetStringField(TEXT("battle"),B.Id);O->SetBoolField(TEXT("used"),!B.Chaos.Id.IsEmpty());
    if(!Y)return O;
    const FString Type=Y->ChaosStock;const auto* Definition=ChaosWeapon(Type);const int32 Level=ChaosLevel(*Y,Type);
    O->SetStringField(TEXT("type"),Type);O->SetStringField(TEXT("stockId"),Y->ChaosStockId);
    O->SetNumberField(TEXT("level"),Level);O->SetNumberField(TEXT("revision"),Y->ChaosRevision);
    if(!B.Chaos.Id.IsEmpty())Reason=TEXT("A Chaos weapon has already been used in this invasion.");
    else if(B.EndsAt<=Now)Reason=TEXT("The invasion timer has ended.");
    else if(!Definition||Level<1||Level>10||Y->ChaosStockId.IsEmpty())Reason=TEXT("Build a Chaos weapon in your Chaos Factory first.");
    const FYard* D=FindYard(B.Defender);
    if(Reason.IsEmpty()&&D&&D->bInferno)Reason=TEXT("Chaos weapons can only be launched in surface yards.");
    if(Definition&&Level>=1&&Level<=10)
    {
        const auto& S=Definition->Levels[Level-1];O->SetNumberField(TEXT("rangePixels"),S.Range);
        O->SetNumberField(TEXT("duration"),S.Duration);O->SetNumberField(TEXT("damage"),S.Damage);
        O->SetNumberField(TEXT("durability"),S.Durability);O->SetNumberField(TEXT("lootRate"),S.LootRate);
        if(Reason.IsEmpty()&&Type==TEXT("vacuum")&&(!D||!D->Buildings.ContainsByPredicate([](const FBuilding& F){return (F.Type==14||F.Type==139)&&F.HP>0&&F.Level>0;})))
            Reason=TEXT("The Loot-o-Tron needs a surviving Town Hall or Resource Outpost.");
    }
    O->SetStringField(TEXT("targetKind"),Type==TEXT("vacuum")?TEXT("automatic"):(Type==TEXT("jars")?TEXT("towers"):TEXT("ground")));O->SetBoolField(TEXT("canDeploy"),Reason.IsEmpty());O->SetBoolField(TEXT("available"),Reason.IsEmpty());O->SetStringField(TEXT("reason"),Reason);return O;
}

FString FBYMSimulation::FImpl::ExecuteChaosDeploy(FYard& Actor,const FObject& P)
{
    FBattle* B=Battles.Find(Actor.Id);
    if(!B||B->Attacker!=Actor.Id||Str(P,TEXT("battle"))!=B->Id)return Reply(false,TEXT("This Chaos command belongs to another invasion."));
    if(B->EndsAt<=Now||!B->Chaos.Id.IsEmpty())return Reply(false,TEXT("A Chaos weapon cannot be launched again in this invasion."));
    const FString Type=Str(P,TEXT("type"));const auto* Definition=ChaosWeapon(Type);const int32 Level=ChaosLevel(Actor,Type);
    if(!Definition||Level<1||Level>10||Actor.ChaosStock!=Type||Actor.ChaosStockId.IsEmpty()
        ||Str(P,TEXT("stockId"))!=Actor.ChaosStockId||Number(P,TEXT("level"),-1)!=Level||Number(P,TEXT("revision"),-1)!=Actor.ChaosRevision)
        return Reply(false,TEXT("Your Chaos weapon has changed. Select the current stock again."));
    FYard* Yard=FindYard(B->Defender);if(!Yard)return Reply(false,TEXT("The defending yard is unavailable."));
    if(Yard->bInferno)return Reply(false,TEXT("Chaos weapons can only be launched in surface yards."));
    const auto& S=Definition->Levels[Level-1];FChaosBattle C;C.Id=NewId();C.Type=Type;C.StockId=Actor.ChaosStockId;
    C.Level=Level;C.Revision=Actor.ChaosRevision;C.StartedAt=B->SimulatedAt;C.Multiplier=DamageMultiplier();C.Seed=GetTypeHash(C.Id);if(C.Seed==0)C.Seed=1;
    if(Type==TEXT("vacuum"))
    {
        const FBuilding* Target=Yard->Buildings.FindByPredicate([](const FBuilding& F){return (F.Type==14||F.Type==139)&&F.HP>0&&F.Level>0;});
        if(!Target)return Reply(false,TEXT("The Loot-o-Tron needs a surviving Town Hall or Resource Outpost."));
        C.Target=Target->Id;C.Position=FVector2D(Target->X,Target->Y);C.HP=S.Durability;
        FYard* Pool=ChaosLootOwner(*B);if(!Pool)return Reply(false,TEXT("This territory has no resource owner."));
        int64 Total=0;for(int64 Resource:Pool->Resource)Total+=Resource;
        C.LootCap=Target->Type==139?Total/10:static_cast<int64>(ResourceLimit)*4;
    }
    else
    {
        double X=0,Y=0;
        if(!P->TryGetNumberField(TEXT("x"),X)||!P->TryGetNumberField(TEXT("y"),Y)||!FMath::IsFinite(X)||!FMath::IsFinite(Y)
            ||X<YardMinX(*Yard)||Y<YardMinY(*Yard)||X>=YardMinX(*Yard)+YardWidth(*Yard)||Y>=YardMinY(*Yard)+YardHeight(*Yard))
            return Reply(false,TEXT("Choose a point inside the defending yard."));
        C.Position=FVector2D(X,Y);
        for(const FBuilding& F:Yard->Buildings)
        {
            const FBuildingDef* D=this->Definition(F);if(!D||F.HP<=0||D->Type==TEXT("mushroom"))continue;
            if(Type==TEXT("decoy"))
            {
                if(D->Type!=TEXT("trap")&&D->Type!=TEXT("decoration")&&BYMCatapultRules::BuildingAdmission(C.Position,CatapultBuildingCenter(F),30.,D->SourceSize))
                    return Reply(false,TEXT("Place the Decoy on clear ground, away from buildings."));
            }
            else if(Type==TEXT("jars")&&BYMChaosCombatRules::Jarable(F.Type)&&BYMCatapultRules::BuildingAdmission(C.Position,CatapultBuildingCenter(F),S.Range,D->SourceSize))
            {FChaosJar J;J.Building=F.Id;J.HP=S.Durability;C.Jars.Add(J);}
        }
        if(Type==TEXT("jars")&&C.Jars.IsEmpty())return Reply(false,TEXT("Target at least one defense tower. Bunkers and Stronghold cores cannot be jarred."));
    }
    const FString ConsentError=ShieldConsentReason(Actor,*B,P);if(!ConsentError.IsEmpty())return Reply(false,ConsentError);
    Actor.ChaosStock.Reset();Actor.ChaosStockId.Reset();Actor.ChaosRevision=FMath::Min(1000000000,Actor.ChaosRevision+1);
    B->Chaos=MoveTemp(C);BreakAttackProtection(Actor,*B);
    FBuilding Empty;CombatEvent(*B,TEXT("chaosLaunch"),B->Chaos.Id,B->Chaos.Target,B->Chaos.Position,B->Chaos.Position,Type,Empty,false,0);
    FObject O=Obj();O->SetBoolField(TEXT("ok"),true);O->SetStringField(TEXT("message"),TEXT("Chaos weapon launched."));O->SetObjectField(TEXT("chaosLaunch"),ChaosLaunchJSON(*B));return Encode(O);
}

bool FBYMSimulation::FImpl::ChaosBuildingImmune(const FBattle& B,const FString& Id) const
{
    if(B.Chaos.Type!=TEXT("jars"))return false;
    const FChaosJar* J=B.Chaos.Jars.FindByPredicate([&](const FChaosJar& V){return V.Building==Id;});
    return J&&(J->HP>0||(J->BreakAt>0&&B.SimulatedAt<J->BreakAt+(23.-J->BreakFrame)/BYMChaosCombatRules::SourceHz));
}

bool FBYMSimulation::FImpl::ChaosJarShot(FBattle& B,FBuilding& Building,const FString& Target,const FVector2D& Point)
{
    if(B.Chaos.Type!=TEXT("jars")||B.SimulatedAt+1e-9<B.Chaos.StartedAt+.6)return false;
    FChaosJar* J=B.Chaos.Jars.FindByPredicate([&](const FChaosJar& V){return V.Building==Building.Id&&V.HP>0;});
    const FLevel* L=Stats(Building);if(!J||!L)return false;
    const auto* Definition=ChaosWeapon(B.Chaos.Type);if(!Definition)return false;
    const double Maximum=Definition->Levels[B.Chaos.Level-1].Durability;
    const int32 Frame=BYMChaosCombatRules::CrackFrame(J->HP,Maximum);
    const double Raw=BYMChaosCombatRules::ShotDamage(L->Damage,Building.HP,L->HP,DamageMultiplier()*MapTowerBonus(B)*StoreTowerDamage(B,Building.Type,B.SimulatedAt),Building.Type);
    const double Applied=FMath::Min(J->HP,Raw);J->HP=FMath::Max(0.,J->HP-Raw);
    FDefenseVisual& Visual=B.DefenseVisuals.FindOrAdd(Building.Id);Visual.Target=Target;Visual.Facing=(Point-CombatCenter(Building)).GetSafeNormal();Visual.LastAttackAt=B.SimulatedAt;++Visual.AttackSequence;
    CombatEvent(B,TEXT("chaosJarHit"),Building.Id,Building.Id,CombatCenter(Building),CombatCenter(Building),TEXT("jars"),Building,false,Applied);
    if(J->HP<=0){J->BreakAt=B.SimulatedAt;J->BreakFrame=Frame;CombatEvent(B,TEXT("chaosJarBreak"),B.Chaos.Id,Building.Id,CombatCenter(Building),CombatCenter(Building),TEXT("jars"),Building,false,0);}
    return true;
}

FYard* FBYMSimulation::FImpl::ChaosLootOwner(FBattle& B)
{
    const FMapCell* Cell=MapCells.Find(B.MapCellId);
    if(Cell&&Cell->Kind!=101&&!Cell->Owner.IsEmpty())return FindYard(Cell->Owner);
    return FindYard(B.Defender);
}
FVector2D FBYMSimulation::FImpl::ChaosHosePosition(const FBattle& B,const FYard& Yard) const
{
    const FBuilding* Target=FindBuilding(Yard,B.Chaos.Target);if(!Target)return B.Chaos.Position;
    const double Age=FMath::Max(0.,B.SimulatedAt-B.Chaos.StartedAt),T=FMath::Min(1.,Age/2.);
    const double Ease=T>=1.?1.:1.-std::pow(2.,-10.*T);
    // Town Hall source spout(1,-67). ResourceOutpost uses its core anchor.
    const double EndY=Target->Type==14?-117.:-50.;
    return BYMChaosCombatRules::Grid(BYMChaosCombatRules::Screen(FVector2D(Target->X,Target->Y))+FVector2D(0.,-400.+(400.+EndY)*Ease));
}

void FBYMSimulation::FImpl::ChaosExplosion(FBattle& B,FYard& Yard)
{
    FChaosBattle& C=B.Chaos;if(C.Type!=TEXT("decoy")||C.bExploded)return;
    const auto* Definition=ChaosWeapon(C.Type);if(!Definition||C.Level<1||C.Level>10)return;
    C.bExploded=true;C.bFinished=true;C.FinishedAt=B.SimulatedAt;
    const auto& S=Definition->Levels[C.Level-1];FTroop Source;Source.Id=C.Id;Source.Type=TEXT("decoy");Source.Position=C.Position;
    double Total=0.;
    for(FBuilding& F:Yard.Buildings)
    {
        if(F.HP<=0||F.Type==114||F.Type==139||ChaosBuildingImmune(B,F.Id))continue;
        const FBuildingDef* D=this->Definition(F);if(!D||D->Type==TEXT("mushroom"))continue;
        const double Distance=ProjectedLength(FVector2D(F.X,F.Y)-C.Position)*20.;if(Distance>=S.Range*.65)continue;
        const double Armor=F.Fortification>0?1.-(F.Fortification*10.+10.)*.01:1.;
        const double MapArmor=MapAttackBonus(B)>0?MapBuildingDamageMultiplier(B)/MapAttackBonus(B):1.;
        const double Raw=BYMChaosCombatRules::LinearDamage(S.Damage,Distance,S.Range)*C.Multiplier*Armor*MapArmor;
        const double Applied=FMath::Min(F.HP,Raw);F.HP=FMath::Max(0.,F.HP-Applied);Total+=Applied;
        CarnageLootBuilding(B,Yard,F,F.HP+Applied,2.);
        CombatEvent(B,TEXT("chaosHit"),C.Id,F.Id,C.Position,FVector2D(F.X,F.Y),C.Type,F,false,Applied);
        if(F.HP<=0)DestroyBattleBuilding(B,Yard,F,Source,Applied);
    }
    for(FBunkerDefender& Unit:B.Defenders)
    {
        if(Unit.HP<=0||Unit.bReturned||Unit.bRetreated)continue;
        const double Distance=ProjectedLength(Unit.Position-C.Position)*20.;if(Distance>S.Range)continue;
        const double Raw=BYMChaosCombatRules::LinearDamage(S.Damage,Distance,S.Range)*C.Multiplier;
        const double Applied=FMath::Min(Unit.HP,CatapultDamage(Unit,Raw,B.SimulatedAt));Unit.HP=FMath::Max(0.,Unit.HP-Applied);Total+=Applied;
        FBuilding Empty;CombatEvent(B,TEXT("chaosHit"),C.Id,Unit.Id,C.Position,Unit.Position,C.Type,Empty,false,Applied);
        if(Unit.HP<=0)RemoveBunkerDefender(B,Yard,Unit);
    }
    FBuilding Empty;CombatEvent(B,TEXT("chaosExplosion"),C.Id,C.Id,C.Position,C.Position,C.Type,Empty,false,Total);C.Lured.Reset();
}

bool FBYMSimulation::FImpl::ChaosLureBunker(FBattle& B,FYard& Yard,FBuilding& Home,double Step)
{
    const auto* Definition=ChaosWeapon(B.Chaos.Type);
    if(Home.Type!=22||!Definition||B.Chaos.Type!=TEXT("decoy")||B.Chaos.bFinished||B.SimulatedAt<B.Chaos.StartedAt+.6||Home.HP<=0||Home.Level<=0||HasWork(Home))return false;
    const double Range=Definition->Levels[B.Chaos.Level-1].Range;const FBuildingDef* D=this->Definition(Home);
    if(!D||!BYMCatapultRules::BuildingAdmission(B.Chaos.Position,CatapultBuildingCenter(Home),Range,D->SourceSize))return false;
    FBunkerState& State=B.Bunkers.FindOrAdd(Home.Id);const double Before=State.DoorFrame;
    State.DoorFrame=FMath::Min(static_cast<double>(BYMBunkerRules::DoorFrames),State.DoorFrame+Step*BYMBunkerRules::DoorFrameRate);
    State.State=State.DoorFrame>=BYMBunkerRules::DoorFrames?TEXT("open"):TEXT("opening");if(Before==0){State.StateStartedAt=B.SimulatedAt;State.ReleaseRemaining=0.;}
    if(State.DoorFrame<BYMBunkerRules::DoorFrames)return true;
    // Each visual source tick ejects one of every available species. Accumulate
    // per bunker; it must not depend on ordinary enemy acquisition/release delay.
    State.ReleaseRemaining-=Step;
    int32 Pulses=0;while(State.ReleaseRemaining<=1e-9&&Pulses<8){State.ReleaseRemaining+=1./40.;++Pulses;}
    TArray<FString> Species;Home.Garrison.GetKeys(Species);Species.Sort();
    for(int32 Pulse=0;Pulse<Pulses;++Pulse)for(const FString& Type:Species)
    {
        const FMonsterDef* M=Monsters.Find(Type);if(!M)continue;int32 Active=0;
        for(const FBunkerDefender& U:B.Defenders)if(U.Bunker==Home.Id&&U.Type==Type&&U.HP>0&&!U.bReturned)++Active;
        if(Home.Garrison.FindRef(Type)<=Active)continue;
        FBunkerDefender* Unit=B.Defenders.FindByPredicate([&](const FBunkerDefender& U){return U.Bunker==Home.Id&&U.Type==Type&&U.HP>0&&U.bReturned;});
        if(!Unit){if(B.Defenders.Num()>=1024)break;FBunkerDefender New;New.Id=NewId();New.Bunker=Home.Id;New.Type=Type;B.Defenders.Add(MoveTemp(New));Unit=&B.Defenders.Last();}
        Unit->Level=FMath::Max(1,MonsterLevel(Yard,Type));Unit->HP=MonsterStats(*M,Unit->Level).HP;InitializeLabTroop(*Unit,DefensiveLabLevel(B,Type),true);RefreshStoreCombatTroop(*Unit,B,true);B.bHasLabCombat|=Unit->LabLevel>0;
        Unit->bReturned=false;Unit->bDeathHandled=false;Unit->State=TEXT("moving");Unit->Target.Reset();Unit->TargetCreep.Reset();Unit->Path.Reset();Unit->RepathAt=0;Unit->AttackCooldown=0;
        Unit->Position=BunkerDoorPoint(Home,B.Chaos.Position);Unit->TargetPosition=B.Chaos.Position;Unit->DeployedAt=B.SimulatedAt;B.Chaos.Lured.Add(Unit->Id);
    }
    return true;
}
bool FBYMSimulation::FImpl::ChaosLureDefender(FBattle& B,FYard& Yard,FBunkerDefender& U,double Step)
{
    FChaosBattle& C=B.Chaos;const auto* Definition=ChaosWeapon(C.Type);
    const bool Lure=Definition&&C.Type==TEXT("decoy")&&!C.bFinished&&B.SimulatedAt>=C.StartedAt+.6&&!IsChampionTroop(U)&&U.HP>0&&!U.bReturned&&!U.bRetreated
        &&ProjectedLength(U.Position-C.Position)*20.<=Definition->Levels[C.Level-1].Range;
    if(!Lure)
    {
        if(C.Lured.Contains(U.Id)){C.Lured.Remove(U.Id);U.Target.Reset();U.TargetCreep.Reset();U.Path.Reset();U.RepathAt=0;U.RetargetRemaining=0;}
        return false;
    }
    C.Lured.Add(U.Id);U.Target.Reset();U.TargetCreep.Reset();const FMonsterDef* M=Monsters.Find(U.Type);if(!M)return true;
    const FVector2D Destination=C.Position+FVector2D(1.,1.);
    const bool Arrived=MoveToUnit(U,Yard,Destination,1.,MonsterStats(*M,U.Level).Speed*BYMBunkerRules::DefenderSpeedMultiplier,Step,U.Bunker,B.SimulatedAt);
    U.State=Arrived?TEXT("idle"):TEXT("moving");U.TargetPosition=Destination;return true;
}

void FBYMSimulation::FImpl::EndChaos(FBattle& B,FYard& Yard,bool bExplode)
{
    if(B.Chaos.Id.IsEmpty())return;
    if(bExplode&&B.Chaos.Type==TEXT("decoy")&&!B.Chaos.bFinished)ChaosExplosion(B,Yard);
    if(!B.Chaos.bFinished){B.Chaos.bFinished=true;B.Chaos.FinishedAt=B.SimulatedAt;}
    B.Chaos.Projectiles.Reset();B.Chaos.Lured.Reset();
}
bool FBYMSimulation::FImpl::ChaosKeepsBattle(const FBattle& B) const
{
    if(B.Chaos.Id.IsEmpty())return false;
    if(!B.Chaos.bFinished)return true;
    for(const FChaosJar& J:B.Chaos.Jars)if(ChaosBuildingImmune(B,J.Building))return true;
    return !B.Chaos.Projectiles.IsEmpty();
}

bool FBYMSimulation::FImpl::ChaosVacuumTower(FBattle& B,FYard& Yard,FBuilding& Building,double Step)
{
    if(Building.Type==115&&ChaosAerialTower(B,Yard,Building,Step))return true;
    FChaosBattle& C=B.Chaos;const FLevel* L=Stats(Building);
    if(Building.Type==115)return false;
    if(C.Type!=TEXT("vacuum")||C.bFinished||C.HP<=0||!BYMChaosCombatRules::CanShootHose(Building.Type)||!L||Building.Level<=0||Building.HP<=0||HasWork(Building))return false;
    const FVector2D Point=ChaosHosePosition(B,Yard),Origin=CombatCenter(Building);
    const bool InRange=ProjectedLength(Point-FVector2D(Building.X,Building.Y))*20.<=L->Range*20.;
    bool Ordinary=false;
    for(const FTroop& T:B.Troops)if(T.HP>0&&LabTargetable(T)&&(Building.Type!=115||UnitFlying(T))&&(T.Position-Origin).Size()<=L->Range){Ordinary=true;break;}
    if(!C.HoseTowers.Contains(Building.Id))
    {
        if(!InRange||(Building.Type!=115&&Ordinary))return false;
        C.HoseTowers.Add(Building.Id);
        // Source acquisition imposes30 simulation ticks before the first shot.
        B.DefenseCooldown.FindOrAdd(Building.Id)=30./72.;
    }
    if(Building.Type==25&&!InRange){C.HoseTowers.Remove(Building.Id);return false;}
    double& Cooldown=B.DefenseCooldown.FindOrAdd(Building.Id);
    FDefenseBurst* Burst=nullptr;
    auto CoolTesla=[&]()
    {
        if(!Burst)return;const int32 Fired=L->BurstShots-Burst->ShotsRemaining;
        Burst->CoolingStartFrame=32+((Fired*4)%9);Burst->Phase=TEXT("cooling");Burst->PhaseSeconds=(55-Burst->CoolingStartFrame)*2./40.;
        Burst->Remaining=Burst->PhaseSeconds;Burst->StartedAt=B.SimulatedAt;Cooldown=0.;
    };
    if(Building.Type==25)
    {
        Burst=&B.DefenseBursts.FindOrAdd(Building.Id);
        if(Burst->Phase==TEXT("idle"))
        {Burst->Phase=TEXT("charging");Burst->PhaseSeconds=32./40.;Burst->Remaining=Burst->PhaseSeconds;Burst->StartedAt=B.SimulatedAt;Burst->ShotsRemaining=L->BurstShots;Cooldown=0;return true;}
        if(Burst->Phase==TEXT("charging")||Burst->Phase==TEXT("cooling"))
        {
            Burst->Remaining=FMath::Max(0.,Burst->Remaining-Step);if(Burst->Remaining>1e-9)return true;
            Burst->PhaseSeconds=0;Burst->StartedAt=B.SimulatedAt;
            if(Burst->Phase==TEXT("cooling")){Burst->Phase=TEXT("idle");Burst->ShotsRemaining=0;}
            else {Burst->Phase=TEXT("active");Cooldown=L->AttackInterval;}
            return true;
        }
    }
    Cooldown-=Step;if(Cooldown>1e-9)return true;
    const double Damage=std::trunc(L->Damage*(.5+.5*Building.HP/L->HP)*DamageMultiplier()*MapTowerBonus(B)*StoreTowerDamage(B,Building.Type,B.SimulatedAt));
    FDefenseVisual& Visual=B.DefenseVisuals.FindOrAdd(Building.Id);Visual.Target=C.Id;Visual.Facing=(Point-Origin).GetSafeNormal();Visual.LastAttackAt=B.SimulatedAt;++Visual.AttackSequence;
    if(Building.Type==25)
    {
        const double Applied=FMath::Min(C.HP,Damage);C.HP=FMath::Max(0.,C.HP-Applied);
        CombatEvent(B,TEXT("chaosHoseHit"),Building.Id,C.Id,Origin,Point,TEXT("vacuum"),Building,true,Applied);
    }
    else if(C.Projectiles.Num()<4096)
    {
        FChaosProjectile P;P.Id=NewId();P.Source=Building.Id;P.Damage=Damage;P.CreatedAt=B.SimulatedAt;
        P.Position=BYMChaosCombatRules::Screen(FVector2D(Building.X,Building.Y))+FVector2D(0.,Building.Type==21?-30.:-5.);
        P.Speed=L->ProjectileSpeed;C.Projectiles.Add(P);
        CombatEvent(B,TEXT("chaosHoseShot"),Building.Id,C.Id,Origin,Point,TEXT("vacuum"),Building,true,0);
    }
    Cooldown+=L->AttackInterval;if(Burst&&--Burst->ShotsRemaining<=0)CoolTesla();
    if(C.HP<=0){C.bFinished=true;C.FinishedAt=B.SimulatedAt;C.Projectiles.Reset();}
    return true;
}

void FBYMSimulation::FImpl::TickChaos(FBattle& B,FYard& Yard,double Step)
{
    FChaosBattle& C=B.Chaos;if(C.Id.IsEmpty())return;
    const auto* Definition=ChaosWeapon(C.Type);if(!Definition||C.Level<1||C.Level>10)return;
    const auto& S=Definition->Levels[C.Level-1];
    if(C.Type==TEXT("jars"))
    {
        bool Active=false;
        for(FChaosJar& J:C.Jars)
        {
            const FBuilding* F=FindBuilding(Yard,J.Building);
            if(!F||F->HP<=0){if(J.HP>0){J.HP=0;J.BreakAt=B.SimulatedAt;J.BreakFrame=0;}}
            if(ChaosBuildingImmune(B,J.Building))Active=true;
        }
        if(!Active&&!C.bFinished){C.bFinished=true;C.FinishedAt=B.SimulatedAt;}
        return;
    }
    if(C.bFinished)return;
    if(C.Type==TEXT("decoy"))
    {if(B.SimulatedAt+1e-9>=C.StartedAt+S.Duration)ChaosExplosion(B,Yard);return;}
    const FBuilding* Target=FindBuilding(Yard,C.Target);
    if(!Target||Target->HP<=0||C.HP<=0){EndChaos(B,Yard,false);return;}
    C.Accumulator+=Step;
    const FMapCell* Cell=MapCells.Find(B.MapCellId);
    const int64 Divisor=B.CarnageStage||(Cell&&Cell->Kind!=101&&Cell->Owner.IsEmpty())?5:1;
    FYard* Pool=ChaosLootOwner(B);FYard* Owner=FindYard(B.Attacker);
    while(C.Accumulator+1e-9>=BYMChaosCombatRules::Step&&!C.bFinished)
    {
        C.Accumulator=FMath::Max(0.,C.Accumulator-BYMChaosCombatRules::Step);
        C.Elapsed=FMath::Min(S.Duration,C.Elapsed+BYMChaosCombatRules::Step);
        const int64 Produced=static_cast<int64>(std::floor(C.Elapsed*S.LootRate+1e-7));
        int64 Amount=FMath::Max<int64>(0,Produced-C.LootProduced);C.LootProduced=Produced;
        if(Pool&&Owner&&C.Looted<C.LootCap&&Amount>0)
        {
            TArray<int32> Choices;const int64 Capacity=Storage(*Owner);
            for(int32 I=0;I<4;++I)if(Pool->Resource[I]>0&&Owner->Resource[I]<Capacity)Choices.Add(I);
            if(!Choices.IsEmpty())
            {
                C.Seed=C.Seed*1664525u+1013904223u;const int32 I=Choices[C.Seed%static_cast<uint32>(Choices.Num())];
                const int64 Room=FMath::Min<int64>(Capacity-Owner->Resource[I],C.LootCap-C.Looted);
                Amount=FMath::Min<int64>(Amount,FMath::Min<int64>(Pool->Resource[I],Room*Divisor));
                const int64 Credit=Amount/Divisor;
                // Do not destroy resource dust without a credited integer unit.
                const int64 Debit=Credit*Divisor;
                if(Credit>0)
                {
                    Pool->Resource[I]-=Debit;Owner->Resource[I]+=Credit;C.Looted+=Credit;C.Loot[I]+=Credit;C.Debited[I]+=Debit;
                    if(!IsBeginnerRival(*Owner))Owner->EarnedExperience=BYMExperience::Add(Owner->EarnedExperience,BYMExperience::LootReward(Credit));
                }
            }
        }
        const FVector2D Hose=BYMChaosCombatRules::Screen(ChaosHosePosition(B,Yard));
        for(int32 I=C.Projectiles.Num()-1;I>=0;--I)
        {
            FChaosProjectile& P=C.Projectiles[I];++P.Frame;const double Speed=P.Speed*.5;
            const FVector2D Delta=Hose-P.Position;const double Distance=Delta.Size();
            if(P.Frame%5==0)P.Velocity=Delta.GetSafeNormal()*Speed;
            P.Position+=P.Velocity;
            if(Distance-Speed<=P.Speed)
            {
                FBuilding Empty;const FBuilding* Source=FindBuilding(Yard,P.Source);if(Source)Empty=*Source;
                double Applied=0.;const FVector2D Impact=BYMChaosCombatRules::Grid(P.Position);
                if(Source&&Source->Type==115)
                {
                    // Original Aerial PROJECTILE.Splash enumerates air creeps;
                    // its direct hose call has zero damage. Preserve that rule.
                    const FLevel* LevelStats=Stats(*Source);const double Radius=LevelStats?LevelStats->Splash*20.:0.;
                    for(FTroop& Troop:B.Troops)if(UnitFlying(Troop)&&LabTargetable(Troop))
                    {
                        const double DistanceToUnit=SourceGroundDistancePixels(Impact,Troop.Position);if(DistanceToUnit>=Radius)continue;
                        const double Hit=FMath::Min(Troop.HP,CatapultDamage(Troop,BYMChaosCombatRules::LinearDamage(P.Damage,DistanceToUnit,Radius),B.SimulatedAt));Troop.HP=FMath::Max(0.,Troop.HP-Hit);
                        if(Troop.HP<=0){Troop.State=TEXT("dead");CombatEvent(B,TEXT("troopDied"),P.Source,Troop.Id,Impact,Troop.Position,Troop.Type,Empty,true,Hit);}
                    }
                }
                else {Applied=FMath::Min(C.HP,P.Damage);C.HP=FMath::Max(0.,C.HP-Applied);}
                CombatEvent(B,TEXT("chaosHoseHit"),P.Source,C.Id,Impact,BYMChaosCombatRules::Grid(Hose),C.Type,Empty,true,Applied);
                C.Projectiles.RemoveAt(I);
            }
        }
        if(C.HP<=0||C.Elapsed+1e-9>=S.Duration)EndChaos(B,Yard,false);
    }
}

// Rivals spend their one manufactured stock through the same quoted command as
// a player. This policy only chooses targets; it grants no ammunition or power.
void FBYMSimulation::FImpl::BotChaosDeploy(FYard& Actor,FBattle& Battle)
{
    if(!Actor.bBot||IsBeginnerRival(Actor)||!Battle.Chaos.Id.IsEmpty()||Actor.ChaosStock.IsEmpty())return;
    const FObject Quote=ChaosLaunchJSON(Battle);if(!Flag(Quote,TEXT("canDeploy")))return;
    const FYard* Yard=FindYard(Battle.Defender);const auto* Weapon=ChaosWeapon(Actor.ChaosStock);const int32 Level=ChaosLevel(Actor,Actor.ChaosStock);
    if(!Yard||!Weapon||Level<1||Level>10)return;
    const double Range=Weapon->Levels[Level-1].Range;FVector2D Target;bool Found=Actor.ChaosStock==TEXT("vacuum");double Best=-1.;
    if(!Found)
    {
        TArray<FVector2D> Candidates;
        for(const FBuilding& F:Yard->Buildings)if(F.HP>0&&IsCombatObjective(F))
        {
            const FVector2D Center=CatapultBuildingCenter(F);
            if(Actor.ChaosStock==TEXT("jars")){if(BYMChaosCombatRules::Jarable(F.Type))Candidates.Add(Center);}
            else
            {
                const FBuildingDef* D=this->Definition(F);const double Offset=D?(D->SourceSize+40.)/40.:5.;
                Candidates.Add(Center+FVector2D(Offset,Offset));Candidates.Add(Center-FVector2D(Offset,Offset));
                Candidates.Add(Center+FVector2D(Offset,-Offset));Candidates.Add(Center+FVector2D(-Offset,Offset));
            }
        }
        for(const FVector2D& Point:Candidates)
        {
            if(Point.X<YardMinX(*Yard)||Point.Y<YardMinY(*Yard)||Point.X>=YardMinX(*Yard)+YardWidth(*Yard)||Point.Y>=YardMinY(*Yard)+YardHeight(*Yard))continue;
            bool Clear=true;double Score=0.;
            for(const FBuilding& F:Yard->Buildings)
            {
                const FBuildingDef* D=this->Definition(F);if(!D||F.HP<=0||D->Type==TEXT("mushroom"))continue;
                if(Actor.ChaosStock==TEXT("jars"))
                {if(BYMChaosCombatRules::Jarable(F.Type)&&BYMCatapultRules::BuildingAdmission(Point,CatapultBuildingCenter(F),Range,D->SourceSize))Score+=1.;}
                else
                {
                    if(D->Type!=TEXT("trap")&&D->Type!=TEXT("decoration")&&BYMCatapultRules::BuildingAdmission(Point,CatapultBuildingCenter(F),30.,D->SourceSize)){Clear=false;break;}
                    if(IsCombatObjective(F))Score+=FMath::Max(0.,Range*.65-ProjectedLength(FVector2D(F.X,F.Y)-Point)*20.);
                }
            }
            if(Clear&&Score>0&&Score>Best){Target=Point;Best=Score;Found=true;}
        }
    }
    if(!Found)return;
    FObject P=Obj();P->SetStringField(TEXT("battle"),Battle.Id);P->SetStringField(TEXT("type"),Actor.ChaosStock);P->SetStringField(TEXT("stockId"),Actor.ChaosStockId);
    P->SetNumberField(TEXT("level"),Level);P->SetNumberField(TEXT("revision"),Actor.ChaosRevision);P->SetNumberField(TEXT("x"),Target.X);P->SetNumberField(TEXT("y"),Target.Y);
    P->SetNumberField(TEXT("acceptedShieldUntil"),Actor.ShieldUntil);Execute(Actor.Id,TEXT("chaosDeploy"),P);
}

// BUILDING115 uses a four-source-tick burst cadence, not generic BTOWER shots.
// This source clock covers only the new Chaos interactions; ordinary surface
// target behavior remains owned by the existing defense system.
bool FBYMSimulation::FImpl::ChaosAerialTower(FBattle& B,FYard& Yard,FBuilding& Building,double Step)
{
    FChaosBattle& C=B.Chaos;const FLevel* L=Stats(Building);if(Building.Type!=115||!L||Building.HP<=0||Building.Level<=0||HasWork(Building))return false;
    const FVector2D Origin=CombatCenter(Building),Hose=ChaosHosePosition(B,Yard);
    const bool bHose=C.Type==TEXT("vacuum")&&!C.bFinished&&C.HP>0&&ProjectedLength(Hose-FVector2D(Building.X,Building.Y))*20.<=L->Range*20.;
    const bool bJar=C.Type==TEXT("jars")&&B.SimulatedAt>=C.StartedAt+.6&&C.Jars.ContainsByPredicate([&](const FChaosJar& J){return J.Building==Building.Id&&J.HP>0;});
    if(!bHose&&!bJar)return false;
    FChaosAerialState& Clock=C.AerialTowers.FindOrAdd(Building.Id);
    if(Clock.Level!=Building.Level){Clock.Level=Building.Level;Clock.FireTicks=FMath::Max(1,FMath::RoundToInt(L->AttackInterval*72./2.));}
    const int32 BurstCount[8]={4,4,6,8,10,12,14,16};const int32 MaxShots=BurstCount[FMath::Clamp(Building.Level-1,0,7)];
    Clock.Accumulator+=Step;
    while(Clock.Accumulator+1e-9>=1./72.)
    {
        Clock.Accumulator=FMath::Max(0.,Clock.Accumulator-1./72.);++Clock.Frame;
        if(!Clock.bBurst&&--Clock.FireTicks<=0){Clock.bBurst=true;Clock.Shots=0;Clock.FireTicks+=FMath::Max(1,FMath::RoundToInt(L->AttackInterval*72.));}
        if(!Clock.bBurst)continue;
        FTroop* Target=nullptr;double Closest=L->Range;
        if(!bHose)for(FTroop& Unit:B.Troops)if(UnitFlying(Unit)&&LabTargetable(Unit))
        {const double Dist=(Unit.Position-Origin).Size();if(Dist<Closest){Closest=Dist;Target=&Unit;}}
        Clock.FireTicks=30;
        if(!bHose&&!Target)continue;
        if(Clock.Shots>=MaxShots){Clock.bBurst=false;continue;}
        if(Clock.Frame%4!=0)continue;
        ++Clock.Shots;
        if(bJar)
        {
            if(!ChaosJarShot(B,Building,Target?Target->Id:FString(),Target?Target->Position:Origin))break;
            const FChaosJar* Jar=C.Jars.FindByPredicate([&](const FChaosJar& J){return J.Building==Building.Id;});if(!Jar||Jar->HP<=0)break;
        }
        else if(C.Projectiles.Num()<4096)
        {
            FChaosProjectile P;P.Id=NewId();P.Source=Building.Id;P.CreatedAt=B.SimulatedAt;P.Speed=L->ProjectileSpeed;
            P.Damage=std::trunc(L->Damage*(.5+.5*Building.HP/L->HP)*DamageMultiplier()*MapTowerBonus(B)*StoreTowerDamage(B,Building.Type,B.SimulatedAt));
            P.Position=BYMChaosCombatRules::Screen(FVector2D(Building.X,Building.Y))+FVector2D(0.,-5.);C.Projectiles.Add(P);C.HoseTowers.Add(Building.Id);
            FDefenseVisual& V=B.DefenseVisuals.FindOrAdd(Building.Id);V.Target=C.Id;V.Facing=(Hose-Origin).GetSafeNormal();V.LastAttackAt=B.SimulatedAt;++V.AttackSequence;
            CombatEvent(B,TEXT("chaosHoseShot"),Building.Id,C.Id,Origin,Hose,TEXT("vacuum"),Building,true,0);
        }
    }
    B.DefenseCooldown.FindOrAdd(Building.Id)=FMath::Max(0,Clock.FireTicks)/72.;return true;
}
