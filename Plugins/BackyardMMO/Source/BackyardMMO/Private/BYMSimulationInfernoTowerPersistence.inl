void FBYMSimulation::FImpl::WriteInfernoTowerCombat(const FBattle& B,const FObject& Out,bool bSave) const
{
    FArray Towers,Shots;const FYard* Yard=FindYard(B.Defender);
    for(const auto& Pair:B.InfernoTowers)
    {
        const FInfernoTowerState& S=Pair.Value;FObject O=Obj();O->SetStringField(TEXT("building"),Pair.Key);
        const FBuilding* F=Yard?FindBuilding(*Yard,Pair.Key):nullptr;O->SetNumberField(TEXT("type"),F?F->Type:0);
        O->SetBoolField(TEXT("windup"),S.bWindup);O->SetNumberField(TEXT("animationFrame"),S.AnimationFrame);
        if(bSave){O->SetStringField(TEXT("target"),S.Target);O->SetNumberField(TEXT("level"),S.Level);O->SetNumberField(TEXT("fireTicks"),S.FireTicks);O->SetNumberField(TEXT("frame"),S.Frame);O->SetNumberField(TEXT("accumulator"),S.Accumulator);O->SetNumberField(TEXT("windupAge"),S.WindupStartedAt>0?FMath::Max(0.,B.SimulatedAt-S.WindupStartedAt):0.);}
        else {O->SetNumberField(TEXT("windupStartedAt"),S.WindupStartedAt);O->SetNumberField(TEXT("sourceTick"),S.Frame);}
        Towers.Add(MakeShared<FJsonValueObject>(O));
    }
    int32 Visible=0;
    for(const FInfernoTowerProjectile& P:B.InfernoTowerProjectiles)
    {
        if(!bSave&&Visible++>=96)break;FObject O=Obj();O->SetStringField(TEXT("id"),P.Id);O->SetStringField(TEXT("source"),P.Source);O->SetStringField(TEXT("target"),P.Target);O->SetNumberField(TEXT("type"),P.Type);
        const FVector2D Position=bSave?P.Position:BYMChaosCombatRules::Grid(P.Position);O->SetNumberField(TEXT("x"),Position.X);O->SetNumberField(TEXT("y"),Position.Y);
        if(bSave){O->SetNumberField(TEXT("vx"),P.Velocity.X);O->SetNumberField(TEXT("vy"),P.Velocity.Y);O->SetNumberField(TEXT("frame"),P.Frame);O->SetNumberField(TEXT("damage"),P.Damage);O->SetNumberField(TEXT("speed"),P.Speed);O->SetNumberField(TEXT("splash"),P.Splash);O->SetNumberField(TEXT("age"),FMath::Max(0.,B.SimulatedAt-P.CreatedAt));}
        Shots.Add(MakeShared<FJsonValueObject>(O));
    }
    if(bSave){FObject State=Obj();State->SetNumberField(TEXT("version"),1);State->SetArrayField(TEXT("towers"),Towers);State->SetArrayField(TEXT("projectiles"),Shots);State->SetNumberField(TEXT("projectileAccumulator"),B.InfernoTowerAccumulator);Out->SetObjectField(TEXT("infernoTowerState"),State);}
    else {Out->SetArrayField(TEXT("infernoTowers"),Towers);Out->SetArrayField(TEXT("infernoTowerShots"),Shots);}
}
bool FBYMSimulation::FImpl::ReadInfernoTowerCombat(FBattle& B,const FObject& In,FString& Error) const
{
    if(!In->HasField(TEXT("infernoTowerState")))return true;
    auto Fail=[&](const TCHAR* Why){Error=FString(TEXT("Invalid saved Inferno tower combat: "))+Why;return false;};
    const FObject State=Child(In,TEXT("infernoTowerState"));const FYard* Yard=FindYard(B.Defender);const FArray *Towers=nullptr,*Shots=nullptr;int32 Version=0;
    if(!State||!Yard||!Integer(State,TEXT("version"),1,1,Version)||!State->TryGetArrayField(TEXT("towers"),Towers)||!Towers||Towers->Num()>Yard->Buildings.Num()
        ||!State->TryGetArrayField(TEXT("projectiles"),Shots)||!Shots||Shots->Num()>4096
        ||!State->TryGetNumberField(TEXT("projectileAccumulator"),B.InfernoTowerAccumulator)||!FMath::IsFinite(B.InfernoTowerAccumulator)||B.InfernoTowerAccumulator<0||B.InfernoTowerAccumulator>1./72.+1e-7)return Fail(TEXT("header or array bounds"));
    for(const auto& V:*Towers)
    {
        if(!V||V->Type!=EJson::Object)return Fail(TEXT("tower object"));const FObject O=V->AsObject();const FString Id=Str(O,TEXT("building"));const FBuilding* F=FindBuilding(*Yard,Id);FInfernoTowerState S;
        const double Age=Number(O,TEXT("windupAge"),-1);S.Target=Str(O,TEXT("target"));S.Accumulator=Number(O,TEXT("accumulator"),-1);
        if(!F||(F->Type!=129&&F->Type!=130&&F->Type!=132)||Number(O,TEXT("type"),-1)!=F->Type||B.InfernoTowers.Contains(Id)
            ||!Integer(O,TEXT("level"),0,20,S.Level)||S.Level!=F->Level||!Integer(O,TEXT("fireTicks"),0,10000,S.FireTicks)
            ||!Integer(O,TEXT("frame"),0,1000000,S.Frame)||!Integer(O,TEXT("animationFrame"),0,33,S.AnimationFrame)
            ||!O->TryGetBoolField(TEXT("windup"),S.bWindup)||(F->Type!=129&&(S.bWindup||S.AnimationFrame!=0||S.Frame!=0||Age!=0.))
            ||!FMath::IsFinite(S.Accumulator)||S.Accumulator<0||S.Accumulator>1./72.+1e-7||!FMath::IsFinite(Age)||Age<0||Age>7200.
            ||S.Target.Len()>80||(!S.Target.IsEmpty()&&!B.Troops.ContainsByPredicate([&](const FTroop& T){return T.Id==S.Target;})))return Fail(TEXT("tower identity, target or clock"));
        S.WindupStartedAt=Age>0||S.bWindup?B.SimulatedAt-Age:0.;B.InfernoTowers.Add(Id,S);
    }
    TSet<FString> Ids;
    for(const auto& V:*Shots)
    {
        if(!V||V->Type!=EJson::Object)return Fail(TEXT("projectile object"));const FObject O=V->AsObject();FInfernoTowerProjectile P;
        P.Id=Str(O,TEXT("id"));P.Source=Str(O,TEXT("source"));P.Target=Str(O,TEXT("target"));const FBuilding* F=FindBuilding(*Yard,P.Source);const FLevel* L=F?Stats(*F):nullptr;
        P.Position=FVector2D(Number(O,TEXT("x"),1e9),Number(O,TEXT("y"),1e9));P.Velocity=FVector2D(Number(O,TEXT("vx"),1e9),Number(O,TEXT("vy"),1e9));
        P.Damage=Number(O,TEXT("damage"),-1);P.Speed=Number(O,TEXT("speed"),-1);P.Splash=Number(O,TEXT("splash"),-1);const double Age=Number(O,TEXT("age"),-1);
        if(!F||!L||P.Id.IsEmpty()||P.Id.Len()>80||Ids.Contains(P.Id)||!Integer(O,TEXT("type"),130,132,P.Type)||P.Type!=F->Type||(P.Type!=130&&P.Type!=132)
            ||!Integer(O,TEXT("frame"),4,3600,P.Frame)||!FMath::IsFinite(Age)||Age<0||Age>7200.||!B.Troops.ContainsByPredicate([&](const FTroop& T){return T.Id==P.Target;})
            ||!FMath::IsFinite(P.Position.X)||!FMath::IsFinite(P.Position.Y)||P.Position.Size()>100000.||!FMath::IsFinite(P.Velocity.X)||!FMath::IsFinite(P.Velocity.Y)
            ||!FMath::IsFinite(P.Damage)||P.Damage<0||P.Damage>std::trunc(L->Damage*100.*100.*1.25)||P.Speed!=L->ProjectileSpeed||P.Speed<=0
            ||P.Velocity.Size()>P.Speed*.5+1e-6||P.Splash!=L->Splash*20.)return Fail(TEXT("projectile source, captured damage or motion"));
        P.CreatedAt=B.SimulatedAt-Age;Ids.Add(P.Id);B.InfernoTowerProjectiles.Add(P);
    }
    return true;
}
