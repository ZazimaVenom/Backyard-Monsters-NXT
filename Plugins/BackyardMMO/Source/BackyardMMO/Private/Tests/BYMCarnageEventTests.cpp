#include "BYMSimulation.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "BYMCarnageTestFixture.h"

namespace BYMCarnageTests
{
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMCarnageAuthoredDiscovery, "BackyardMMO.Events.Carnage.OriginalTenYardsAndPrivateArmy", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FBYMCarnageAuthoredDiscovery::RunTest(const FString& Parameters)
{
    (void)Parameters; FEventGuard Guard; FBYMSimulation S; if (!Open(*this, S, Fixture(*this))) return false;
    const FObject I = Info(S), Selection = Request(S);
    TestEqual(TEXT("The complete original campaign exposes ten stages"), Array(I, TEXT("entries")).Num(), 10);
    TestTrue(TEXT("Eligible Town Hall automatically enrols when the host offers this run"), Flag(I, TEXT("everStarted")) && Flag(I, TEXT("enrolled")));
    TestFalse(TEXT("Vorg is not awarded just for visiting the event"), Flag(I, TEXT("vorgUnlocked")));
    TestEqual(TEXT("Original first camp identity"), Number(Entry(S), TEXT("baseId")), 906.);
    TestFalse(TEXT("Later camp remains locked until its predecessor is genuinely destroyed"), Command(S, TEXT("eventScout"), Request(S, 2)));
    if (!TestTrue(TEXT("Current original camp is scoutable"), Command(S, TEXT("eventScout"), Selection))) return false;
    const FObject View = Decode(S.Snapshot(Owner, String(Selection, TEXT("target")))), Y = Child(View, TEXT("yard")), Hall = TypeBuilding(Y, 14);
    TestEqual(TEXT("First source yard has its twelve original buildings"), Array(Y, TEXT("buildings")).Num(), 12);
    TestEqual(TEXT("Original Town Hall X is projected without rearranging the source map"), Number(Hall, TEXT("x")), 21.75);
    TestEqual(TEXT("Original Town Hall Y is projected without rearranging the source map"), Number(Hall, TEXT("y")), 10.75);
    TestEqual(TEXT("Original Town Hall level3 is retained"), Number(Hall, TEXT("level")), 3.);
    TestEqual(TEXT("Unspecified source defender army remains empty"), Array(Y, TEXT("residentRoster")).Num(), 0);
    TestEqual(TEXT("Player reserve remains their own private army"), Number(Child(Child(View, TEXT("home")), TEXT("army")), TEXT("C1")), 30.);
    TestEqual(TEXT("Event yards do not become ladder accounts"), Array(Decode(S.Ladder(0)), TEXT("entries")).Num(), 2);
    const FObject Stored = S.Serialize(); FBYMSimulation Reload; if (!Open(*this, Reload, Stored)) return false;
    TestTrue(TEXT("An original unmodified scout survives host save/reload"), Command(Reload, TEXT("eventScout"), Request(Reload)));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMCarnageTenActualVictories, "BackyardMMO.Events.Carnage.TenActualTownHallKillsUnlockVorgOnce", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FBYMCarnageTenActualVictories::RunTest(const FString& Parameters)
{
    (void)Parameters; FEventGuard Guard; Guard.S->MonsterMovementMultiplier = 1.f; FObject Save = Fixture(*this); if (!Save) return false;
    const double StartingShiny = Number(Child(Yard(Save, Owner), TEXT("economy")), TEXT("shiny"));
    for (int32 Stage = 1; Stage <= 10; ++Stage)
    {
        FBYMSimulation Start; if (!Open(*this, Start, Save)) return false;
        const FObject Selection = Request(Start, Stage);
        if (!TestTrue(TEXT("Next sequential stage admits its host-bound invasion"), Command(Start, TEXT("eventInvade"), Selection)) || !Deploy(*this, Start)) return false;
        const FObject Preview = Child(OwnSnapshot(Start), TEXT("yard")), Hall = TypeBuilding(Preview, 14); Save = Start.Serialize();
        const FObject B = SavedBattle(Save), Unit = First(Array(B, TEXT("troops"))), Damage = CampBuilding(Save, Stage, String(Hall, TEXT("id")));
        if (!TestTrue(TEXT("Actual battle has a saved source Town Hall and deployed attacker"), Unit && Damage)) return false;
        // Prepare one remaining HP, then execute the real production strike,
        // destruction, loot, end-battle and event-reward paths after a restart.
        Damage->SetNumberField(TEXT("hp"), 1); Unit->SetNumberField(TEXT("x"), Number(Hall, TEXT("x")) + 3.25); Unit->SetNumberField(TEXT("y"), Number(Hall, TEXT("y")) + 3.25);
        Unit->SetStringField(TEXT("target"), String(Hall, TEXT("id"))); Unit->SetNumberField(TEXT("attackCooldown"), 0);
        FBYMSimulation Strike; if (!Open(*this, Strike, Save)) return false;
        double At = Number(Info(Strike), TEXT("start")) + 61.;
        for (int32 Tick = 0; Tick < 20 && !Array(Strike.Serialize(), TEXT("battles")).IsEmpty(); ++Tick) { At += .05; Strike.Tick(At, .05f); }
        Save = Strike.Serialize();
        if (!TestEqual(TEXT("A genuine final blow ends the event Town Hall objective"), Array(Save, TEXT("battles")).Num(), 0))
        {
            const FObject FailedBattle = SavedBattle(Save), FailedTroop = First(Array(FailedBattle, TEXT("troops")));
            const FObject ActualHall = TypeBuilding(Child(OwnSnapshot(Strike), TEXT("yard")), 14);
            AddError(FString::Printf(TEXT("Stage %d: troop x=%.2f y=%.2f hp=%.2f state=%s target=%s cooldown=%.2f; Town Hall x=%.2f y=%.2f hp=%.2f; battle simulation=%.2f host=%.2f."), Stage,
                Number(FailedTroop,TEXT("x")), Number(FailedTroop,TEXT("y")), Number(FailedTroop,TEXT("hp")), *String(FailedTroop,TEXT("state")), *String(FailedTroop,TEXT("target")), Number(FailedTroop,TEXT("attackCooldown")),
                Number(ActualHall,TEXT("x")), Number(ActualHall,TEXT("y")), Number(ActualHall,TEXT("hp")), Number(FailedBattle,TEXT("simulatedAt")), Number(Info(Strike),TEXT("now"))));
            return false;
        }
        TestEqual(TEXT("Exactly one stage is credited"), Number(Progress(Save), TEXT("completed")), static_cast<double>(Stage));
        TestEqual(TEXT("Wild event victory never awards PvP ranking"), Number(Yard(Save, Owner), TEXT("rp")), 0.);
        TestEqual(TEXT("Wild event victory never increments PvP wins"), Number(Yard(Save, Owner), TEXT("wins")), 0.);
        TestEqual(TEXT("Original event grants no Shiny reward"), Number(Child(Yard(Save, Owner), TEXT("economy")), TEXT("shiny")), StartingShiny);
        TestEqual(TEXT("Vorg is learned only after all ten original Town Halls fall"), Number(Child(Yard(Save, Owner), TEXT("monsterLevels")), TEXT("C16")), Stage == 10 ? 1. : 0.);
        TestFalse(TEXT("Destroyed stage cannot be replayed for loot or another reward"), Command(Strike, TEXT("eventInvade"), Selection));
    }
    const double XP = Number(Yard(Save, Owner), TEXT("earnedExperience")); FBYMSimulation Reload; if (!Open(*this, Reload, Save)) return false;
    TestTrue(TEXT("Earned event entitlement survives reload"), Flag(Info(Reload), TEXT("vorgUnlocked")));
    const double Next = Number(Info(Reload), TEXT("nextStart")); Reload.Tick(Next + 60., 0.f);
    TestEqual(TEXT("A later calendar run cannot grant the permanent unlock twice"), Number(Child(Yard(Reload.Serialize(), Owner), TEXT("monsterLevels")), TEXT("C16")), 1.);
    TestEqual(TEXT("Calendar rollover grants no extra experience"), Number(Yard(Reload.Serialize(), Owner), TEXT("earnedExperience")), XP);
    FBYMSimulation Again; Again.SetHostClockForAutomation(Next + 60.); return Load(*this, Again, Reload.Serialize());
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMCarnageTownFallback, "BackyardMMO.Events.Carnage.TownHallFallbackAndEnrolledUpgrade", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FBYMCarnageTownFallback::RunTest(const FString& Parameters)
{
    (void)Parameters; FEventGuard Guard; FBYMSimulation S; if (!Open(*this, S, Fixture(*this))) return false;
    FObject Save = S.Serialize(); SetTown(Yard(Save, Owner), 5); FBYMSimulation Upgraded; if (!Open(*this, Upgraded, Save)) return false;
    TestTrue(TEXT("An enrolled player can finish their current run after a Town Hall upgrade"), Flag(Info(Upgraded), TEXT("canParticipate")));
    TestEqual(TEXT("Town Hall upgrade never gives the free earned reward"), Number(Child(Yard(Upgraded.Serialize(), Owner), TEXT("monsterLevels")), TEXT("C16")), 0.);
    Upgraded.Tick(Number(Info(Upgraded), TEXT("end")), 0.f);
    TestTrue(TEXT("Expired TH5 player receives paid Locker availability rather than permanent exclusion"), Flag(Info(Upgraded), TEXT("vorgAvailable")));
    TestFalse(TEXT("Paid fallback is not a free monster unlock"), Flag(Info(Upgraded), TEXT("vorgUnlocked")));
    FObject Fresh = Fixture(*this); Fresh->RemoveField(TEXT("events")); SetTown(Yard(Fresh, Owner), 5); FBYMSimulation NeverOffered;
    if (!Load(*this, NeverOffered, Fresh)) return false;
    TestTrue(TEXT("Source TH5 never-offered fallback is available"), Flag(Info(NeverOffered), TEXT("vorgAvailable")));
    TestFalse(TEXT("Fallback does not fabricate event completion"), Flag(Info(NeverOffered), TEXT("vorgUnlocked")));
    return true;
}
}
#endif
