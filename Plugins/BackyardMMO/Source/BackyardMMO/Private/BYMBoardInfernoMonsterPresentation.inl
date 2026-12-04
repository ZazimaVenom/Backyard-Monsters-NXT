// Original dirt particles and Spurtz ground burns. Cosmetic and bounded per client.
void ABYMBoard::SpawnInfernoDirt(const FString& Identity,const FVector2D& Position,float Age,bool bDig)
{
    if(Age>FMath::Max(.8f,SnapshotInterval+.15f))return;
    const auto Art=Object(InfernoMonsterArt,TEXT("digParticles"));if(!Art.IsValid())return;
    const FString Texture=String(Art,TEXT("texture"));if(Texture.IsEmpty())return;
    int32 Active=0;for(const auto& Existing:EffectPool)if(Existing.bActive&&Existing.bInfernoDirt)++Active;
    if(Active>=80)return;
    FRandomStream Random(GetTypeHash(Identity));
    const int32 Count=FMath::Min(bDig?20:3,80-Active);const float PixelUnits=CellUnits/20.f;
    const FVector Origin=GridToLocal(Position,.025f);
    const double Size=Random.FRandRange(bDig?1.f:.5f,bDig?1.5f:1.f);
    const FVector Pivot((Number(Art,TEXT("frameWidth"))*.5-Number(Art,TEXT("pivotX")))*PixelUnits*Size,
        (Number(Art,TEXT("frameHeight"))*.5-Number(Art,TEXT("pivotY")))*PixelUnits*Size,0);
    for(int32 I=0;I<Count;++I)
    {
        const double Radius=(bDig?30.:10.);double Distance=Radius*.2+Random.FRand()*Radius*.8;
        if(Random.FRand()<=.3f)Distance*=1.5;
        Distance=FMath::Max(1.,std::floor(Distance));
        const double Angle=Random.FRand()*360.; // Original source passes degrees directly to sin/cos.
        const FVector Start=Origin+Pivot+FVector(Random.FRandRange(-3,3)*PixelUnits,Random.FRandRange(-2,2)*PixelUnits,0);
        const double X=std::cos(Angle)*Distance,Y=std::sin(Angle)*Distance;
        int32 Slot=INDEX_NONE;for(int32 J=0;J<EffectPool.Num();++J)if(!EffectPool[J].bActive){Slot=J;break;}
        if(Slot==INDEX_NONE&&EffectPool.Num()<128)Slot=EffectPool.AddDefaulted();
        if(Slot==INDEX_NONE)break;
        auto& Effect=EffectPool[Slot];Effect.Key=FString::Printf(TEXT("fx_%d"),Slot);
        Effect.Start=Start;Effect.End=Start+FVector((X-Y)*PixelUnits,(X+Y)*.5*PixelUnits,0);
        // Brief events arriving within a snapshot interval start visibly once.
        Effect.StartedAt=AnimationClock+I*.01f;Effect.Duration=FMath::Max(.3,FMath::Sqrt(Distance*.3)*.2);
        Effect.bProjectile=true;Effect.bGiblet=false;Effect.bInfernoDirt=true;Effect.bActive=true;
        Effect.FollowTarget.Empty();Effect.ProjectileIdentity.Empty();Effect.Tint=FLinearColor::White;Effect.AlphaDivisorPerFrame=1.f;
        PutSprite(Effect.Key,Texture,Start,FVector2D(Number(Art,TEXT("frameWidth")),Number(Art,TEXT("frameHeight")))*PixelUnits*Size,FLinearColor::White);
        SetAtlas(Effect.Key,Art);
        if(auto* Visual=Sprites.Find(Effect.Key))
        {
            Visual->bMonster=false;Visual->bAmbient=false;Visual->RequestedState=TEXT("idle");Visual->DisplayedState.Empty();
            Visual->EffectStartedAt=Effect.StartedAt;Visual->EffectDuration=Effect.Duration;Visual->AnimationStartedAt=Effect.StartedAt;
            Visual->bPresentationVisible=I==0;
            if(Visual->Mesh.IsValid()){Visual->Mesh->SetVisibility(Visual->bPresentationVisible&&Visual->bAtlasReady);Visual->Mesh->SetRelativeRotation(FRotator::ZeroRotator);}
        }
    }
}

void ABYMBoard::PresentInfernoMonsterEvent(const TSharedPtr<FJsonObject>& Event,const TSharedPtr<FJsonObject>& Battle,float Age,int32& SoundsInBatch)
{
    const FString Kind=String(Event,TEXT("kind")),Id=String(Event,TEXT("id"));if(Id.IsEmpty())return;
    const FVector2D Position(Number(Event,TEXT("sourceX")),Number(Event,TEXT("sourceY")));
    if(Kind==TEXT("infernoBurn"))
    {
        const auto Art=Object(InfernoMonsterArt,TEXT("spurtzBurn"));const TArray<TSharedPtr<FJsonValue>>* Variants=nullptr;
        if(!Art.IsValid()||!Art->TryGetArrayField(TEXT("variants"),Variants)||Variants->Num()!=3||Age>=172800.f)return;
        const int32 Choice=static_cast<int32>(GetTypeHash(Id)%4);if(Choice==0)return; // Source negative crop is blank.
        const FString Key=TEXT("scorch_inferno_")+Id;if(ScorchExpiry.Contains(Key))return;
        const auto Value=(*Variants)[Choice-1];if(!Value.IsValid()||Value->Type!=EJson::Object)return;
        const FString Texture=String(Value->AsObject(),TEXT("texture"));if(Texture.IsEmpty())return;
        while(ScorchOrder.Num()>=128)
        {const FString Oldest=ScorchOrder[0];ScorchOrder.RemoveAt(0);ScorchExpiry.Remove(Oldest);ReleaseSprite(Oldest);}
        PutSprite(Key,Texture,GridToLocal(Position,.005f),FVector2D(80,40)*(CellUnits/20.f),FLinearColor::White);
        SetAtlas(Key,nullptr);ScorchOrder.Add(Key);ScorchExpiry.Add(Key,AnimationClock+172800.f-FMath::Max(0.f,Age));
    }
    else if(Kind==TEXT("infernoBurrow")||Kind==TEXT("infernoEmerge"))
    {
        SpawnInfernoDirt(Id,Position,Age,true);
        PlayCombatSound(Kind==TEXT("infernoEmerge")?TEXT("wormzer_arise"):TEXT("wormzer_dig"),Battle,Age,SoundsInBatch);
    }
}
