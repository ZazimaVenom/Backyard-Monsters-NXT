// Optional schema-5 extension to the existing host world save. Account .sav
// storage, world storage format, and client persistence behavior are unchanged.
void FBYMSimulation::FImpl::WriteCatapult(const FBattle& B,const FObject& Out,bool bSave) const
{
    FArray Salvos;
    for(const FCatapultSalvo& S:B.Bombardments)
    {
        if(!bSave&&B.SimulatedAt-S.LaunchedAt>BYMCatapultRules::VisualSeconds)continue;
        FObject O=Obj();O->SetStringField(TEXT("id"),S.Id);O->SetStringField(TEXT("item"),S.Item);
        O->SetNumberField(TEXT("seed"),static_cast<double>(S.Seed));O->SetNumberField(TEXT("x"),S.Position.X);O->SetNumberField(TEXT("y"),S.Position.Y);
        if(!bSave)O->SetNumberField(TEXT("launchedAt"),S.LaunchedAt);
        else
        {
            const auto* A=BYMCatapultRules::Find(S.Item);
            O->SetNumberField(TEXT("age"),FMath::Max(0.,B.SimulatedAt-S.LaunchedAt));O->SetNumberField(TEXT("processed"),S.Processed);
            O->SetNumberField(TEXT("paid"),A?static_cast<double>(A->Cost):0.);O->SetNumberField(TEXT("multiplier"),S.Multiplier);
            FArray Targets;for(const FCatapultTarget& T:S.Targets)
            {FObject V=Obj();V->SetStringField(TEXT("id"),T.Id);V->SetNumberField(TEXT("x"),T.Position.X);V->SetNumberField(TEXT("y"),T.Position.Y);V->SetNumberField(TEXT("damage"),T.Damage);Targets.Add(MakeShared<FJsonValueObject>(V));}
            O->SetArrayField(TEXT("targets"),Targets);
        }
        Salvos.Add(MakeShared<FJsonValueObject>(O));
    }
    if(!bSave){Out->SetArrayField(TEXT("bombardments"),Salvos);return;}
    FObject State=Obj();State->SetNumberField(TEXT("version"),1);State->SetNumberField(TEXT("level"),B.CatapultLevel);
    State->SetNumberField(TEXT("used"),B.CatapultUsed);State->SetArrayField(TEXT("launches"),Salvos);FArray Putty;
    for(const FTroop& T:B.Troops)if(T.PuttyUntil>B.SimulatedAt)
    {
        FObject V=Obj();V->SetStringField(TEXT("troop"),T.Id);V->SetStringField(TEXT("launch"),T.PuttyLaunch);
        V->SetNumberField(TEXT("remaining"),T.PuttyUntil-B.SimulatedAt);V->SetNumberField(TEXT("startedAge"),B.SimulatedAt-T.PuttyStartedAt);Putty.Add(MakeShared<FJsonValueObject>(V));
    }
    State->SetArrayField(TEXT("putty"),Putty);Out->SetObjectField(TEXT("catapultState"),State);
}
bool FBYMSimulation::FImpl::ReadCatapult(FBattle& B,const FObject& In,FString& Error) const
{
    auto Fail=[&](const TCHAR* Detail){Error=FString(TEXT("Invalid saved Catapult: "))+Detail;return false;};
    if(!In->HasField(TEXT("catapultState")))
    {const FYard* Owner=FindYard(B.Attacker);B.CatapultLevel=Owner?FMath::Clamp(AttainedLevel(*Owner,51),0,4):0;return true;}
    const FObject State=Child(In,TEXT("catapultState"));int32 Version=0;
    if(!State||!Integer(State,TEXT("version"),1,1,Version)||!Integer(State,TEXT("level"),0,4,B.CatapultLevel)||!Integer(State,TEXT("used"),0,7,B.CatapultUsed))return Fail(TEXT("header"));
    const FArray *Launches=nullptr,*Statuses=nullptr;
    if(!State->TryGetArrayField(TEXT("launches"),Launches)||!Launches||Launches->Num()>3
        ||!State->TryGetArrayField(TEXT("putty"),Statuses)||!Statuses||Statuses->Num()>B.Troops.Num())return Fail(TEXT("bounded launch or status array"));
    const FYard& Yard=*FindYard(B.Defender);int32 Used=0;TSet<FString> LaunchIds;
    for(const auto& Entry:*Launches)
    {
        if(!Entry||Entry->Type!=EJson::Object)return Fail(TEXT("launch object"));
        const FObject O=Entry->AsObject();FCatapultSalvo S;S.Id=Str(O,TEXT("id"));S.Item=Str(O,TEXT("item"));
        const auto* A=BYMCatapultRules::Find(S.Item);const double Seed=Number(O,TEXT("seed"),-1),Age=Number(O,TEXT("age"),-1);
        S.Multiplier=Number(O,TEXT("multiplier"),-1);S.Position=FVector2D(Number(O,TEXT("x"),1e9),Number(O,TEXT("y"),1e9));
        if(!A||S.Id.IsEmpty()||S.Id.Len()>80||LaunchIds.Contains(S.Id)||A->RequiredLevel>B.CatapultLevel
            ||Seed<1||Seed>4294967295.||Seed!=std::trunc(Seed)||Age<0||Age>7200.||S.Multiplier<.01||S.Multiplier>100.
            ||Number(O,TEXT("paid"),-1)!=static_cast<double>(A->Cost)||!Integer(O,TEXT("processed"),0,A->Particles,S.Processed)
            ||S.Position.X<YardMinX(Yard)||S.Position.Y<YardMinY(Yard)||S.Position.X>=YardMinX(Yard)+YardWidth(Yard)||S.Position.Y>=YardMinY(Yard)+YardHeight(Yard))return Fail(TEXT("launch identity, price or bounds"));
        const int32 Family=1<<(A->Resource-1);if((Used&Family)!=0)return Fail(TEXT("resource family repeated"));Used|=Family;
        S.Seed=static_cast<uint32>(Seed);S.LaunchedAt=B.SimulatedAt-Age;CatapultOrder(S);
        int32 ExpectedProcessed=0;for(int32 Index:S.Order){const auto P=BYMCatapultRules::Particle(S.Seed,*A,Index);if(P.Delay+P.Duration<=Age+.0000002)++ExpectedProcessed;}
        if(ExpectedProcessed!=S.Processed)return Fail(TEXT("processed impact cursor disagrees with launch clock"));
        const FArray* Targets=nullptr;
        if(!O->TryGetArrayField(TEXT("targets"),Targets)||!Targets||Targets->Num()>(A->Resource==3?B.Troops.Num():Yard.Buildings.Num()))return Fail(TEXT("target snapshot array"));
        TSet<FString> TargetIds;
        for(const auto& TargetEntry:*Targets)
        {
            if(!TargetEntry||TargetEntry->Type!=EJson::Object)return Fail(TEXT("target object"));
            const FObject V=TargetEntry->AsObject();FCatapultTarget T;T.Id=Str(V,TEXT("id"));T.Position=FVector2D(Number(V,TEXT("x"),1e9),Number(V,TEXT("y"),1e9));T.Damage=Number(V,TEXT("damage"),-1);
            if(T.Id.IsEmpty()||TargetIds.Contains(T.Id)||T.Damage<0||T.Position.X<YardMinX(Yard)||T.Position.Y<YardMinY(Yard)||T.Position.X>YardMinX(Yard)+YardWidth(Yard)||T.Position.Y>YardMinY(Yard)+YardHeight(Yard))return Fail(TEXT("target identity or bounds"));
            if(A->Resource==3)
            {
                if(!B.Troops.ContainsByPredicate([&](const FTroop& U){return U.Id==T.Id;})||T.Damage!=0||!BYMCatapultRules::PuttyOverlap(S.Position,T.Position,A->Radius))return Fail(TEXT("putty launch target"));
            }
            else
            {
                const FBuilding* Building=FindBuilding(Yard,T.Id);const FBuildingDef* D=Building?this->Definition(*Building):nullptr;
                if(!Building||!D||D->Type==TEXT("trap")||D->Type==TEXT("decoration")||D->Type==TEXT("enemy")||D->Type==TEXT("immovable")
                    ||(CatapultBuildingCenter(*Building)-T.Position).Size()>.000001||!BYMCatapultRules::BuildingOverlap(S.Position,T.Position,A->Radius,D->SourceSize)
                    ||FMath::Abs(T.Damage-std::trunc(A->Damage/A->Particles)*S.Multiplier)>.000001)return Fail(TEXT("building target ownership or captured damage"));
            }
            TargetIds.Add(T.Id);S.Targets.Add(MoveTemp(T));
        }
        LaunchIds.Add(S.Id);B.Bombardments.Add(MoveTemp(S));
    }
    if(Used!=B.CatapultUsed)return Fail(TEXT("spent family mask disagrees with paid launches"));
    TSet<FString> StatusIds;
    for(const auto& Entry:*Statuses)
    {
        if(!Entry||Entry->Type!=EJson::Object)return Fail(TEXT("putty status object"));
        const FObject O=Entry->AsObject();const FString Id=Str(O,TEXT("troop")),Launch=Str(O,TEXT("launch"));
        FTroop* T=B.Troops.FindByPredicate([&](const FTroop& U){return U.Id==Id;});
        const FCatapultSalvo* S=B.Bombardments.FindByPredicate([&](const FCatapultSalvo& V){return V.Id==Launch;});
        const auto* A=S?BYMCatapultRules::Find(S->Item):nullptr;
        const double Remaining=Number(O,TEXT("remaining"),-1),Age=Number(O,TEXT("startedAge"),-1);
        if(!T||StatusIds.Contains(Id)||!S||!A||A->Resource!=3||S->Processed<1||Remaining<=0||Remaining>A->Duration||Age<0||Age>=A->Duration
            ||FMath::Abs(Age+Remaining-A->Duration)>.000001||!S->Targets.ContainsByPredicate([&](const FCatapultTarget& V){return V.Id==Id;}))return Fail(TEXT("putty identity or lifetime"));
        bool Hit=false;const double FromLaunch=B.SimulatedAt-S->LaunchedAt-Age;
        for(int32 I=0;I<S->Processed;++I){const auto P=BYMCatapultRules::Particle(S->Seed,*A,S->Order[I]);if(FMath::Abs(P.Delay+P.Duration-FromLaunch)<.000001){Hit=true;break;}}
        if(!Hit)return Fail(TEXT("putty start has no processed impact"));
        T->PuttyLaunch=Launch;T->PuttyStartedAt=B.SimulatedAt-Age;T->PuttyUntil=B.SimulatedAt+Remaining;T->PuttySpeed=A->Speed;T->PuttyArmor=A->Armor;StatusIds.Add(Id);
    }
    // Targeting selection deliberately does not survive a reload. Old clients
    // cannot reuse an arm identity, and reload never spends/refunds resources.
    return true;
}
