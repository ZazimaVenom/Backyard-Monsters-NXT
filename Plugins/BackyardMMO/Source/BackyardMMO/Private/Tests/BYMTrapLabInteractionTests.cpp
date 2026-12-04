#include "BYMSimulation.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "BYMTrapTestFixture.h"
#include "BYMCatapultTestFixture.h"
namespace BYMTrapTests
{
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMTrapInvisibleGroundTest,"BackyardMMO.Traps.CloakedAndBurrowingGroundHitButBlinkExcluded",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMTrapInvisibleGroundTest::RunTest(const FString& Parameters)
{
    FSettingsGuard Guard;FObject Save=CombatBase(*this);if(!Save)return false;
    for(const TCHAR* Type:{TEXT("C3"),TEXT("C9"),TEXT("C13")})
    {SetPower(Yard(Save,Owner),Type,3);Child(Yard(Save,Owner),TEXT("army"))->SetNumberField(Type,3);}
    FBYMSimulation Before;if(!Begin(*this,Before,Save))return false;
    for(const TCHAR* Type:{TEXT("C10"),TEXT("C3"),TEXT("C9"),TEXT("C13")})if(!DeployType(*this,Before,Type))return false;
    Save=Before.Serialize();const auto B=SavedBattle(Save);
    for(const auto& Value:Array(B,TEXT("troops")))Position(Value->AsObject(),40,40);
    const auto Brain=Troop(B,TEXT("C9")),Worm=Troop(B,TEXT("C13")),Bolt=Troop(B,TEXT("C3"));
    Child(Brain,TEXT("lab"))->SetBoolField(TEXT("cloaked"),true);Child(Brain,TEXT("lab"))->SetNumberField(TEXT("cloakRemaining"),-1.);
    const auto Blink=Child(Bolt,TEXT("lab"));Blink->SetBoolField(TEXT("blinking"),true);Blink->SetNumberField(TEXT("blinkPoints"),10);Blink->SetNumberField(TEXT("blinkDistance"),1);
    Blink->SetNumberField(TEXT("blinkX"),41);Blink->SetNumberField(TEXT("blinkY"),40);Clock(Save);
    {const auto Bad=Clone(Save);Child(Troop(SavedBattle(Bad),TEXT("C13")),TEXT("lab"))->SetStringField(TEXT("wormTarget"),Hidden);
        TestTrue(TEXT("Saved Wormzer power metadata cannot expose a hidden trap as its previous target"),Rejected(Bad));}
    const FString BrainId=String(Brain,TEXT("id")),WormId=String(Worm,TEXT("id")),BoltId=String(Bolt,TEXT("id"));
    const double BrainHP=Number(Brain,TEXT("hp")),WormHP=Number(Worm,TEXT("hp")),BoltHP=Number(Bolt,TEXT("hp"));
    FBYMSimulation S;if(!Load(*this,S,Save))return false;
    TestTrue(TEXT("Fixture retains an actual researched Brain cloak"),Flag(Child(Troop(Battle(S),TEXT("C9")),TEXT("lab")),TEXT("cloaked")));
    TestTrue(TEXT("Fixture retains actual researched Bolt blink points"),Flag(Child(Troop(Battle(S),TEXT("C3")),TEXT("lab")),TEXT("blinking")));
    SmallStep(S);
    TestEqual(TEXT("Ground trap blast sees an invisible Brain"),UnitHP(S,BrainId),FMath::Max(0.,BrainHP-1000.));
    TestEqual(TEXT("Ground trap blast sees a burrowing Wormzer"),UnitHP(S,WormId),FMath::Max(0.,WormHP-1000.));
    TestEqual(TEXT("Blinking Bolt remains untargetable to the same blast"),UnitHP(S,BoltId),BoltHP);
    TestFalse(TEXT("The same real one-use blast consumes the trap"),HasHidden(S));
    FBYMSimulation Reload;TestTrue(TEXT("Combined laboratory deaths and trap cleanup remain a valid host save"),Load(*this,Reload,S.Serialize()));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMTrapPuttyArmorTest,"BackyardMMO.Traps.PaidCatapultPuttyArmorReducesIncomingBlast",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMTrapPuttyArmorTest::RunTest(const FString& Parameters)
{
    FSettingsGuard Guard;const auto TrapBase=CombatBase(*this);if(!TrapBase)return false;
    FObject Save=BYMCatapultTests::Base(*this,3,Array(Yard(TrapBase,Other),TEXT("buildings")));if(!Save)return false;
    Child(Yard(Save,Owner),TEXT("army"))->SetNumberField(TEXT("C10"),3);Child(Yard(Save,Owner),TEXT("monsterLevels"))->SetNumberField(TEXT("C10"),4);
    FBYMSimulation Seed;if(!Begin(*this,Seed,Save)||!DeployType(*this,Seed,TEXT("C10")))return false;
    Save=Seed.Serialize();Position(Troop(SavedBattle(Save)),5,5);FBYMSimulation Coated;if(!Load(*this,Coated,Save))return false;
    if(!BYMCatapultTests::Fire(*this,Coated,TEXT("pu3"),5,5))return false;BYMCatapultTests::Advance(Coated,1.9);
    if(!TestEqual(TEXT("A genuinely paid Putty launch supplies ninety-percent armor"),Number(Troop(Battle(Coated)),TEXT("puttyArmor")),.9))return false;
    Save=Coated.Serialize();const auto Unit=Troop(SavedBattle(Save));Position(Unit,40,40);Clock(Save);
    const FString Id=String(Unit,TEXT("id"));const double HP=Number(Unit,TEXT("hp"));FBYMSimulation S;if(!Load(*this,S,Save))return false;SmallStep(S);
    TestTrue(TEXT("Original Putty armor reduces a thousand-point trap blast to one hundred damage"),FMath::Abs(UnitHP(S,Id)-(HP-100.))<.000001);
    TestFalse(TEXT("Armor mitigation does not prevent single-use trap consumption"),HasHidden(S));return true;
}
}
#endif
