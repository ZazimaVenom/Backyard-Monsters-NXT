#include "BYMSimulation.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "BYMRailgunTestFixture.h"
#include "BYMCatapultTestFixture.h"
namespace BYMRailgunTests
{
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMRailgunPaidPuttyTest,"BackyardMMO.Railgun.GenuinelyPaidPuttyArmorMitigatesPiercingDamage",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMRailgunPaidPuttyTest::RunTest(const FString& Parameters)
{
    FSettingsGuard Guard;auto Save=BYMCatapultTests::Base(*this,3,EnemyBuildings());if(!Save)return false;
    Child(Yard(Save,Owner),TEXT("army"))->SetNumberField(TEXT("C12"),3);Child(Yard(Save,Owner),TEXT("monsterLevels"))->SetNumberField(TEXT("C12"),4);
    FBYMSimulation Seed;if(!Begin(*this,Seed,Save)||!DeployType(*this,Seed,TEXT("C12")))return false;
    Save=Seed.Serialize();Position(Troop(SavedBattle(Save)),5,5);FBYMSimulation Coated;if(!Load(*this,Coated,Save))return false;
    if(!BYMCatapultTests::Fire(*this,Coated,TEXT("pu3"),5,5))return false;BYMCatapultTests::Advance(Coated,1.9);
    if(!TestEqual(TEXT("An actual paid Catapult launch supplies the source ninety-percent armor"),Number(Troop(Battle(Coated)),TEXT("puttyArmor")),.9))return false;
    Save=Coated.Serialize();const auto U=Troop(SavedBattle(Save));Position(U,44.75,36.75);Clock(Save,1,String(U,TEXT("id")));const FString Id=String(U,TEXT("id"));const double HP=Number(U,TEXT("hp"));
    FBYMSimulation S;if(!Load(*this,S,Save))return false;SmallStep(S);
    TestTrue(TEXT("Original incoming Putty mitigation reduces400Railgun damage to40"),FMath::Abs(UnitHP(S,Id)-(HP-40.))<.000001);
    TestEqual(TEXT("Armor changes damage without cancelling the source beam"),Events(Battle(S),TEXT("railgunFire")),1);return true;
}
}
#endif
