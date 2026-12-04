// Original Inferno visual layers. The host alone acquires targets and applies hits.
void ABYMBoard::PutInfernoTowerLayers(const FString& Key,const TSharedPtr<FJsonObject>& Variant,
    const FVector& Anchor,const FLinearColor& Tint)
{
    const TArray<TSharedPtr<FJsonValue>>* Parts=nullptr;
    const bool Available=Variant.IsValid()&&Variant->TryGetArrayField(TEXT("layers"),Parts);
    TSet<FString> Seen;
    for(int32 I=0;I<3;++I)
    {
        const FString LayerKey=FString::Printf(TEXT("lab_layer_%d_%s"),I,*Key);
        if(!Available||!Parts->IsValidIndex(I)||!(*Parts)[I].IsValid()||(*Parts)[I]->Type!=EJson::Object)
        {ReleaseSprite(LayerKey);continue;}
        const auto Part=(*Parts)[I]->AsObject();
        PutChaosSprite(LayerKey,Part,Anchor+FVector(0,0,(I+1)*.001f),0,Tint,Seen);
    }
}

void ABYMBoard::ClearInfernoTowerPresentation()
{
    for(const FString& Key:InfernoProjectileKeys)ReleaseSprite(Key);
    for(const FString& Key:InfernoQuakeKeys)ReleaseSprite(Key);
    InfernoProjectileKeys.Empty();InfernoQuakeKeys.Empty();InfernoQuakes.Empty();
    InfernoTowerBattle.Reset();InfernoTowerServerTime=0.;InfernoTowerReceivedAt=BunkerClock;
}

void ABYMBoard::ApplyInfernoTowerPresentation(const TSharedPtr<FJsonObject>& Battle)
{
    if(!bInfernoYard||!Battle.IsValid()){ClearInfernoTowerPresentation();return;}
    const double Now=Number(Battle,TEXT("serverTime"));
    if(!InfernoTowerBattle.IsValid()||Now>InfernoTowerServerTime)
    {InfernoTowerServerTime=Now;InfernoTowerReceivedAt=BunkerClock;}
    InfernoTowerBattle=Battle;PresentInfernoTowerPresentation();
}

void ABYMBoard::PresentInfernoTowerPresentation()
{
    if(!bInfernoYard||!InfernoTowerBattle.IsValid())return;
    const auto SetFrame=[&](const FString& Id,int32 Frame)
    {
        for(int32 I=0;I<3;++I)if(auto* Visual=Sprites.Find(FString::Printf(TEXT("lab_layer_%d_b_%s"),I,*Id)))
        {
            Visual->bExplicitFrame=true;
            if(!Visual->bAtlasReady&&Visual->PendingAtlas.IsValid())TryConfigureAtlas(*Visual,Visual->PendingAtlas);
            if(!Visual->bAtlasReady||!Visual->Material.IsValid())continue;
            const int32 SafeFrame=FMath::Clamp(Frame,0,Visual->Frames-1),Columns=FMath::Max(1,Visual->Columns);
            const auto UV=BYMSpriteAtlas::FrameOffset(Visual->AtlasLayout,SafeFrame%Columns,SafeFrame/Columns);
            Visual->Material->SetVectorParameterValue(TEXT("UVOffset"),FLinearColor(UV.X,UV.Y,0,0));
        }
    };
    const TArray<TSharedPtr<FJsonValue>>* Defenses=nullptr;
    if(InfernoTowerBattle->TryGetArrayField(TEXT("defenses"),Defenses))for(const auto& V:*Defenses)
    {
        if(!V.IsValid()||V->Type!=EJson::Object)continue;
        const auto D=V->AsObject();const FString Id=String(D,TEXT("id"));const auto Building=Buildings.FindRef(Id);
        const int32 Type=static_cast<int32>(Number(Building,TEXT("type")));
        if(Type!=130&&Type!=132)continue;
        const FVector2D Facing(Number(D,TEXT("facingX")),Number(D,TEXT("facingY")));
        if(Facing.IsNearlyZero())continue;
        const double Angle=FMath::Fmod(FMath::RadiansToDegrees(FMath::Atan2(Facing.Y,Facing.X))+360.,360.);
        SetFrame(Id,FMath::FloorToInt(Angle/11.25));
    }
    const TArray<TSharedPtr<FJsonValue>>* Towers=nullptr;
    if(InfernoTowerBattle->TryGetArrayField(TEXT("infernoTowers"),Towers))for(const auto& V:*Towers)
    {
        if(!V.IsValid()||V->Type!=EJson::Object)continue;
        const auto State=V->AsObject();if(Number(State,TEXT("type"))!=129.)continue;
        int32 Frame=FMath::Clamp(static_cast<int32>(Number(State,TEXT("animationFrame"))),0,33);
        int32 Phase=static_cast<int32>(Number(State,TEXT("sourceTick")))%6;
        if(Boolean(State,TEXT("windup")))
        {
            // Continue only the source animation between packets; never predict damage.
            const int32 Steps=FMath::Clamp(FMath::FloorToInt(FMath::Max(0.,BunkerClock-InfernoTowerReceivedAt)*72.),0,240);
            for(int32 Step=0;Step<Steps&&Frame<33;++Step)
            {Phase=(Phase+1)%6;if(Phase==0||Frame>=29)++Frame;}
        }
        SetFrame(String(State,TEXT("building")),FMath::Max(0,Frame-1));
    }
    TSet<FString> Seen;
    const TArray<TSharedPtr<FJsonValue>>* Shots=nullptr;
    if(InfernoTowerBattle->TryGetArrayField(TEXT("infernoTowerShots"),Shots))
        for(int32 I=0;I<FMath::Min(Shots->Num(),BYMChaosPresentation::MaximumProjectileSprites);++I)
        {
            if(!(*Shots)[I].IsValid()||(*Shots)[I]->Type!=EJson::Object)continue;
            const auto P=(*Shots)[I]->AsObject();const FString Id=String(P,TEXT("id"));if(Id.IsEmpty())continue;
            const auto Art=Object(CombatEffects,Number(P,TEXT("type"))==132.?TEXT("fireball"):TEXT("cannonball"));
            PutChaosSprite(TEXT("inferno_projectile_")+Id,Art,
                GridToLocal(FVector2D(Number(P,TEXT("x")),Number(P,TEXT("y"))),20.16f),0,FLinearColor::White,Seen,true);
        }
    for(const FString& Key:InfernoProjectileKeys)if(!Seen.Contains(Key))ReleaseSprite(Key);
    InfernoProjectileKeys=MoveTemp(Seen);
    TSet<FString> QuakeSeen;const float PixelUnits=CellUnits/20.f;
    for(int32 Index=InfernoQuakes.Num()-1;Index>=0;--Index)
    {
        const auto& Quake=InfernoQuakes[Index];const double Age=BunkerClock-Quake.StartedAt;
        if(Age>=1.){InfernoQuakes.RemoveAt(Index);continue;}
        // TweenLite's default Quad.easeOut, original three vector ellipses.
        const double Progress=1.-FMath::Square(1.-FMath::Clamp(Age,0.,1.));
        const double Radius=20.+(Quake.RangePixels*2.-20.)*Progress;
        FVector Center=GridToLocal(Quake.Position,20.12f);Center.Y+=40.*PixelUnits;
        for(int32 Ring=0;Ring<3;++Ring)for(int32 Segment=0;Segment<32;++Segment)
        {
            const double R=Radius*(1.-Ring*.2),A=2.*PI*Segment/32.,B=2.*PI*(Segment+1)/32.;
            const FVector Start=Center+FVector(std::cos(A)*R*PixelUnits,std::sin(A)*R*.5*PixelUnits,0);
            const FVector Finish=Center+FVector(std::cos(B)*R*PixelUnits,std::sin(B)*R*.5*PixelUnits,0);
            for(int32 Pass=0;Pass<2;++Pass)
            {
                const FString Key=FString::Printf(TEXT("inferno_quake_%s_%d_%d_%d"),*Quake.Id,Ring,Segment,Pass);
                // Native translucent glow underlay uses the source #3390CA/20px
                // filter extent; its GPU blend is not a Flash GlowFilter pixel match.
                const FLinearColor Tint=FLinearColor::FromSRGBColor(Pass==0?FColor(51,144,202,255):FColor(102,102,204,255));
                const FVector Position=(Start+Finish)*.5+FVector(0,0,Pass*.001f);
                PutSprite(Key,TEXT("derived/effects/source_line.png"),Position,
                    FVector2D(FMath::Max(1.,(Finish-Start).Size2D()),(Pass==0?20.:.3)*PixelUnits),
                    FLinearColor(Tint.R,Tint.G,Tint.B,(Pass==0?.08:.5)*(1.-Progress)));
                QuakeSeen.Add(Key);
                if(auto* Visual=Sprites.Find(Key))if(Visual->Mesh.IsValid())
                    Visual->Mesh->SetRelativeRotation(FRotator(0,FMath::RadiansToDegrees(FMath::Atan2((Finish-Start).Y,(Finish-Start).X)),0));
            }
        }
    }
    for(const FString& Key:InfernoQuakeKeys)if(!QuakeSeen.Contains(Key))ReleaseSprite(Key);
    InfernoQuakeKeys=MoveTemp(QuakeSeen);
}

void ABYMBoard::PresentInfernoTowerEvent(const TSharedPtr<FJsonObject>& Event,
    const TSharedPtr<FJsonObject>& Battle,float Age,int32& SoundsInBatch)
{
    const FString Kind=String(Event,TEXT("kind"));const int32 Type=static_cast<int32>(Number(Event,TEXT("buildingType")));
    if(Kind==TEXT("defenseAttack"))
        PlayCombatSound(Type==130?TEXT("inferno_cannonfire"):(GetTypeHash(String(Event,TEXT("id")))%2?TEXT("magma_attack1"):TEXT("magma_attack2")),Battle,Age,SoundsInBatch);
    else if(Kind==TEXT("quakeSound"))PlayCombatSound(TEXT("quake_attack"),Battle,Age,SoundsInBatch);
    else if(Kind==TEXT("quakeImpact")&&Age<=FMath::Max(1.f,SnapshotInterval+.15f))
    {
        const auto B=Buildings.FindRef(String(Event,TEXT("actor")));if(!B.IsValid())return;
        const auto Def=PresentationBuilding(129);const TArray<TSharedPtr<FJsonValue>>* Levels=nullptr;
        const int32 Level=FMath::Max(1,static_cast<int32>(Number(B,TEXT("level"),1)));double Range=0.;
        if(Def.IsValid()&&Def->TryGetArrayField(TEXT("levels"),Levels)&&Levels->IsValidIndex(Level-1))
            Range=Number((*Levels)[Level-1]->AsObject(),TEXT("range"));
        if(Range<=0.)return;
        while(InfernoQuakes.Num()>=4)InfernoQuakes.RemoveAt(0);
        FBYMInfernoQuakeVisual Q;Q.Id=String(Event,TEXT("id"));Q.Position=FVector2D(Number(B,TEXT("x")),Number(B,TEXT("y")));
        Q.StartedAt=BunkerClock-(Age<=SnapshotInterval+.15f?0.:Age);Q.RangePixels=Range;InfernoQuakes.Add(Q);
    }
}
