#include "BYMSimulation.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "BYMTrapTestFixture.h"

namespace BYMTrapTests
{
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMTrapConstructionTest,"BackyardMMO.Traps.SourceCostsTownHallQuantityAndSingleLevel",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMTrapConstructionTest::RunTest(const FString& Parameters)
{
    FSettingsGuard Guard;FObject Save=Homes(*this,1);if(!Save)return false;FBYMSimulation S;if(!Load(*this,S,Save))return false;
    TestFalse(TEXT("Booby Traps are locked below original Town Hall two"),Accepted(S.Execute(Owner,TEXT("build"),BuildRequest(24,1,1))));
    Save=S.Serialize();SetTown(Yard(Save,Owner),2);FBYMSimulation Ready;if(!Load(*this,Ready,Save))return false;
    const double Twigs=Number(Child(Own(Ready),TEXT("resources")),TEXT("twigs")),Pebbles=Number(Child(Own(Ready),TEXT("resources")),TEXT("pebbles")),Putty=Number(Child(Own(Ready),TEXT("resources")),TEXT("putty"));
    const FString BuildReply=Ready.Execute(Owner,TEXT("build"),BuildRequest(24,1,1));
    if(!TestTrue(TEXT("Booby Trap has a real construction command: ")+BuildReply,Accepted(BuildReply)))return false;
    const FObject Started=TypeBuilding(Own(Ready),24);if(!TestTrue(TEXT("Started trap is in owner yard"),Started.IsValid()))return false;
    TestEqual(TEXT("Booby Trap costs one thousand Twigs"),Number(Child(Own(Ready),TEXT("resources")),TEXT("twigs")),Twigs-1000.);
    TestEqual(TEXT("Booby Trap costs one thousand Pebbles"),Number(Child(Own(Ready),TEXT("resources")),TEXT("pebbles")),Pebbles-1000.);
    TestEqual(TEXT("Booby Trap costs one thousand Putty"),Number(Child(Own(Ready),TEXT("resources")),TEXT("putty")),Putty-1000.);
    TestEqual(TEXT("Trap keeps original five seconds of construction work"),Number(Started,TEXT("workRemaining")),5.);
    TestEqual(TEXT("Trap does not appear completed before worker construction"),Number(Started,TEXT("level")),0.);
    Elapse(Ready,120);
    for(int32 Index=1;Index<8;++Index)if(!FinishBuild(*this,Ready,24,1,Index+1))return false;
    TestEqual(TEXT("Adjacent one-cell traps can fill the eight allowed Town Hall two slots"),CountType(Own(Ready),24),8);
    TestFalse(TEXT("Ninth Booby Trap is rejected by the original quantity limit"),Accepted(Ready.Execute(Owner,TEXT("build"),BuildRequest(24,1,9))));
    TestFalse(TEXT("Heavy Traps remain locked at Town Hall two"),Accepted(Ready.Execute(Owner,TEXT("build"),BuildRequest(117,3,1))));
    TestFalse(TEXT("A completed trap has no invented upgrade level"),Accepted(Ready.Execute(Owner,TEXT("upgrade"),BuildingRequest(String(TypeBuilding(Own(Ready),24),TEXT("id"))))));
    Save=Ready.Serialize();SetTown(Yard(Save,Owner),4);FBYMSimulation Heavy;if(!Load(*this,Heavy,Save))return false;
    const FObject Before=Clone(Child(Own(Heavy),TEXT("resources")));
    for(int32 Index=0;Index<4;++Index)if(!FinishBuild(*this,Heavy,117,3,Index+1))return false;
    for(const TCHAR* Resource:{TEXT("twigs"),TEXT("pebbles"),TEXT("putty")})
        TestEqual(TEXT("Heavy Trap source price is fifty thousand of each resource"),Number(Child(Own(Heavy),TEXT("resources")),Resource),Number(Before,Resource)-200000.);
    TestEqual(TEXT("Town Hall four permits exactly four Heavy Traps"),CountType(Own(Heavy),117),4);
    TestFalse(TEXT("Fifth Heavy Trap is rejected"),Accepted(Heavy.Execute(Owner,TEXT("build"),BuildRequest(117,3,5))));
    const auto Info=Child(TypeBuilding(Own(Heavy),117),TEXT("trap"));
    TestTrue(TEXT("Owner sees source single-use description"),Flag(Info,TEXT("singleUse")));TestEqual(TEXT("Owner sees genuine Heavy Trap damage"),Number(Info,TEXT("damage")),10000.);
    TestEqual(TEXT("Owner sees the armed state"),String(Info,TEXT("state")),FString(TEXT("armed")));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMTrapPrivacyTest,"BackyardMMO.Traps.OwnerVisibilityAndHostileSnapshotPrivacy",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMTrapPrivacyTest::RunTest(const FString& Parameters)
{
    FSettingsGuard Guard;FObject Save=CombatBase(*this);FBYMSimulation S;if(!Save||!Load(*this,S,Save))return false;
    TestTrue(TEXT("The yard owner can see its armed trap"),Find(Array(Own(S,Other),TEXT("buildings")),Hidden).IsValid());
    const FString Scouted=S.Snapshot(Owner,Other);TestFalse(TEXT("Scouting cannot leak hidden trap identity anywhere in the response"),Scouted.Contains(Hidden));
    TestFalse(TEXT("Scouting cannot leak private trigger state"),Scouted.Contains(TEXT("trapState")));
    if(!TestTrue(TEXT("The real invasion starts"),Accepted(S.Execute(Owner,TEXT("invade"),TEXT("{\"target\":\"lab-defender\"}"))))||!DeployType(*this,S,TEXT("C10")))return false;
    TestFalse(TEXT("Active attacker snapshot does not disclose still-hidden traps"),S.Snapshot(Owner,Other).Contains(Hidden));
    TestEqual(TEXT("Trap is excluded from victory building count"),Number(Battle(S),TEXT("initialBuildings")),4.);
    TestFalse(TEXT("Players cannot remotely trigger a hidden trap"),Accepted(S.Execute(Owner,TEXT("triggerTrap"),BuildingRequest(Hidden))));
    TestFalse(TEXT("Players cannot repair someone else's hidden trap"),Accepted(S.Execute(Owner,TEXT("repair"),BuildingRequest(Hidden))));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMTrapDeploymentPrivacyTest,"BackyardMMO.Traps.HiddenTrapsDoNotBlockDeploymentOrLeakRestoredTarget",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMTrapDeploymentPrivacyTest::RunTest(const FString& Parameters)
{
    FSettingsGuard Guard;FObject Save=CombatBase(*this);if(!Save)return false;
    const auto Trap=TypeBuilding(Yard(Save,Other),24);Trap->SetNumberField(TEXT("x"),123);Trap->SetNumberField(TEXT("y"),23);
    FBYMSimulation S;if(!Begin(*this,S,Save))return false;
    if(!TestTrue(TEXT("A hidden trap does not block legal deployment at its exact position"),Accepted(S.Execute(Owner,TEXT("deploy"),TEXT("{\"type\":\"C10\",\"count\":1,\"x\":123,\"y\":23}")))))return false;
    TestFalse(TEXT("Deploying onto a hidden one-cell trap does not reveal its identity"),S.Snapshot(Owner,Other).Contains(Hidden));
    Save=S.Serialize();const auto Unit=Troop(SavedBattle(Save));Unit->SetStringField(TEXT("target"),Hidden);
    FBYMSimulation Reload;if(!Load(*this,Reload,Save))return false;
    TestTrue(TEXT("A legacy troop reference to a hidden trap is cleared on host reload"),String(Troop(SavedBattle(Reload.Serialize())),TEXT("target")).IsEmpty());
    TestFalse(TEXT("Restored target metadata cannot disclose the hidden trap"),Reload.Snapshot(Owner,Other).Contains(Hidden));
    return true;
}
}
#endif
