#include "BYMSimulation.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "BYMRailgunTestFixture.h"
namespace BYMRailgunTests
{
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMRailgunCrowdTest,"BackyardMMO.Railgun.CrowdedAcquisitionCountsAttackersButNotBunkerDefenders",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMRailgunCrowdTest::RunTest(const FString& Parameters)
{
    struct FCrowdGuard : FSettingsGuard
    {
        const int32 TroopLimit=S->MaximumTroopsPerBattle;
        FCrowdGuard(){S->MaximumTroopsPerBattle=200;}
        ~FCrowdGuard(){S->MaximumTroopsPerBattle=TroopLimit;}
    } Guard;
    double Countdown[3]={};
    for(int32 Scenario=0;Scenario<3;++Scenario)
    {
        const int32 Attackers=Scenario==1?151:150;const bool WithBunker=Scenario==2;
        auto Save=CombatBase(*this);if(!Save)return false;
        Child(Yard(Save,Owner),TEXT("army"))->SetNumberField(TEXT("C1"),Attackers);
        if(WithBunker)
        {
            auto Buildings=Array(Yard(Save,Other),TEXT("buildings"));const auto Bunker=Building(TEXT("crowd-bunker"),22,20,20,10000);
            Child(Bunker,TEXT("garrison"))->SetNumberField(TEXT("C1"),1);Buildings.Add(MakeShared<FJsonValueObject>(Bunker));Yard(Save,Other)->SetArrayField(TEXT("buildings"),Buildings);
        }
        FBYMSimulation Deployed;if(!Begin(*this,Deployed,Save)||!DeployType(*this,Deployed,TEXT("C1"),100)||!DeployType(*this,Deployed,TEXT("C1"),Attackers-100))return false;
        Save=Deployed.Serialize();for(const auto& V:Array(SavedBattle(Save),TEXT("troops")))Position(V->AsObject(),5,5);
        Position(Troop(SavedBattle(Save)),32,23);FBYMSimulation Released;if(!Load(*this,Released,Save))return false;
        if(WithBunker)
        {
            SmallStep(Released,20);
            if(!TestEqual(TEXT("A genuine Bunker door cycle releases one stored defender"),Array(Battle(Released),TEXT("defenders")).Num(),1))return false;
        }
        Save=Released.Serialize();for(const auto& V:Array(SavedBattle(Save),TEXT("troops")))Position(V->AsObject(),5,5);
        Position(Troop(SavedBattle(Save)),44.75,36.75);Clock(Save,1);
        FBYMSimulation Acquiring;if(!Load(*this,Acquiring,Save))return false;SmallStep(Acquiring);
        const auto State=StateEntry(Acquiring.Serialize());Countdown[Scenario]=Number(State,TEXT("fireTicks"));
        TestTrue(TEXT("The source search acquires an actual visible attacker"),Flag(State,TEXT("hasTargets")));
        TestEqual(TEXT("Crowd acquisition never fires in its search tick"),Events(Battle(Acquiring),TEXT("railgunFire")),0);
        TestEqual(TEXT("The host retains every genuinely deployed attacker"),Array(Battle(Acquiring),TEXT("troops")).Num(),Attackers);
        if(WithBunker)TestEqual(TEXT("The extra creature is still a separate living Bunker defender"),Array(Battle(Acquiring),TEXT("defenders")).Num(),1);
    }
    // One .05-second host step consumes three source ticks: acquire on the
    // first, then two ticks of the authored thirty-tick waiting period.
    TestEqual(TEXT("Exactly150attackers retain the ordinary thirty-tick wait"),Countdown[0],28.);
    TestEqual(TEXT("The151st attacker adds source integer151/15crowd delay"),Countdown[1]-Countdown[0],10.);
    TestEqual(TEXT("Bunker defenders do not push150attackers over the original threshold"),Countdown[2],Countdown[0]);return true;
}
}
#endif
