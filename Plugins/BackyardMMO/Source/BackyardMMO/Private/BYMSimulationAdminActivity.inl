// Host monitoring is a transient observer, never part of a yard, save or RPC.
namespace BYMServerActivityText
{
    FString SingleLine(const FString& Value, int32 Limit)
    {
        FString Clean;
        for (const TCHAR Character : Value)
        {
            if (Clean.Len() >= Limit) break;
            Clean.AppendChar(Character < 32 || Character == 127 ? TEXT(' ') : Character);
        }
        return Clean;
    }

    const TCHAR* ActionLabel(const FString& Operation)
    {
        struct FLabel { const TCHAR* Operation; const TCHAR* Label; };
        static const FLabel Labels[] = {
            {TEXT("build"), TEXT("Construction")}, {TEXT("upgrade"), TEXT("Upgrade")},
            {TEXT("move"), TEXT("Building moved")}, {TEXT("plannerMove"), TEXT("Yard Planner")},
            {TEXT("repair"), TEXT("Repair")}, {TEXT("repairAll"), TEXT("Yard repairs")},
            {TEXT("cancelConstruction"), TEXT("Construction cancelled")}, {TEXT("cancelUpgrade"), TEXT("Upgrade cancelled")},
            {TEXT("collect"), TEXT("Resources collected")}, {TEXT("train"), TEXT("Hatching ordered")},
            {TEXT("cancelTraining"), TEXT("Hatching cancelled")}, {TEXT("unlock"), TEXT("Monster unlock")},
            {TEXT("research"), TEXT("Monster research")}, {TEXT("cancelUnlock"), TEXT("Unlock cancelled")},
            {TEXT("cancelResearch"), TEXT("Research cancelled")}, {TEXT("deploy"), TEXT("Monsters deployed")},
            {TEXT("bunkerTransfer"), TEXT("Bunker garrison")}, {TEXT("bunkerDismiss"), TEXT("Bunker dismissal")},
            {TEXT("bunkerJuice"), TEXT("Bunker Juicer")}, {TEXT("juice"), TEXT("Monster Juicer")},
            {TEXT("hccFinish"), TEXT("Hatchery Control Center")}, {TEXT("missionClaim"), TEXT("Quest reward")},
            {TEXT("shopBuy"), TEXT("Store purchase")}, {TEXT("shopSpeedup"), TEXT("Building speedup")},
            {TEXT("decorate"), TEXT("Decoration placed")}, {TEXT("clearmushroom"), TEXT("Mushroom clearing")},
            {TEXT("labStart"), TEXT("Monster Lab research")}, {TEXT("labInstant"), TEXT("Instant Lab research")},
            {TEXT("labFinish"), TEXT("Lab research finished")}, {TEXT("labCancel"), TEXT("Lab research cancelled")},
            {TEXT("championRaise"), TEXT("Champion raised")}, {TEXT("championFeed"), TEXT("Champion fed")},
            {TEXT("championEvolve"), TEXT("Champion evolved")}, {TEXT("championHeal"), TEXT("Champion healed")},
            {TEXT("championRename"), TEXT("Champion renamed")}, {TEXT("championFreeze"), TEXT("Champion frozen")},
            {TEXT("championThaw"), TEXT("Champion thawed")}, {TEXT("championRelease"), TEXT("Champion released")},
            {TEXT("championDeploy"), TEXT("Champion deployed")}, {TEXT("championRetreat"), TEXT("Champion withdrawn")},
            {TEXT("catapultFire"), TEXT("Catapult fired")}, {TEXT("recycleTrap"), TEXT("Trap recycled")},
            {TEXT("recycleBuilding"), TEXT("Building recycled")},
            {TEXT("eventScout"), TEXT("Creature Carnage scouting")},
            {TEXT("mapAbandon"), TEXT("Territory abandoned")}, {TEXT("mapRelocate"), TEXT("Backyard relocated")},
            {TEXT("mapRepair"), TEXT("Territory repairs")}, {TEXT("mapMove"), TEXT("Territory building moved")}
        };
        for (const FLabel& Entry : Labels) if (Operation == Entry.Operation) return Entry.Label;
        return nullptr;
    }
}

void FBYMSimulation::FImpl::QueueServerActivity(const FString& Category, const FString& Actor, const FString& Message) const
{
    if (!bInitialized || !FMath::IsFinite(Now) || Message.IsEmpty()) return;
    FBYMServerActivity Event;
    Event.Time = Now;
    Event.Category = Category;
    Event.Actor = BYMServerActivityText::SingleLine(Actor, 80);
    Event.Message = BYMServerActivityText::SingleLine(Message, 320);
    // Retain the newest observations, even when the admin window is closed.
    if (ServerActivity.Num() >= 512) ServerActivity.RemoveAt(0);
    ServerActivity.Add(MoveTemp(Event));
}

void FBYMSimulation::FImpl::ReportActivity(const FYard& Actor, const FString& Message, const FString& BotKind, const FYard* Other) const
{
    if (!bInitialized || IsMapSite(Actor.Id)) return;
    if (Actor.bBot && (!Other || Other->bBot || IsMapSite(Other->Id)))
    {
        // Automatic rivals can perform many actions in one accrual batch. Store
        // only fixed-category counts and publish at most one summary per 5 s.
        if (PendingBotActivity.IsEmpty()) LastBotActivityFlush = Now;
        int32& Count = PendingBotActivity.FindOrAdd(BotKind);
        Count = FMath::Min(1000000, Count + 1);
        return;
    }
    QueueServerActivity(TEXT("players"), Actor.Name, Message);
}

void FBYMSimulation::FImpl::FlushBotActivity() const
{
    if (PendingBotActivity.IsEmpty() || Now < LastBotActivityFlush + 5.) return;
    TArray<FString> Kinds; PendingBotActivity.GetKeys(Kinds); Kinds.Sort();
    FString Message = TEXT("Rival activity: ");
    bool First = true;
    for (const FString& Kind : Kinds)
    {
        if (!First) Message += TEXT("; ");
        Message += FString::Printf(TEXT("%d %s"), PendingBotActivity.FindChecked(Kind), *Kind);
        First = false;
    }
    Message += TEXT(".");
    QueueServerActivity(TEXT("bots"), TEXT("Rival bots"), Message);
    PendingBotActivity.Reset(); LastBotActivityFlush = Now;
}

void FBYMSimulation::FImpl::ReportBattleStart(FBattle& Battle) const
{
    const FYard* Attacker = FindYard(Battle.Attacker);
    const FYard* Defender = FindYard(Battle.Defender);
    if (!Attacker || !Defender) return;
    Battle.bSourceMapRoom3=!Battle.CarnageStage&&(!Battle.MapCellId.IsEmpty()||MapParticipant(Attacker->OwnerId.IsEmpty()?Attacker->Id:Attacker->OwnerId));
    const FMapCell* Cell = MapCells.Find(Battle.MapCellId);
    const FYard* Owner = Cell && Cell->Kind != 101 ? Yards.Find(Cell->Owner) : Defender;
    const FString Prefix = Battle.MapCellId.IsEmpty() ? TEXT("Invasion started against ") : TEXT("Map invasion started against ");
    ReportActivity(*Attacker, Prefix + Defender->Name + TEXT("."), TEXT("invasions started"), Owner);
}

FString FBYMSimulation::FImpl::Execute(const FString& Id, const FString& Op, const FObject& P)
{
    // Preserve the exact command result and validator. Observe success only;
    // never echo raw payloads, arbitrary rejected operations or read requests.
    FYard* Primary = Yards.Find(Id);
    if (!Primary || IsMapSite(Id)) return Reply(false, TEXT("This session has no authenticated main yard."));
    FString RequestedYard = Id;
    if (P->HasField(TEXT("yard")) && (!P->TryGetStringField(TEXT("yard"), RequestedYard) || RequestedYard.IsEmpty()))
        return Reply(false, TEXT("Invalid owned yard context."));
    FYard* Secondary = nullptr;
    if (RequestedYard != Id)
    {
        if (RequestedYard != InfernoYardId(Id) || !InfernoUnlocked(*Primary))
            return Reply(false, TEXT("This yard does not belong to your account."));
        Secondary = OwnedInferno(*Primary);
        if (!Secondary || Secondary->Id != RequestedYard) return Reply(false, TEXT("Your Inferno yard is unavailable."));
        const bool bOwnedOperation = Op == TEXT("build") || Op == TEXT("upgrade") || Op == TEXT("move") || Op == TEXT("plannerMove")
            || Op == TEXT("collect") || Op == TEXT("repair") || Op == TEXT("repairAll") || Op == TEXT("cancelConstruction") || Op == TEXT("cancelUpgrade")
            || Op == TEXT("train") || Op == TEXT("unlock") || Op == TEXT("research") || Op == TEXT("cancelUnlock") || Op == TEXT("cancelResearch")
            || Op == TEXT("cancelTraining") || Op == TEXT("shopBuy") || Op == TEXT("shopSpeedup") || Op == TEXT("deploy") || Op == TEXT("retreat")
            || Op == TEXT("missionClaim") || Op == TEXT("recycleBuilding");
        if (!bOwnedOperation) return Reply(false, TEXT("Use this action from your main backyard."));
        // Project the single account wallet only for this serialized command.
        // The secondary save never owns a spendable copy of Shiny.
        Secondary->Shiny = Primary->Shiny;
    }
    if (Secondary || Op.StartsWith(TEXT("inferno"))) TouchInfernoNeighbourActivity(*Primary);
    const FString Result = ExecuteInternal(RequestedYard, Op, P);
    if (Secondary)
    {
        Primary = Yards.Find(Id); Secondary = InfernoYards.Find(Id);
        if (Primary && Secondary)
        {
            Primary->Shiny = Secondary->Shiny; Secondary->Shiny = 0;
            for (auto& Entry : Battles) if (Entry.Value.Defender == Secondary->Id)
                InitializeInfernoHousing(Entry.Value, *Secondary);
        }
    }
    const TCHAR* Label = BYMServerActivityText::ActionLabel(Op);
    if (!Label) return Result;
    FObject Parsed;
    if (!Decode(Result, Parsed) || !Flag(Parsed, TEXT("ok"))) return Result;
    const FYard* Actor = Yards.Find(Id);
    if (Actor) ReportActivity(*Actor, FString(Label) + TEXT(": ") + Str(Parsed, TEXT("message")));
    return Result;
}
