#include "BYMSimulation.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "BYMCatapultTestFixture.h"
namespace BYMCatapultTests
{
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMCatapultWormzerVisibilityTest,"BackyardMMO.Catapult.PuttyRespectsActualBurrowingWormzerVisibility",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMCatapultWormzerVisibilityTest::RunTest(const FString& Parameters)
{
    FSettingsGuard Guard;
    for(bool Moving:{false,true})
    {
        FObject Save=Base(*this,3);if(!Save)return false;SetPower(Yard(Save,Owner),TEXT("C13"),3);Child(Yard(Save,Owner),TEXT("army"))->SetNumberField(TEXT("C13"),3);
        Save=Deploy(*this,Save,TEXT("C13"));if(!Save)return false;FObject Unit=Troop(SavedBattle(Save));const double Position=Moving?5.:42.;
        Unit->SetNumberField(TEXT("x"),Position);Unit->SetNumberField(TEXT("y"),Position);Unit->SetNumberField(TEXT("attackCooldown"),60);
        FBYMSimulation S;if(!Load(*this,S,Save)||!Fire(*this,S,TEXT("pu3"),Position,Position))return false;
        const FObject Salvo=First(Array(Child(SavedBattle(S.Serialize()),TEXT("catapultState")),TEXT("launches")));
        if(!TestEqual(TEXT("Both Wormzers are captured inside the actual launch snapshot"),Array(Salvo,TEXT("targets")).Num(),1))return false;
        Advance(S,1.9);Unit=Troop(Battle(S));
        TestEqual(TEXT("Fixture exercises actual moving versus surfaced monster state"),String(Unit,TEXT("state"))==TEXT("moving"),Moving);
        TestEqual(TEXT("Source _visible excludes burrowing recipient but permits surfaced Wormzer"),Number(Unit,TEXT("puttyArmor")),Moving?0.:.9);
        FBYMSimulation Reload;TestTrue(TEXT("Visibility outcome and paid launch remain valid host state"),Load(*this,Reload,S.Serialize()));
    }
    return true;
}
}
#endif
