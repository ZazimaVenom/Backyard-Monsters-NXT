// Original neighbour scheduling and directed attack history. The history lives
// only in the host save; timestamps are never accepted from a client command.
#include <ctime>

namespace BYMInfernoNeighbours
{
    constexpr double Day = 86400.;
    constexpr int32 CountLimit = 100000000;

    bool Recent(double LastAttackAt, double At)
    { return LastAttackAt > 0 && LastAttackAt >= At - 14. * Day; }

    bool Hidden(int32 AttacksOnLastDay, double LastAttackAt, double At)
    { return AttacksOnLastDay >= 10 && Recent(LastAttackAt, At); }

    bool Active(double LastActiveAt, double At)
    { return LastActiveAt > 0 && LastActiveAt >= At - 30. * Day; }

    bool RefreshDue(double LastRefreshAt, int32 LinkCount, double At)
    { return LastRefreshAt <= 0 || LastRefreshAt < At - (LinkCount < 10 ? 1800. : Day); }

    double LocalDayStart(double At)
    {
        // The retained server uses Date.setHours(0,0,0,0), i.e. host-local
        // midnight, not an elapsed 24-hour window or the connecting player's TZ.
        const std::time_t Stamp = static_cast<std::time_t>(std::floor(At));
        std::tm Local = {};
#if defined(_WIN32)
        if (localtime_s(&Local, &Stamp) != 0) return std::floor(At / Day) * Day;
#else
        if (!localtime_r(&Stamp, &Local)) return std::floor(At / Day) * Day;
#endif
        Local.tm_hour = 0; Local.tm_min = 0; Local.tm_sec = 0; Local.tm_isdst = -1;
        const std::time_t Midnight = std::mktime(&Local);
        return Midnight == static_cast<std::time_t>(-1) ? std::floor(At / Day) * Day : static_cast<double>(Midnight);
    }

    int32 CountOnAttack(int32 PreviousCount, double LastAttackAt, double At)
    { return LastAttackAt < LocalDayStart(At) ? 1 : FMath::Min(CountLimit, PreviousCount + 1); }
}

bool FBYMSimulation::FImpl::InfernoNeighbourPairHidden(const FString& OwnerId, const FString& OtherId) const
{
    const FInfernoNeighbourState* Mine = InfernoNeighbourStates.Find(OwnerId);
    const FInfernoNeighbourState* Theirs = InfernoNeighbourStates.Find(OtherId);
    return (Mine && BYMInfernoNeighbours::Hidden(Mine->AttacksToday.FindRef(OtherId), Mine->LastAttackAt.FindRef(OtherId), Now))
        || (Theirs && BYMInfernoNeighbours::Hidden(Theirs->AttacksToday.FindRef(OwnerId), Theirs->LastAttackAt.FindRef(OwnerId), Now));
}

bool FBYMSimulation::FImpl::InfernoNeighbourRecentOpponent(const FString& OwnerId, const FString& OtherId) const
{
    const FInfernoNeighbourState* Mine = InfernoNeighbourStates.Find(OwnerId);
    const FInfernoNeighbourState* Theirs = InfernoNeighbourStates.Find(OtherId);
    return (Mine && BYMInfernoNeighbours::Recent(Mine->LastAttackAt.FindRef(OtherId), Now))
        || (Theirs && BYMInfernoNeighbours::Recent(Theirs->LastAttackAt.FindRef(OwnerId), Now));
}

double FBYMSimulation::FImpl::InfernoNeighbourActivityAt(const FYard& Owner) const
{
    // NXT bots participate continuously; passive resource advancement is not
    // activity for a disconnected human. This is independent of hourly saves.
    if ((Owner.bBot && ActiveBot(Owner.Id)) || OnlinePlayers.Contains(Owner.Id)) return Now;
    const FInfernoNeighbourState* State = InfernoNeighbourStates.Find(Owner.Id);
    return State ? State->LastActiveAt : 0.;
}

void FBYMSimulation::FImpl::TouchInfernoNeighbourActivity(const FYard& Owner)
{
    if (!InfernoMapGate(Owner).IsEmpty()) return;
    FInfernoNeighbourState& State = InfernoNeighbourStates.FindOrAdd(Owner.Id); State.LastActiveAt = Now; State.bActivityKnown = true;
}

bool FBYMSimulation::FImpl::InfernoNeighbourKeep(const FYard& Owner, const FYard& Other) const
{
    if (Owner.Id == Other.Id || !InfernoMapGate(Owner).IsEmpty() || !InfernoMapGate(Other).IsEmpty()) return false;
    if (InfernoNeighbourRecentOpponent(Owner.Id, Other.Id)) return true;
    return FMath::Abs(InfernoMapLevel(Owner) - InfernoMapLevel(Other)) <= 13
        && BYMInfernoNeighbours::Active(InfernoNeighbourActivityAt(Other), Now);
}

void FBYMSimulation::FImpl::RefreshInfernoNeighbourLinks(const FYard& Owner)
{
    if (!InfernoMapGate(Owner).IsEmpty()) return;
    TouchInfernoNeighbourActivity(Owner);
    const FInfernoNeighbourState& Existing = InfernoNeighbourStates.FindChecked(Owner.Id);
    if (!BYMInfernoNeighbours::RefreshDue(Existing.LastRefreshAt, Existing.Neighbours.Num(), Now)) return;

    // Existing 0.3.6 hosts have no neighbour activity extension. Register each
    // unlocked account once, granting the source's normal 30-day activity window.
    // The value is persisted, so reopening a map cannot renew offline accounts.
    for (const auto& Pair : InfernoYards)
    {
        const FYard* Account = Yards.Find(Pair.Key);
        if (!Account || !InfernoMapGate(*Account).IsEmpty()) continue;
        if (!InfernoNeighbourStates.Contains(Account->Id))
        { FInfernoNeighbourState Initial; Initial.LastActiveAt = Now; InfernoNeighbourStates.Add(Account->Id, MoveTemp(Initial)); }
        else if ((Account->bBot && ActiveBot(Account->Id)) || OnlinePlayers.Contains(Account->Id))
            { auto& Active = InfernoNeighbourStates.FindChecked(Account->Id); Active.LastActiveAt = Now; Active.bActivityKnown = true; }
    }
    const FInfernoNeighbourState& Before = InfernoNeighbourStates.FindChecked(Owner.Id);

    TArray<FString> Remove, Kept;
    for (const FString& Id : Before.Neighbours)
    {
        const FYard* Other = Yards.Find(Id);
        if (!Other || !InfernoNeighbourKeep(Owner, *Other)) Remove.Add(Id);
        else Kept.Add(Id);
    }
    Kept.Sort([&](const FString& A, const FString& B)
    {
        const auto& Links = InfernoNeighbourStates.FindChecked(Owner.Id).LinkedAt;
        const double AT = Links.FindRef(A), BT = Links.FindRef(B);
        return AT != BT ? AT > BT : A < B;
    });
    // Trim the oldest unprotected links. Recent opponents may legitimately
    // keep a map above the soft cap; 180 is a display cap, not a storage cap.
    int32 Excess = FMath::Max(0, Kept.Num() - 50);
    for (int32 I = Kept.Num() - 1; I >= 0 && Excess > 0; --I)
        if (!InfernoNeighbourRecentOpponent(Owner.Id, Kept[I])) { Remove.Add(Kept[I]); --Excess; }
    for (const FString& Id : Remove)
    {
        auto& Mine = InfernoNeighbourStates.FindChecked(Owner.Id); Mine.Neighbours.Remove(Id); Mine.LinkedAt.Remove(Id);
        if (auto* Theirs = InfernoNeighbourStates.Find(Id)) { Theirs->Neighbours.Remove(Owner.Id); Theirs->LinkedAt.Remove(Owner.Id); }
        // Directed history survives unlinking, exactly like neighbour_attack.
    }

    TArray<const FYard*> Candidates;
    for (const auto& Pair : InfernoYards)
    {
        const FYard* Other = Yards.Find(Pair.Key);
        if (!Other || Other->Id == Owner.Id || !InfernoMapGate(*Other).IsEmpty()
            || InfernoNeighbourStates.FindChecked(Owner.Id).Neighbours.Contains(Other->Id)) continue;
        const FInfernoNeighbourState* TheirState = InfernoNeighbourStates.Find(Other->Id);
        if (FMath::Abs(InfernoMapLevel(Owner) - InfernoMapLevel(*Other)) <= 10
            && BYMInfernoNeighbours::Active(InfernoNeighbourActivityAt(*Other), Now)
            && (!TheirState || TheirState->Neighbours.Num() < 50)) Candidates.Add(Other);
    }
    Candidates.Sort([&](const FYard& A, const FYard& B)
    {
        const FInfernoNeighbourState* AS = InfernoNeighbourStates.Find(A.Id);
        const FInfernoNeighbourState* BS = InfernoNeighbourStates.Find(B.Id);
        const int32 AC = AS ? AS->Neighbours.Num() : 0, BC = BS ? BS->Neighbours.Num() : 0;
        if (AC != BC) return AC < BC;
        const double AT = InfernoNeighbourActivityAt(A), BT = InfernoNeighbourActivityAt(B);
        return AT != BT ? AT > BT : A.Id < B.Id;
    });
    for (const FYard* Other : Candidates)
    {
        if (InfernoNeighbourStates.FindChecked(Owner.Id).Neighbours.Num() >= 40) break;
        InfernoNeighbourStates.FindOrAdd(Other->Id);
        auto& Mine = InfernoNeighbourStates.FindChecked(Owner.Id);
        auto& Theirs = InfernoNeighbourStates.FindChecked(Other->Id);
        Mine.Neighbours.Add(Other->Id); Theirs.Neighbours.Add(Owner.Id);
        Mine.LinkedAt.Add(Other->Id, Now); Theirs.LinkedAt.Add(Owner.Id, Now);
    }
    auto& Final = InfernoNeighbourStates.FindChecked(Owner.Id);
    Final.LastRefreshAt = Now;
    Final.NextRefresh = Now + (Final.Neighbours.Num() < 10 ? 1800. : BYMInfernoNeighbours::Day);
}

void FBYMSimulation::FImpl::RecordInfernoNeighbourAttack(const FYard& AttackerOwner, const FYard& DefenderOwner, bool bRetaliation)
{
    // Call once after accepting a PvP invasion, including a subsequent empty
    // retreat. The original server records at attack start, not battle outcome.
    if (AttackerOwner.Id == DefenderOwner.Id || !OwnedInferno(AttackerOwner) || !OwnedInferno(DefenderOwner)) return;
    InfernoNeighbourStates.FindOrAdd(AttackerOwner.Id);
    InfernoNeighbourStates.FindOrAdd(DefenderOwner.Id);
    auto& Mine = InfernoNeighbourStates.FindChecked(AttackerOwner.Id);
    auto& Theirs = InfernoNeighbourStates.FindChecked(DefenderOwner.Id);
    const FString& OtherId = DefenderOwner.Id;
    Mine.AttacksTo.Add(OtherId, FMath::Min(BYMInfernoNeighbours::CountLimit, Mine.AttacksTo.FindRef(OtherId) + 1));
    Mine.AttacksToday.Add(OtherId, BYMInfernoNeighbours::CountOnAttack(Mine.AttacksToday.FindRef(OtherId), Mine.LastAttackAt.FindRef(OtherId), Now));
    Mine.LastAttackAt.Add(OtherId, Now); Mine.LastActiveAt = Now; Mine.bActivityKnown = true;
    if (bRetaliation)
    {
        const int32 Remaining = FMath::Max(0, Mine.Retaliations.FindRef(OtherId) - 1);
        if (Remaining > 0) Mine.Retaliations.Add(OtherId, Remaining); else Mine.Retaliations.Remove(OtherId);
    }
    else
    {
        const int32 A = InfernoMapLevel(AttackerOwner), D = InfernoMapLevel(DefenderOwner);
        if (!(A >= 40 && D >= 40) && D - A > 7)
            Theirs.Retaliations.Add(AttackerOwner.Id, FMath::Min(BYMInfernoNeighbours::CountLimit, Theirs.Retaliations.FindRef(AttackerOwner.Id) + 1));
    }
    // Attack start retains the existing link age. This is a no-op for the
    // normal path, whose authoritative admission already requires the link.
    double Linked = Mine.LinkedAt.FindRef(OtherId);
    if (Linked <= 0) Linked = Theirs.LinkedAt.FindRef(AttackerOwner.Id);
    if (Linked <= 0) Linked = Now;
    Mine.Neighbours.Add(OtherId); Theirs.Neighbours.Add(AttackerOwner.Id);
    Mine.LinkedAt.Add(OtherId, Linked); Theirs.LinkedAt.Add(AttackerOwner.Id, Linked);
}
