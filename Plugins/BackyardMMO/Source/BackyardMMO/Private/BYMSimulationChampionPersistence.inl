void FBYMSimulation::FImpl::WriteChampions(const FYard& Y, const FObject& O) const
{
    FObject State=Obj(); State->SetNumberField(TEXT("version"),1); State->SetNumberField(TEXT("revision"),Y.ChampionRevision); FArray Entries;
    for (const FChampion& C:Y.Champions)
    {
        FObject Item=Obj(); Item->SetStringField(TEXT("id"),C.Id); Item->SetStringField(TEXT("type"),C.Type); Item->SetStringField(TEXT("name"),C.Name);
        Item->SetNumberField(TEXT("level"),C.Level); Item->SetNumberField(TEXT("feeds"),C.Feeds); Item->SetNumberField(TEXT("bonus"),C.Bonus);
        Item->SetNumberField(TEXT("hp"),C.HP); Item->SetNumberField(TEXT("feedReadyAt"),C.FeedReadyAt); Item->SetNumberField(TEXT("lastAdvance"),C.LastAdvance);
        Item->SetNumberField(TEXT("healAccumulator"),C.HealAccumulator); Item->SetBoolField(TEXT("frozen"),C.bFrozen); Entries.Add(MakeShared<FJsonValueObject>(Item));
    }
    State->SetArrayField(TEXT("entries"),Entries); O->SetObjectField(TEXT("champions"),State);
}
bool FBYMSimulation::FImpl::ReadChampions(FYard& Y, const FObject& O, FString& Error) const
{
    if (!O->HasField(TEXT("champions"))) return true; // Optional addition to the existing world schema.
    auto Fail=[&](const TCHAR* Why){ Error=FString(TEXT("Invalid saved champions: "))+Why; return false; };
    const FObject State=Child(O,TEXT("champions")); int32 Version=0,Revision=0; const FArray* Entries=nullptr;
    if (!Integer(State,TEXT("version"),1,1,Version) || !Integer(State,TEXT("revision"),0,1000000000,Revision) || !State->TryGetArrayField(TEXT("entries"),Entries) || !Entries || Entries->Num()>3) return Fail(TEXT("version or bounded entries"));
    TArray<FChampion> Loaded; TSet<FString> Ids,Types; int32 Active=0;
    for (const auto& Value:*Entries)
    {
        if (!Value || Value->Type!=EJson::Object) return Fail(TEXT("invalid individual"));
        const FObject Item=Value->AsObject(); FChampion C; C.Id=Str(Item,TEXT("id")); C.Type=Str(Item,TEXT("type")); C.Name=Str(Item,TEXT("name"));
        if (C.Id.IsEmpty() || C.Id.Len()>80 || Ids.Contains(C.Id) || Types.Contains(C.Type) || !BYMChampionRules::Ordinary(C.Type) || !ChampionDefinition(C.Type)
            || C.Name.IsEmpty() || C.Name.Len()>BYMChampionRules::RenameLimit || !Integer(Item,TEXT("level"),1,6,C.Level) || !Integer(Item,TEXT("feeds"),0,15,C.Feeds)
            || !Integer(Item,TEXT("bonus"),0,3,C.Bonus) || !Item->TryGetBoolField(TEXT("frozen"),C.bFrozen)) return Fail(TEXT("identity, source type, name or progression"));
        for (const TCHAR Ch:C.Name) if (Ch<32 || Ch==127) return Fail(TEXT("control characters in name"));
        C.HP=Number(Item,TEXT("hp"),-1); C.FeedReadyAt=Number(Item,TEXT("feedReadyAt"),-1); C.LastAdvance=Number(Item,TEXT("lastAdvance"),-1); C.HealAccumulator=Number(Item,TEXT("healAccumulator"),-1);
        if (C.HP<0 || C.HP>ChampionStats(C).HP || C.FeedReadyAt<0 || C.LastAdvance<0 || C.LastAdvance>FMath::Max(Now,Y.LastEconomy)+86400. || C.HealAccumulator<0 || C.HealAccumulator>=5.
            || (C.bFrozen && (C.FeedReadyAt>BYMChampionRules::FeedSeconds || C.HP!=ChampionStats(C).HP)) || (!C.bFrozen && C.FeedReadyAt>FMath::Max(Now,Y.LastEconomy)+BYMChampionRules::FeedSeconds)
            || (C.Level<6 && (C.Bonus!=0 || C.Feeds>=Number(ChampionLevel(C),TEXT("feedCount")))) || (C.Level==6 && C.Feeds!=0)) return Fail(TEXT("health, feeding clock or progression range"));
        if (!C.bFrozen && ++Active>1) return Fail(TEXT("multiple active ordinary champions"));
        Ids.Add(C.Id); Types.Add(C.Type); Loaded.Add(MoveTemp(C));
    }
    Y.Champions=MoveTemp(Loaded); Y.ChampionRevision=Revision; return true;
}
