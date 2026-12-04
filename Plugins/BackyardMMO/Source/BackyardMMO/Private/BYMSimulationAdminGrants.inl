// Administrative intervention, not an original Flash shop/reward mechanic.
// Only the authenticated local-host subsystem calls this native transaction;
// none of these operations is registered in gameplay Execute or an RPC.
bool FBYMSimulation::GrantAdmin(const FString& Id,const FString& Kind,const FString& Item,int64 Amount,
    TFunctionRef<bool(FString&)> Commit,FString& Result,FString& Error)
{
    Result.Reset(); Error.Reset();
    FYard* Y = Impl->bInitialized ? Impl->Yards.Find(Id) : nullptr;
    if (!Y || Y->bBot || Impl->IsMapSite(Id)) { Error=TEXT("That account has no human player yard on this host."); return false; }
    if (Amount < 1 || Amount > 1000000000LL) { Error=TEXT("Grant amount must be a whole number from 1 to 1000000000."); return false; }
    const bool Shiny=Kind==TEXT("giveshiny"), Resource=Kind==TEXT("giveresource"), ResourcesGrant=Kind==TEXT("giveresources");
    const bool Monster=Kind==TEXT("givemonster"), Experience=Kind==TEXT("givexp"), Ranking=Kind==TEXT("giverp");
    if (!Shiny&&!Resource&&!ResourcesGrant&&!Monster&&!Experience&&!Ranking) { Error=TEXT("Unsupported administrative grant."); return false; }
    if (!Resource&&!Monster&&!Item.IsEmpty()) { Error=TEXT("This grant does not take a resource or monster type."); return false; }
    int32 ResourceIndex=-1; FString MonsterType,MonsterName;
    if (Resource)
    {
        for(int32 I=0;I<4;++I) if(Item.Compare(BYMSim::Resources[I],ESearchCase::IgnoreCase)==0) ResourceIndex=I;
        if(ResourceIndex<0) { Error=TEXT("Resource must be twigs, pebbles, putty or goo."); return false; }
    }
    if(Shiny && Amount>BYMStoreRules::ShinyLimit-Y->Shiny)
    { Error=FString::Printf(TEXT("Shiny has room for %lld more; the entire grant must fit the 1000000000 balance limit."),static_cast<long long>(BYMStoreRules::ShinyLimit-Y->Shiny)); return false; }
    if(Resource||ResourcesGrant)
    {
        const int64 Capacity=Impl->Storage(*Y);
        for(int32 I=0;I<4;++I) if(ResourcesGrant||I==ResourceIndex)
            if(Amount>Capacity-Y->Resource[I])
            { Error=FString::Printf(TEXT("%s storage has room for %lld more. No resources were granted."),BYMSim::Resources[I],static_cast<long long>(FMath::Max<int64>(0,Capacity-Y->Resource[I]))); return false; }
    }
    if(Experience && Amount>BYMExperience::MaximumPoints-Y->EarnedExperience)
    { Error=TEXT("The entire experience grant must fit the saved earned-experience limit (9007199254740991)."); return false; }
    if(Ranking && Amount>static_cast<int64>(ResourceLimit)-Y->RP)
    { Error=TEXT("The entire ranking grant must fit the 1000000000 RP upper limit."); return false; }
    if(Monster)
    {
        // No champion, Inferno species, blocked source creature, monster
        // unlock or Academy level is invented. Earned Vorg stock is allowed.
        for(int32 I=1;I<=16;++I)
        { const FString Candidate=FString::Printf(TEXT("C%d"),I); if(Item.Compare(Candidate,ESearchCase::IgnoreCase)==0){MonsterType=Candidate;break;} }
        const FMonsterDef* D=Impl->Monsters.Find(MonsterType);
        if(!D||(D->bSourceBlocked&&!(MonsterType==TEXT("C16")&&Impl->CarnageVorgAvailable(*Y)))||D->bSourceFake||Impl->MonsterLevel(*Y,MonsterType)<1)
        { Error=TEXT("Choose an already unlocked monster C1 through C16. Vorg requires its earned availability; champions and other event monsters cannot be granted."); return false; }
        const int64 Each=FMath::Max(1,Impl->MonsterStats(*Y,*D).Housing);
        const int64 Free=FMath::Max<int64>(0,Impl->Housing(*Y)-Impl->UsedHousing(*Y));
        const int64 Available=FMath::Min<int64>(100000-Y->Army.FindRef(MonsterType),Free/Each);
        if(Amount>Available)
        { Error=FString::Printf(TEXT("Housing has room for %lld more %s at its current level. No monsters were granted."),static_cast<long long>(Available),*D->Name); return false; }
        MonsterName=D->Name;
    }
    // Snapshot only grant-owned fields. Commit is synchronous on the host game
    // thread; failure restores their exact prior values and key presence.
    const int64 PreviousShiny=Y->Shiny,PreviousExperience=Y->EarnedExperience,PreviousRP=Y->RP;
    int64 PreviousResources[4]; for(int32 I=0;I<4;++I)PreviousResources[I]=Y->Resource[I];
    const bool HadMonster=Monster&&Y->Army.Contains(MonsterType);
    const int32 PreviousMonsters=Monster?Y->Army.FindRef(MonsterType):0;
    if(Shiny)Y->Shiny+=Amount;
    if(Resource)Y->Resource[ResourceIndex]+=Amount;
    if(ResourcesGrant)for(int32 I=0;I<4;++I)Y->Resource[I]+=Amount;
    if(Experience)Y->EarnedExperience=BYMExperience::Add(Y->EarnedExperience,Amount);
    if(Ranking)Y->RP+=Amount;
    if(Monster)Y->Army.FindOrAdd(MonsterType)=PreviousMonsters+static_cast<int32>(Amount);
    if(!Commit(Error))
    {
        Y->Shiny=PreviousShiny;Y->EarnedExperience=PreviousExperience;Y->RP=PreviousRP;
        for(int32 I=0;I<4;++I)Y->Resource[I]=PreviousResources[I];
        if(Monster){if(HadMonster)Y->Army.FindOrAdd(MonsterType)=PreviousMonsters;else Y->Army.Remove(MonsterType);}
        if(Error.IsEmpty())Error=TEXT("The host could not commit the world save.");
        Error+=TEXT(" The grant was rolled back; the account's prior balances and inventory are unchanged."); return false;
    }
    if(Shiny)Result=FString::Printf(TEXT("Granted %lld Shiny; new balance %lld."),static_cast<long long>(Amount),static_cast<long long>(Y->Shiny));
    else if(Resource)Result=FString::Printf(TEXT("Granted %lld %s; new balance %lld."),static_cast<long long>(Amount),BYMSim::Resources[ResourceIndex],static_cast<long long>(Y->Resource[ResourceIndex]));
    else if(ResourcesGrant)Result=FString::Printf(TEXT("Granted %lld of each resource; Twigs %lld, Pebbles %lld, Putty %lld, Goo %lld."),static_cast<long long>(Amount),static_cast<long long>(Y->Resource[0]),static_cast<long long>(Y->Resource[1]),static_cast<long long>(Y->Resource[2]),static_cast<long long>(Y->Resource[3]));
    else if(Experience)Result=FString::Printf(TEXT("Granted %lld earned experience; earned total %lld, player level %d."),static_cast<long long>(Amount),static_cast<long long>(Y->EarnedExperience),BYMExperience::Progress(Y->EarnedExperience,Y->BaseValue).Level);
    else if(Ranking)Result=FString::Printf(TEXT("Granted %lld RP; new ranking points %lld."),static_cast<long long>(Amount),static_cast<long long>(Y->RP));
    else Result=FString::Printf(TEXT("Granted %lld %s (%s); ready inventory %d."),static_cast<long long>(Amount),*MonsterName,*MonsterType,Y->Army.FindRef(MonsterType));
    return true;
}
