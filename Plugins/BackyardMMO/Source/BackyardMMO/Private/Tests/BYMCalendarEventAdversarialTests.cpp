#include "BYMSimulation.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "BYMTrapTestFixture.h"
#include "../BYMEventCalendar.h"

namespace BYMCalendarEventAdversarial
{
using namespace BYMTrapTests;
struct FEventGuard : BYMTrapTests::FSettingsGuard
{
    const bool Enabled = S->bCreatureCarnageEnabled;
    const int32 Weekday = S->CreatureCarnageStartWeekday, Hour = S->CreatureCarnageStartHour, Days = S->CreatureCarnageDurationDays;
    FEventGuard() { S->bCreatureCarnageEnabled = true; S->CreatureCarnageStartWeekday = 0; S->CreatureCarnageStartHour = 0; S->CreatureCarnageDurationDays = 6; }
    ~FEventGuard() { S->bCreatureCarnageEnabled = Enabled; S->CreatureCarnageStartWeekday = Weekday; S->CreatureCarnageStartHour = Hour; S->CreatureCarnageDurationDays = Days; }
};
bool RecentCalendar(FAutomationTestBase& Test, FEventGuard& Guard, int32 DurationDays)
{
    std::tm Local{};
    if (!Test.TestTrue(TEXT("The host local time is available for the boundary fixture"), BYMEventCalendar::LocalTime(std::time(nullptr), Local))) return false;
    // Start in the previous local hour, so a one-day boundary and repair+1s
    // remain within the existing saved-economy future-clock integrity limit.
    Guard.S->CreatureCarnageStartWeekday = ((Local.tm_wday + 6) % 7 + (Local.tm_hour == 0 ? 6 : 0)) % 7;
    Guard.S->CreatureCarnageStartHour = (Local.tm_hour + 23) % 24;
    Guard.S->CreatureCarnageDurationDays = DurationDays;
    return true;
}
FObject Info(FBYMSimulation& Sim, const FString& Id = Owner)
{ return Child(Decode(Sim.Execute(Id, TEXT("eventInfo"), TEXT("{}"))), TEXT("events")); }
FObject Selection(FBYMSimulation& Sim, const FString& Id = Owner)
{
    const FObject Information = Info(Sim, Id);
    const FArray Entries = Array(Information, TEXT("entries"));
    if (Entries.IsEmpty()) return nullptr;
    const FObject Entry = Entries[0]->AsObject(), P = Obj();
    P->SetStringField(TEXT("event"), TEXT("creatureCarnage"));
    for (const TCHAR* K : {TEXT("stage"), TEXT("generation"), TEXT("runStart")}) P->SetNumberField(K, Number(Entry, K));
    P->SetStringField(TEXT("target"), String(Entry, TEXT("target"))); P->SetNumberField(TEXT("acceptedShieldUntil"), 0);
    return P;
}
bool Prepare(FAutomationTestBase& Test, FBYMSimulation& Sim)
{
    FObject Save = Homes(Test, 3); if (!Save) return false;
    for (const FString& Id : {Owner, Other})
    {
        FObject Y = Yard(Save, Id); FArray B = Array(Y, TEXT("buildings"));
        B.Add(MakeShared<FJsonValueObject>(Building(TEXT("event-adversarial-map"), 11, 80, 70, 5000)));
        Y->SetArrayField(TEXT("buildings"), B); Child(Y, TEXT("army"))->SetNumberField(TEXT("C1"), 10);
    }
    if (!Load(Test, Sim, Save)) return false;
    const UBYMSettings* Settings = GetDefault<UBYMSettings>();
    const auto Window = BYMEventCalendar::Resolve(Number(OwnSnapshot(Sim), TEXT("now")), Settings->bCreatureCarnageEnabled, Settings->CreatureCarnageStartWeekday, Settings->CreatureCarnageStartHour, Settings->CreatureCarnageDurationDays);
    if (!Test.TestTrue(TEXT("Host calendar resolves a real local weekly window"), Window.Valid)) return false;
    Sim.Tick(Window.Start + 60., 0.f);
    return Test.TestTrue(TEXT("Eligible player receives a live source event"), Flag(Info(Sim), TEXT("canParticipate")));
}
bool Command(FBYMSimulation& Sim, const TCHAR* Operation, const FObject& P, const FString& Id = Owner)
{ return P && Accepted(Sim.Execute(Id, Operation, Encode(P))); }
FObject SavedProgress(const FObject& Save, const FString& Id = Owner)
{
    for (const auto& Value : Array(Child(Save, TEXT("events")), TEXT("owners")))
        if (String(Value->AsObject(), TEXT("owner")) == Id) return Value->AsObject();
    return nullptr;
}
FObject SavedCamp(const FObject& Save)
{ return First(Array(SavedProgress(Save), TEXT("camps"))); }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMCalendarEventForeignAuthority, "BackyardMonstersNXT.CalendarEvents.AdversarialForeignTargetsAndYardOperations", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FBYMCalendarEventForeignAuthority::RunTest(const FString& Parameters)
{
    using namespace BYMCalendarEventAdversarial; (void)Parameters; FEventGuard Guard; FBYMSimulation Sim;
    if (!Prepare(*this, Sim)) return false;
    const FObject Mine = Selection(Sim), Theirs = Selection(Sim, Other);
    if (!TestTrue(TEXT("Both accounts have separate first-stage selections"), Mine && Theirs)) return false;
    const FString Target = String(Mine, TEXT("target"));
    TestFalse(TEXT("Personal event identities differ"), Target == String(Theirs, TEXT("target")));
    TestFalse(TEXT("Another account cannot scout a copied private selection"), Command(Sim, TEXT("eventScout"), Mine, Other));
    TestFalse(TEXT("Another account cannot start a copied private invasion"), Command(Sim, TEXT("eventInvade"), Mine, Other));
    if (!TestTrue(TEXT("Owner can scout the legitimate authored yard"), Command(Sim, TEXT("eventScout"), Mine))) return false;
    const FObject OwnView = Child(Decode(Sim.Snapshot(Owner, Target)), TEXT("yard"));
    TestEqual(TEXT("Own scout loads the selected personal event yard"), String(OwnView, TEXT("id")), Target);
    const FObject ForeignView = Child(Decode(Sim.Snapshot(Other, Target)), TEXT("yard"));
    TestEqual(TEXT("Direct foreign snapshot request cannot expose a personal event yard"), String(ForeignView, TEXT("id")), Other);
    TestFalse(TEXT("Public event yard does not expose private progress"), OwnView->HasField(TEXT("events")));
    TestFalse(TEXT("Public ordinary rival yard does not expose private progress"), Child(Decode(Sim.Snapshot(Other, Owner)), TEXT("yard"))->HasField(TEXT("events")));
    FObject Action = Obj(); Action->SetStringField(TEXT("yard"), Target); Action->SetStringField(TEXT("building"), TEXT("source-33"));
    TestFalse(TEXT("Ownership of the event attempt never permits collector withdrawal"), Command(Sim, TEXT("collect"), Action));
    Action->SetNumberField(TEXT("type"), 1); Action->SetNumberField(TEXT("x"), 1); Action->SetNumberField(TEXT("y"), 1);
    TestFalse(TEXT("Personal event ownership never permits construction"), Command(Sim, TEXT("build"), Action));
    TestFalse(TEXT("Synthetic event yard cannot authenticate as an account"), Accepted(Sim.Execute(Target, TEXT("eventInfo"), TEXT("{}"))));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMCalendarEventTypedQuotes, "BackyardMonstersNXT.CalendarEvents.AdversarialMistypedForgedAndReplayedSelection", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FBYMCalendarEventTypedQuotes::RunTest(const FString& Parameters)
{
    using namespace BYMCalendarEventAdversarial; (void)Parameters; FEventGuard Guard; FBYMSimulation Sim;
    if (!Prepare(*this, Sim)) return false; const FObject Good = Selection(Sim); if (!Good) return false;
    const FString BeforeWallet = Encode(Child(Own(Sim), TEXT("resources")));
    for (int32 Case = 0; Case < 8; ++Case)
    {
        const FObject Bad = Clone(Good);
        if (Case == 0) Bad->SetStringField(TEXT("stage"), TEXT("1"));
        if (Case == 1) Bad->SetStringField(TEXT("generation"), TEXT("1"));
        if (Case == 2) Bad->SetStringField(TEXT("runStart"), FString::Printf(TEXT("%.0f"), Number(Good, TEXT("runStart"))));
        if (Case == 3) Bad->SetBoolField(TEXT("stage"), true);
        if (Case == 4) Bad->SetNumberField(TEXT("generation"), 2);
        if (Case == 5) Bad->SetNumberField(TEXT("runStart"), Number(Good, TEXT("runStart")) + 1.);
        if (Case == 6) Bad->SetStringField(TEXT("target"), TEXT("carnage:someone-else:1:1"));
        if (Case == 7) Bad->RemoveField(TEXT("event"));
        TestFalse(TEXT("Mistyped, modified and missing authoritative selection fields are refused"), Command(Sim, TEXT("eventInvade"), Bad));
    }
    TestEqual(TEXT("Rejected payloads never spend or grant resources"), Encode(Child(Own(Sim), TEXT("resources"))), BeforeWallet);
    if (!TestTrue(TEXT("Exact current owner selection starts one invasion"), Command(Sim, TEXT("eventInvade"), Good))) return false;
    TestFalse(TEXT("Repeated selection cannot create a concurrent duplicate invasion"), Command(Sim, TEXT("eventInvade"), Good));
    TestEqual(TEXT("One authoritative battle remains"), Array(Sim.Serialize(), TEXT("battles")).Num(), 1);
    TestEqual(TEXT("Merely starting a battle never awards event progress"), Number(Info(Sim), TEXT("completedStages")), 0.);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMCalendarEventClosedRollback, "BackyardMonstersNXT.CalendarEvents.AdversarialClosedRunCannotReopenAfterClockRollback", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FBYMCalendarEventClosedRollback::RunTest(const FString& Parameters)
{
    using namespace BYMCalendarEventAdversarial; (void)Parameters; FEventGuard Guard; FBYMSimulation Sim;
    if (!RecentCalendar(*this, Guard, 1) || !Prepare(*this, Sim)) return false;
    const FObject Before = Info(Sim), Request = Selection(Sim);
    const double Start = Number(Before, TEXT("start")), End = Number(Before, TEXT("end"));
    if (!TestTrue(TEXT("A legitimate event invasion starts before closure"), Command(Sim, TEXT("eventInvade"), Request))) return false;
    Sim.Tick(End, .1f); Info(Sim);
    TestEqual(TEXT("Host event expiry removes a waiting invasion"), Array(Sim.Serialize(), TEXT("battles")).Num(), 0);
    TestFalse(TEXT("The host's exact end boundary stops participation"), Flag(Info(Sim), TEXT("canParticipate")));
    Sim.Tick(Start + 120., 0.f);
    TestFalse(TEXT("Turning the host clock backwards cannot reopen an observed closed run"), Flag(Info(Sim), TEXT("canParticipate")));
    TestFalse(TEXT("Old exact quote stays invalid after clock rollback"), Command(Sim, TEXT("eventInvade"), Request));
    TestFalse(TEXT("No completed event reward was manufactured"), Flag(Info(Sim), TEXT("vorgUnlocked")));
    FBYMSimulation Reloaded; if (!Load(*this, Reloaded, Sim.Serialize())) return false;
    Reloaded.Tick(Start + 180., 0.f);
    TestFalse(TEXT("Closed-run evidence survives saving and restarting the host"), Flag(Info(Reloaded), TEXT("canParticipate")));
    TestFalse(TEXT("A retained old selection is still rejected after restart"), Command(Reloaded, TEXT("eventInvade"), Request));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMCalendarEventSaveForgery, "BackyardMonstersNXT.CalendarEvents.AdversarialSavedForgeryAndBattleAssociation", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FBYMCalendarEventSaveForgery::RunTest(const FString& Parameters)
{
    using namespace BYMCalendarEventAdversarial; (void)Parameters; FEventGuard Guard; FBYMSimulation Sim;
    if (!Prepare(*this, Sim) || !TestTrue(TEXT("Authenticated owner starts the saved event battle"), Command(Sim, TEXT("eventInvade"), Selection(Sim)))) return false;
    const FObject Original = Sim.Serialize();
    if (!TestTrue(TEXT("The unmodified event save contains progress and a personal camp"), SavedProgress(Original) && SavedCamp(Original))) return false;
    FBYMSimulation RoundTrip; if (!Load(*this, RoundTrip, Clone(Original))) return false;
    TestEqual(TEXT("Unmodified active battle survives save/load"), Array(RoundTrip.Serialize(), TEXT("battles")).Num(), 1);
    for (int32 Case = 0; Case < 14; ++Case)
    {
        const FObject Bad = Clone(Original), Progress = SavedProgress(Bad), Camp = SavedCamp(Bad);
        const FObject State = Child(Camp, TEXT("state")), BattleState = Child(SavedBattle(Bad), TEXT("carnageBattle"));
        if (Case == 0) Child(Bad, TEXT("events"))->SetStringField(TEXT("schema"), TEXT("1"));
        if (Case == 1) Progress->SetStringField(TEXT("completed"), TEXT("0"));
        if (Case == 2) Progress->SetStringField(TEXT("closed"), TEXT("false"));
        if (Case == 3) Progress->SetBoolField(TEXT("vorgUnlocked"), true);
        if (Case == 4) Progress->SetNumberField(TEXT("completed"), 10);
        if (Case == 5) Camp->SetNumberField(TEXT("generation"), 2);
        if (Case == 6) First(Array(State, TEXT("buildings")))->SetStringField(TEXT("hp"), TEXT("1"));
        if (Case == 7) First(Array(State, TEXT("buildings")))->SetStringField(TEXT("id"), TEXT("forged-building"));
        if (Case == 8) Child(State, TEXT("resources"))->SetNumberField(TEXT("twigs"), 999999999);
        if (Case == 9) BattleState->SetStringField(TEXT("runStart"), FString::Printf(TEXT("%.0f"), Number(BattleState, TEXT("runStart"))));
        if (Case == 10) BattleState->SetNumberField(TEXT("runEnd"), Number(BattleState, TEXT("runEnd")) + 1.);
        if (Case == 11) SavedBattle(Bad)->RemoveField(TEXT("carnageBattle"));
        if (Case == 12) SavedBattle(Bad)->SetStringField(TEXT("attacker"), Other);
        if (Case == 13) BattleState->SetObjectField(TEXT("loot"), Obj());
        TestTrue(FString::Printf(TEXT("Forged saved event case %d is rejected with a load error"), Case), Rejected(Bad));
    }
    TestEqual(TEXT("Rejecting copied saves never changes the running source battle"), Array(Sim.Serialize(), TEXT("battles")).Num(), 1);
    TestFalse(TEXT("Rejecting copied saves never grants Vorg"), Flag(Info(Sim), TEXT("vorgUnlocked")));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMCalendarEventRepairGeneration, "BackyardMonstersNXT.CalendarEvents.AdversarialRepairInvalidatesQuotesWithoutRegeneratingLoot", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FBYMCalendarEventRepairGeneration::RunTest(const FString& Parameters)
{
    using namespace BYMCalendarEventAdversarial; (void)Parameters; FEventGuard Guard; FBYMSimulation Sim;
    if (!RecentCalendar(*this, Guard, 6) || !Prepare(*this, Sim)) return false;
    const FObject OriginalSelection = Selection(Sim);
    if (!TestTrue(TEXT("A real first attempt establishes its repair clock"), Command(Sim, TEXT("eventInvade"), OriginalSelection))) return false;
    if (!TestTrue(TEXT("Player can end the attempt without advancing a stage"), Accepted(Sim.Execute(Owner, TEXT("retreat"), TEXT("{}"))))) return false;
    const FObject Save = Sim.Serialize(), Camp = SavedCamp(Save), State = Child(Camp, TEXT("state"));
    if (!TestTrue(TEXT("Ended attempt retains its mutable authored camp"), Camp && State)) return false;
    const double FirstAttackAt = Number(Camp, TEXT("firstAttackAt"));
    const FObject BuildingState = First(Array(State, TEXT("buildings")));
    const FString BuildingId = String(BuildingState, TEXT("id")); const double OriginalHP = Number(BuildingState, TEXT("hp"));
    BuildingState->SetNumberField(TEXT("hp"), OriginalHP / 2.);
    const FObject Resources = Child(State, TEXT("resources"));
    const double RemainingTwigs = Number(Resources, TEXT("twigs")) / 2.; Resources->SetNumberField(TEXT("twigs"), RemainingTwigs);
    FBYMSimulation Damaged; if (!Load(*this, Damaged, Save)) return false;
    Damaged.Tick(FirstAttackAt + 86399., 0.f);
    if (!TestTrue(TEXT("The current quote remains valid before the 24-hour repair boundary"), Command(Damaged, TEXT("eventScout"), OriginalSelection))) return false;
    FObject BeforeCamp = SavedCamp(Damaged.Serialize());
    TestEqual(TEXT("Damage persists until the exact repair boundary"), Number(Find(Array(Child(BeforeCamp, TEXT("state")), TEXT("buildings")), BuildingId), TEXT("hp")), OriginalHP / 2.);
    Damaged.Tick(FirstAttackAt + 86400., 0.f);
    TestFalse(TEXT("An old generation cannot scout the repaired yard"), Command(Damaged, TEXT("eventScout"), OriginalSelection));
    const FObject NewSelection = Selection(Damaged);
    TestEqual(TEXT("Repair increments the authoritative camp generation once"), Number(NewSelection, TEXT("generation")), Number(OriginalSelection, TEXT("generation")) + 1.);
    TestFalse(TEXT("An old generation also cannot invade the repaired yard"), Command(Damaged, TEXT("eventInvade"), OriginalSelection));
    if (!TestTrue(TEXT("The refreshed exact selection can scout"), Command(Damaged, TEXT("eventScout"), NewSelection))) return false;
    const FObject RepairedSave = Damaged.Serialize(), RepairedCamp = SavedCamp(RepairedSave), RepairedState = Child(RepairedCamp, TEXT("state"));
    TestEqual(TEXT("Original source building health is restored"), Number(Find(Array(RepairedState, TEXT("buildings")), BuildingId), TEXT("hp")), OriginalHP);
    TestEqual(TEXT("Repair does not regenerate depleted event loot"), Number(Child(RepairedState, TEXT("resources")), TEXT("twigs")), RemainingTwigs);
    TestEqual(TEXT("A repaired camp waits for its next actual attack to restart the repair clock"), Number(RepairedCamp, TEXT("firstAttackAt")), 0.);
    TestEqual(TEXT("Repair never awards stage completion"), Number(Info(Damaged), TEXT("completedStages")), 0.);
    FBYMSimulation Reloaded; if (!Load(*this, Reloaded, RepairedSave)) return false;
    Reloaded.Tick(FirstAttackAt + 86401., 0.f);
    TestEqual(TEXT("The repaired generation survives host restart"), Number(Selection(Reloaded), TEXT("generation")), Number(NewSelection, TEXT("generation")));
    return true;
}
#endif
