#include "BYMSimulation.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "BYMCatapultTestFixture.h"
namespace BYMCatapultTests
{
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMCatapultSiloCompletionTest,"BackyardMMO.Catapult.SourceSiloLevelIsReadAtImpactAfterRealUpgradeCompletion",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMCatapultSiloCompletionTest::RunTest(const FString& Parameters)
{
    FSettingsGuard Guard;FArray Enemy;FObject Silo=Building(TEXT("primary"),6,40,40,105000,9);
    Silo->SetNumberField(TEXT("targetLevel"),10);Silo->SetStringField(TEXT("jobId"),TEXT("paid-silo-final-upgrade"));Silo->SetNumberField(TEXT("workRemaining"),2);
    Enemy.Add(MakeShared<FJsonValueObject>(Silo));Enemy.Add(MakeShared<FJsonValueObject>(Building(TEXT("remote"),14,80,80,200000,6)));
    FObject Save=Base(*this,4,Enemy);if(!Save)return false;for(const auto& V:Array(Save,TEXT("yards")))V->AsObject()->RemoveField(TEXT("workerState"));
    FBYMSimulation S;if(!Load(*this,S,Save))return false;if(!TestTrue(TEXT("Invasion starts against an actual nearly completed paid Silo upgrade"),Accepted(S.Execute(Owner,TEXT("invade"),TEXT("{\"target\":\"lab-defender\"}")))))return false;
    if(!Fire(*this,S,TEXT("pb0")))return false;
    TestEqual(TEXT("Silo still has attained level9 at launch snapshot"),Number(Find(Array(Yard(S.Serialize(),Other),TEXT("buildings")),TEXT("primary")),TEXT("level")),9.);
    Advance(S,1);Save=S.Serialize();Silo=Find(Array(Yard(Save,Other),TEXT("buildings")),TEXT("primary"));
    TestEqual(TEXT("Real assigned worker completes level10 before the first particle lands"),Number(Silo,TEXT("level")),10.);
    TestEqual(TEXT("Completed Silo has full original level10 HP before impacts"),Number(Silo,TEXT("hp")),190000.);
    const FObject Salvo=First(Array(Child(SavedBattle(Save),TEXT("catapultState")),TEXT("launches")));
    TestEqual(TEXT("Save is taken after upgrade completion but before first source impact"),Number(Salvo,TEXT("processed")),0.);
    FBYMSimulation Reload;if(!Load(*this,Reload,Save))return false;Advance(S,6);Advance(Reload,6);
    TestEqual(TEXT("Source reads live Silo10 for all200 impacts:12times10times200"),HP(S,TEXT("primary")),166000.);
    TestEqual(TEXT("Upgrade between launch and impact cannot invalidate or change resumed damage"),HP(Reload,TEXT("primary")),HP(S,TEXT("primary")));
    FBYMSimulation Again;TestTrue(TEXT("Completed paid salvo and upgraded target remain loadable"),Load(*this,Again,Reload.Serialize()));return true;
}
}
#endif
