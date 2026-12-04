// INFERNOQUAKETOWER129, INFERNO_CANNON_TOWER130, INFERNO_MAGMA_TOWER132.
// Their source BTOWER acquisition clock and real projectile hits are host-owned.
bool FBYMSimulation::FImpl::TickInfernoTower(FBattle& B,FYard& Yard,FBuilding& Building,double Step)
{
    if(Building.Type!=129&&Building.Type!=130&&Building.Type!=132)return false;
    const FLevel* L=Stats(Building);if(!L)return true;
    if(Building.HP<=0)
    {
        if(FInfernoTowerState* Dead=B.InfernoTowers.Find(Building.Id)){Dead->bWindup=false;Dead->AnimationFrame=0;}
        return true;
    }
    FInfernoTowerState& S=B.InfernoTowers.FindOrAdd(Building.Id);
    if(S.Level!=Building.Level){S.Level=Building.Level;S.FireTicks=FMath::Max(1,FMath::RoundToInt(L->AttackInterval*72./2.));}
    if(!S.bWindup&&(Building.Level<=0||HasWork(Building)))return true;
    S.Accumulator+=Step;const FVector2D Anchor(Building.X,Building.Y),Search=Anchor+FVector2D(1.75,1.75);
    auto Eligible=[&](const FTroop& T){return LabTargetable(T)&&(Building.Type==132||UnitGroundTarget(T));};
    auto Acquire=[&]()
    {
        S.Target.Reset();double Closest=L->Range*20.;
        for(const FTroop& T:B.Troops)if(Eligible(T))
        {const double Distance=SourceGroundDistancePixels(Search,T.Position);if(Distance<Closest){Closest=Distance;S.Target=T.Id;}}
        int32 Count=0;for(const FTroop& T:B.Troops)if(T.HP>0&&!T.bRetreated)++Count;S.FireTicks=30+(Count>150?Count/15:0);
    };
    while(S.Accumulator+1e-9>=1./72.)
    {
        S.Accumulator=FMath::Max(0.,S.Accumulator-1./72.);
        if(S.bWindup)
        {
            ++S.Frame;
            if(S.Frame%6==0||S.AnimationFrame>=29)
            {
                if(S.AnimationFrame<33)
                {
                    if(S.AnimationFrame==27)CombatEvent(B,TEXT("quakeSound"),Building.Id,Building.Id,Anchor,Anchor,FString(),Building,false,0);
                    ++S.AnimationFrame;
                }
                else {S.bWindup=false;FireInfernoTower(B,Yard,Building,nullptr,true);}
            }
            continue;
        }
        if(--S.FireTicks>0)continue;
        S.FireTicks+=FMath::Max(1,FMath::RoundToInt(L->AttackInterval*72.));
        FTroop* Target=B.Troops.FindByPredicate([&](const FTroop& T){return T.Id==S.Target;});
        if(!Target||!Eligible(*Target)||SourceGroundDistancePixels(Anchor,Target->Position)>=L->Range*20.){Acquire();continue;}
        if(Building.Type==129)
        {
            S.bWindup=true;S.AnimationFrame=0;S.WindupStartedAt=B.SimulatedAt;
            FDefenseVisual& V=B.DefenseVisuals.FindOrAdd(Building.Id);V.Target=Target->Id;V.Facing=(Target->Position-Search).GetSafeNormal();V.LastAttackAt=B.SimulatedAt;++V.AttackSequence;
            CombatEvent(B,TEXT("quakeWindup"),Building.Id,Target->Id,Anchor,Target->Position,FString(),Building,false,0);
        }
        else FireInfernoTower(B,Yard,Building,Target,false);
    }
    return true;
}

void FBYMSimulation::FImpl::FireInfernoTower(FBattle& B,FYard& Yard,FBuilding& Building,FTroop* Target,bool bQuakeImpact)
{
    const FLevel* L=Stats(Building);if(!L||Building.HP<=0)return;
    const FVector2D Anchor(Building.X,Building.Y),Search=Anchor+FVector2D(1.75,1.75);
    const double HealthFactor=bQuakeImpact?1.:(.5+.5*Building.HP/L->HP);
    const double Raw=std::trunc(L->Damage*HealthFactor*DamageMultiplier()*MapTowerBonus(B)*StoreTowerDamage(B,Building.Type,B.SimulatedAt));
    if(bQuakeImpact)
    {
        double Total=0.;
        for(FTroop& T:B.Troops)
        {
            if(!UnitGroundTarget(T)||!LabTargetable(T,true))continue;
            const double Distance=SourceGroundDistancePixels(Search,T.Position),Range=L->Range*20.;if(Distance>=Range)continue;
            const double Falloff=FMath::Max(std::trunc(Raw*(Range-std::trunc(Distance))/Range),std::trunc(Raw/3.));
            // Quake clamps its requested damage to current HP before armor.
            const double Damage=CatapultDamage(T,FMath::Min(T.HP,Falloff),B.SimulatedAt);T.HP=FMath::Max(0.,T.HP-Damage);Total+=Damage;
            if(T.HP<=0){T.State=TEXT("dead");CombatEvent(B,TEXT("troopDied"),Building.Id,T.Id,Search,T.Position,T.Type,Building,false,Damage);}
        }
        CombatEvent(B,TEXT("quakeImpact"),Building.Id,Building.Id,Search,Search,FString(),Building,false,Total);return;
    }
    if(!Target||B.InfernoTowerProjectiles.Num()>=4096)return;
    FInfernoTowerProjectile P;P.Id=NewId();P.Source=Building.Id;P.Target=Target->Id;P.Type=Building.Type;P.Damage=Raw;P.Speed=L->ProjectileSpeed;P.Splash=L->Splash*20.;P.CreatedAt=B.SimulatedAt;
    P.Position=BYMChaosCombatRules::Screen(Anchor)+FVector2D(0.,Building.Type==130?-25.:-30.);B.InfernoTowerProjectiles.Add(P);
    FDefenseVisual& V=B.DefenseVisuals.FindOrAdd(Building.Id);V.Target=Target->Id;V.Facing=(Target->Position-Search).GetSafeNormal();V.LastAttackAt=B.SimulatedAt;++V.AttackSequence;
    CombatEvent(B,TEXT("defenseAttack"),Building.Id,Target->Id,Anchor,Target->Position,Target->Type,Building,true,0);
}

void FBYMSimulation::FImpl::TickInfernoTowerProjectiles(FBattle& B,FYard& Yard,double Step)
{
    if(B.InfernoTowerProjectiles.IsEmpty()){B.InfernoTowerAccumulator=0;return;}B.InfernoTowerAccumulator+=Step;
    while(B.InfernoTowerAccumulator+1e-9>=1./72.)
    {
        B.InfernoTowerAccumulator=FMath::Max(0.,B.InfernoTowerAccumulator-1./72.);const double At=B.SimulatedAt-B.InfernoTowerAccumulator;
        for(int32 I=B.InfernoTowerProjectiles.Num()-1;I>=0;--I)
        {
            FInfernoTowerProjectile& P=B.InfernoTowerProjectiles[I];if(At+1e-9<P.CreatedAt)continue;
            FTroop* Target=B.Troops.FindByPredicate([&](const FTroop& T){return T.Id==P.Target;});
            if(!Target||Target->HP<=0||Target->bRetreated||P.Frame>=3600){B.InfernoTowerProjectiles.RemoveAt(I);continue;}
            FVector2D Destination=BYMChaosCombatRules::Screen(Target->Position);if(UnitFlying(*Target))Destination.Y-=UnitAltitude(*Target);
            const double Speed=P.Speed*.5,Distance=(Destination-P.Position).Size();++P.Frame;
            if(P.Frame%5==0)P.Velocity=(Destination-P.Position).GetSafeNormal()*Speed;P.Position+=P.Velocity;
            if(Distance-Speed>P.Speed)continue;
            const FBuilding* Source=FindBuilding(Yard,P.Source);FBuilding Empty;if(Source)Empty=*Source;const FVector2D Impact=BYMChaosCombatRules::Grid(P.Position);double Total=0.;
            const bool Flying=UnitFlying(*Target);const FString TargetId=Target->Id;
            for(FTroop& T:B.Troops)
            {
                if(T.HP<=0||T.bRetreated)continue;double Hit=0.;
                if(P.Splash<=0){if(T.Id!=TargetId)continue;Hit=P.Damage;}
                else
                {
                    if((P.Type==130&&!UnitGroundTarget(T))||(P.Type==132&&UnitFlying(T)!=Flying)||!LabTargetable(T,P.Type==130))continue;
                    const double Dist=SourceGroundDistancePixels(Impact,T.Position);if(Dist>=P.Splash)continue;
                    if(P.Type==130)Hit=BYMChaosCombatRules::LinearDamage(P.Damage,Dist,P.Splash);
                    else Hit=T.Id==TargetId?P.Damage:std::trunc(P.Damage*.75*(P.Splash-Dist)/P.Splash);
                }
                const double Applied=FMath::Min(T.HP,CatapultDamage(T,Hit,At));T.HP=FMath::Max(0.,T.HP-Applied);Total+=Applied;
                if(T.HP<=0){T.State=TEXT("dead");CombatEvent(B,TEXT("troopDied"),P.Source,T.Id,Impact,T.Position,T.Type,Empty,true,Applied);}
            }
            CombatEvent(B,TEXT("infernoTowerImpact"),P.Source,TargetId,Impact,Impact,P.Type==130?TEXT("cannon"):TEXT("magma"),Empty,true,Total);
            B.InfernoTowerProjectiles.RemoveAt(I);
        }
    }
}
