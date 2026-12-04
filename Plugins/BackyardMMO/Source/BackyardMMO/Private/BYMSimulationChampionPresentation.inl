// Source: CHAMPIONCAGE.FeedGuardian, CHAMPIONCHAMBER.FreezeGuardian/
// ThawGuardian and ChampionBase.changeModeJuice. Economics commit immediately;
// these bounded receipts only let the viewing owner reconstruct local walks.
FObject FBYMSimulation::FImpl::ChampionPresentationEvent(const FYard& Y, const FChampion& C, const FString& Op, bool Paid) const
{
    const bool Feed = Op == TEXT("championFeed") && !Paid;
    const bool Freeze = Op == TEXT("championFreeze"), Thaw = Op == TEXT("championThaw"), Release = Op == TEXT("championRelease");
    if (!Feed && !Freeze && !Thaw && !Release) return FObject();
    const FBuilding* Cage = Y.Buildings.FindByPredicate([](const FBuilding& B){return B.Type == 114 && B.Level > 0;});
    const FBuilding* Chamber = Y.Buildings.FindByPredicate([](const FBuilding& B){return B.Type == 119 && B.Level > 0;});
    const FBuilding* Source = Thaw ? Chamber : Cage;
    const FBuilding* Target = Freeze ? Chamber : Release ? Juicer(Y) : Cage;
    // A legacy yard without its original structure still obeys existing game
    // rules; do not invent a route from a zero/default map position.
    if (!Source || !Target) return FObject();
    auto BuildingPoint = [](const FBuilding& B)
    {
        FObject O = Obj(); O->SetStringField(TEXT("building"),B.Id); O->SetNumberField(TEXT("type"),B.Type);
        O->SetNumberField(TEXT("x"),B.X); O->SetNumberField(TEXT("y"),B.Y); return O;
    };
    FObject E = Obj(); E->SetStringField(TEXT("id"),NewId()); E->SetNumberField(TEXT("at"),Now);
    E->SetStringField(TEXT("kind"),Feed ? TEXT("feed") : Freeze ? TEXT("freeze") : Thaw ? TEXT("thaw") : TEXT("release"));
    E->SetStringField(TEXT("champion"),C.Id); E->SetStringField(TEXT("type"),C.Type);
    E->SetNumberField(TEXT("level"),C.Level); E->SetNumberField(TEXT("bonus"),C.Bonus);
    E->SetBoolField(TEXT("flying"),C.Type == TEXT("G3") && C.Level >= 3);
    // ChampionBase: sourceSpeed/2, move *0.5, cage/freeze/juice *1.5 at 72Hz.
    E->SetNumberField(TEXT("sourceSpeedPixelsPerSecond"),ChampionStats(C).SourceSpeed * 27.);
    E->SetObjectField(TEXT("source"),BuildingPoint(*Source)); E->SetObjectField(TEXT("target"),BuildingPoint(*Target));
    if (Feed)
    {
        const FObject Diet = ChampionDiet(C); FArray Food, Housing;
        TArray<FString> Types; if (Diet) for (const auto& Pair : Diet->Values) Types.Add(FString(*Pair.Key)); Types.Sort();
        for (const FString& Type : Types)
        {
            const FMonsterDef* Definition = Monsters.Find(Type); if (!Definition) continue;
            const FMonsterStats& S = MonsterStats(Y,*Definition); FObject Item = Obj();
            Item->SetStringField(TEXT("type"),Type); Item->SetNumberField(TEXT("count"),Number(Diet,*Type));
            Item->SetNumberField(TEXT("level"),OwnedMonsterLevel(Y,Type)); Item->SetNumberField(TEXT("speed"),S.SourceSpeed * 18.);
            Item->SetNumberField(TEXT("goo"),static_cast<double>(S.Goo)); Item->SetBoolField(TEXT("flying"),Definition->bFlying);
            Food.Add(MakeShared<FJsonValueObject>(Item));
        }
        for (const FBuilding& B : Y.Buildings) if (B.Type == 15 && B.Level > 0) Housing.Add(MakeShared<FJsonValueObject>(BuildingPoint(B)));
        E->SetArrayField(TEXT("food"),Food); E->SetArrayField(TEXT("housing"),Housing);
    }
    return E;
}

void FBYMSimulation::FImpl::PruneChampionPresentationEvents(FYard& Y, double At) const
{
    Y.ChampionPresentationEvents.RemoveAll([At](const FObject& E){return Number(E,TEXT("at")) <= At - 120.;});
    if (Y.ChampionPresentationEvents.Num() > 16) Y.ChampionPresentationEvents.RemoveAt(0,Y.ChampionPresentationEvents.Num()-16);
}

void FBYMSimulation::FImpl::QueueChampionPresentationEvent(FYard& Y, const FObject& Event) const
{
    if (!Event) return;
    Y.ChampionPresentationEvents.Add(Event); PruneChampionPresentationEvents(Y,Now);
}
