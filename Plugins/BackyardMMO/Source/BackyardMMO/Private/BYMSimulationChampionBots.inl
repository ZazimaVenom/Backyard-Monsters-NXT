// Rivals use precisely the player command and its priced quote. The permanent
// beginner population is excluded before any construction or champion action.
bool FBYMSimulation::FImpl::BotChampionAction(FYard& Y)
{
    if (IsBeginnerRival(Y) || Busy(Y.Id) || AttainedLevel(Y,14)<4 || Y.Decisions%13!=0) return false;
    auto Command=[&](const FString& Op,const FObject& P){FObject R; Decode(Execute(Y.Id,Op,P),R); return Flag(R,TEXT("ok"));};
    for (int32 Type : {114,119}) if (CountOf(Y,Type)==0)
    {
        const FBuildingDef* D=Buildings.Find(Type); int32 X=0,PosY=0;
        if (!D || !BuildReason(Y,*D).IsEmpty() || !FreeSpot(Y,D->Cells,X,PosY,Type)) return false;
        FObject P=Obj(); P->SetNumberField(TEXT("type"),Type); P->SetNumberField(TEXT("x"),X); P->SetNumberField(TEXT("y"),PosY); return Command(TEXT("build"),P);
    }
    FChampion* C=ActiveChampion(Y);
    if (!C)
    {
        const FString Type=FString::Printf(TEXT("G%d"),1+static_cast<int32>(GetTypeHash(Y.Id)%3));
        const FObject A=ChampionAction(Y,nullptr,TEXT("championRaise"),false,Type);
        return Flag(A,TEXT("allowed")) && Command(TEXT("championRaise"),Child(A,TEXT("payload")));
    }
    if (Now<C->FeedReadyAt) return false;
    const FObject Feed=ChampionAction(Y,C,TEXT("championFeed"));
    if (Flag(Feed,TEXT("allowed"))) return Command(TEXT("championFeed"),Child(Feed,TEXT("payload")));
    // Build the source diet through the same unlock, research and hatchery
    // commands as humans. Never mint food or skip housing/cost/time limits.
    const FObject Diet=ChampionDiet(*C); if (!Diet) return false;
    TArray<FString> Types; for (const auto& Pair : Diet->Values) Types.Add(FString(*Pair.Key)); Types.Sort();
    for (const FString& Type:Types)
    {
        const int32 Needed=static_cast<int32>(Number(Diet,*Type))-Y.Army.FindRef(Type); if (Needed<=0) continue;
        const FMonsterDef* D=Monsters.Find(Type); if (!D) continue;
        FObject P=Obj(); P->SetStringField(TEXT("type"),Type);
        if (MonsterLevel(Y,Type)<1) { if (UnlockReason(Y,*D).IsEmpty()) return Command(TEXT("unlock"),P); continue; }
        int32 Queued=0; for (const FTraining& Job:Y.Queue) if (Job.Type==Type) Queued+=Job.Count;
        const int32 Count=FMath::Min(Needed-Queued,MaxTrainCount(Y,*D));
        if (Count>0 && TrainReason(Y,*D).IsEmpty()) { P->SetNumberField(TEXT("count"),FMath::Min(100,Count)); return Command(TEXT("train"),P); }
    }
    return false;
}
void FBYMSimulation::FImpl::BotChampionDeploy(FYard& Y)
{
    if (IsBeginnerRival(Y)) return;
    const FChampion* C=ActiveChampion(Y); const FBattle* B=Battles.Find(Y.Id); if (!C || !B) return;
    const FYard* D=FindYard(B->Defender); if (!D) return;
    FObject A=ChampionAction(Y,C,TEXT("championDeploy")); if (!Flag(A,TEXT("allowed"))) return;
    const FObject P=Child(A,TEXT("payload")); const bool North=(GetTypeHash(Y.Id)+Y.Decisions)%2==0;
    P->SetNumberField(TEXT("x"),YardMinX(*D)+(North?YardWidth(*D)/2:1)); P->SetNumberField(TEXT("y"),YardMinY(*D)+(North?1:YardHeight(*D)/2));
    P->SetNumberField(TEXT("acceptedShieldUntil"),Y.ShieldUntil);
    Execute(Y.Id,TEXT("championDeploy"),P);
}
