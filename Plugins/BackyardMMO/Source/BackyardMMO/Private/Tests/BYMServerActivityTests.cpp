#include "BYMSimulation.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "BYMRailgunTestFixture.h"
namespace BYMServerActivityTests
{
using namespace BYMRailgunTests;

bool ContainsMessage(const TArray<FBYMServerActivity>& Events, const FString& Needle)
{
    for (const FBYMServerActivity& Event : Events) if (Event.Message.Contains(Needle)) return true;
    return false;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMServerActivitySuccessTest,"BackyardMMO.ServerActivity.OnlyCommittedGameplayActionsAndNoPublicState",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMServerActivitySuccessTest::RunTest(const FString& Parameters)
{
    BYMRailgunTests::FSettingsGuard Guard; FBYMSimulation S; FString Error;
    if (!Load(*this,S,nullptr) || !S.AddPlayer(Owner,TEXT("Activity Player"),Error)) return false;
    TArray<FBYMServerActivity> Events; S.DrainServerActivity(Events);
    TestEqual(TEXT("Initialization and yard creation do not synthesize gameplay events"),Events.Num(),0);
    TestTrue(TEXT("Read-only inspection succeeds"),Accepted(S.Execute(Owner,TEXT("inspect"),TEXT("{\"target\":\"lab-fighter\"}"))));
    TestFalse(TEXT("Invalid construction fails"),Accepted(S.Execute(Owner,TEXT("build"),TEXT("{\"type\":99999,\"x\":1,\"y\":1}"))));
    TestFalse(TEXT("Unknown request fails"),Accepted(S.Execute(Owner,TEXT("password-secret-unknown"),TEXT("{}"))));
    S.DrainServerActivity(Events); TestEqual(TEXT("Inspection and failures never enter the activity feed"),Events.Num(),0);
    TestTrue(TEXT("Normal collection succeeds"),Accepted(S.Execute(Owner,TEXT("collect"),TEXT("{}"))));
    const FString SavedBefore=Encode(S.Serialize()),PublicBefore=S.Snapshot(Owner,Owner);
    S.DrainServerActivity(Events);
    if(!TestEqual(TEXT("One accepted mutating action produces one observation"),Events.Num(),1))return false;
    TestEqual(TEXT("Human activity category"),Events[0].Category,FString(TEXT("players")));
    TestEqual(TEXT("Safe display actor, not a session key"),Events[0].Actor,FString(TEXT("Activity Player")));
    TestTrue(TEXT("Useful successful action details"),Events[0].Message.Contains(TEXT("Resources collected")));
    TestTrue(TEXT("Finite authoritative timestamp"),FMath::IsFinite(Events[0].Time)&&Events[0].Time>0);
    TestEqual(TEXT("Draining never mutates the world save"),Encode(S.Serialize()),SavedBefore);
    TestEqual(TEXT("Admin queue never enters public gameplay snapshots"),S.Snapshot(Owner,Owner),PublicBefore);
    TestFalse(TEXT("Activity details are absent from world persistence"),SavedBefore.Contains(TEXT("Resources collected")));
    TestFalse(TEXT("Activity details are absent from network snapshot"),PublicBefore.Contains(TEXT("Resources collected")));
    S.DrainServerActivity(Events);TestEqual(TEXT("Drain consumes events exactly once"),Events.Num(),0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMServerActivityBoundTest,"BackyardMMO.ServerActivity.BoundedPrivateQueueSanitizationAndRestart",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMServerActivityBoundTest::RunTest(const FString& Parameters)
{
    BYMRailgunTests::FSettingsGuard Guard;FBYMSimulation S;FString Error;
    if(!Load(*this,S,nullptr)||!S.AddPlayer(Owner,TEXT("Activity\nForged\tHost"),Error))return false;
    for(int32 Index=0;Index<600;++Index)
        if(!Accepted(S.Execute(Owner,TEXT("collect"),TEXT("{}"))))return false;
    const auto Save=S.Serialize();TArray<FBYMServerActivity> Events;S.DrainServerActivity(Events);
    TestEqual(TEXT("Undrained monitoring retains only the newest512 events"),Events.Num(),512);
    for(const FBYMServerActivity& Event:Events)
    {
        TestFalse(TEXT("Actor cannot inject another console line"),Event.Actor.Contains(TEXT("\n"))||Event.Actor.Contains(TEXT("\t")));
        TestTrue(TEXT("Bounded actor/message text"),Event.Actor.Len()<=80&&Event.Message.Len()<=320);
    }
    TestTrue(TEXT("Another success is observed after a full queue"),Accepted(S.Execute(Owner,TEXT("collect"),TEXT("{}"))));
    if(!Load(*this,S,Save))return false;S.DrainServerActivity(Events);
    TestEqual(TEXT("Reload discards every previous transient event"),Events.Num(),0);
    TestEqual(TEXT("Reload preserves the gameplay account yard"),S.HasYard(Owner),true);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMServerActivityLifecycleTest,"BackyardMMO.ServerActivity.PaidConstructionAndHatchingCompletions",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMServerActivityLifecycleTest::RunTest(const FString& Parameters)
{
    BYMRailgunTests::FSettingsGuard Guard;const auto Save=Homes(*this,5);FBYMSimulation S;
    if(!Save||!Load(*this,S,Save))return false;
    TestTrue(TEXT("Real paid Railgun work starts"),Accepted(S.Execute(Owner,TEXT("build"),BuildRequest(1,1))));
    TArray<FBYMServerActivity> Events;S.DrainServerActivity(Events);
    TestTrue(TEXT("Construction acceptance is visible"),ContainsMessage(Events,TEXT("Construction:")));
    TestFalse(TEXT("Queued building is not reported complete early"),ContainsMessage(Events,TEXT("Construction completed")));
    Elapse(S,700.);S.DrainServerActivity(Events);
    TestTrue(TEXT("Actual worker completion is visible"),ContainsMessage(Events,TEXT("Construction completed: Railgun level 1")));
    S.DrainServerActivity(Events);TestEqual(TEXT("Completion is not replayed by monitoring"),Events.Num(),0);
    TestTrue(TEXT("Paid normal Hatchery order accepted"),Accepted(S.Execute(Owner,TEXT("train"),TEXT("{\"type\":\"C1\",\"count\":2}"))));
    S.DrainServerActivity(Events);TestTrue(TEXT("Hatching order visible"),ContainsMessage(Events,TEXT("Hatching ordered")));
    Elapse(S,1000.);S.DrainServerActivity(Events);
    TestTrue(TEXT("Hatchery arrival into ready army is visible"),ContainsMessage(Events,TEXT("Hatched")));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMServerActivityBattleTest,"BackyardMMO.ServerActivity.LiveBattleCountAndAutonomousOutcome",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMServerActivityBattleTest::RunTest(const FString& Parameters)
{
    BYMRailgunTests::FSettingsGuard Guard;FBYMSimulation S;
    if(!Begin(*this,S,CombatBase(*this)))return false;
    TArray<FBYMServerActivity> Events;S.DrainServerActivity(Events);
    TestEqual(TEXT("The current invasion is counted"),S.GetActiveBattleCount(),1);
    TestTrue(TEXT("A real invasion start is observed"),ContainsMessage(Events,TEXT("Invasion started against")));
    TestTrue(TEXT("Start includes the defending name"),ContainsMessage(Events,Other));
    TestFalse(TEXT("Duplicate invasion is rejected"),Accepted(S.Execute(Owner,TEXT("invade"),TEXT("{\"target\":\"lab-defender\"}"))));
    S.DrainServerActivity(Events);TestEqual(TEXT("Rejected duplicate creates no fake start"),Events.Num(),0);
    const double Now=Number(OwnSnapshot(S),TEXT("now"));S.Tick(Now+301.,.1f);S.DrainServerActivity(Events);
    TestEqual(TEXT("Autonomously finished battle is removed from live count"),S.GetActiveBattleCount(),0);
    TestTrue(TEXT("Timeout reports actual outcome without another player command"),ContainsMessage(Events,TEXT("Invasion ended without combat")));
    TestTrue(TEXT("The terminal reason is visible"),ContainsMessage(Events,TEXT("Invasion timer expired")));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMServerActivityBotTest,"BackyardMMO.ServerActivity.RivalCountsAndFiveSecondAggregation",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMServerActivityBotTest::RunTest(const FString& Parameters)
{
    BYMRailgunTests::FSettingsGuard Guard;Guard.S->RivalBotCount=4;FBYMSimulation S;if(!Load(*this,S,nullptr))return false;
    TestEqual(TEXT("Loaded configured rivals are counted separately"),S.GetActiveRivalCount(),4);
    Guard.S->RivalBotCount=2;TestEqual(TEXT("Inactive retired rivals are not counted"),S.GetActiveRivalCount(),2);
    Guard.S->RivalBotCount=8;TestEqual(TEXT("A setting increase cannot invent unloaded rivals"),S.GetActiveRivalCount(),4);Guard.S->RivalBotCount=4;
    for(int32 Index=0;Index<200;++Index)if(!Accepted(S.Execute(TEXT("bot-000001"),TEXT("collect"),TEXT("{}"))))return false;
    TArray<FBYMServerActivity> Events;S.DrainServerActivity(Events);
    TestEqual(TEXT("Bot actions accumulate instead of spamming each drain"),Events.Num(),0);
    const double Now=Number(Decode(S.Snapshot(TEXT("bot-000001"),TEXT("bot-000001"))),TEXT("now"));
    S.Tick(Now+4.,0.f);S.DrainServerActivity(Events);TestEqual(TEXT("No early bot flush"),Events.Num(),0);
    S.Tick(Now+5.,0.f);S.DrainServerActivity(Events);
    if(!TestEqual(TEXT("One bounded summary for200 rival actions"),Events.Num(),1))return false;
    TestEqual(TEXT("Rivals have their own filter category"),Events[0].Category,FString(TEXT("bots")));
    TestTrue(TEXT("Summary reports actual count"),Events[0].Message.Contains(TEXT("200 actions")));
    S.DrainServerActivity(Events);TestEqual(TEXT("Summary is consumed once"),Events.Num(),0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMServerActivityHumanDefenseTest,"BackyardMMO.ServerActivity.BotAttackOnHumanRemainsIndividuallyVisible",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMServerActivityHumanDefenseTest::RunTest(const FString& Parameters)
{
    BYMRailgunTests::FSettingsGuard Guard;Guard.S->RivalBotCount=1;FBYMSimulation Seed;FString Error;
    if(!Load(*this,Seed,nullptr)||!Seed.AddPlayer(Owner,TEXT("Defending player"),Error))return false;
    const auto Save=Seed.Serialize();Child(Yard(Save,TEXT("bot-000001")),TEXT("army"))->SetNumberField(TEXT("C1"),10);
    FBYMSimulation S;if(!Load(*this,S,Save))return false;
    if(!TestTrue(TEXT("Rival starts an ordinary valid invasion of a human"),Accepted(S.Execute(TEXT("bot-000001"),TEXT("invade"),TEXT("{\"target\":\"lab-fighter\"}")))))return false;
    TArray<FBYMServerActivity> Events;S.DrainServerActivity(Events);
    if(!TestEqual(TEXT("Human defense start bypasses rival-only aggregation"),Events.Num(),1))return false;
    TestEqual(TEXT("Human-involved event is in player activity"),Events[0].Category,FString(TEXT("players")));
    TestTrue(TEXT("Human defender name is retained"),Events[0].Message.Contains(TEXT("Defending player")));
    const double Now=Number(Decode(S.Snapshot(Owner,Owner)),TEXT("now"));S.Tick(Now+301.,.1f);S.DrainServerActivity(Events);
    TestTrue(TEXT("Bot-on-human timeout outcome is individually visible"),ContainsMessage(Events,TEXT("Invasion ended without combat")));
    for(const auto& Event:Events)if(Event.Message.Contains(TEXT("Invasion ended")))TestEqual(TEXT("End remains player category"),Event.Category,FString(TEXT("players")));
    return true;
}
}
#endif
