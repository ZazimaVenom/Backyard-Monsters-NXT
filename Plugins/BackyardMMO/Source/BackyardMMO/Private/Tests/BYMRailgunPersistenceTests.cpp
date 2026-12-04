#include "BYMSimulation.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "BYMRailgunTestFixture.h"
namespace BYMRailgunTests
{
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMRailgunCadencePersistenceTest,"BackyardMMO.Railgun.AcquireWaitFireAndReloadPreserveSourceCadence",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMRailgunCadencePersistenceTest::RunTest(const FString& Parameters)
{
    FSettingsGuard Guard;auto Save=Armed(*this);if(!Save)return false;const auto Unit=Troop(SavedBattle(Save));const FString Id=String(Unit,TEXT("id"));const double Before=Number(Unit,TEXT("hp"));
    Clock(Save,1);FBYMSimulation S;if(!Load(*this,S,Save))return false;SmallStep(S);
    TestEqual(TEXT("Source search acquires but does not fire in the same tick"),Events(Battle(S),TEXT("railgunFire")),0);
    TestEqual(TEXT("Acquisition alone causes no damage"),UnitHP(S,Id),Before);
    const auto Acquired=StateEntry(S.Serialize());if(!TestTrue(TEXT("Actual source target cache is retained privately"),Acquired.IsValid()))return false;
    TestEqual(TEXT("The visible ground monster is the retained target"),String(Acquired,TEXT("target")),Id);
    TestTrue(TEXT("Source acquisition resets to the thirty tick aim wait"),Number(Acquired,TEXT("fireTicks"))>20.&&Number(Acquired,TEXT("fireTicks"))<=30.);
    TestFalse(TEXT("Private source fire countdown is absent from public snapshots"),S.Snapshot(Owner,Other).Contains(TEXT("fireTicks")));
    Save=S.Serialize();FBYMSimulation Reload;if(!Load(*this,Reload,Save))return false;
    TestEqual(TEXT("Reload retains the source aim frame"),Number(StateEntry(Reload.Serialize()),TEXT("aimFrame")),Number(StateEntry(Save),TEXT("aimFrame")));
    SmallStep(S,6);SmallStep(Reload,6);
    TestEqual(TEXT("The thirty tick acquisition wait is not bypassed"),UnitHP(S,Id),Before);TestEqual(TEXT("Reload cannot shorten the acquisition wait"),UnitHP(Reload,Id),Before);
    SmallStep(S,4);SmallStep(Reload,4);
    TestEqual(TEXT("Exactly one source shot resolves after the aim wait"),UnitHP(S,Id),Before-400.);
    TestEqual(TEXT("Resumed aim wait matches uninterrupted host damage"),UnitHP(Reload,Id),UnitHP(S,Id));
    TestEqual(TEXT("Only one beam is emitted after resumption"),Events(Battle(Reload),TEXT("railgunFire")),1);
    const auto Fired=Reload.Serialize();FBYMSimulation Again;if(!Load(*this,Again,Fired))return false;
    TestEqual(TEXT("Completed one-shot events are not replayed on host reload"),Events(Battle(Again),TEXT("railgunFire")),0);
    SmallStep(Again,60);TestEqual(TEXT("A reloaded shot retains its full source cooldown rather than firing immediately"),UnitHP(Again,Id),Before-400.);
    SmallStep(Again,32);TestEqual(TEXT("The next paid-inventory battle shot follows the original320tick interval"),UnitHP(Again,Id),Before-800.);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMRailgunStrictStateTest,"BackyardMMO.Railgun.PrivateStateRejectsMalformedClockTargetsAndIdentity",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMRailgunStrictStateTest::RunTest(const FString& Parameters)
{
    FSettingsGuard Guard;auto Save=Armed(*this);if(!Save)return false;
    for(const double BadTicks:{-1.,0.,321.,1.5}){const auto Bad=Clone(Save);StateEntry(Bad)->SetNumberField(TEXT("fireTicks"),BadTicks);TestTrue(TEXT("Malformed source fire tick counters are rejected"),Rejected(Bad));}
    for(const double BadAccumulator:{-1.,1./72.,1.}){const auto Bad=Clone(Save);StateEntry(Bad)->SetNumberField(TEXT("accumulator"),BadAccumulator);TestTrue(TEXT("The fractional source tick must stay within one step"),Rejected(Bad));}
    for(const double BadFrame:{-1.,31.,.5}){const auto Bad=Clone(Save);StateEntry(Bad)->SetNumberField(TEXT("aimFrame"),BadFrame);TestTrue(TEXT("Saved directional frame must be a real source index"),Rejected(Bad));}
    {const auto Bad=Clone(Save);StateEntry(Bad)->SetStringField(TEXT("building"),TEXT("primary"));TestTrue(TEXT("A source clock cannot turn a wall into a Railgun"),Rejected(Bad));}
    {const auto Bad=Clone(Save);StateEntry(Bad)->SetNumberField(TEXT("level"),2);TestTrue(TEXT("Clock cannot silently promote the saved building level"),Rejected(Bad));}
    {const auto Bad=Clone(Save);StateEntry(Bad)->SetStringField(TEXT("target"),TEXT("unknown-creature"));TestTrue(TEXT("Clock cannot target an invented creature"),Rejected(Bad));}
    {const auto Bad=Clone(Save);StateEntry(Bad)->SetBoolField(TEXT("hasTargets"),false);TestTrue(TEXT("A false acquisition flag cannot retain a live target"),Rejected(Bad));}
    {const auto Bad=Clone(Save);StateEntry(Bad)->SetStringField(TEXT("target"),TEXT(""));TestTrue(TEXT("A true acquisition flag requires a target identity"),Rejected(Bad));}
    {const auto Bad=Clone(Save),State=Child(SavedBattle(Bad),TEXT("railgunState"));auto Rows=Array(State,TEXT("states"));Rows.Add(Rows[0]);State->SetArrayField(TEXT("states"),Rows);TestTrue(TEXT("Duplicate clocks cannot double the same tower's firing"),Rejected(Bad));}
    {const auto Bad=Clone(Save);Child(SavedBattle(Bad),TEXT("railgunState"))->SetNumberField(TEXT("version"),2);TestTrue(TEXT("Unknown private Railgun schema is not silently accepted"),Rejected(Bad));}
    {const auto Legacy=Clone(Save);SavedBattle(Legacy)->RemoveField(TEXT("railgunState"));FBYMSimulation S;if(!TestTrue(TEXT("A baseline battle with no optional Railgun state still loads"),Load(*this,S,Legacy)))return false;SmallStep(S);TestEqual(TEXT("Legacy restoration starts the authored initial delay, not a free shot"),Events(Battle(S),TEXT("railgunFire")),0);}
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMRailgunRepairPauseTest,"BackyardMMO.Railgun.OngoingRepairCanFireButDestroyedTowerCannot",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMRailgunRepairPauseTest::RunTest(const FString& Parameters)
{
    FSettingsGuard Guard;auto Save=CombatBase(*this,8820);if(!Save)return false;FBYMSimulation Repair;if(!Load(*this,Repair,Save))return false;
    if(!TestTrue(TEXT("Actual owner starts ordinary free Railgun repairs"),Accepted(Repair.Execute(Other,TEXT("repair"),Request(Gun)))))return false;
    Save=Repair.Serialize();FBYMSimulation Combat;if(!Begin(*this,Combat,Save)||!DeployType(*this,Combat,TEXT("C12")))return false;
    Save=Combat.Serialize();const auto U=Troop(SavedBattle(Save));Position(U,44.75,36.75);Clock(Save,1,String(U,TEXT("id")));const FString Id=String(U,TEXT("id"));const double HP=Number(U,TEXT("hp"));
    FBYMSimulation S;if(!Load(*this,S,Save))return false;SmallStep(S);
    TestEqual(TEXT("BTOWER permits an ongoing repair to fire"),Events(Battle(S),TEXT("railgunFire")),1);
    TestTrue(TEXT("The repairing tower still deals health-scaled damage"),UnitHP(S,Id)<HP&&UnitHP(S,Id)>=HP-400.);
    const auto Dead=Clone(Save);Find(Array(Yard(Dead,Other),TEXT("buildings")),Gun)->SetNumberField(TEXT("hp"),0);Find(Array(Yard(Dead,Other),TEXT("buildings")),Gun)->SetBoolField(TEXT("repairing"),false);
    FBYMSimulation Gone;if(!Load(*this,Gone,Dead))return false;SmallStep(Gone,20);TestEqual(TEXT("A destroyed Railgun cannot fire its retained target cache"),Events(Battle(Gone),TEXT("railgunFire")),0);TestEqual(TEXT("Destroyed tower cannot damage an attacker"),UnitHP(Gone,Id),HP);return true;
}
}
#endif
