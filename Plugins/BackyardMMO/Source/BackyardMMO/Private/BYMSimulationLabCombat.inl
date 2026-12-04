// Active original Monster Lab components. The new components/projectiles use
// GLOBAL's 72Hz clock, matching existing source simulation and healing.
namespace BYMLabCombat
{
    constexpr double Step = 1. / 72.;
    constexpr int32 MaximumProjectiles = 4096;
    FVector2D Screen(const FVector2D& P) { return FVector2D((P.X-P.Y)*20.,(P.X+P.Y)*10.); }
    FVector2D Grid(const FVector2D& P) { return FVector2D((P.Y+P.X*.5)/20.,(P.Y-P.X*.5)/20.); }
    double Linear(double Damage,double Distance,double Radius,double Inner)
    {
        if(Distance>=Radius||Radius<=0||Damage<=0)return 0.;
        const double D=std::trunc(Distance);
        return FMath::Max(std::trunc(D<Inner?Damage:Damage/Radius*(Radius-D)),std::trunc(Damage/5.));
    }
}

int32 FBYMSimulation::FImpl::DefensiveLabLevel(const FBattle& B,const FString& Type) const
{
    const FYard* Owner=FindYard(B.Defender);
    if(const FMapCell* Cell=MapCells.Find(B.MapCellId))
        if(Cell->Kind!=101)Owner=FindYard(Cell->Owner);
    return Owner?FMath::Clamp(Owner->MonsterPowers.FindRef(Type),0,3):0;
}
void FBYMSimulation::FImpl::InitializeLabTroop(FTroop& T,int32 Level,bool bDefending) const
{
    T.LabLevel=FMath::Clamp(Level,0,3);T.LabComponentTicks=0;T.LabSearchTicks=0;T.BlinkPoints=0;T.BlinkDistancePixels=0;
    T.CloakRevealAt=0;T.bCloaked=false;T.bLabDeathHandled=false;T.VenomStacks=0;T.VenomTicks=0;
    T.VenomMultiplier=1;T.VenomMapBonus=1;T.VenomInitialDamage=0;T.VenomStartedAt=0;T.VenomSource.Reset();T.WormLastTarget.Reset();T.WormRechargedAt=0;
    T.AirburstAt=0;T.AirburstTarget.Reset();T.LabSpinDegrees=0;T.bLabDefending=bDefending;T.bAirburstResolved=false;
}
bool FBYMSimulation::FImpl::LabTargetable(const FTroop& T,bool bSeeInvisible) const
{return T.HP>0&&!T.bRetreated&&T.BlinkPoints<=0&&(bSeeInvisible||(!T.bCloaked&&!T.bInfernoBurrowed));}
bool FBYMSimulation::FImpl::LabCanAttackFlying(const FTroop& T) const
{return T.Type==TEXT("IC5")||T.Type==TEXT("IC7")||(T.LabLevel>0&&(T.Type==TEXT("C5")||T.Type==TEXT("C12")));}
double FBYMSimulation::FImpl::LabAttackInterval(const FTroop& T,const FMonsterStats& S,double At) const
{
    const double Interval=T.Type==TEXT("C7")&&T.LabLevel>0?S.AttackInterval/(1.+T.LabLevel*.5):S.AttackInterval+(BYMInfernoMonsterRules::IsInfernoMonster(T.Type)?1./72.:0.);
    // CreepBase casts the composed attackDelay property to integer source ticks.
    return T.PuttyUntil>At||T.ChampionAuraSpeed!=1.||StoreMonsterSpeed(T,At)!=1.?std::trunc(Interval*SourceSimulationHz/CatapultSpeed(T,At))/SourceSimulationHz:Interval;
}
double FBYMSimulation::FImpl::LabAttackRange(const FTroop& T,const FMonsterStats& S) const
{return T.Type==TEXT("C12")&&T.LabLevel>0?(100.+40.*T.LabLevel)/SourcePixelsPerCell:S.Range;}
FTroop* FBYMSimulation::FImpl::FindLabUnit(FBattle& B,const FString& Id,bool* bDefending) const
{
    if(FTroop* T=B.Troops.FindByPredicate([&](const FTroop& U){return U.Id==Id;})){if(bDefending)*bDefending=false;return T;}
    if(FBunkerDefender* T=B.Defenders.FindByPredicate([&](const FBunkerDefender& U){return U.Id==Id;})){if(bDefending)*bDefending=true;return T;}
    return nullptr;
}
const FTroop* FBYMSimulation::FImpl::FindLabUnit(const FBattle& B,const FString& Id,bool* bDefending) const
{
    if(const FTroop* T=B.Troops.FindByPredicate([&](const FTroop& U){return U.Id==Id;})){if(bDefending)*bDefending=false;return T;}
    if(const FBunkerDefender* T=B.Defenders.FindByPredicate([&](const FBunkerDefender& U){return U.Id==Id;})){if(bDefending)*bDefending=true;return T;}
    return nullptr;
}
double FBYMSimulation::FImpl::LabBaseDamage(const FBattle& B,const FTroop& T,bool bDefending) const
{
    const FMonsterDef* D=Monsters.Find(T.Type);return D?FMath::Max(0.,UnitStats(T).Damage)*DamageMultiplier()*StoreMonsterDamage(T,B.SimulatedAt)*(bDefending?1.:MapAttackBonus(B)):0.;
}
double FBYMSimulation::FImpl::LabBuildingDamage(const FBattle& B,const FBuilding& Target,double BaseDamage,bool bPreferred) const
{
    if(ChaosBuildingImmune(B,Target.Id))return 0.;
    const double Ratio=MapAttackBonus(B)>0?MapBuildingDamageMultiplier(B)/MapAttackBonus(B):1.;
    return BaseDamage*Ratio*(Target.Fortification>0?1.-(Target.Fortification*10.+10.)*.01:1.)*(bPreferred?2.:1.);
}
void FBYMSimulation::FImpl::LabDamageBuilding(FBattle& B,FYard& Yard,const FString& Id,const FTroop& Source,double Damage,const FString& Kind)
{
    FBuilding* Target=FindBuilding(Yard,Id);if(!Target||Target->Type==114||Target->HP<=0||Damage<=0||ChaosBuildingImmune(B,Id))return;
    const FTroop SourceCopy=Source;const double PreviousHP=Target->HP,Applied=FMath::Min(Target->HP,Damage);Target->HP=FMath::Max(0.,Target->HP-Applied);
    InfernoMapLootBuilding(B,Yard,*Target,PreviousHP,B.CarnageStage&&IsChampionTroop(SourceCopy)?(SourceCopy.Type==TEXT("G3")?2.:4.):InfernoLootMultiplier(SourceCopy));
    if(IsChampionTroop(SourceCopy))ChampionHarvest(B,Yard,*Target,SourceCopy,Applied);
    CombatEvent(B,*Kind,SourceCopy.Id,Target->Id,SourceCopy.Position,CombatCenter(*Target),SourceCopy.Type,*Target,false,Applied);
    if(Target->HP<=0)DestroyBattleBuilding(B,Yard,*Target,SourceCopy,Applied);
}
void FBYMSimulation::FImpl::LabDamageUnit(FBattle& B,FYard& Yard,const FString& Id,const FTroop& Source,double Damage,const FString& Kind)
{
    bool bDefending=false;FTroop* Target=FindLabUnit(B,Id,&bDefending);if(!Target||Target->HP<=0||(IsChampionTroop(*Target)&&Target->bRetreated)||Damage<=0)return;
    const FTroop SourceCopy=Source;const double Applied=FMath::Min(Target->HP,CatapultDamage(*Target,Damage,B.SimulatedAt));Target->HP=FMath::Max(0.,Target->HP-Applied);
    FBuilding EventBuilding;
    CombatEvent(B,*Kind,SourceCopy.Id,Target->Id,SourceCopy.Position,Target->Position,SourceCopy.Type,EventBuilding,false,Applied);
    if(Target->HP<=0)
    {
        Target->State=TEXT("dead");
        if(bDefending){if(FBunkerDefender* Defender=B.Defenders.FindByPredicate([&](const FBunkerDefender& U){return U.Id==Id;}))RemoveBunkerDefender(B,Yard,*Defender);}
        else CombatEvent(B,TEXT("troopDied"),SourceCopy.Id,Target->Id,SourceCopy.Position,Target->Position,Target->Type,EventBuilding,false,Applied);
    }
}
void FBYMSimulation::FImpl::LabAreaDamage(FBattle& B,FYard& Yard,const FTroop& Source,bool bDefending,const FString& Initial,double Damage,double Radius,double Inner,int32 Maximum,bool bBuildings,bool bIncludeInitial,const FString& Power)
{
    struct FVictim{FString Id;double Distance=0;bool bBuilding=false;};TArray<FVictim> Victims;
    const FTroop Copy=Source;
    if(bBuildings&&!bDefending)
        for(const FBuilding& Building:Yard.Buildings)
        {
            const FBuildingDef* D=this->Definition(Building);
            if(!D||Building.HP<=0||ChaosBuildingImmune(B,Building.Id)||Building.Type==139||D->Type==TEXT("decoration")||D->Type==TEXT("immovable")||D->Type==TEXT("enemy")||D->Type==TEXT("trap")||D->Type==TEXT("cage")||(!bIncludeInitial&&Building.Id==Initial))continue;
            const double Distance=(BYMLabCombat::Screen(Copy.Position)-BYMLabCombat::Screen(FVector2D(Building.X,Building.Y))).Size();
            if(Distance<Radius){FVictim V;V.Id=Building.Id;V.Distance=Distance;V.bBuilding=true;Victims.Add(V);}
        }
    auto AddUnit=[&](const FTroop& T)
    {
        const FMonsterDef* D=Monsters.Find(T.Type);if(!D||!UnitGroundTarget(T)||!LabTargetable(T)||(!bIncludeInitial&&T.Id==Initial))return;
        const double Distance=SourceGroundDistancePixels(Copy.Position,T.Position);
        if(Distance<Radius){FVictim V;V.Id=T.Id;V.Distance=Distance;Victims.Add(V);}
    };
    if(bDefending){for(const FTroop& T:B.Troops)AddUnit(T);}
    else for(const FBunkerDefender& T:B.Defenders)if(!T.bReturned)AddUnit(T);
    Victims.Sort([](const FVictim& A,const FVictim& C){return A.Distance==C.Distance?A.Id<C.Id:A.Distance<C.Distance;});
    if(Victims.Num()>Maximum)Victims.SetNum(Maximum);
    for(const FVictim& V:Victims)
    {
        double Applied=BYMLabCombat::Linear(Damage,V.Distance,Radius,Inner);
        if(V.bBuilding){if(const FBuilding* Target=FindBuilding(Yard,V.Id))Applied=LabBuildingDamage(B,*Target,Applied);LabDamageBuilding(B,Yard,V.Id,Copy,Applied,TEXT("labHit"));}
        else LabDamageUnit(B,Yard,V.Id,Copy,Applied,TEXT("labHit"));
    }
    FBuilding Empty;CombatEvent(B,TEXT("labArea"),Copy.Id,Initial,Copy.Position,Copy.Position,Copy.Type,Empty,false,Damage);
    if(!B.Events.IsEmpty()){B.Events.Last()->SetStringField(TEXT("power"),Power);B.Events.Last()->SetNumberField(TEXT("radiusPixels"),Radius);}
}
void FBYMSimulation::FImpl::LabAfterAttack(FBattle& B,FYard& Yard,FTroop& Source,bool bDefending,const FString& Target,bool bBuilding,double Damage)
{
    if(Source.LabLevel<=0)return;
    // CreepBase captures modifyHealth into an int before component callbacks.
    Damage=std::trunc(Damage);
    if(Source.Type==TEXT("C4"))LabAreaDamage(B,Yard,Source,bDefending,Target,Damage,60,60,Source.LabLevel,true,false,TEXT("fink"));
    else if(Source.Type==TEXT("C7"))LabAreaDamage(B,Yard,Source,bDefending,Target,Damage,60,60,MAX_int32,false,false,TEXT("bandito"));
    else if(Source.Type==TEXT("C13")&&Source.WormLastTarget!=Target&&B.SimulatedAt>=Source.WormRechargedAt)
    {
        Source.WormLastTarget=Target;Source.WormRechargedAt=std::floor(B.SimulatedAt)+1.;
        LabAreaDamage(B,Yard,Source,bDefending,Target,Damage*Source.LabLevel,100,0,MAX_int32,true,true,TEXT("wormzer"));
    }
    else if(Source.Type==TEXT("C8")&&!bBuilding)
        if(FTroop* Victim=FindLabUnit(B,Target))if(Victim->HP>0)
        {
            if(Victim->VenomStacks==0){Victim->VenomMultiplier=DamageMultiplier()*StoreMonsterDamage(Source,B.SimulatedAt);Victim->VenomMapBonus=bDefending?1.:MapAttackBonus(B);Victim->VenomInitialDamage=LabBaseDamage(B,Source,bDefending)*Source.LabLevel*.1;Victim->VenomTicks=0;Victim->VenomStartedAt=B.SimulatedAt;Victim->VenomSource=Source.Id;}
            Victim->VenomStacks=FMath::Min(1000000,Victim->VenomStacks+1);B.bHasLabCombat=true;
        }
}

void FBYMSimulation::FImpl::LabProjectileEvent(FBattle& B,const FYard& Yard,const FLabProjectile& P,const FString& Kind,double Damage)
{
    const FTroop* Source=FindLabUnit(B,P.Source);if(!Source)return;
    FBuilding Empty;if(const FBuilding* Target=FindBuilding(Yard,P.Target))Empty=*Target;
    CombatEvent(B,*Kind,P.Source,P.Target,BYMLabCombat::Grid(P.ScreenPosition),BYMLabCombat::Grid(P.TargetPoint),Source->Type,Empty,true,Damage);
    if(!B.Events.IsEmpty())
    {
        const FObject E=B.Events.Last();E->SetStringField(TEXT("projectile"),P.Kind);E->SetStringField(TEXT("projectileId"),P.Id);
        E->SetStringField(TEXT("targetKind"),P.bBuilding?TEXT("building"):(P.bDefending?TEXT("troop"):TEXT("defender")));
        E->SetNumberField(TEXT("travelSeconds"),FMath::Max(BYMLabCombat::Step,(P.Distance-P.MaxSpeed)/(P.MaxSpeed*.5)*BYMLabCombat::Step));
    }
}
bool FBYMSimulation::FImpl::LabLaunchAttack(FBattle& B,FYard& Yard,FTroop& Source,bool bDefending,const FString& Target,bool bBuilding)
{
    const bool Sabnox=Source.Type==TEXT("IC7");
    if(!Sabnox&&(Source.LabLevel<=0||(Source.Type!=TEXT("C12")&&Source.Type!=TEXT("C14"))))return false;
    const int32 Count=Source.Type==TEXT("C12")?2:1;
    if(B.LabProjectiles.Num()+Count>BYMLabCombat::MaximumProjectiles)return true; // No instant-damage fallback under pressure.
    FVector2D Destination;
    if(bBuilding){const FBuilding* Building=FindBuilding(Yard,Target);if(!Building)return true;Destination=BYMLabCombat::Screen(Sabnox?FVector2D(Building->X,Building->Y):CombatCenter(*Building));}
    else {const FTroop* Unit=FindLabUnit(B,Target);if(!Unit||Unit->HP<=0)return true;Destination=BYMLabCombat::Screen(Unit->Position);}
    for(int32 Index=0;Index<Count;++Index)
    {
        FLabProjectile P;P.CreatedAt=B.SimulatedAt;P.Id=NewId();P.Source=Source.Id;P.Target=Target;P.bDefending=bDefending;P.bBuilding=bBuilding;
        P.Kind=Count==2?TEXT("rocket"):TEXT("magma");P.ScreenPosition=BYMLabCombat::Screen(Source.Position);
        if(Count==2)P.ScreenPosition+=Index==0?FVector2D(-6,-4):FVector2D(6,4);
        else if(bBuilding&&!Sabnox)P.ScreenPosition.Y-=UnitAltitude(Source);
        P.TargetPoint=Destination;P.Distance=(Destination-P.ScreenPosition).Size();P.MaxSpeed=Source.Type==TEXT("C14")&&bBuilding?6.:10.;
        P.Multiplier=DamageMultiplier()*StoreMonsterDamage(Source,B.SimulatedAt);P.MapBonus=bDefending?1.:MapAttackBonus(B);
        P.Damage=std::trunc(LabBaseDamage(B,Source,bDefending)/Count);
        if(Sabnox&&bBuilding){const FBuilding* TargetBuilding=FindBuilding(Yard,Target);const FBuildingDef* Def=TargetBuilding?this->Definition(*TargetBuilding):nullptr;if(Def&&Def->Type==TEXT("tower"))P.Damage*=2.;}
        P.Bounces=Source.Type==TEXT("C14")&&bBuilding?Source.LabLevel:0;
        LabProjectileEvent(B,Yard,P,TEXT("labProjectile"));B.LabProjectiles.Add(P);
    }
    B.bHasLabCombat=true;return true;
}

bool FBYMSimulation::FImpl::LabStartAirburst(FBattle& B,FTroop& T,const FString& Target)
{
    if(T.Type!=TEXT("C5")||T.LabLevel<=0)return false;
    if(T.AirburstAt<=0){T.AirburstAt=B.SimulatedAt+.4;T.AirburstTarget=Target;T.State=TEXT("attacking");B.bHasLabCombat=true;}
    return true;
}
void FBYMSimulation::FImpl::LabAirburst(FBattle& B,FYard& Yard,FTroop& T,bool bDefending)
{
    if(T.HP<=0&&T.AirburstAt<=0)return;
    const FTroop Source=T;T.AirburstAt=0;T.AirburstTarget.Reset();T.HP=0;T.State=TEXT("dead");T.bAirburstResolved=true;
    const double Base=LabBaseDamage(B,Source,bDefending),Multiplier=1.1+Source.LabLevel*.1;
    const double GroundRadius=std::floor(90.*Multiplier);
    if(!bDefending)
    {
        TArray<FString> BuildingIds;for(const FBuilding& Building:Yard.Buildings)BuildingIds.Add(Building.Id);
        const double Radius=std::floor(60.*Multiplier);
        for(const FString& Id:BuildingIds)
        {
            const FBuilding* Target=FindBuilding(Yard,Id);const FBuildingDef* D=Target?this->Definition(*Target):nullptr;
            if(!Target||!D||Target->HP<=0||Target->Type==139||D->Type==TEXT("decoration")||D->Type==TEXT("enemy")||D->Type==TEXT("trap"))continue;
            const double Distance=SourceGroundDistancePixels(Source.Position-FVector2D(.25,.25),FVector2D(Target->X,Target->Y));
            double Damage=Id==Source.Target?Base*Multiplier:(Distance<Radius?std::trunc(Base*Multiplier*(1.-Distance*Distance/(Radius*Radius))):0.);
            LabDamageBuilding(B,Yard,Id,Source,LabBuildingDamage(B,*Target,Damage),TEXT("explosionHit"));
        }
        TArray<FString> UnitIds;for(const FBunkerDefender& U:B.Defenders)if(U.HP>0&&!U.bReturned)UnitIds.Add(U.Id);
        for(const FString& Id:UnitIds)if(const FTroop* Victim=FindLabUnit(B,Id))
        {
            const double Distance=ProjectedLength(Victim->Position-Source.Position)*20.;
            // Correct the original stale building-loop coordinate by using this actual creep.
            const double FlightScale=IsChampionTroop(*Victim)&&UnitFlying(*Victim)&&Id!=Source.AirburstTarget?.01:1.;
            const double Damage=Distance<GroundRadius?(Id==Source.AirburstTarget?Base*Multiplier:std::trunc(Base*Multiplier*FlightScale*(1.-Distance*Distance/(GroundRadius*GroundRadius)))):0.;
            LabDamageUnit(B,Yard,Id,Source,Damage,TEXT("explosionHit"));
        }
    }
    else
    {
        for(int32 Flying=0;Flying<2;++Flying)
        {
            struct FVictim{FString Id;double Distance=0;};TArray<FVictim> Victims;
            const double Radius=Flying?90.:GroundRadius;
            for(const FTroop& Victim:B.Troops)
            {
                const FMonsterDef* D=Monsters.Find(Victim.Type);if(!D||UnitFlying(Victim)!=(Flying!=0)||!LabTargetable(Victim,true))continue;
                const double Distance=SourceGroundDistancePixels(Source.Position,Victim.Position);
                if(Distance<Radius){FVictim V;V.Id=Victim.Id;V.Distance=Distance;Victims.Add(V);}
            }
            Victims.Sort([](const FVictim& A,const FVictim& C){return A.Distance==C.Distance?A.Id<C.Id:A.Distance<C.Distance;});
            for(int32 I=0;I<Victims.Num();++I)
            {
                const double Scale=(Flying?.1*Source.LabLevel+.1:1.)*(I==0?1.:(Radius-Victims[I].Distance)/Radius);
                LabDamageUnit(B,Yard,Victims[I].Id,Source,Base*Multiplier*Scale,TEXT("explosionHit"));
            }
        }
        if(FBunkerDefender* Unit=B.Defenders.FindByPredicate([&](const FBunkerDefender& U){return U.Id==Source.Id;}))RemoveBunkerDefender(B,Yard,*Unit);
    }
    FBuilding Empty;CombatEvent(B,TEXT("monsterExplode"),Source.Id,Source.AirburstTarget,Source.Position,Source.Position,Source.Type,Empty,false,Base*Multiplier);
    if(!B.Events.IsEmpty())B.Events.Last()->SetBoolField(TEXT("scorch"),!bDefending);
    if(!bDefending)CombatEvent(B,TEXT("troopDied"),Source.Id,Source.Id,Source.Position,Source.Position,Source.Type,Empty,false,Source.HP);
}

void FBYMSimulation::FImpl::ProcessLabDeaths(FBattle& B,FYard& Yard)
{
    if(!B.bHasLabCombat)return;
    // Resolve by copied IDs after damage phases; nested building destruction
    // may erase returned Bunker records but never invalidates these copies.
    for(int32 Pass=0;Pass<=B.Troops.Num()+B.Defenders.Num();++Pass)
    {
        TArray<FString> Dead;
        for(const FTroop& T:B.Troops)if(T.HP<=0&&!T.bLabDeathHandled)Dead.Add(T.Id);
        for(const FBunkerDefender& T:B.Defenders)if(T.HP<=0&&!T.bLabDeathHandled)Dead.Add(T.Id);
        if(Dead.IsEmpty())break;
        for(const FString& Id:Dead)
        {
            bool bDefending=false;FTroop* Unit=FindLabUnit(B,Id,&bDefending);if(!Unit||Unit->bLabDeathHandled)continue;
            Unit->bLabDeathHandled=true;Unit->bCloaked=false;Unit->CloakRevealAt=0;Unit->BlinkPoints=0;Unit->AirburstAt=0;Unit->VenomStacks=0;
            const FTroop Copy=*Unit;
            if(Copy.Type==TEXT("C11")&&Copy.LabLevel>0)
                LabAreaDamage(B,Yard,Copy,bDefending,FString(),LabBaseDamage(B,Copy,bDefending)*(1.+Copy.LabLevel*.5),60,0,MAX_int32,true,true,TEXT("projectx"));
        }
    }
}

void FBYMSimulation::FImpl::TickLabCombat(FBattle& B,FYard& Yard,double Elapsed)
{
    if(!B.bHasLabCombat)return;
    B.LabAccumulator+=Elapsed;
    while(B.LabAccumulator+.000000001>=BYMLabCombat::Step)
    {
        B.LabAccumulator=FMath::Max(0.,B.LabAccumulator-BYMLabCombat::Step);
        const double At=B.SimulatedAt-B.LabAccumulator;
        TArray<FString> Units;for(const FTroop& T:B.Troops)if(T.HP>0)Units.Add(T.Id);
        for(const FBunkerDefender& T:B.Defenders)if(T.HP>0&&!T.bReturned)Units.Add(T.Id);
        for(const FString& Id:Units)
        {
            bool bDefending=false;FTroop* T=FindLabUnit(B,Id,&bDefending);if(!T||T->HP<=0)continue;
            if(T->AirburstAt>0&&At+.0000001>=T->AirburstAt){LabAirburst(B,Yard,*T,bDefending);continue;}
            if(T->Type==TEXT("C12")&&T->LabLevel>0&&++T->LabSearchTicks>=30)
            {
                T->LabSearchTicks=0;
                if(!bDefending&&T->State!=TEXT("attacking")&&T->TargetCreep.IsEmpty())
                {
                    double Nearest=400.;FString Target;
                    for(const FBunkerDefender& Candidate:B.Defenders)
                        if(Candidate.Type==TEXT("C5")&&LabTargetable(Candidate)&&!Candidate.bReturned)
                        {
                            const double Distance=(BYMLabCombat::Screen(Candidate.Position)-BYMLabCombat::Screen(T->Position)).Size();
                            if(Distance<Nearest){Nearest=Distance;Target=Candidate.Id;}
                        }
                    if(!Target.IsEmpty()){T->TargetCreep=Target;T->Path.Reset();T->RepathAt=0;}
                }
            }
            if(++T->LabComponentTicks<3)continue;T->LabComponentTicks=0;
            if(T->VenomStacks>0&&At>T->VenomStartedAt+.0000001)
            {
                T->VenomTicks+=3;
                if(T->VenomTicks>=40)
                {
                    T->VenomTicks-=40;const FTroop* Venom=FindLabUnit(B,T->VenomSource);
                    const FTroop Source=Venom?*Venom:*T;
                    LabDamageUnit(B,Yard,Id,Source,T->VenomInitialDamage*T->VenomStacks,TEXT("labPoison"));
                    T=FindLabUnit(B,Id,&bDefending);if(!T||T->HP<=0)continue;
                }
            }
            if(T->LabLevel<=0)continue;
            const bool AtTarget=T->State==TEXT("attacking");
            const bool HasTarget=!T->Target.IsEmpty()||!T->TargetCreep.IsEmpty();
            if(T->Type==TEXT("C9"))
            {
                if(T->bCloaked)
                {
                    if(AtTarget)
                    {
                        if(T->CloakRevealAt<=0)T->CloakRevealAt=std::floor(At)+T->LabLevel;
                        else if(At>=T->CloakRevealAt){T->bCloaked=false;T->CloakRevealAt=0;}
                    }
                    else T->CloakRevealAt=0;
                }
                else if(HasTarget&&!AtTarget)T->bCloaked=true;
            }
            if(T->Type==TEXT("C7")&&AtTarget&&(bDefending||!T->TargetCreep.IsEmpty()))
            {
                // attackCooldown is stored in baseline seconds; the original
                // rotation expression consumes its source-frame counter.
                T->LabSpinDegrees+=T->AttackCooldown*SourceSimulationHz*(6.*(.5+T->LabLevel*.5));
            }
            if(T->Type==TEXT("C3")&&!AtTarget&&HasTarget)
            {
                if(T->BlinkPoints>0)
                {
                    const FVector2D Delta=T->BlinkDestination-T->Position;const double Distance=ProjectedLength(Delta)*20.;
                    if(Distance>.00001)T->Position+=Delta*(FMath::Min(Distance,T->BlinkDistancePixels)/Distance);
                    T->State=TEXT("moving");if(Delta.Size()>.00001)T->Facing=Delta.GetSafeNormal();
                    if(--T->BlinkPoints<=0){T->Path.Reset();T->PathIndex=0;T->RepathAt=0;T->BlinkDistancePixels=0;}
                }
                else if(T->PathIndex<T->Path.Num()&&T->Path.Num()-T->PathIndex<T->LabLevel*5)
                {
                    const FIntPoint Last=T->Path.Last();const FVector2D Destination(Last.X+.5,Last.Y+.5);
                    const double Distance=ProjectedLength(Destination-T->Position)*20.;
                    if(Distance>0.&&Distance<=T->LabLevel*150.)
                    {T->BlinkPoints=10;T->BlinkDistancePixels=std::trunc(Distance/10.);T->BlinkDestination=Destination;}
                }
            }
            else if(T->Type==TEXT("C3")&&T->BlinkPoints>0){T->BlinkPoints=0;T->BlinkDistancePixels=0;}
        }
        ProcessLabDeaths(B,Yard);
        for(int32 Index=B.LabProjectiles.Num()-1;Index>=0;--Index)
        {
            FLabProjectile& P=B.LabProjectiles[Index];
            bool TargetIsDefending=false;FTroop* Unit=P.bBuilding?nullptr:FindLabUnit(B,P.Target,&TargetIsDefending);
            // Original completed return removes that dispatched creature. Its
            // old missiles must disappear before the native reusable identity
            // can leave again; stored Bunker stock is not a combat target.
            if(Unit&&TargetIsDefending&&static_cast<FBunkerDefender*>(Unit)->bReturned)
            {B.LabProjectiles.RemoveAt(Index);continue;}
            if(At+.0000001<P.CreatedAt)continue;const FTroop* Shooter=FindLabUnit(B,P.Source);
            if(!Shooter||P.Frame>=1800){B.LabProjectiles.RemoveAt(Index);continue;}
            const FTroop Source=*Shooter;
            FBuilding* Building=P.bBuilding?FindBuilding(Yard,P.Target):nullptr;
            if((P.bBuilding&&!Building)||(!P.bBuilding&&(!Unit||Unit->HP<=0))){B.LabProjectiles.RemoveAt(Index);continue;}
            if(Building)P.TargetPoint=BYMLabCombat::Screen(Source.Type==TEXT("IC7")?FVector2D(Building->X,Building->Y):CombatCenter(*Building));
            else
            {
                P.TargetPoint=BYMLabCombat::Screen(Unit->Position);
                const FMonsterDef* D=Monsters.Find(Unit->Type);if(D&&UnitFlying(*Unit))P.TargetPoint.Y-=UnitAltitude(*Unit);
            }
            P.Distance=(P.TargetPoint-P.ScreenPosition).Size();++P.Frame;
            if(P.Frame%5==0)P.ScreenVelocity=(P.TargetPoint-P.ScreenPosition).GetSafeNormal()*(P.MaxSpeed*.5);
            P.ScreenPosition+=P.ScreenVelocity;P.Distance-=P.MaxSpeed*.5;
            if(P.Distance>P.MaxSpeed)continue;
            const double Damage=Building?LabBuildingDamage(B,*Building,P.Damage):P.Damage;
            const double Applied=Building?FMath::Min(Building->HP,Damage):(Unit?FMath::Min(Unit->HP,Damage):0.);
            LabProjectileEvent(B,Yard,P,TEXT("labImpact"),FMath::Max(0.,Applied));
            if(Building)LabDamageBuilding(B,Yard,P.Target,Source,Damage,TEXT("labHit"));
            else LabDamageUnit(B,Yard,P.Target,Source,Damage,TEXT("labHit"));
            bool Bounced=false;
            if(P.bBuilding&&P.Bounces>0)
            {
                struct FCandidate{FString Id;double Distance=0;};TArray<FCandidate> Candidates;
                for(int32 Walls=0;Walls<2&&Candidates.IsEmpty();++Walls)
                    for(const FBuilding& Candidate:Yard.Buildings)
                    {
                        const FBuildingDef* D=this->Definition(Candidate);
                        if(!D||Candidate.HP<=0||ChaosBuildingImmune(B,Candidate.Id)||Candidate.Id==P.Target||Candidate.Type==139||(D->Type==TEXT("wall"))!=(Walls!=0)||D->Type==TEXT("decoration")||D->Type==TEXT("immovable")||D->Type==TEXT("enemy")||D->Type==TEXT("trap")||D->Type==TEXT("cage"))continue;
                        const double Distance=(BYMLabCombat::Screen(CombatCenter(Candidate))-P.ScreenPosition).Size();
                        if(Distance<=100.){FCandidate C;C.Id=Candidate.Id;C.Distance=Distance;Candidates.Add(C);}
                    }
                Candidates.Sort([](const FCandidate& A,const FCandidate& C){return A.Distance==C.Distance?A.Id<C.Id:A.Distance<C.Distance;});
                if(!Candidates.IsEmpty()&&Candidates[0].Id==P.PreviousTarget)Candidates.RemoveAt(0);
                if(!Candidates.IsEmpty())
                {
                    P.PreviousTarget=P.Target;P.Target=Candidates[0].Id;--P.Bounces;P.Damage*=.5;
                    if(const FBuilding* Next=FindBuilding(Yard,P.Target))
                    {P.TargetPoint=BYMLabCombat::Screen(CombatCenter(*Next));P.Distance=(P.TargetPoint-P.ScreenPosition).Size();LabProjectileEvent(B,Yard,P,TEXT("labProjectile"));Bounced=true;}
                }
            }
            if(!Bounced)B.LabProjectiles.RemoveAt(Index);
            ProcessLabDeaths(B,Yard);
        }
    }
}

void FBYMSimulation::FImpl::WriteLabTroop(const FTroop& T,const FObject& Out,bool bSave,double Clock) const
{
    if(T.LabLevel<=0&&T.VenomStacks<=0)return;
    FObject L=Obj();L->SetNumberField(TEXT("level"),T.LabLevel);L->SetBoolField(TEXT("cloaked"),T.bCloaked);
    L->SetBoolField(TEXT("blinking"),T.BlinkPoints>0);L->SetNumberField(TEXT("poisonStacks"),T.VenomStacks);
    L->SetBoolField(TEXT("spinning"),T.Type==TEXT("C7")&&T.LabLevel>0&&T.State==TEXT("attacking")&&(!T.TargetCreep.IsEmpty()||T.bLabDefending));
    L->SetNumberField(TEXT("spinDegrees"),T.LabSpinDegrees);
    if(T.AirburstAt>0){L->SetNumberField(TEXT("jumpStartedAt"),T.AirburstAt-.4);L->SetNumberField(TEXT("jumpDuration"),.4);L->SetNumberField(TEXT("jumpHeightPixels"),40.+20.*(T.LabLevel-1));}
    if(bSave)
    {
        L->SetNumberField(TEXT("componentTicks"),T.LabComponentTicks);L->SetNumberField(TEXT("searchTicks"),T.LabSearchTicks);L->SetNumberField(TEXT("blinkPoints"),T.BlinkPoints);
        L->SetNumberField(TEXT("blinkDistance"),T.BlinkDistancePixels);L->SetNumberField(TEXT("blinkX"),T.BlinkDestination.X);L->SetNumberField(TEXT("blinkY"),T.BlinkDestination.Y);
        L->SetNumberField(TEXT("cloakRemaining"),T.CloakRevealAt>0?FMath::Max(0.,T.CloakRevealAt-Clock):-1.);
        L->SetNumberField(TEXT("venomMultiplier"),T.VenomMultiplier);L->SetNumberField(TEXT("venomMapBonus"),T.VenomMapBonus);
        L->SetNumberField(TEXT("venomAge"),FMath::Max(0.,Clock-T.VenomStartedAt));L->SetNumberField(TEXT("venomDamage"),T.VenomInitialDamage);L->SetNumberField(TEXT("venomTicks"),T.VenomTicks);L->SetStringField(TEXT("venomSource"),T.VenomSource);
        L->SetStringField(TEXT("wormTarget"),T.WormLastTarget);L->SetNumberField(TEXT("wormWait"),FMath::Clamp(T.WormRechargedAt-Clock,0.,1.));
        L->SetBoolField(TEXT("deathHandled"),T.bLabDeathHandled);L->SetBoolField(TEXT("airburstResolved"),T.bAirburstResolved);
        L->SetNumberField(TEXT("airburstRemaining"),T.AirburstAt>0?FMath::Max(0.,T.AirburstAt-Clock):0.);L->SetStringField(TEXT("airburstTarget"),T.AirburstTarget);
    }
    Out->SetObjectField(TEXT("lab"),L);
}
void FBYMSimulation::FImpl::WriteLabCombat(const FBattle& B,const FObject& Out,bool bSave) const
{
    if(!B.bHasLabCombat)return;
    FArray Shots;
    for(const FLabProjectile& P:B.LabProjectiles)
    {
        FObject O=Obj();O->SetStringField(TEXT("id"),P.Id);O->SetStringField(TEXT("source"),P.Source);O->SetStringField(TEXT("target"),P.Target);
        O->SetStringField(TEXT("projectile"),P.Kind);O->SetNumberField(TEXT("frame"),P.Frame);
        const FVector2D Position=bSave?P.ScreenPosition:BYMLabCombat::Grid(P.ScreenPosition),Target=bSave?P.TargetPoint:BYMLabCombat::Grid(P.TargetPoint);
        if(!bSave){const FVector2D Velocity=BYMLabCombat::Grid(P.Frame==4?(P.TargetPoint-P.ScreenPosition).GetSafeNormal()*(P.MaxSpeed*.5):P.ScreenVelocity)*SourceSimulationHz;O->SetNumberField(TEXT("velocityX"),Velocity.X);O->SetNumberField(TEXT("velocityY"),Velocity.Y);}
        O->SetNumberField(TEXT("x"),Position.X);O->SetNumberField(TEXT("y"),Position.Y);O->SetNumberField(TEXT("targetX"),Target.X);O->SetNumberField(TEXT("targetY"),Target.Y);
        O->SetStringField(TEXT("targetKind"),P.bBuilding?TEXT("building"):(P.bDefending?TEXT("troop"):TEXT("defender")));
        if(bSave)
        {
            O->SetNumberField(TEXT("multiplier"),P.Multiplier);O->SetNumberField(TEXT("mapBonus"),P.MapBonus);
            O->SetNumberField(TEXT("age"),FMath::Max(0.,B.SimulatedAt-P.CreatedAt));O->SetStringField(TEXT("previous"),P.PreviousTarget);O->SetBoolField(TEXT("defending"),P.bDefending);O->SetBoolField(TEXT("building"),P.bBuilding);
            O->SetNumberField(TEXT("vx"),P.ScreenVelocity.X);O->SetNumberField(TEXT("vy"),P.ScreenVelocity.Y);O->SetNumberField(TEXT("damage"),P.Damage);
            O->SetNumberField(TEXT("distance"),FMath::Max(0.,P.Distance));O->SetNumberField(TEXT("maxSpeed"),P.MaxSpeed);O->SetNumberField(TEXT("bounces"),P.Bounces);
        }
        Shots.Add(MakeShared<FJsonValueObject>(O));
    }
    Out->SetArrayField(TEXT("labProjectiles"),Shots);
    if(bSave){FObject L=Obj();L->SetNumberField(TEXT("version"),1);L->SetNumberField(TEXT("accumulator"),B.LabAccumulator);Out->SetObjectField(TEXT("labCombat"),L);}
}
bool FBYMSimulation::FImpl::ReadLabCombat(FBattle& B,const FObject& In,FString& Error) const
{
    auto Fail=[&](const TCHAR* Message){Error=FString(TEXT("Invalid saved Lab combat: "))+Message;return false;};
    bool Any=false;const FYard& Yard=*FindYard(B.Defender);
    // Shots/statuses retain their launch strength when host tuning or another
    // map battle changes today's multiplier/Stronghold ownership. Validate the
    // captured inputs against legal host/source bounds, not the current world.
    const int32 MaximumRange=BYMMapRoomRules::Range(103,50);
    const double MaximumMapBonus=1.+(1.+3.*MaximumRange*(MaximumRange+1))*BYMMapRoomRules::StrongholdBonus(50)*.01;
    auto ValidScale=[&](double Multiplier,double MapBonus,bool Side)
    {return Multiplier>=.01&&Multiplier<=125.&&MapBonus>=1.&&MapBonus<=(Side||B.MapCellId.IsEmpty()?1.:MaximumMapBonus);};
    auto CapturedBase=[&](const FTroop& Source,double Multiplier,double MapBonus)
    {const FMonsterDef* D=Monsters.Find(Source.Type);return D?FMath::Max(0.,UnitStats(Source).Damage)*Multiplier*MapBonus:0.;};
    auto ReadUnit=[&](FTroop& T,const FObject& O,bool bDefending)
    {
        if(!O->HasField(TEXT("lab")))return true;
        Any=true;T.bLabDefending=bDefending;const FObject L=Child(O,TEXT("lab"));
        const FYard* Owner=FindYard(B.Attacker);const int32 Maximum=bDefending?DefensiveLabLevel(B,T.Type):(Owner?Owner->MonsterPowers.FindRef(T.Type):0);
        double Cloak=-2,Air=-1,Worm=-1;bool Blinking=false;
        if(!L||!Integer(L,TEXT("level"),0,3,T.LabLevel)||T.LabLevel>Maximum
            ||!Integer(L,TEXT("searchTicks"),0,29,T.LabSearchTicks)||!Integer(L,TEXT("componentTicks"),0,2,T.LabComponentTicks)||!Integer(L,TEXT("blinkPoints"),0,10,T.BlinkPoints)
            ||!Integer(L,TEXT("poisonStacks"),0,1000000,T.VenomStacks)||!Integer(L,TEXT("venomTicks"),0,39,T.VenomTicks)
            ||!L->TryGetBoolField(TEXT("cloaked"),T.bCloaked)||!L->TryGetBoolField(TEXT("blinking"),Blinking)
            ||!L->TryGetBoolField(TEXT("deathHandled"),T.bLabDeathHandled)||!L->TryGetBoolField(TEXT("airburstResolved"),T.bAirburstResolved))return false;
        T.BlinkDistancePixels=Number(L,TEXT("blinkDistance"),-1);T.BlinkDestination=FVector2D(Number(L,TEXT("blinkX"),1e9),Number(L,TEXT("blinkY"),1e9));
        Cloak=Number(L,TEXT("cloakRemaining"),-2);T.VenomInitialDamage=Number(L,TEXT("venomDamage"),-1);T.VenomSource=Str(L,TEXT("venomSource"));
        T.WormLastTarget=Str(L,TEXT("wormTarget"));Worm=Number(L,TEXT("wormWait"),-1);Air=Number(L,TEXT("airburstRemaining"),-1);T.AirburstTarget=Str(L,TEXT("airburstTarget"));T.LabSpinDegrees=Number(L,TEXT("spinDegrees"),-1);
        if(T.BlinkDistancePixels<0||T.BlinkDistancePixels>45||Blinking!=(T.BlinkPoints>0)||Cloak< -1||Cloak>3.000001||Air<0||Air>.400001||Worm<0||Worm>1
            ||T.VenomInitialDamage<0||T.VenomInitialDamage>1e12||T.LabSpinDegrees<0||T.LabSpinDegrees>1e12
            ||T.VenomSource.Len()>80||T.WormLastTarget.Len()>80||T.AirburstTarget.Len()>80
            ||(T.BlinkPoints>0&&(T.Type!=TEXT("C3")||T.LabLevel<=0||T.HP<=0||T.BlinkDestination.X<YardMinX(Yard)||T.BlinkDestination.Y<YardMinY(Yard)||T.BlinkDestination.X>YardMinX(Yard)+YardWidth(Yard)||T.BlinkDestination.Y>YardMinY(Yard)+YardHeight(Yard)))
            ||(T.bCloaked&&(T.Type!=TEXT("C9")||T.LabLevel<=0||T.HP<=0))||(!T.bCloaked&&Cloak>=0)
            ||(Air>0&&(T.Type!=TEXT("C5")||T.LabLevel<=0||T.HP<=0||T.bAirburstResolved))
            ||(T.bAirburstResolved&&(T.Type!=TEXT("C5")||T.LabLevel<=0||T.HP>0))
            ||(T.VenomStacks>0&&(T.VenomInitialDamage<=0||T.VenomSource.IsEmpty()||T.HP<=0))
            ||(T.HP>0&&T.bLabDeathHandled)||(T.LabLevel>0&&T.HP<=0&&!T.bLabDeathHandled))return false;
        T.VenomMultiplier=Number(L,TEXT("venomMultiplier"),-1);T.VenomMapBonus=Number(L,TEXT("venomMapBonus"),-1);
        const double VenomAge=Number(L,TEXT("venomAge"),-1);if(VenomAge<0||VenomAge>1e12)return false;T.VenomStartedAt=Now-VenomAge;
        T.CloakRevealAt=Cloak>=0?Now+Cloak:0.;T.AirburstAt=Air>0?Now+Air:0.;T.WormRechargedAt=Now+Worm;
        return true;
    };
    const FArray& Attackers=Array(In,TEXT("troops"));const FArray& Defenders=Array(In,TEXT("defenders"));
    for(int32 I=0;I<B.Troops.Num();++I)if(!ReadUnit(B.Troops[I],Attackers[I]->AsObject(),false))return Fail(TEXT("invalid attacker power/status"));
    for(int32 I=0;I<B.Defenders.Num();++I)if(!ReadUnit(B.Defenders[I],Defenders[I]->AsObject(),true))return Fail(TEXT("invalid defensive power/status"));
    auto CheckVenom=[&](const FTroop& T,bool Side)
    {
        if(T.VenomStacks<=0)return true;bool SourceSide=false;const FTroop* Source=FindLabUnit(B,T.VenomSource,&SourceSide);
        return Source&&SourceSide!=Side&&Source->Type==TEXT("C8")&&Source->LabLevel>0&&ValidScale(T.VenomMultiplier,T.VenomMapBonus,SourceSide)
            &&T.VenomInitialDamage<=CapturedBase(*Source,T.VenomMultiplier,T.VenomMapBonus)*Source->LabLevel*.1+.000001;
    };
    for(const FTroop& T:B.Troops)if(!CheckVenom(T,false))return Fail(TEXT("invalid venom authority"));
    for(const FBunkerDefender& T:B.Defenders)if(!CheckVenom(T,true))return Fail(TEXT("invalid defensive venom authority"));
    if(Any&&!In->HasField(TEXT("labCombat")))return Fail(TEXT("missing component clock"));
    if(In->HasField(TEXT("labCombat")))
    {
        const FObject L=Child(In,TEXT("labCombat"));int32 Version=0;
        if(!L||!Integer(L,TEXT("version"),1,1,Version))return Fail(TEXT("unknown state version"));
        B.LabAccumulator=Number(L,TEXT("accumulator"),-1);
        if(B.LabAccumulator<0||B.LabAccumulator>=BYMLabCombat::Step+.00000001)return Fail(TEXT("invalid component clock"));
        Any=true;
    }
    if(In->HasField(TEXT("labProjectiles")))
    {
        const FArray* Shots=nullptr;if(!Any||!In->TryGetArrayField(TEXT("labProjectiles"),Shots)||!Shots||Shots->Num()>BYMLabCombat::MaximumProjectiles)return Fail(TEXT("invalid projectile array"));
        TSet<FString> Ids;
        for(const auto& V:*Shots)
        {
            if(!V||V->Type!=EJson::Object)return Fail(TEXT("invalid projectile record"));const FObject O=V->AsObject();FLabProjectile P;
            P.Id=Str(O,TEXT("id"));P.Source=Str(O,TEXT("source"));P.Target=Str(O,TEXT("target"));P.PreviousTarget=Str(O,TEXT("previous"));P.Kind=Str(O,TEXT("projectile"));
            P.ScreenPosition=FVector2D(Number(O,TEXT("x"),1e9),Number(O,TEXT("y"),1e9));P.ScreenVelocity=FVector2D(Number(O,TEXT("vx"),1e9),Number(O,TEXT("vy"),1e9));
            P.TargetPoint=FVector2D(Number(O,TEXT("targetX"),1e9),Number(O,TEXT("targetY"),1e9));P.Damage=Number(O,TEXT("damage"),-1);P.Distance=Number(O,TEXT("distance"),-1);P.MaxSpeed=Number(O,TEXT("maxSpeed"),-1);
            P.Multiplier=Number(O,TEXT("multiplier"),-1);P.MapBonus=Number(O,TEXT("mapBonus"),-1);
            const double Age=Number(O,TEXT("age"),-1);P.CreatedAt=Now-Age;
            bool Side=false;const FTroop* Source=FindLabUnit(B,P.Source,&Side);
            if(Age<0||Age>1e12||!Source||(Source->LabLevel<=0&&Source->Type!=TEXT("IC7"))||P.Id.IsEmpty()||P.Id.Len()>80||Ids.Contains(P.Id)||P.Target.Len()>80||P.PreviousTarget.Len()>80
                ||!O->TryGetBoolField(TEXT("defending"),P.bDefending)||P.bDefending!=Side||!O->TryGetBoolField(TEXT("building"),P.bBuilding)
                ||!Integer(O,TEXT("frame"),4,1800,P.Frame)||!Integer(O,TEXT("bounces"),0,3,P.Bounces)
                ||!ValidScale(P.Multiplier,P.MapBonus,Side)||P.Damage<=0||P.Damage>CapturedBase(*Source,P.Multiplier,P.MapBonus)*(Source->Type==TEXT("IC7")?2.:1.)+.000001||P.Distance<0||P.Distance>50000
                ||FMath::Abs(P.ScreenPosition.X)>50000||FMath::Abs(P.ScreenPosition.Y)>50000||FMath::Abs(P.TargetPoint.X)>50000||FMath::Abs(P.TargetPoint.Y)>50000||P.ScreenVelocity.Size()>5.000001
                ||(P.Kind!=TEXT("rocket")&&P.Kind!=TEXT("magma"))||(P.Kind==TEXT("rocket")&&(Source->Type!=TEXT("C12")||P.MaxSpeed!=10.||P.Bounces!=0||P.Damage>std::trunc(CapturedBase(*Source,P.Multiplier,P.MapBonus)/2.)+.000001))
                ||(P.Kind==TEXT("magma")&&Source->Type!=TEXT("IC7")&&(Source->Type!=TEXT("C14")||P.Bounces>Source->LabLevel||P.MaxSpeed!=(P.bBuilding?6.:10.)||(!P.bBuilding&&P.Bounces!=0)||P.Damage>std::trunc(CapturedBase(*Source,P.Multiplier,P.MapBonus))*std::pow(.5,P.bBuilding?Source->LabLevel-P.Bounces:0)+.000001))
                ||(Source->Type==TEXT("IC7")&&(P.Kind!=TEXT("magma")||P.MaxSpeed!=10.||P.Bounces!=0||!P.PreviousTarget.IsEmpty()))
                ||(P.bBuilding&&(Side||!FindBuilding(Yard,P.Target)))||(!P.PreviousTarget.IsEmpty()&&!FindBuilding(Yard,P.PreviousTarget)))return Fail(TEXT("invalid projectile authority or motion"));
            if(Source->Type==TEXT("IC7")){const FBuilding* Target=P.bBuilding?FindBuilding(Yard,P.Target):nullptr;const FBuildingDef* Def=Target?this->Definition(*Target):nullptr;const double Scale=Def&&Def->Type==TEXT("tower")?2.:1.;if(P.Damage>std::trunc(CapturedBase(*Source,P.Multiplier,P.MapBonus))*Scale+.000001)return Fail(TEXT("invalid Sabnox captured damage"));}
            if(!P.bBuilding){bool TargetSide=false;const FTroop* Target=FindLabUnit(B,P.Target,&TargetSide);if(!Target||TargetSide==Side)return Fail(TEXT("projectile target is not hostile"));}
            Ids.Add(P.Id);B.LabProjectiles.Add(P);
        }
    }
    B.bHasLabCombat=Any;return true;
}
