#include "BYMSimulation.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "BYMTrapTestFixture.h"
namespace BYMTrapTests
{
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMTrapBotEconomyTest,"BackyardMMO.Traps.OrdinaryBotsPayForConstructionAndSpentReplacement",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMTrapBotEconomyTest::RunTest(const FString& Parameters)
{
    FSettingsGuard Guard;Guard.S->RivalBotCount=1;const FString Bot(TEXT("bot-000001"));
    FObject Save=Homes(*this);if(!Save)return false;FObject Y=Yard(Save,Bot);
    SetTown(Y,4);TypeBuilding(Y,14)->SetNumberField(TEXT("hp"),42000);Y->SetNumberField(TEXT("decisions"),4);Y->SetNumberField(TEXT("nextDecision"),0);
    Child(Y,TEXT("economy"))->SetArrayField(TEXT("mushrooms"),FArray());
    for(const auto& V:Array(Y,TEXT("buildings")))V->AsObject()->SetNumberField(TEXT("stored"),0);
    FBYMSimulation S;if(!Load(*this,S,Save))return false;
    const auto Before=Clone(Child(Own(S,Bot),TEXT("resources")));Elapse(S,1);
    if(!TestEqual(TEXT("An ordinary rival autonomously starts an actual trap building"),CountType(Own(S,Bot),24),1))return false;
    for(const TCHAR* Resource:{TEXT("twigs"),TEXT("pebbles"),TEXT("putty")})
        TestEqual(TEXT("Bot pays exactly the same one-thousand source resource cost"),Number(Child(Own(S,Bot),TEXT("resources")),Resource),Number(Before,Resource)-1000.);
    TestEqual(TEXT("Autonomous purchase uses worker construction, not an instant bot-only grant"),Number(TypeBuilding(Own(S,Bot),24),TEXT("level")),0.);
    Elapse(S,120);Save=S.Serialize();Y=Yard(Save,Bot);const auto PaidTrap=Clone(TypeBuilding(Y,24));
    if(!TestEqual(TEXT("Ordinary worker completes the paid bot trap"),Number(PaidTrap,TEXT("level")),1.))return false;
    const FString SpentId=String(PaidTrap,TEXT("id"));PaidTrap->SetNumberField(TEXT("x"),40);PaidTrap->SetNumberField(TEXT("y"),40);
    FArray Buildings;Buildings.Add(MakeShared<FJsonValueObject>(PaidTrap));
    Buildings.Add(MakeShared<FJsonValueObject>(Building(TEXT("primary"),17,60,60,1000)));
    Buildings.Add(MakeShared<FJsonValueObject>(Building(TEXT("town"),14,80,80,42000,4)));
    Buildings.Add(MakeShared<FJsonValueObject>(Building(TEXT("remote-a"),1,4,80,500)));
    Buildings.Add(MakeShared<FJsonValueObject>(Building(TEXT("remote-b"),2,15,80,500)));
    Y->SetArrayField(TEXT("buildings"),Buildings);Y->SetArrayField(TEXT("hatcheries"),FArray());Y->SetNumberField(TEXT("shieldUntil"),0);
    const auto Attacker=Yard(Save,Owner);Child(Attacker,TEXT("army"))->SetNumberField(TEXT("C10"),3);Child(Attacker,TEXT("monsterLevels"))->SetNumberField(TEXT("C10"),4);
    const auto Flinger=TypeBuilding(Attacker,5);Flinger->SetNumberField(TEXT("level"),5);Flinger->SetNumberField(TEXT("targetLevel"),5);Flinger->SetNumberField(TEXT("hp"),56000);
    FBYMSimulation Invaded;if(!Load(*this,Invaded,Save))return false;
    if(!TestTrue(TEXT("A genuine player raid can invade the trap-owning rival"),Accepted(Invaded.Execute(Owner,TEXT("invade"),TEXT("{\"target\":\"bot-000001\"}"))))||!DeployType(*this,Invaded,TEXT("C10")))return false;
    Save=Invaded.Serialize();Position(Troop(SavedBattle(Save)),40,40);Clock(Save);ClockEntry(Save)->SetStringField(TEXT("building"),SpentId);
    FBYMSimulation Combat;if(!Load(*this,Combat,Save))return false;SmallStep(Combat);
    TestEqual(TEXT("The real invasion consumes the bot's paid trap"),CountType(Own(Combat,Bot),24),0);
    if(!TestTrue(TEXT("Player exits the real battle normally"),Accepted(Combat.Execute(Owner,TEXT("retreat"),TEXT("{}")))))return false;
    Save=Combat.Serialize();Y=Yard(Save,Bot);Y->SetNumberField(TEXT("decisions"),9);Y->SetNumberField(TEXT("nextDecision"),0);
    FBYMSimulation Replenish;if(!Load(*this,Replenish,Save))return false;
    const auto BeforeReplacement=Clone(Child(Own(Replenish,Bot),TEXT("resources")));Elapse(Replenish,1);
    if(!TestEqual(TEXT("Rival autonomously buys a replacement after its trap is spent"),CountType(Own(Replenish,Bot),24),1))return false;
    for(const TCHAR* Resource:{TEXT("twigs"),TEXT("pebbles"),TEXT("putty")})
        TestEqual(TEXT("Replacement pays full price instead of free repair or rearming"),Number(Child(Own(Replenish,Bot),TEXT("resources")),Resource),Number(BeforeReplacement,Resource)-1000.);
    TestTrue(TEXT("Replacement has a new construction identity"),String(TypeBuilding(Own(Replenish,Bot),24),TEXT("id"))!=SpentId);
    TestEqual(TEXT("Replacement must also finish normal construction"),Number(TypeBuilding(Own(Replenish,Bot),24),TEXT("level")),0.);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMTrapBeginnerRestrictionTest,"BackyardMMO.Traps.ReservedBeginnerRivalsCannotAcquireAdvancedTraps",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMTrapBeginnerRestrictionTest::RunTest(const FString& Parameters)
{
    FSettingsGuard Guard;Guard.S->RivalBotCount=1;Guard.S->BeginnerRivalPercent=15;
    FBYMSimulation S;if(!Load(*this,S,nullptr))return false;const FString Bot(TEXT("bot-000001"));
    TestTrue(TEXT("The configured fifteen-percent reservation still selects the genuine starter rival"),Flag(Own(S,Bot),TEXT("beginnerRival")));
    const FString Wallet=Encode(Child(Own(S,Bot),TEXT("resources")));
    for(const int32 Type:{24,117})
    {
        const FObject Result=Decode(S.Execute(Bot,TEXT("build"),BuildRequest(Type,0,0)));
        TestFalse(TEXT("New trap construction cannot bypass the beginner command policy"),Flag(Result,TEXT("ok")));
        TestTrue(TEXT("Refusal is the preserved beginner rule, not accidental placement failure"),String(Result,TEXT("error")).Contains(TEXT("beginner"))||String(Result,TEXT("error")).Contains(TEXT("Beginner")));
    }
    TestEqual(TEXT("Refused trap purchases preserve the beginner wallet"),Encode(Child(Own(S,Bot),TEXT("resources"))),Wallet);
    TestEqual(TEXT("Beginner Town Hall remains original level one"),Number(TypeBuilding(Own(S,Bot),14),TEXT("level")),1.);
    TestEqual(TEXT("No Booby Traps were granted"),CountType(Own(S,Bot),24),0);
    TestEqual(TEXT("No Heavy Traps were granted"),CountType(Own(S,Bot),117),0);
    return true;
}
}
#endif
