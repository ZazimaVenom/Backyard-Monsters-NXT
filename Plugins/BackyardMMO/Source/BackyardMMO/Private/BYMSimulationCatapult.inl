// Original ResourceBombs, ResourceBomb and CATAPULTPOPUP. Authority is entirely
// host-owned; the compact public launches are presentation inputs only.
FVector2D FBYMSimulation::FImpl::CatapultBuildingCenter(const FBuilding& B) const
{
    const FBuildingDef* D=this->Definition(B);
    // BFOUNDATION._middle is half the first footprint HEIGHT in screen pixels,
    // not half catalog size, and does not add the collision rectangle origin.
    const double Half=D&&!D->CombatRects.IsEmpty()?(D->CombatRects[0].Max.Y-D->CombatRects[0].Min.Y)*.5:.5;
    return FVector2D(B.X+Half,B.Y+Half);
}
double FBYMSimulation::FImpl::CatapultBuildingDamage(const FBuilding& B,const BYMCatapultRules::FAmmo& Ammo,double Multiplier) const
{
    const FBuildingDef* D=this->Definition(B);// ResourceOutpost139 rejects modifyHealth through source isUntargetable.
    if(!D||B.Type==114||B.Type==139)return 0.;
    double Damage=std::trunc(Ammo.Damage/Ammo.Particles);
    if(B.Type==6)Damage*=B.Level;
    if(D->Type==TEXT("wall"))Damage=std::trunc(Damage*.06);
    if(D->Type==TEXT("tower"))Damage=std::trunc(Damage*.9);
    return Damage*Multiplier*(B.Fortification>0?1.-(B.Fortification*10.+10.)*.01:1.);
}
void FBYMSimulation::FImpl::CatapultOrder(FCatapultSalvo& S) const
{
    S.Order.Reset();const auto* Ammo=BYMCatapultRules::Find(S.Item);if(!Ammo)return;
    for(int32 I=0;I<Ammo->Particles;++I)S.Order.Add(I);
    S.Order.Sort([&](int32 A,int32 B)
    {const auto PA=BYMCatapultRules::Particle(S.Seed,*Ammo,A),PB=BYMCatapultRules::Particle(S.Seed,*Ammo,B);
        const double TA=PA.Delay+PA.Duration,TB=PB.Delay+PB.Duration;return TA==TB?A<B:TA<TB;});
}
FObject FBYMSimulation::FImpl::CatapultJSON(const FBattle& B) const
{
    FObject O=Obj();O->SetNumberField(TEXT("level"),B.CatapultLevel);FArray Offers;
    const FYard* Owner=FindYard(B.Attacker);
    for(int32 I=0;I<BYMCatapultRules::AmmoCount;++I)
    {
        const auto& A=BYMCatapultRules::All()[I];const bool Used=(B.CatapultUsed&(1<<(A.Resource-1)))!=0;
        FString Reason;
        if(B.EndsAt<=Now)Reason=TEXT("The invasion timer has ended.");
        else if(B.CatapultLevel<A.RequiredLevel)Reason=FString::Printf(TEXT("Requires Catapult level %d."),A.RequiredLevel);
        else if(Used)Reason=TEXT("This resource family has already been launched in this invasion.");
        else if(!Owner||Owner->Resource[A.Resource-1]<A.Cost)Reason=TEXT("Not enough resources in your home yard.");
        FObject Item=Obj();Item->SetStringField(TEXT("id"),A.Id);Item->SetNumberField(TEXT("resource"),A.Resource);
        Item->SetNumberField(TEXT("cost"),static_cast<double>(A.Cost));Item->SetNumberField(TEXT("radius"),A.Radius);
        Item->SetNumberField(TEXT("damage"),A.Damage);Item->SetNumberField(TEXT("particles"),A.Particles);
        Item->SetNumberField(TEXT("requiredLevel"),A.RequiredLevel);Item->SetNumberField(TEXT("speed"),A.Speed);
        Item->SetNumberField(TEXT("duration"),A.Duration);Item->SetNumberField(TEXT("armor"),A.Armor);
        Item->SetBoolField(TEXT("used"),Used);Item->SetBoolField(TEXT("available"),Reason.IsEmpty());Item->SetStringField(TEXT("reason"),Reason);
        Offers.Add(MakeShared<FJsonValueObject>(Item));
    }
    O->SetArrayField(TEXT("offers"),Offers);FObject Arm=Obj();
    if(const auto* A=BYMCatapultRules::Find(B.CatapultArmItem))if(!B.CatapultArmId.IsEmpty())
    {Arm->SetStringField(TEXT("id"),B.CatapultArmId);Arm->SetStringField(TEXT("item"),A->Id);Arm->SetNumberField(TEXT("price"),static_cast<double>(A->Cost));Arm->SetNumberField(TEXT("readyAt"),B.CatapultReadyAt);Arm->SetNumberField(TEXT("radius"),A->Radius);}
    O->SetObjectField(TEXT("arm"),Arm);return O;
}
FString FBYMSimulation::FImpl::ExecuteCatapult(FYard& Actor,const FString& Op,const FObject& P)
{
    FBattle* B=Battles.Find(Actor.Id);
    if(!B||B->Attacker!=Actor.Id||Str(P,TEXT("battle"))!=B->Id)return Reply(false,TEXT("This Catapult command belongs to another invasion. Refresh the battle."));
    if(B->EndsAt<=Now)return Reply(false,TEXT("The invasion timer has ended."));
    auto Success=[&](const TCHAR* Message)
    {FObject O=Obj();O->SetBoolField(TEXT("ok"),true);O->SetStringField(TEXT("message"),Message);O->SetObjectField(TEXT("catapult"),CatapultJSON(*B));return Encode(O);};
    if(Op==TEXT("catapultCancel"))
    {
        if(B->CatapultArmId.IsEmpty()||Str(P,TEXT("armId"))!=B->CatapultArmId)return Reply(false,TEXT("That Catapult selection has already changed."));
        B->CatapultArmId.Reset();B->CatapultArmItem.Reset();B->CatapultReadyAt=0;
        return Success(TEXT("Catapult targeting cancelled. No resources spent."));
    }
    const auto* A=BYMCatapultRules::Find(Str(P,TEXT("item")));
    if(!A||Number(P,TEXT("price"),-1)!=static_cast<double>(A->Cost))return Reply(false,TEXT("Confirm a current Catapult resource price."));
    if(B->CatapultLevel<A->RequiredLevel)return Reply(false,TEXT("Upgrade your Catapult before the next invasion to unlock this ammunition."));
    if((B->CatapultUsed&(1<<(A->Resource-1)))!=0)return Reply(false,TEXT("That resource family has already been launched in this invasion."));
    if(Actor.Resource[A->Resource-1]<A->Cost)return Reply(false,TEXT("Not enough resources in your home yard."));
    if(Op==TEXT("catapultArm"))
    {
        B->CatapultArmId=NewId();B->CatapultArmItem=A->Id;B->CatapultReadyAt=Now+1.;
        return Success(TEXT("Catapult armed. Choose a target after the one-second preparation."));
    }
    if(B->CatapultArmId.IsEmpty()||Str(P,TEXT("armId"))!=B->CatapultArmId||B->CatapultArmItem!=A->Id)
        return Reply(false,TEXT("That Catapult selection is stale. Select ammunition again."));
    if(Now+.0000001<B->CatapultReadyAt)return Reply(false,TEXT("The Catapult needs one second to prepare."));
    FYard* Yard=FindYard(B->Defender);if(!Yard)return Reply(false,TEXT("The defending yard is unavailable."));
    double X=0,Y=0;
    if(!P->TryGetNumberField(TEXT("x"),X)||!P->TryGetNumberField(TEXT("y"),Y)||!FMath::IsFinite(X)||!FMath::IsFinite(Y)
        ||X<YardMinX(*Yard)||Y<YardMinY(*Yard)||X>=YardMinX(*Yard)+YardWidth(*Yard)||Y>=YardMinY(*Yard)+YardHeight(*Yard))
        return Reply(false,TEXT("Place the Catapult target inside this yard."));
    FCatapultSalvo Salvo;Salvo.Id=NewId();Salvo.Item=A->Id;Salvo.Position=FVector2D(X,Y);
    Salvo.LaunchedAt=B->SimulatedAt;Salvo.Multiplier=DamageMultiplier();Salvo.Seed=GetTypeHash(Salvo.Id);if(Salvo.Seed==0)Salvo.Seed=1;
    bool Admitted=false;
    if(A->Resource==3)
    {
        // CREATURES owns Bunker defenders; only CREEPS attacker stock is in the
        // original putty target registry. Dead native tombstones are excluded.
        for(const FTroop& T:B->Troops)if(T.HP>0&&!T.bRetreated)
        {
            const FMonsterDef* M=Monsters.Find(T.Type);if(!M)continue;
            const FVector2D Middle((M->SourceSpriteMiddle.Y+M->SourceSpriteMiddle.X*.5)/20.,(M->SourceSpriteMiddle.Y-M->SourceSpriteMiddle.X*.5)/20.);
            Admitted|=BYMCatapultRules::BuildingAdmission(Salvo.Position,T.Position+Middle,A->Radius,M->SourceSpriteWidth);
            if(BYMCatapultRules::PuttyOverlap(Salvo.Position,T.Position,A->Radius))
            {FCatapultTarget Target;Target.Id=T.Id;Target.Position=T.Position;Salvo.Targets.Add(Target);}
        }
    }
    else for(const FBuilding& Building:Yard->Buildings)
    {
        const FBuildingDef* D=this->Definition(Building);
        if(!D||Building.HP<=0||D->Type==TEXT("trap")||D->Type==TEXT("decoration"))continue;
        const FVector2D Center=CatapultBuildingCenter(Building);
        Admitted|=BYMCatapultRules::BuildingAdmission(Salvo.Position,Center,A->Radius,D->SourceSize);
        if(D->Type!=TEXT("enemy")&&D->Type!=TEXT("immovable")&&BYMCatapultRules::BuildingOverlap(Salvo.Position,Center,A->Radius,D->SourceSize))
        {FCatapultTarget Target;Target.Id=Building.Id;Target.Position=Center;Target.Damage=std::trunc(A->Damage/A->Particles)*Salvo.Multiplier;Salvo.Targets.Add(Target);}
    }
    if(!Admitted)return Reply(false,A->Resource==3?TEXT("Aim Putty at your deployed monsters."):TEXT("Aim Twigs or Pebbles at a living building."));
    // Admission intentionally differs from launch snapshots in the source.
    // A ring can overlap without catching a target in the narrower damage area.
    CatapultOrder(Salvo);
    const FString ConsentError=ShieldConsentReason(Actor,*B,P); if (!ConsentError.IsEmpty()) return Reply(false,ConsentError);
    Actor.Resource[A->Resource-1]-=A->Cost;BreakAttackProtection(Actor,*B);
    B->CatapultUsed|=1<<(A->Resource-1);B->CatapultArmId.Reset();B->CatapultArmItem.Reset();B->CatapultReadyAt=0;
    B->Bombardments.Add(MoveTemp(Salvo));
    return Success(TEXT("Catapult launched. This resource family is spent for this invasion."));
}
void FBYMSimulation::FImpl::TickCatapult(FBattle& B,FYard& Yard)
{
    for(FTroop& T:B.Troops)if(T.PuttyUntil>0&&T.PuttyUntil<=B.SimulatedAt)
    {T.PuttyLaunch.Reset();T.PuttyUntil=0;T.PuttyStartedAt=0;T.PuttySpeed=1;T.PuttyArmor=0;}
    for(FCatapultSalvo& S:B.Bombardments)
    {
        const auto* A=BYMCatapultRules::Find(S.Item);if(!A)continue;
        while(S.Processed<S.Order.Num())
        {
            const auto P=BYMCatapultRules::Particle(S.Seed,*A,S.Order[S.Processed]);
            const double HitAt=S.LaunchedAt+P.Delay+P.Duration;
            if(HitAt>B.SimulatedAt+.0000001)break;
            ++S.Processed; // Commit before damage; destruction can trigger other host effects.
            if(A->Resource==3)
            {
                for(const FCatapultTarget& Target:S.Targets)
                    if(FTroop* T=B.Troops.FindByPredicate([&](const FTroop& U){return U.Id==Target.Id;}))
                        // Source _visible is false while Wormzer burrows; Blink only
                        // changes alpha/targetability and still accepts Putty.
                        if(T->HP>0&&!T->bRetreated&&!T->bInfernoBurrowed&&!(T->Type==TEXT("C13")&&T->State==TEXT("moving"))&&T->PuttyUntil<=HitAt)
                        {T->PuttyLaunch=S.Id;T->PuttyStartedAt=HitAt;T->PuttyUntil=HitAt+A->Duration;T->PuttySpeed=A->Speed;T->PuttyArmor=A->Armor;}
            }
            else
            {
                FTroop Source;Source.Id=S.Id;Source.Type=TEXT("catapult");Source.Position=S.Position;
                for(const FCatapultTarget& Target:S.Targets)
                {
                    FBuilding* Building=FindBuilding(Yard,Target.Id);if(!Building||Building->HP<=0||Target.Damage<=0||ChaosBuildingImmune(B,Building->Id))continue;
                    // Source reads Silo level and target fortification at each impact.
                    // Healthy paid upgrades may finish while the salvo is in flight.
                    const double Damage=CatapultBuildingDamage(*Building,*A,S.Multiplier);if(Damage<=0)continue;
                    const double Applied=FMath::Min(Building->HP,Damage);Building->HP=FMath::Max(0.,Building->HP-Applied);
                    CarnageLootBuilding(B,Yard,*Building,Building->HP+Applied,2.);
                    // No 200*target replicated hit events: building HP and one
                    // seeded launch are sufficient. Preserve terminal destruction.
                    if(Building->HP<=0)DestroyBattleBuilding(B,Yard,*Building,Source,Applied);
                }
            }
        }
    }
}
bool FBYMSimulation::FImpl::CatapultPending(const FBattle& B) const
{for(const FCatapultSalvo& S:B.Bombardments)if(S.Processed<S.Order.Num())return true;return false;}
bool FBYMSimulation::FImpl::CatapultKeepsBattle(const FBattle& B) const
{
    if(CatapultPending(B))return true;
    const FYard* Owner=FindYard(B.Attacker);if(!Owner)return false;
    for(int32 I=0;I<BYMCatapultRules::AmmoCount;++I)
    {const auto& A=BYMCatapultRules::All()[I];if(A.RequiredLevel<=B.CatapultLevel&&(B.CatapultUsed&(1<<(A.Resource-1)))==0&&(A.Resource!=3||ArmyCount(*Owner)>0))return true;}
    return false;
}
void FBYMSimulation::FImpl::BotCatapult(FYard& Y,FBattle& B)
{
    const FYard* Yard=FindYard(B.Defender);if(!Yard||B.EndsAt<=Now)return;
    const auto* Armed=BYMCatapultRules::Find(B.CatapultArmItem);
    if(Armed&&!B.CatapultArmId.IsEmpty())
    {
        if(Now<B.CatapultReadyAt)return;
        FVector2D Target=FVector2D::ZeroVector;bool Found=false;
        if(Armed->Resource==3)
        {for(const FTroop& T:B.Troops)if(T.HP>0&&!T.bRetreated){Target=T.Position;Found=true;break;}}
        else for(const FBuilding& Building:Yard->Buildings)if(Building.HP>0&&IsCombatObjective(Building))
        {Target=CatapultBuildingCenter(Building);Found=true;if(Building.Type==14)break;}
        FObject P=Obj();P->SetStringField(TEXT("battle"),B.Id);P->SetStringField(TEXT("armId"),B.CatapultArmId);
        P->SetStringField(TEXT("item"),Armed->Id);P->SetNumberField(TEXT("price"),static_cast<double>(Armed->Cost));P->SetNumberField(TEXT("x"),Target.X);P->SetNumberField(TEXT("y"),Target.Y);
        P->SetNumberField(TEXT("acceptedShieldUntil"),Y.ShieldUntil);
        Execute(Y.Id,Found?TEXT("catapultFire"):TEXT("catapultCancel"),P);return;
    }
    // One ordinary command per bot decision. Spend at most ten percent of the
    // current family wallet, never more than 100k, preserving development funds.
    const BYMCatapultRules::FAmmo* Chosen=nullptr;
    for(int32 I=0;I<BYMCatapultRules::AmmoCount;++I)
    {
        const auto& A=BYMCatapultRules::All()[I];
        if(A.RequiredLevel>B.CatapultLevel||(B.CatapultUsed&(1<<(A.Resource-1)))!=0||A.Cost>100000||A.Cost>Y.Resource[A.Resource-1]/10)continue;
        if(A.Resource==3&&!B.Troops.ContainsByPredicate([](const FTroop& T){return T.HP>0&&!T.bRetreated;}))continue;
        if(!Chosen||A.Resource==Chosen->Resource)Chosen=&A;
    }
    if(Chosen){FObject P=Obj();P->SetStringField(TEXT("battle"),B.Id);P->SetStringField(TEXT("item"),Chosen->Id);P->SetNumberField(TEXT("price"),static_cast<double>(Chosen->Cost));Execute(Y.Id,TEXT("catapultArm"),P);}
}
void FBYMSimulation::FImpl::WriteCatapultTroop(const FTroop& T,const FObject& Out,double Clock) const
{
    if(T.bRetreated)Out->SetBoolField(TEXT("retreated"),true);
    if(const FMonsterDef* M=Monsters.Find(T.Type))
    {Out->SetNumberField(TEXT("catapultSize"),M->SourceSpriteWidth);Out->SetNumberField(TEXT("catapultOffsetX"),(M->SourceSpriteMiddle.Y+M->SourceSpriteMiddle.X*.5)/20.);Out->SetNumberField(TEXT("catapultOffsetY"),(M->SourceSpriteMiddle.Y-M->SourceSpriteMiddle.X*.5)/20.);}
    if(T.PuttyUntil>Clock)
    {Out->SetNumberField(TEXT("puttyUntil"),T.PuttyUntil);Out->SetNumberField(TEXT("puttySpeed"),T.PuttySpeed);Out->SetNumberField(TEXT("puttyArmor"),T.PuttyArmor);}
}
