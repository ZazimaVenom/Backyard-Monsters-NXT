#include "BYMSimulation.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "BYMCatapultTestFixture.h"
namespace BYMCatapultTests
{
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMCatapultPendingVictoryTest,"BackyardMMO.Catapult.BattleEnd.PendingBombOnlyVictoryAndProtection",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMCatapultPendingVictoryTest::RunTest(const FString& Parameters)
{
    FSettingsGuard Guard;FObject Save=Base(*this,2);if(!Save)return false;Find(Array(Yard(Save,Other),TEXT("buildings")),TEXT("primary"))->SetNumberField(TEXT("hp"),1);
    FBYMSimulation S;if(!Load(*this,S,Save))return false;if(!TestTrue(TEXT("Bomb-only invasion starts"),Accepted(S.Execute(Owner,TEXT("invade"),TEXT("{\"target\":\"lab-defender\"}")))))return false;
    if(!Fire(*this,S,TEXT("pb0")))return false;Advance(S,2);
    TestEqual(TEXT("First falling impacts destroy the actual enemy Town Hall"),HP(S,TEXT("primary")),0.);
    TestTrue(TEXT("Pending salvo survives troop-free victory condition"),S.HasActiveBattles());
    TestEqual(TEXT("Defender protection does not precede final battle settlement"),Number(Yard(S.Serialize(),Other),TEXT("shieldUntil")),0.);
    Advance(S,4);TestFalse(TEXT("Victory settles after all pending source impacts"),S.HasActiveBattles());
    TestTrue(TEXT("Bomb-only attack receives ordinary defender protection"),Number(Yard(S.Serialize(),Other),TEXT("shieldUntil"))>Number(Snapshot(S),TEXT("now")));
    TestTrue(TEXT("Ordinary ladder records bomb-only attacker victory"),Number(Yard(S.Serialize(),Owner),TEXT("wins"))>0);
    FBYMSimulation Reload;TestTrue(TEXT("Settled bomb-only world saves without pending effects"),Load(*this,Reload,S.Serialize()));TestFalse(TEXT("Settled salvo cannot revive a battle after reload"),Reload.HasActiveBattles());return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMCatapultRetreatTest,"BackyardMMO.Catapult.BattleEnd.RetreatCancelsPendingEffectsWithoutRefund",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMCatapultRetreatTest::RunTest(const FString& Parameters)
{
    FSettingsGuard Guard;FBYMSimulation S;if(!StartBattle(*this,S)||!Fire(*this,S,TEXT("pb0")))return false;const double Paid=Wallet(S,TEXT("pebbles"));
    TestTrue(TEXT("Attacker can explicitly retreat from a pending salvo"),Accepted(S.Execute(Owner,TEXT("retreat"),TEXT("{}"))));TestFalse(TEXT("Retreat removes active battle authority immediately"),S.HasActiveBattles());
    Advance(S,7);TestEqual(TEXT("Canceled pending impacts cannot mutate the ended yard"),HP(S,TEXT("primary")),200000.);TestEqual(TEXT("Retreat does not refund already launched ammunition"),Wallet(S,TEXT("pebbles")),Paid);
    TestTrue(TEXT("Launch makes retreat contested and grants normal defender protection"),Number(Yard(S.Serialize(),Other),TEXT("shieldUntil"))>Number(Snapshot(S),TEXT("now")));
    FBYMSimulation Reload;if(!Load(*this,Reload,S.Serialize()))return false;Advance(Reload,7);TestEqual(TEXT("Reload cannot resurrect pending retreat damage"),HP(Reload,TEXT("primary")),200000.);return true;
}
}
#endif
