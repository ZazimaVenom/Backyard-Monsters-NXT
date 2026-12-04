#include "BYMSimulation.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "BYMRailgunTestFixture.h"
#include "BYMRailgunRules.h"
namespace BYMRailgunTests
{
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMRailgunGeometryTest,"BackyardMMO.Railgun.SourceIsoBeamStrictTangencyAndCartesianDomains",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMRailgunGeometryTest::RunTest(const FString& Parameters)
{
    using namespace BYMRailgunRules;
    const FVector2D A(0,0),B(1600,0);
    TestTrue(TEXT("A centered original projectile line intersects a ground circle"),LineIntersectsCircle(A,B,FVector2D(800,0)));
    TestTrue(TEXT("A circle narrowly within twenty ISO pixels intersects"),LineIntersectsCircle(A,B,FVector2D(800,19.999)));
    TestFalse(TEXT("Original zero-discriminant tangency is deliberately excluded"),LineIntersectsCircle(A,B,FVector2D(800,20)));
    TestFalse(TEXT("An off-axis ground circle is not radial splash"),LineIntersectsCircle(A,B,FVector2D(800,21)));
    TestFalse(TEXT("A circle wholly behind the muzzle is outside the segment"),LineIntersectsCircle(A,B,FVector2D(-21,0)));
    TestTrue(TEXT("The source includes a circle crossing the muzzle endpoint"),LineIntersectsCircle(A,B,FVector2D(-19,0)));
    TestTrue(TEXT("The source includes a circle crossing the terminal endpoint"),LineIntersectsCircle(A,B,FVector2D(1619,0)));
    TestFalse(TEXT("A circle wholly beyond the terminal endpoint is excluded"),LineIntersectsCircle(A,B,FVector2D(1621,0)));
    const FVector2D End=BeamEnd(FVector2D(15,25),FVector2D(115,25));
    TestTrue(TEXT("Fifty source segments of32pixels form the1600pixel ray"),(End-FVector2D(1615,25)).Size()<.000001);
    const FVector2D Grid(40.75,40.75),Iso=GridToISO(Grid);
    TestTrue(TEXT("Railgun muzzle uses original isometric pixel transform"),(Iso-FVector2D(0,815)).Size()<.000001);
    TestTrue(TEXT("Inverse projection does not replace screen-space beam intersection with a ground circle"),(ISOToGrid(FVector2D(160,815))-FVector2D(44.75,36.75)).Size()<.000001);
    TestTrue(TEXT("PATHING integer and GRID ceiling conversions retain their separate source rules"),(CartesianInt(FVector2D(.5,.5))-CartesianCeil(FVector2D(.5,.5))).Size()>0.);
    TestEqual(TEXT("Source full-health shot uses authored damage"),HealthDamage(400,17640,17640),400.);
    TestEqual(TEXT("Source half-health shot retains three quarters damage"),HealthDamage(400,8820,17640),300.);
    TestTrue(TEXT("Railgun does not copy generic tower integer truncation"),FMath::Abs(HealthDamage(400,10000,17640)-(200.+200.*10000./17640.))<.000001);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMRailgunPiercingTest,"BackyardMMO.Railgun.PiercesBeyondAcquisitionWithoutSplashOrAirDamage",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMRailgunPiercingTest::RunTest(const FString& Parameters)
{
    FSettingsGuard Guard;FBYMSimulation Before;if(!Begin(*this,Before,CombatBase(*this))||!DeployType(*this,Before,TEXT("C12"),4)||!DeployType(*this,Before,TEXT("C14")))return false;
    const auto Save=Before.Serialize(),B=SavedBattle(Save);const auto Near=Troop(B,TEXT("C12")),Far=Troop(B,TEXT("C12"),1),Off=Troop(B,TEXT("C12"),2),Behind=Troop(B,TEXT("C12"),3),Air=Troop(B,TEXT("C14"));
    Position(Near,44.75,36.75);Position(Far,55.75,25.75);Position(Off,57.25,27.25);Position(Behind,36.75,44.75);Position(Air,50.75,30.75);
    Clock(Save,1,String(Near,TEXT("id")));const FString NearId=String(Near,TEXT("id")),FarId=String(Far,TEXT("id")),OffId=String(Off,TEXT("id")),BehindId=String(Behind,TEXT("id")),AirId=String(Air,TEXT("id"));
    const double NearHP=Number(Near,TEXT("hp")),FarHP=Number(Far,TEXT("hp")),OffHP=Number(Off,TEXT("hp")),BehindHP=Number(Behind,TEXT("hp")),AirHP=Number(Air,TEXT("hp"));
    FBYMSimulation S;if(!Load(*this,S,Save))return false;SmallStep(S);
    TestEqual(TEXT("Acquired visible ground monster takes one original shot"),UnitHP(S,NearId),NearHP-400.);
    TestEqual(TEXT("Same beam pierces a second monster outside300pixel acquisition range"),UnitHP(S,FarId),FarHP-400.);
    TestEqual(TEXT("Nearby off-axis monster does not take invented splash"),UnitHP(S,OffId),OffHP);
    TestEqual(TEXT("Monster behind the muzzle is not hit"),UnitHP(S,BehindId),BehindHP);
    TestEqual(TEXT("Flying monster on the same line is excluded"),UnitHP(S,AirId),AirHP);
    TestEqual(TEXT("One source shot emits one compact beam event"),Events(Battle(S),TEXT("railgunFire")),1);
    TestEqual(TEXT("Railgun never also executes generic tower attack damage"),Events(Battle(S),TEXT("defenseAttack")),0);
    const auto E=FirstBeam(S);if(!TestTrue(TEXT("Original beam has authoritative endpoints"),E.IsValid()))return false;
    TestEqual(TEXT("Muzzle includes original fifteen pixel elevation offset in both ground axes"),Number(E,TEXT("muzzleX")),40.75);
    TestEqual(TEXT("Muzzle is not the normal building center"),Number(E,TEXT("muzzleY")),40.75);
    const auto Start=BYMRailgunRules::GridToISO(FVector2D(Number(E,TEXT("muzzleX")),Number(E,TEXT("muzzleY")))),End=BYMRailgunRules::GridToISO(FVector2D(Number(E,TEXT("beamEndX")),Number(E,TEXT("beamEndY"))));
    TestTrue(TEXT("Authoritative event reconstructs a1600ISO-pixel beam"),FMath::Abs((End-Start).Size()-1600.)<.000001);
    TestFalse(TEXT("Private acquisition clock never goes to the attacker"),S.Snapshot(Owner,Other).Contains(TEXT("railgunState")));
    TestEqual(TEXT("Firing does not consume the permanent Railgun"),CountType(Own(S,Other),118),1);return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMRailgunTargetabilityTest,"BackyardMMO.Railgun.HiddenCollateralButVisibleGroundAcquisition",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMRailgunTargetabilityTest::RunTest(const FString& Parameters)
{
    FSettingsGuard Guard;auto Save=CombatBase(*this);if(!Save)return false;
    for(const TCHAR* Type:{TEXT("C3"),TEXT("C9"),TEXT("C13")})SetPower(Yard(Save,Owner),Type,3);
    FBYMSimulation Before;if(!Begin(*this,Before,Save))return false;
    for(const TCHAR* Type:{TEXT("C12"),TEXT("C9"),TEXT("C13"),TEXT("C3")})if(!DeployType(*this,Before,Type))return false;
    Save=Before.Serialize();const auto B=SavedBattle(Save),Visible=Troop(B,TEXT("C12")),Brain=Troop(B,TEXT("C9")),Worm=Troop(B,TEXT("C13")),Bolt=Troop(B,TEXT("C3"));
    Position(Visible,44.75,36.75);Position(Brain,50.75,30.75);Position(Worm,55.75,25.75);Position(Bolt,52.75,28.75);
    Child(Brain,TEXT("lab"))->SetBoolField(TEXT("cloaked"),true);Child(Brain,TEXT("lab"))->SetNumberField(TEXT("cloakRemaining"),-1);
    const auto Blink=Child(Bolt,TEXT("lab"));Blink->SetBoolField(TEXT("blinking"),true);Blink->SetNumberField(TEXT("blinkPoints"),10);Blink->SetNumberField(TEXT("blinkDistance"),1);Blink->SetNumberField(TEXT("blinkX"),53);Blink->SetNumberField(TEXT("blinkY"),29);
    Clock(Save,1,String(Visible,TEXT("id")));const FString BrainId=String(Brain,TEXT("id")),WormId=String(Worm,TEXT("id")),BoltId=String(Bolt,TEXT("id"));
    const double BrainHP=Number(Brain,TEXT("hp")),WormHP=Number(Worm,TEXT("hp")),BoltHP=Number(Bolt,TEXT("hp"));FBYMSimulation S;if(!Load(*this,S,Save))return false;SmallStep(S);
    TestEqual(TEXT("Original old-style minus-one victims include a cloaked Brain"),UnitHP(S,BrainId),BrainHP-400.);
    TestEqual(TEXT("A moving underground Wormzer can be incidental beam damage"),UnitHP(S,WormId),WormHP-400.);
    TestEqual(TEXT("Blink targetableStatus still excludes Bolt from the beam"),UnitHP(S,BoltId),BoltHP);
    for(const TCHAR* Type:{TEXT("C9"),TEXT("C13"),TEXT("C14")})
    {
        auto Only=CombatBase(*this);if(!Only)return false;if(FString(Type)==TEXT("C9"))SetPower(Yard(Only,Owner),Type,3);
        FBYMSimulation Spawn;if(!Begin(*this,Spawn,Only)||!DeployType(*this,Spawn,Type))return false;Only=Spawn.Serialize();const auto U=Troop(SavedBattle(Only));Position(U,44.75,36.75);
        if(FString(Type)==TEXT("C9")){Child(U,TEXT("lab"))->SetBoolField(TEXT("cloaked"),true);Child(U,TEXT("lab"))->SetNumberField(TEXT("cloakRemaining"),-1);}
        Clock(Only,1);FBYMSimulation Hidden;if(!Load(*this,Hidden,Only))return false;SmallStep(Hidden,12);
        TestEqual(TEXT("Air or invisible ground alone cannot trigger Railgun acquisition"),Events(Battle(Hidden),TEXT("railgunFire")),0);
        TestTrue(TEXT("Invalid primary targets never enter the retained Railgun cache"),String(StateEntry(Hidden.Serialize()),TEXT("target")).IsEmpty());
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMRailgunHealthDamageTest,"BackyardMMO.Railgun.AllLevelsHealthScalingAndFractionalDamage",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMRailgunHealthDamageTest::RunTest(const FString& Parameters)
{
    FSettingsGuard Guard;const double HPs[8]={17640,34400,45000,58000,75500,90000,100000,110000},Damage[8]={400,600,900,1200,1600,2000,2200,2500};
    for(int32 Level=1;Level<=8;++Level)
    {
        const double Health=Level==1?10000.:HPs[Level-1]*.5;const auto Save=Armed(*this,Health,Level);if(!Save)return false;
        const auto U=Troop(SavedBattle(Save));const FString Id=String(U,TEXT("id"));const double Before=Number(U,TEXT("hp"));FBYMSimulation S;if(!Load(*this,S,Save))return false;SmallStep(S);
        const double Expected=Damage[Level-1]*(.5+.5*Health/HPs[Level-1]);
        TestTrue(TEXT("Actual host shot retains source health-scaled damage without generic integer truncation"),FMath::Abs(UnitHP(S,Id)-(Before-Expected))<.000001);
        TestEqual(TEXT("Exactly one beam per source shot at every building level"),Events(Battle(S),TEXT("railgunFire")),1);
    }
    return true;
}
}
#endif
