// Optional extension; existing host save format and account .sav are unchanged.
void FBYMSimulation::FImpl::WriteChaosCombat(const FBattle& B,const FObject& Out,bool bSave) const
{
    const FChaosBattle& C=B.Chaos;FObject O=Obj();O->SetNumberField(TEXT("version"),1);O->SetBoolField(TEXT("used"),!C.Id.IsEmpty());
    Out->SetObjectField(bSave?TEXT("chaosCombatState"):TEXT("chaosCombat"),O);if(C.Id.IsEmpty())return;
    const auto* D=ChaosWeapon(C.Type);if(!D||C.Level<1||C.Level>10)return;const auto& S=D->Levels[C.Level-1];
    O->SetStringField(TEXT("id"),C.Id);O->SetStringField(TEXT("type"),C.Type);O->SetNumberField(TEXT("level"),C.Level);
    O->SetStringField(TEXT("target"),C.Target);O->SetNumberField(TEXT("x"),C.Position.X);O->SetNumberField(TEXT("y"),C.Position.Y);
    O->SetBoolField(TEXT("finished"),C.bFinished);O->SetBoolField(TEXT("exploded"),C.bExploded);O->SetNumberField(TEXT("hp"),C.HP);
    O->SetNumberField(TEXT("duration"),S.Duration);O->SetNumberField(TEXT("rangePixels"),S.Range);O->SetNumberField(TEXT("maxHP"),S.Durability);
    O->SetObjectField(TEXT("loot"),ResourceObject(C.Loot));O->SetNumberField(TEXT("lootTotal"),static_cast<double>(C.Looted));O->SetNumberField(TEXT("lootCap"),static_cast<double>(C.LootCap));
    if(bSave)
    {
        O->SetStringField(TEXT("stockId"),C.StockId);O->SetNumberField(TEXT("revision"),C.Revision);O->SetNumberField(TEXT("age"),FMath::Max(0.,B.SimulatedAt-C.StartedAt));
        O->SetNumberField(TEXT("finishedAge"),C.bFinished?FMath::Max(0.,B.SimulatedAt-C.FinishedAt):0.);O->SetNumberField(TEXT("multiplier"),C.Multiplier);
        O->SetNumberField(TEXT("accumulator"),C.Accumulator);O->SetNumberField(TEXT("elapsed"),C.Elapsed);O->SetNumberField(TEXT("produced"),static_cast<double>(C.LootProduced));
        O->SetNumberField(TEXT("seed"),static_cast<double>(C.Seed));O->SetObjectField(TEXT("debited"),ResourceObject(C.Debited));
        FArray Towers;for(const FString& Id:C.HoseTowers)Towers.Add(MakeShared<FJsonValueString>(Id));O->SetArrayField(TEXT("hoseTowers"),Towers);
        FArray Aerial;
        for(const auto& Pair:C.AerialTowers)
        {
            FObject V=Obj();const FChaosAerialState& A=Pair.Value;V->SetStringField(TEXT("building"),Pair.Key);V->SetNumberField(TEXT("level"),A.Level);
            V->SetNumberField(TEXT("frame"),A.Frame);V->SetNumberField(TEXT("fireTicks"),A.FireTicks);V->SetNumberField(TEXT("shots"),A.Shots);
            V->SetBoolField(TEXT("burst"),A.bBurst);V->SetNumberField(TEXT("accumulator"),A.Accumulator);Aerial.Add(MakeShared<FJsonValueObject>(V));
        }
        O->SetArrayField(TEXT("aerialTowers"),Aerial);
    }
    else
    {
        O->SetNumberField(TEXT("startedAt"),C.StartedAt);O->SetNumberField(TEXT("finishedAt"),C.FinishedAt);O->SetNumberField(TEXT("endsAt"),S.Duration>0?C.StartedAt+S.Duration:0.);
        O->SetNumberField(TEXT("landAt"),C.StartedAt+.6);O->SetNumberField(TEXT("now"),B.SimulatedAt);
        if(C.Type==TEXT("vacuum")){const FYard* Yard=FindYard(B.Defender);if(Yard){const FVector2D P=ChaosHosePosition(B,*Yard);O->SetNumberField(TEXT("hoseX"),P.X);O->SetNumberField(TEXT("hoseY"),P.Y);}}
    }
    FArray Jars;
    for(const FChaosJar& J:C.Jars)
    {
        if(!bSave&&!ChaosBuildingImmune(B,J.Building)&&B.SimulatedAt-J.BreakAt>1.)continue;
        FObject V=Obj();V->SetStringField(TEXT("building"),J.Building);V->SetNumberField(TEXT("hp"),J.HP);V->SetNumberField(TEXT("breakFrame"),J.BreakFrame);
        V->SetBoolField(TEXT("breaking"),J.BreakAt>0);V->SetNumberField(bSave?TEXT("breakAge"):TEXT("breakAt"),bSave?(J.BreakAt>0?B.SimulatedAt-J.BreakAt:0.):J.BreakAt);
        V->SetNumberField(TEXT("crackFrame"),BYMChaosCombatRules::CrackFrame(J.HP,S.Durability));Jars.Add(MakeShared<FJsonValueObject>(V));
    }
    O->SetArrayField(TEXT("jars"),Jars);FArray Lured;for(const FString& Id:C.Lured)Lured.Add(MakeShared<FJsonValueString>(Id));O->SetArrayField(TEXT("lured"),Lured);
    FArray Projectiles;
    int32 VisibleShots=0;
    for(const FChaosProjectile& P:C.Projectiles)
    {
        if(!bSave&&VisibleShots++>=96)break;
        FObject V=Obj();V->SetStringField(TEXT("id"),P.Id);V->SetStringField(TEXT("source"),P.Source);
        const FVector2D Point=bSave?P.Position:BYMChaosCombatRules::Grid(P.Position);V->SetNumberField(TEXT("x"),Point.X);V->SetNumberField(TEXT("y"),Point.Y);
        if(bSave){V->SetNumberField(TEXT("vx"),P.Velocity.X);V->SetNumberField(TEXT("vy"),P.Velocity.Y);V->SetNumberField(TEXT("damage"),P.Damage);V->SetNumberField(TEXT("speed"),P.Speed);V->SetNumberField(TEXT("frame"),P.Frame);V->SetNumberField(TEXT("age"),FMath::Max(0.,B.SimulatedAt-P.CreatedAt));}
        Projectiles.Add(MakeShared<FJsonValueObject>(V));
    }
    O->SetArrayField(TEXT("projectiles"),Projectiles);
}

bool FBYMSimulation::FImpl::ReadChaosCombat(FBattle& B,const FObject& In,FString& Error) const
{
    if(!In->HasField(TEXT("chaosCombatState")))return true;
    auto Fail=[&](const TCHAR* Why){Error=FString(TEXT("Invalid saved Chaos combat: "))+Why;return false;};
    const FObject O=Child(In,TEXT("chaosCombatState"));int32 Version=0;bool Used=false;
    if(!O||!Integer(O,TEXT("version"),1,1,Version)||!O->TryGetBoolField(TEXT("used"),Used))return Fail(TEXT("header"));
    if(!Used){if(O->Values.Num()!=2)return Fail(TEXT("unused payload"));return true;}
    FChaosBattle C;C.Id=Str(O,TEXT("id"));C.Type=Str(O,TEXT("type"));C.Target=Str(O,TEXT("target"));C.StockId=Str(O,TEXT("stockId"));
    const auto* D=ChaosWeapon(C.Type);const FYard* Owner=FindYard(B.Attacker);const FYard* Yard=FindYard(B.Defender);
    if(!D||!Owner||!Yard||Yard->bInferno||C.Id.IsEmpty()||C.Id.Len()>80||C.StockId.IsEmpty()||C.StockId.Len()>80||C.Target.Len()>80
        ||!Integer(O,TEXT("level"),1,10,C.Level)||C.Level>ChaosLevel(*Owner,C.Type)||!Integer(O,TEXT("revision"),0,1000000000,C.Revision)
        ||!O->TryGetBoolField(TEXT("finished"),C.bFinished)||!O->TryGetBoolField(TEXT("exploded"),C.bExploded))return Fail(TEXT("owner, identity or level"));
    const auto& S=D->Levels[C.Level-1];
    auto N=[&](const TCHAR* Key,double Min,double Max,double& V){return O->TryGetNumberField(Key,V)&&FMath::IsFinite(V)&&V>=Min&&V<=Max;};
    double Age=0,FinishedAge=0,Seed=0,Cap=0,Looted=0,Produced=0;
    if(!N(TEXT("x"),YardMinX(*Yard),YardMinX(*Yard)+YardWidth(*Yard),C.Position.X)||!N(TEXT("y"),YardMinY(*Yard),YardMinY(*Yard)+YardHeight(*Yard),C.Position.Y)
        ||!N(TEXT("age"),0.,7200.,Age)||!N(TEXT("finishedAge"),0.,Age,FinishedAge)||!N(TEXT("hp"),0.,S.Durability,C.HP)
        ||!N(TEXT("multiplier"),.01,100.,C.Multiplier)||!N(TEXT("accumulator"),0.,BYMChaosCombatRules::Step+1e-7,C.Accumulator)
        ||!N(TEXT("elapsed"),0.,S.Duration,C.Elapsed)||!N(TEXT("seed"),0.,4294967295.,Seed)||Seed!=std::trunc(Seed)
        ||!N(TEXT("lootCap"),0.,ResourceLimit*4,Cap)||Cap!=std::trunc(Cap)||!N(TEXT("lootTotal"),0.,Cap,Looted)||Looted!=std::trunc(Looted)
        ||!N(TEXT("produced"),0.,S.LootRate*S.Duration+1.,Produced)||Produced!=std::trunc(Produced)
        ||!ReadResources(Child(O,TEXT("loot")),C.Loot)||!ReadResources(Child(O,TEXT("debited")),C.Debited))return Fail(TEXT("clock, health, bounds or resources"));
    C.Seed=static_cast<uint32>(Seed);C.LootCap=static_cast<int64>(Cap);C.Looted=static_cast<int64>(Looted);C.LootProduced=static_cast<int64>(Produced);
    C.StartedAt=B.SimulatedAt-Age;C.FinishedAt=C.bFinished?B.SimulatedAt-FinishedAge:0.;
    if((C.bExploded&&(C.Type!=TEXT("decoy")||!C.bFinished))||(!C.bFinished&&FinishedAge!=0.)||C.Elapsed>Age+BYMChaosCombatRules::Step+1e-6
        ||(C.Type!=TEXT("vacuum")&&(C.Elapsed!=0||C.LootCap!=0||C.Looted!=0||C.LootProduced!=0||C.HP!=0||!C.Target.IsEmpty()))
        ||(C.Type==TEXT("vacuum")&&(C.LootProduced!=static_cast<int64>(std::floor(C.Elapsed*S.LootRate+1e-7))||(!C.bFinished&&(C.HP<=0||C.Elapsed>=S.Duration)))))return Fail(TEXT("effect phase"));
    const FMapCell* Cell=MapCells.Find(B.MapCellId);const int64 Divisor=Cell&&Cell->Kind!=101&&Cell->Owner.IsEmpty()?5:1;int64 Sum=0;
    for(int32 I=0;I<4;++I){Sum+=C.Loot[I];if(C.Debited[I]!=C.Loot[I]*Divisor)return Fail(TEXT("resource transfer ledger"));}
    if(Sum!=C.Looted)return Fail(TEXT("resource total"));
    if(C.Type==TEXT("vacuum"))
    {
        const FBuilding* F=FindBuilding(*Yard,C.Target);
        if(!F||(F->Type!=14&&F->Type!=139)||(C.Position-FVector2D(F->X,F->Y)).Size()>1e-6||(!C.bFinished&&F->HP<=0))return Fail(TEXT("hose target"));
    }
    const FArray *Jars=nullptr,*Projectiles=nullptr,*Lured=nullptr,*Towers=nullptr;
    if(!O->TryGetArrayField(TEXT("jars"),Jars)||!Jars||Jars->Num()>Yard->Buildings.Num()
        ||!O->TryGetArrayField(TEXT("projectiles"),Projectiles)||!Projectiles||Projectiles->Num()>4096
        ||!O->TryGetArrayField(TEXT("lured"),Lured)||!Lured||Lured->Num()>B.Defenders.Num()
        ||!O->TryGetArrayField(TEXT("hoseTowers"),Towers)||!Towers||Towers->Num()>Yard->Buildings.Num())return Fail(TEXT("bounded effect arrays"));
    TSet<FString> Ids;
    for(const auto& V:*Jars)
    {
        if(!V||V->Type!=EJson::Object||C.Type!=TEXT("jars"))return Fail(TEXT("jar type"));const FObject J=V->AsObject();FChaosJar Jar;Jar.Building=Str(J,TEXT("building"));
        const FBuilding* F=FindBuilding(*Yard,Jar.Building);const FBuildingDef* BD=F?this->Definition(*F):nullptr;bool Breaking=false;double BreakAge=-1;
        Jar.HP=Number(J,TEXT("hp"),-1);
        if(!F||!BD||Ids.Contains(Jar.Building)||!BYMChaosCombatRules::Jarable(F->Type)||!FMath::IsFinite(Jar.HP)||Jar.HP<0||Jar.HP>S.Durability
            ||!BYMCatapultRules::BuildingAdmission(C.Position,CatapultBuildingCenter(*F),S.Range,BD->SourceSize)
            ||!J->TryGetBoolField(TEXT("breaking"),Breaking)||!J->TryGetNumberField(TEXT("breakAge"),BreakAge)||!FMath::IsFinite(BreakAge)||BreakAge<0||BreakAge>Age
            ||!Integer(J,TEXT("breakFrame"),0,2,Jar.BreakFrame)||(Breaking!=(Jar.HP==0))||(!Breaking&&(BreakAge!=0||Jar.BreakFrame!=0)))return Fail(TEXT("jar identity, durability or phase"));
        Jar.BreakAt=Breaking?B.SimulatedAt-BreakAge:0.;Ids.Add(Jar.Building);C.Jars.Add(Jar);
    }
    if(C.Type==TEXT("jars")&&C.Jars.IsEmpty())return Fail(TEXT("missing jars"));
    Ids.Reset();
    for(const auto& V:*Lured)
    {
        if(!V||V->Type!=EJson::String||C.Type!=TEXT("decoy")||C.bFinished)return Fail(TEXT("lure type"));const FString Id=V->AsString();
        const FBunkerDefender* U=B.Defenders.FindByPredicate([&](const FBunkerDefender& T){return T.Id==Id;});
        if(!U||IsChampionTroop(*U)||Ids.Contains(Id))return Fail(TEXT("lure owner"));Ids.Add(Id);C.Lured.Add(Id);
    }
    Ids.Reset();
    for(const auto& V:*Towers)
    {
        if(!V||V->Type!=EJson::String||C.Type!=TEXT("vacuum"))return Fail(TEXT("hose tower type"));const FString Id=V->AsString();const FBuilding* F=FindBuilding(*Yard,Id);
        if(!F||!BYMChaosCombatRules::CanShootHose(F->Type)||Ids.Contains(Id))return Fail(TEXT("hose tower ownership"));Ids.Add(Id);C.HoseTowers.Add(Id);
    }
    Ids.Reset();
    for(const auto& V:*Projectiles)
    {
        if(!V||V->Type!=EJson::Object||C.Type!=TEXT("vacuum")||C.bFinished)return Fail(TEXT("projectile type"));const FObject P=V->AsObject();FChaosProjectile Shot;
        Shot.Id=Str(P,TEXT("id"));Shot.Source=Str(P,TEXT("source"));const FBuilding* F=FindBuilding(*Yard,Shot.Source);const FLevel* L=F?Stats(*F):nullptr;
        Shot.Position=FVector2D(Number(P,TEXT("x"),1e9),Number(P,TEXT("y"),1e9));Shot.Velocity=FVector2D(Number(P,TEXT("vx"),1e9),Number(P,TEXT("vy"),1e9));
        Shot.Damage=Number(P,TEXT("damage"),-1);Shot.Speed=Number(P,TEXT("speed"),-1);const double ShotAge=Number(P,TEXT("age"),-1);
        if(!F||!L||F->Type==25||!BYMChaosCombatRules::CanShootHose(F->Type)||!C.HoseTowers.Contains(F->Id)||Shot.Id.IsEmpty()||Shot.Id.Len()>80||Ids.Contains(Shot.Id)
            ||!FMath::IsFinite(Shot.Position.X)||!FMath::IsFinite(Shot.Position.Y)||Shot.Position.Size()>100000.||!FMath::IsFinite(Shot.Velocity.X)||!FMath::IsFinite(Shot.Velocity.Y)
            ||!FMath::IsFinite(Shot.Damage)||Shot.Damage<0||Shot.Damage>std::trunc(L->Damage*100.*100.*1.25)
            ||Shot.Speed!=L->ProjectileSpeed||Shot.Speed<=0||Shot.Velocity.Size()>Shot.Speed*.5+1e-6
            ||!Integer(P,TEXT("frame"),4,100000,Shot.Frame)||!FMath::IsFinite(ShotAge)||ShotAge<0||ShotAge>Age)return Fail(TEXT("projectile ownership, captured damage or motion"));
        Shot.CreatedAt=B.SimulatedAt-ShotAge;Ids.Add(Shot.Id);C.Projectiles.Add(Shot);
    }
    if(O->HasField(TEXT("aerialTowers")))
    {
        const FArray* Aerial=nullptr;if(!O->TryGetArrayField(TEXT("aerialTowers"),Aerial)||!Aerial||Aerial->Num()>Yard->Buildings.Num())return Fail(TEXT("aerial clock count"));
        for(const auto& V:*Aerial)
        {
            if(!V||V->Type!=EJson::Object||(C.Type!=TEXT("jars")&&C.Type!=TEXT("vacuum")))return Fail(TEXT("aerial clock type"));
            const FObject A=V->AsObject();const FString Id=Str(A,TEXT("building"));const FBuilding* F=FindBuilding(*Yard,Id);FChaosAerialState Clock;
            const int32 BurstCount[8]={4,4,6,8,10,12,14,16};
            if(!F||F->Type!=115||C.AerialTowers.Contains(Id)||!Integer(A,TEXT("level"),1,8,Clock.Level)||Clock.Level!=F->Level
                ||!Integer(A,TEXT("frame"),0,1000000,Clock.Frame)||!Integer(A,TEXT("fireTicks"),0,10000,Clock.FireTicks)
                ||!Integer(A,TEXT("shots"),0,BurstCount[Clock.Level-1],Clock.Shots)||!A->TryGetBoolField(TEXT("burst"),Clock.bBurst)
                ||!A->TryGetNumberField(TEXT("accumulator"),Clock.Accumulator)||!FMath::IsFinite(Clock.Accumulator)||Clock.Accumulator<0||Clock.Accumulator>1./72.+1e-7
                ||(C.Type==TEXT("jars")&&!C.Jars.ContainsByPredicate([&](const FChaosJar& J){return J.Building==Id;})))return Fail(TEXT("aerial identity or burst clock"));
            C.AerialTowers.Add(Id,Clock);
        }
    }
    B.Chaos=MoveTemp(C);return true;
}
