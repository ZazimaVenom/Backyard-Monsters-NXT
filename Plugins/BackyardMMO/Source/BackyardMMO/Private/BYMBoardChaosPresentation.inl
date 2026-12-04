// Included by BYMBoard.cpp. Presentation follows host state; no economy or damage lives here.
TSharedPtr<FJsonObject> ABYMBoard::PresentationBuilding(int32 Type) const
{
    return bInfernoYard?InfernoBuildingCatalog.FindRef(Type):BuildingCatalog.FindRef(Type);
}

void ABYMBoard::SetChaosTargetPreview(const FVector2D& Point,double SourceDiameter,bool bValid)
{
    if(!FMath::IsFinite(SourceDiameter)||SourceDiameter<=0.||SourceDiameter>500.){ClearHover();return;}
    // Both original weapons and catapult draw width=1.2*range,height=.6*range.
    // The host's admission ellipse is a separate source rule.
    SetCatapultTargetPreview(Point,static_cast<float>(SourceDiameter),bValid);
}

void ABYMBoard::ClearChaosPresentation()
{
    for(const FString& Key:ChaosSpriteKeys)ReleaseSprite(Key);
    ChaosSpriteKeys.Empty();ChaosState.Reset();ChaosIdentity.Empty();
    ChaosServerTime=0.;ChaosReceivedAt=BunkerClock;ChaosFrozenHoseFrame=-1;
    ChaosLootObservedTotal=0.;ChaosLootObservedAt=-1.;
    SetChaosLoop(FString(),false);
}

void ABYMBoard::ApplyChaosPresentation(const TSharedPtr<FJsonObject>& Battle)
{
    const auto State=Object(Battle,TEXT("chaosCombat"));
    const FString Id=String(State,TEXT("id")),Type=String(State,TEXT("type"));
    const double Now=Number(State,TEXT("now"));
    if(bInfernoYard||!Boolean(State,TEXT("used"))||Id.IsEmpty()||!FMath::IsFinite(Now)
        ||(Type!=TEXT("jars")&&Type!=TEXT("decoy")&&Type!=TEXT("vacuum")))
    {ClearChaosPresentation();return;}
    const bool bNew=Id!=ChaosIdentity;
    if(bNew){ClearChaosPresentation();ChaosIdentity=Id;}
    if(!bNew&&Type==TEXT("vacuum")&&!Boolean(ChaosState,TEXT("finished"))&&Boolean(State,TEXT("finished")))
    {
        int32 SoundCount=0;
        const double Age=FMath::Max(0.,Now-Number(State,TEXT("finishedAt"),Now));
        PlayChaosSound(Number(State,TEXT("hp"))<=0.?TEXT("vacuumBroken"):TEXT("vacuumStop"),Id,
            static_cast<float>(Age),SoundCount);
    }
    // Duplicate snapshots cannot restart an animation or rewind its clock.
    if(bNew||Now>ChaosServerTime){ChaosServerTime=Now;ChaosReceivedAt=BunkerClock;}
    const double LootTotal=Number(State,TEXT("lootTotal"));
    if(LootTotal>ChaosLootObservedTotal){ChaosLootObservedTotal=LootTotal;ChaosLootObservedAt=Now;}
    ChaosState=State;PresentChaosPresentation();
}

void ABYMBoard::PutChaosSprite(const FString& Key,const TSharedPtr<FJsonObject>& Art,
    const FVector& Anchor,int32 Frame,const FLinearColor& Tint,TSet<FString>& Seen,bool bSmooth)
{
    const FString Texture=String(Art,TEXT("texture"));
    const int32 Frames=static_cast<int32>(Number(Art,TEXT("frames"),1));
    if(Texture.IsEmpty()||Frame<0||Frame>=Frames||Anchor.ContainsNaN())return;
    const float W=Number(Art,TEXT("frameWidth"),Number(Art,TEXT("pixelWidth"),1));
    const float H=Number(Art,TEXT("frameHeight"),Number(Art,TEXT("pixelHeight"),1));
    const float PixelUnits=CellUnits/20.f*Number(Art,TEXT("sourceScale"),1);
    const FVector Offset((W*.5-Number(Art,TEXT("pivotX"),W*.5))*PixelUnits,
        (H*.5-Number(Art,TEXT("pivotY"),H*.5))*PixelUnits,0);
    PutSprite(Key,Texture,Anchor+Offset,FVector2D(W,H)*PixelUnits,Tint,bSmooth);
    SetAtlas(Key,Art);Seen.Add(Key);
    if(auto* V=Sprites.Find(Key))
    {
        V->bExplicitFrame=true;V->bMonster=false;V->bAmbient=false;
        if(V->bAtlasReady&&V->Material.IsValid())
        {
            const int32 Columns=FMath::Max(1,V->Columns);
            const FVector2D UV=BYMSpriteAtlas::FrameOffset(V->AtlasLayout,Frame%Columns,Frame/Columns);
            V->Material->SetVectorParameterValue(TEXT("UVOffset"),FLinearColor(UV.X,UV.Y,0,0));
        }
    }
}

void ABYMBoard::PresentChaosPresentation()
{
    if(!ChaosState.IsValid()||!ChaosArt.IsValid())return;
    using namespace BYMChaosPresentation;
    const double Now=ChaosServerTime+FMath::Max(0.,BunkerClock-ChaosReceivedAt);
    const double Started=Number(ChaosState,TEXT("startedAt"),Now);
    const double Age=FMath::Max(0.,Now-Started),FinishedAt=Number(ChaosState,TEXT("finishedAt"));
    const bool bFinished=Boolean(ChaosState,TEXT("finished"));
    const double End=Number(ChaosState,TEXT("endsAt"),Started);
    const FString Type=String(ChaosState,TEXT("type"));
    const auto Effects=Object(ChaosArt,TEXT("effects"));
    const FVector2D Target(Number(ChaosState,TEXT("x")),Number(ChaosState,TEXT("y")));
    const float PixelUnits=CellUnits/20.f;
    TSet<FString> Seen;FString Loop;
    if(Type==TEXT("jars"))
    {
        const TArray<TSharedPtr<FJsonValue>>* Jars=nullptr;
        if(ChaosState->TryGetArrayField(TEXT("jars"),Jars))for(int32 I=0;I<FMath::Min(Jars->Num(),MaximumJarSprites);++I)
        {
            if(!(*Jars)[I].IsValid()||(*Jars)[I]->Type!=EJson::Object)continue;
            const auto Jar=(*Jars)[I]->AsObject();const FString Building=String(Jar,TEXT("building"));
            const auto B=Buildings.FindRef(Building);if(!B.IsValid())continue;
            const bool bBreaking=Boolean(Jar,TEXT("breaking"));
            if(bFinished&&!bBreaking)continue;
            const int32 Frame=bBreaking?OneShotFrame(Now-Number(Jar,TEXT("breakAt"),Now),23,72.,
                FMath::Clamp(static_cast<int32>(Number(Jar,TEXT("breakFrame"))),0,2))
                :FMath::Clamp(static_cast<int32>(Number(Jar,TEXT("crackFrame"))),0,2);
            const auto Def=PresentationBuilding(static_cast<int32>(Number(B,TEXT("type"))));
            const double Height=Number(Def,TEXT("collisionFootprintHeight"),Number(Def,TEXT("size"),80));
            FVector Anchor=GridToLocal(FVector2D(Number(B,TEXT("x")),Number(B,TEXT("y"))),20.15f);
            Anchor+=FVector(Height*.25*PixelUnits,DropOffset(Age)*PixelUnits,0);
            PutChaosSprite(TEXT("chaos_jar_")+Building,Object(Effects,TEXT("jars")),Anchor,Frame,FLinearColor::White,Seen);
        }
    }
    else if(Type==TEXT("decoy"))
    {
        FVector Anchor=GridToLocal(Target,20.15f);
        if(bFinished&&Boolean(ChaosState,TEXT("exploded")))
            PutChaosSprite(TEXT("chaos_decoy_explosion"),Object(Effects,TEXT("decoyExplosion")),Anchor,
                OneShotFrame(Now-FinishedAt,33,40.),FLinearColor::White,Seen);
        else if(!bFinished)
        {
            Anchor.Y+=DropOffset(Age)*PixelUnits;
            PutChaosSprite(TEXT("chaos_decoy_wave"),Object(Effects,TEXT("decoyWave")),Anchor,
                WaveFrame(Age-.6),FLinearColor::White,Seen);
            const int32 Fuse=Now<End-.5?0:OneShotFrame(Now-(End-.5),21,40.);
            PutChaosSprite(TEXT("chaos_decoy_fuse"),Object(Effects,TEXT("decoyFuse")),Anchor,Fuse,FLinearColor::White,Seen);
            if(Age+1.e-7>=.6)Loop=TEXT("decoyLoop");
        }
    }
    else if(Type==TEXT("vacuum"))
    {
        const double FinishAge=FMath::Max(0.,Now-FinishedAt);
        if(!bFinished||FinishAge<2.)
        {
            const auto TargetBuilding=Buildings.FindRef(String(ChaosState,TEXT("target")));
            const double EndY=Number(TargetBuilding,TEXT("type"))==14.?-117.:-50.;
            const double Y=bFinished?HoseReturnY(FinishAge,HoseY(FinishedAt-Started,EndY)):HoseY(Age,EndY);
            const float Alpha=bFinished?1.-ExpoOut(FinishAge/2.):ExpoOut(Age/2.);
            FVector Anchor=GridToLocal(Target,20.15f);Anchor.Y+=Y*PixelUnits;
            int32 Frame=HoseFrame(Age);
            if(Number(ChaosState,TEXT("lootCap"))>0.&&Number(ChaosState,TEXT("lootTotal"))>=Number(ChaosState,TEXT("lootCap")))
            {if(ChaosFrozenHoseFrame<0)ChaosFrozenHoseFrame=Frame;Frame=ChaosFrozenHoseFrame;}
            const FLinearColor Tint(1,1,1,Alpha);
            PutChaosSprite(TEXT("chaos_vacuum_end"),Object(Effects,TEXT("vacuumEnd")),Anchor,Frame,Tint,Seen);
            for(int32 I=0;I<MaximumPipeSegments;++I)
                PutChaosSprite(FString::Printf(TEXT("chaos_vacuum_pipe_%d"),I),Object(Effects,TEXT("vacuumPipe")),
                    Anchor+FVector(0,(-52.-97.*I)*PixelUnits,.001f),Frame,Tint,Seen);
            const TArray<TSharedPtr<FJsonValue>>* Starts=nullptr;
            const auto Sounds=Object(ChaosArt,TEXT("sounds"));double StartSeconds=0.;
            if(Sounds.IsValid()&&Sounds->TryGetArrayField(TEXT("vacuumStart"),Starts)&&!Starts->IsEmpty())
            {
                const auto Sound=(*Starts)[0]->AsObject();
                StartSeconds=Number(Sound,TEXT("frames"))/FMath::Max(1.,Number(Sound,TEXT("sampleRate")));
            }
            if(!bFinished&&Age>=StartSeconds)Loop=TEXT("vacuumLoop");
            // A bounded cosmetic stream uses only resources already awarded by the host.
            if(!bFinished&&ChaosLootObservedAt>=0.&&Now-ChaosLootObservedAt<=1.)
            {
                const auto Loot=Object(ChaosState,TEXT("loot"));const auto LootArt=Object(Object(ChaosArt,TEXT("vacuumLoot")),TEXT("resources"));
                TArray<FString> Resources;
                for(const TCHAR* R:{TEXT("twigs"),TEXT("pebbles"),TEXT("putty"),TEXT("goo")})
                    if(Number(Loot,R)>0.)Resources.Add(FString(R));
                if(!Resources.IsEmpty())for(int32 I=0;I<8;++I)
                {
                    const double T=std::fmod(Age+I*.125,1.);
                    const double Rise=1.-std::cos(T*PI*.5);
                    FVector Dot=GridToLocal(Target,20.16f);
                    const bool bTownHall=Number(TargetBuilding,TEXT("type"))==14.;
                    const double SpoutX=bTownHall?1.:0.,SpoutY=bTownHall?-67.:0.;
                    Dot+=FVector((SpoutX+((I*17)%21-10)*(1.-Rise))*PixelUnits,
                        (SpoutY+(SpoutY-200.)*Rise)*PixelUnits,0);
                    PutChaosSprite(FString::Printf(TEXT("chaos_loot_%d"),I),Object(LootArt,*Resources[I%Resources.Num()]),Dot,0,FLinearColor::White,Seen);
                }
            }
        }
        const TArray<TSharedPtr<FJsonValue>>* Projectiles=nullptr;
        if(!bFinished&&ChaosState->TryGetArrayField(TEXT("projectiles"),Projectiles))
            for(int32 I=0;I<FMath::Min(Projectiles->Num(),MaximumProjectileSprites);++I)
            {
                if(!(*Projectiles)[I].IsValid()||(*Projectiles)[I]->Type!=EJson::Object)continue;
                const auto P=(*Projectiles)[I]->AsObject();const FString Id=String(P,TEXT("id"));if(Id.IsEmpty())continue;
                const auto B=Buildings.FindRef(String(P,TEXT("source")));
                const auto Art=Object(CombatEffects,Number(B,TEXT("type"))==132.?TEXT("fireball"):TEXT("bullet"));
                PutChaosSprite(TEXT("chaos_projectile_")+Id,Art,
                    GridToLocal(FVector2D(Number(P,TEXT("x")),Number(P,TEXT("y"))),20.16f),0,FLinearColor::White,Seen,true);
            }
    }
    for(const FString& Key:ChaosSpriteKeys)if(!Seen.Contains(Key))ReleaseSprite(Key);
    ChaosSpriteKeys=MoveTemp(Seen);SetChaosLoop(Loop,!Loop.IsEmpty());
}

void ABYMBoard::PlayChaosSound(const FString& SoundRole,const FString& Seed,float Age,int32& SoundsInBatch)
{
    const auto* Settings=GetDefault<UBYMSettings>();
    if(!Settings->bCombatSoundsEnabled||Settings->CombatSoundVolume<=0.f||GetNetMode()==NM_DedicatedServer
        ||Age>SnapshotInterval+.15f||SoundsInBatch>=2||CombatSoundsInWindow>=12)return;
    const TArray<TSharedPtr<FJsonValue>>* Choices=nullptr;const auto Sounds=Object(ChaosArt,TEXT("sounds"));
    if(!Sounds.IsValid()||!Sounds->TryGetArrayField(*SoundRole,Choices)||Choices->IsEmpty())return;
    const auto Entry=(*Choices)[GetTypeHash(Seed)%Choices->Num()]->AsObject();
    const FString Path=String(Entry,TEXT("playback")),Key=TEXT("chaos_")+SoundRole+Path;
    const float* Last=LastCombatSoundAt.Find(Key);
    if(Path.IsEmpty()||(Last&&AnimationClock-*Last<.12f))return;
    USoundBase* Sound=CombatSoundCache.FindRef(Key).Get();
    if(!CombatSoundCache.Contains(Key))
    {Sound=LoadObject<USoundBase>(nullptr,*AssetObjectPath(Path));CombatSoundCache.Add(Key,Sound);}
    if(Sound)
    {
        UGameplayStatics::PlaySound2D(this,Sound,FMath::Clamp(Settings->CombatSoundVolume,0.f,1.f));
        LastCombatSoundAt.Add(Key,AnimationClock);++SoundsInBatch;++CombatSoundsInWindow;
    }
}

void ABYMBoard::SetChaosLoop(const FString& SoundRole,bool bPlay)
{
    if(!ChaosLoop)return;
    const auto* Settings=GetDefault<UBYMSettings>();
    bPlay=bPlay&&Settings->bCombatSoundsEnabled&&Settings->CombatSoundVolume>0.f&&GetNetMode()!=NM_DedicatedServer;
    if(!bPlay)
    {if(!ChaosLoopRole.IsEmpty()||ChaosLoop->IsPlaying())ChaosLoop->Stop();ChaosLoopRole.Empty();return;}
    ChaosLoop->SetVolumeMultiplier(FMath::Clamp(Settings->CombatSoundVolume,0.f,1.f)*.8f);
    if(ChaosLoopRole==SoundRole&&ChaosLoop->IsPlaying())return;
    const TArray<TSharedPtr<FJsonValue>>* Choices=nullptr;const auto Sounds=Object(ChaosArt,TEXT("sounds"));
    if(!Sounds.IsValid()||!Sounds->TryGetArrayField(*SoundRole,Choices)||Choices->IsEmpty())return;
    const FString Path=String((*Choices)[0]->AsObject(),TEXT("playback")),Key=TEXT("chaos_loop_")+SoundRole;
    USoundBase* Sound=CombatSoundCache.FindRef(Key).Get();
    if(!CombatSoundCache.Contains(Key))
    {Sound=LoadObject<USoundBase>(nullptr,*AssetObjectPath(Path));CombatSoundCache.Add(Key,Sound);}
    if(!Sound)return;
    if(auto* Wave=Cast<USoundWave>(Sound))Wave->bLooping=true;
    ChaosLoop->Stop();ChaosLoop->SetSound(Sound);ChaosLoop->Play();ChaosLoopRole=SoundRole;
}

void ABYMBoard::PresentChaosEvent(const TSharedPtr<FJsonObject>& Event,
    const TSharedPtr<FJsonObject>& Battle,float Age,int32& SoundsInBatch)
{
    const FString Kind=String(Event,TEXT("kind")),Weapon=String(Event,TEXT("monsterType"));
    const FString Id=String(Event,TEXT("id"));
    if(Kind==TEXT("chaosLaunch"))
        PlayChaosSound(Weapon==TEXT("jars")?TEXT("jarLand"):(Weapon==TEXT("decoy")?TEXT("decoyLand"):TEXT("vacuumStart")),Id,Age,SoundsInBatch);
    else if(Kind==TEXT("chaosJarHit"))PlayChaosSound(TEXT("jarCrack"),Id,Age,SoundsInBatch);
    else if(Kind==TEXT("chaosJarBreak"))PlayChaosSound(TEXT("jarBreak"),Id,Age,SoundsInBatch);
    else if(Kind==TEXT("chaosExplosion"))PlayChaosSound(TEXT("decoyExplosion"),Id,Age,SoundsInBatch);
    else if(Kind==TEXT("chaosHoseShot"))
        PlayCombatSound(Number(Event,TEXT("buildingType"))==132.?TEXT("magma_attack1"):TEXT("snipe1"),Battle,Age,SoundsInBatch);
    else if(Kind==TEXT("chaosHoseHit")&&Number(Event,TEXT("buildingType"))==25.)
    {
        SpawnCombatEffect(Object(CombatEffects,TEXT("lightning")),
            FVector2D(Number(Event,TEXT("sourceX")),Number(Event,TEXT("sourceY"))),
            FVector2D(Number(Event,TEXT("targetX")),Number(Event,TEXT("targetY"))),Age,false);
        PlayCombatSound(TEXT("lightningfire"),Battle,Age,SoundsInBatch);
    }
}
