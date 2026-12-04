#include "BYMSimulation.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "BYMTrapTestFixture.h"
#include "BYMTrapRules.h"

namespace BYMTrapTests
{
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMTrapSourceClockTest,"BackyardMMO.Traps.SourcePollClockAndNextTickDetonation",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMTrapSourceClockTest::RunTest(const FString& Parameters)
{
    BYMTrapRules::FClock ClockState;
    TestTrue(TEXT("An original trap scans immediately on its first native tick"),BYMTrapRules::Tick(ClockState)==BYMTrapRules::EAction::Scan);
    TestEqual(TEXT("The first scan retains nineteen quiet native ticks"),ClockState.ScanTicks,19);
    for(int32 I=0;I<19;++I)TestTrue(TEXT("No early repeated scan inside the twenty-tick interval"),BYMTrapRules::Tick(ClockState)==BYMTrapRules::EAction::None);
    TestTrue(TEXT("The next scan occurs exactly twenty native ticks later"),BYMTrapRules::Tick(ClockState)==BYMTrapRules::EAction::Scan);
    ClockState.bTriggered=true;
    TestTrue(TEXT("Detected targets detonate on the following native tick"),BYMTrapRules::Tick(ClockState)==BYMTrapRules::EAction::Detonate);
    TestFalse(TEXT("Detonation clears its pending trigger instead of replaying"),ClockState.bTriggered);
    TestTrue(TEXT("No repeated detonation without a newly detected target"),BYMTrapRules::Tick(ClockState)!=BYMTrapRules::EAction::Detonate);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMTrapNormalBlastTest,"BackyardMMO.Traps.BoobyRadialGroundDamageAndConsumption",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMTrapNormalBlastTest::RunTest(const FString& Parameters)
{
    FSettingsGuard Guard;FBYMSimulation Before;if(!Begin(*this,Before,CombatBase(*this,24))||!DeployType(*this,Before,TEXT("C10"),3)||!DeployType(*this,Before,TEXT("C14")))return false;
    FObject Save=Before.Serialize();FObject B=SavedBattle(Save);const FObject Centre=Troop(B,TEXT("C10"),0),Middle=Troop(B,TEXT("C10"),1),Boundary=Troop(B,TEXT("C10"),2),Air=Troop(B,TEXT("C14"));
    Position(Centre,40,40);Position(Middle,41.25,40);Position(Boundary,42.5,40);Position(Air,40,40);Clock(Save);
    const FString CentreId=String(Centre,TEXT("id")),MiddleId=String(Middle,TEXT("id")),BoundaryId=String(Boundary,TEXT("id")),AirId=String(Air,TEXT("id"));
    const double CentreHP=Number(Centre,TEXT("hp")),MiddleHP=Number(Middle,TEXT("hp")),BoundaryHP=Number(Boundary,TEXT("hp")),AirHP=Number(Air,TEXT("hp"));
    FBYMSimulation S;if(!Load(*this,S,Save))return false;SmallStep(S);
    TestEqual(TEXT("Booby Trap does its original thousand damage at the anchor"),UnitHP(S,CentreId),CentreHP-1000.);
    TestEqual(TEXT("Original radial falloff does seven hundred fifty damage at twenty-five pixels"),UnitHP(S,MiddleId),MiddleHP-750.);
    TestEqual(TEXT("Strict source radius excludes exactly fifty pixels"),UnitHP(S,BoundaryId),BoundaryHP);
    TestEqual(TEXT("Ordinary Booby Traps do not damage flying creatures"),UnitHP(S,AirId),AirHP);
    TestFalse(TEXT("The detonated trap is consumed immediately"),HasHidden(S));
    TestEqual(TEXT("Trap consumption does not count towards the invasion objective"),Number(Battle(S),TEXT("destructionPercent")),0.);
    TestEqual(TEXT("One source trap creates one public blast event"),Events(Battle(S),TEXT("trapBlast")),1);
    const double After=UnitHP(S,CentreId);for(int32 I=0;I<8;++I)SmallStep(S);
    TestEqual(TEXT("The spent trap cannot repeatedly damage its survivors"),UnitHP(S,CentreId),After);
    TestTrue(TEXT("The original raid can retreat normally"),Accepted(S.Execute(Owner,TEXT("retreat"),TEXT("{}"))));
    TestFalse(TEXT("Consumed trap cannot be restored through free repair"),Accepted(S.Execute(Other,TEXT("repair"),BuildingRequest(Hidden))));
    FBYMSimulation Reload;if(!Load(*this,Reload,S.Serialize()))return false;TestFalse(TEXT("Save/reload does not restore a spent trap"),HasHidden(Reload));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMTrapHeavyTriggerTest,"BackyardMMO.Traps.HeavySelectiveTriggerAndHalfAirSplash",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMTrapHeavyTriggerTest::RunTest(const FString& Parameters)
{
    FSettingsGuard Guard;
    for(const TCHAR* Type:{TEXT("C1"),TEXT("C9"),TEXT("C13"),TEXT("C14"),TEXT("C15")})
    {
        FObject Save=ArmedFixture(*this,117,Type);if(!Save)return false;FBYMSimulation S;if(!Load(*this,S,Save))return false;
        SmallStep(S);TestTrue(FString(TEXT("Heavy Trap ignores non-heavy trigger species "))+Type,HasHidden(S));
    }
    for(const TCHAR* Type:{TEXT("C10"),TEXT("C11"),TEXT("C12")})
    {
        FObject Save=ArmedFixture(*this,117,Type);if(!Save)return false;FBYMSimulation S;if(!Load(*this,S,Save))return false;
        SmallStep(S);TestFalse(FString(TEXT("Heavy Trap recognizes original heavy species "))+Type,HasHidden(S));
    }
    FBYMSimulation Before;if(!Begin(*this,Before,CombatBase(*this,117))||!DeployType(*this,Before,TEXT("C12"),2)||!DeployType(*this,Before,TEXT("C15")))return false;
    FObject Save=Before.Serialize();const FObject B=SavedBattle(Save),Centre=Troop(B,TEXT("C12")),Edge=Troop(B,TEXT("C12"),1),Air=Troop(B,TEXT("C15"));
    Position(Centre,40,40);Position(Edge,42.25,40);Position(Air,40,40);Clock(Save);
    const double CentreHP=Number(Centre,TEXT("hp")),EdgeHP=Number(Edge,TEXT("hp")),AirHP=Number(Air,TEXT("hp"));
    const FString CentreId=String(Centre,TEXT("id")),EdgeId=String(Edge,TEXT("id")),AirId=String(Air,TEXT("id"));
    FBYMSimulation S;if(!Load(*this,S,Save))return false;SmallStep(S);
    TestEqual(TEXT("Heavy Trap uses original ten thousand center damage"),UnitHP(S,CentreId),FMath::Max(0.,CentreHP-10000.));
    TestEqual(TEXT("Heavy Trap retains its ninety-pixel radial falloff"),UnitHP(S,EdgeId),FMath::Max(0.,EdgeHP-7500.));
    TestEqual(TEXT("Heavy Trap splashes flying attackers at half damage"),UnitHP(S,AirId),AirHP-5000.);
    TestFalse(TEXT("Heavy Trap is consumed after its one blast"),HasHidden(S));return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMTrapPendingPersistenceTest,"BackyardMMO.Traps.PendingNextTickSaveReloadAndStrictState",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMTrapPendingPersistenceTest::RunTest(const FString& Parameters)
{
    FSettingsGuard Guard;FObject Save=ArmedFixture(*this);if(!Save)return false;Clock(Save,2,false,0.);FBYMSimulation S;if(!Load(*this,S,Save))return false;
    const FString Unit=String(Troop(SavedBattle(Save)),TEXT("id"));const double InitialHP=Number(Troop(SavedBattle(Save)),TEXT("hp"));
    SmallStep(S);Save=S.Serialize();const FObject Pending=ClockEntry(Save);
    TestTrue(TEXT("Third native tick detects a target but does not detonate in that same tick"),Flag(Pending,TEXT("triggered")));
    TestTrue(TEXT("Pending trap still exists until its next native tick"),HasHidden(S));TestEqual(TEXT("Pending activation has not dealt early damage"),UnitHP(S,Unit),InitialHP);
    TestFalse(TEXT("An armed pending clock remains private on the wire"),S.Snapshot(Owner,Other).Contains(TEXT("trapState")));
    {
        const auto Escaped=Clone(Save);Position(Troop(SavedBattle(Escaped)),30,30);FBYMSimulation Whiff;if(!Load(*this,Whiff,Escaped))return false;SmallStep(Whiff);
        TestFalse(TEXT("A pending trap still consumes itself when its triggering monster escapes before the blast"),HasHidden(Whiff));
        TestEqual(TEXT("Escaping beyond the radius avoids delayed blast damage"),UnitHP(Whiff,Unit),InitialHP);
        TestEqual(TEXT("A whiff still publishes exactly one completed blast"),Events(Battle(Whiff),TEXT("trapBlast")),1);
        for(const auto& V:Array(Battle(Whiff),TEXT("events")))if(String(V->AsObject(),TEXT("kind"))==TEXT("trapBlast"))
        {TestFalse(TEXT("An empty blast does not invent a scorch mark"),Flag(V->AsObject(),TEXT("scorch")));TestEqual(TEXT("An empty blast does not invent casualties"),Number(V->AsObject(),TEXT("killed")),0.);}
        FBYMSimulation WhiffReload;if(!Load(*this,WhiffReload,Whiff.Serialize()))return false;TestFalse(TEXT("Reload cannot restore a trap after an empty blast"),HasHidden(WhiffReload));
    }
    FBYMSimulation Reload;if(!Load(*this,Reload,Save))return false;SmallStep(S);SmallStep(Reload);
    TestEqual(TEXT("Resumed next-tick blast matches uninterrupted damage"),UnitHP(Reload,Unit),UnitHP(S,Unit));
    TestEqual(TEXT("Exactly one source-strength blast happened after resumption"),UnitHP(Reload,Unit),InitialHP-1000.);
    TestFalse(TEXT("Reloaded pending trap is consumed once"),HasHidden(Reload));
    FBYMSimulation Twice;if(!Load(*this,Twice,Reload.Serialize()))return false;SmallStep(Twice);TestEqual(TEXT("A second reload cannot replay consumed damage"),UnitHP(Twice,Unit),UnitHP(Reload,Unit));
    const FObject RestoredVisual=First(Array(Battle(Twice),TEXT("trapBlasts")));
    TestTrue(TEXT("Reloaded blast history explicitly suppresses replayed audio and giblets"),Flag(RestoredVisual,TEXT("restored")));
    for(const double InvalidAge:{-1.,7201.})
    {const auto Bad=Clone(Reload.Serialize());First(Array(SavedBattle(Bad),TEXT("trapBlasts")))->SetNumberField(TEXT("age"),InvalidAge);TestTrue(TEXT("Malformed persisted blast age is rejected"),Rejected(Bad));}
    for(const int32 Invalid:{-1,20,1000})
    {const auto Bad=Clone(Save);ClockEntry(Bad)->SetNumberField(TEXT("scanTicks"),Invalid);TestTrue(TEXT("Host rejects an invalid native trap poll counter"),Rejected(Bad));}
    {const auto Bad=Clone(Save);ClockEntry(Bad)->SetNumberField(TEXT("scanTicks"),0);TestTrue(TEXT("A pending trigger must retain its genuine post-scan phase"),Rejected(Bad));}
    {const auto Bad=Clone(Save);ClockEntry(Bad)->SetStringField(TEXT("building"),TEXT("town"));TestTrue(TEXT("Private clock cannot refer to a non-trap building"),Rejected(Bad));}
    {const auto Bad=Clone(Save);ClockEntry(Bad)->SetStringField(TEXT("building"),TEXT("missing-trap"));TestTrue(TEXT("Private clock cannot invent a missing trap"),Rejected(Bad));}
    {const auto Bad=Clone(Save);const auto Trap=Child(SavedBattle(Bad),TEXT("trapState"));Trap->SetNumberField(TEXT("accumulator"),1./72.);TestTrue(TEXT("An out-of-range fractional native clock is rejected"),Rejected(Bad));}
    {const auto Bad=Clone(Save);const auto Trap=Child(SavedBattle(Bad),TEXT("trapState"));FArray A=Array(Trap,TEXT("states"));A.Add(A[0]);Trap->SetArrayField(TEXT("states"),A);TestTrue(TEXT("Duplicate trap clocks cannot double a blast"),Rejected(Bad));}
    {const auto Legacy=Clone(Save);SavedBattle(Legacy)->RemoveField(TEXT("trapState"));FBYMSimulation Old;TestTrue(TEXT("Existing schema-five battles without trap-state extension remain loadable"),Load(*this,Old,Legacy));}
    return true;
}
}
#endif
