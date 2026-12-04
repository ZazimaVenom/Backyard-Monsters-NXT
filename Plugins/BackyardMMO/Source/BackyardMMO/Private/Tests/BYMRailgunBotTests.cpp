#include "BYMSimulation.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "BYMRailgunTestFixture.h"
#include "BYMBotLayout.h"
namespace BYMRailgunTests
{
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMRailgunPaidBotTest,"BackyardMMO.Railgun.OrdinaryRivalPaysForSourceConstructionAndUpgrades",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMRailgunPaidBotTest::RunTest(const FString& Parameters)
{
    FSettingsGuard Guard;Guard.S->RivalBotCount=1;const FString Bot(TEXT("bot-000001"));auto Save=Homes(*this,5);if(!Save)return false;
    auto Y=Yard(Save,Bot);SetTown(Y,5);TypeBuilding(Y,14)->SetNumberField(TEXT("hp"),94000);Child(Y,TEXT("economy"))->SetArrayField(TEXT("mushrooms"),FArray());
    for(const auto& V:Array(Y,TEXT("buildings")))V->AsObject()->SetNumberField(TEXT("stored"),0);
    // This case isolates paid Railgun planning. A healthy Town Hall5 rival now
    // legitimately prioritizes its first Cavern emergence; place the fixture
    // inside the original twelve-hour intermission so that independent campaign
    // does not consume the explicitly scheduled construction decision.
    const auto InfernoProgress=Obj();InfernoProgress->SetNumberField(TEXT("schema"),1);
    InfernoProgress->SetNumberField(TEXT("portalLevel"),1);InfernoProgress->SetNumberField(TEXT("descentCompleted"),0);
    InfernoProgress->SetNumberField(TEXT("portalNextAt"),Number(Y,TEXT("lastEconomy"))+43200.);
    Y->SetObjectField(TEXT("infernoProgress"),InfernoProgress);
    FBYMSimulation S;
    for(int32 Purchase=0;Purchase<4;++Purchase)
    {
        if(Purchase>0)Save=S.Serialize();Y=Yard(Save,Bot);
        if(Purchase>=2){SetTown(Y,6);TypeBuilding(Y,14)->SetNumberField(TEXT("hp"),200000);}
        Y->SetNumberField(TEXT("decisions"),(Purchase+1)*11-1);Y->SetNumberField(TEXT("nextDecision"),0);
        if(!Load(*this,S,Save))return false;
        FIntPoint ExpectedAnchor(0,0);bool AnchorIsLegal=false;
        if(Purchase==0)
        {
            const auto Before=Own(S,Bot);const int32 MinX=static_cast<int32>(Number(Before,TEXT("minX"))),MinY=static_cast<int32>(Number(Before,TEXT("minY")));
            const auto Plan=BYMBotLayout::MakePlan(Bot,118,0,FIntRect(MinX,MinY,static_cast<int32>(Number(Before,TEXT("maxX"))),static_cast<int32>(Number(Before,TEXT("maxY")))),4);
            TestTrue(TEXT("Advanced Railgun has a deterministic rival defense plan"),Plan.bValid);ExpectedAnchor=Plan.Anchor;
            FBYMSimulation Probe;if(!Load(*this,Probe,Save))return false;
            AnchorIsLegal=Accepted(Probe.Execute(Bot,TEXT("build"),BuildRequest(ExpectedAnchor.X,ExpectedAnchor.Y)));
            TestTrue(TEXT("Fixture's planned defensive anchor passes ordinary paid host placement"),AnchorIsLegal);
        }
        const double Twigs=Wallet(S,TEXT("twigs"),Bot),Pebbles=Wallet(S,TEXT("pebbles"),Bot),Putty=Wallet(S,TEXT("putty"),Bot);Elapse(S,1);
        TestEqual(TEXT("Ordinary rival uses the original paid Railgun Twig price"),Wallet(S,TEXT("twigs"),Bot),Twigs-(Purchase<3?2000000.:3600000.));
        TestEqual(TEXT("Ordinary rival uses the original paid Railgun Pebble price"),Wallet(S,TEXT("pebbles"),Bot),Pebbles-(Purchase<3?2400000.:4320000.));
        TestEqual(TEXT("Ordinary rival uses the original paid Railgun Putty price"),Wallet(S,TEXT("putty"),Bot),Putty-(Purchase<3?1600000.:2880000.));
        TestEqual(TEXT("Rival builds the source quantity before upgrading"),CountType(Own(S,Bot),118),FMath::Min(Purchase+1,3));
        if(Purchase==0&&AnchorIsLegal)
        {
            const auto Placed=TypeBuilding(Own(S,Bot),118);
            TestEqual(TEXT("Paid rival Railgun uses its legal defensive plan X"),Number(Placed,TEXT("x")),static_cast<double>(ExpectedAnchor.X));
            TestEqual(TEXT("Paid rival Railgun uses its legal defensive plan Y"),Number(Placed,TEXT("y")),static_cast<double>(ExpectedAnchor.Y));
        }
        bool Working=false;for(const auto& V:Array(Own(S,Bot),TEXT("buildings")))if(Number(V->AsObject(),TEXT("type"))==118&&Number(V->AsObject(),TEXT("targetLevel"))>Number(V->AsObject(),TEXT("level")))Working=true;
        TestTrue(TEXT("Rival receives ordinary worker construction instead of an instant grant"),Working);Elapse(S,1200);
    }
    int32 Upgraded=0;for(const auto& V:Array(Own(S,Bot),TEXT("buildings")))if(Number(V->AsObject(),TEXT("type"))==118&&Number(V->AsObject(),TEXT("level"))==2)++Upgraded;
    TestEqual(TEXT("Paid rival upgrade completes through ordinary work"),Upgraded,1);FBYMSimulation Reload;if(!Load(*this,Reload,S.Serialize()))return false;TestEqual(TEXT("All paid rival Railguns survive the normal host save"),CountType(Own(Reload,Bot),118),3);return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMRailgunBeginnerTest,"BackyardMMO.Railgun.FifteenPercentBeginnerCohortKeepsPokeyOnlyPolicy",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMRailgunBeginnerTest::RunTest(const FString& Parameters)
{
    FSettingsGuard Guard;Guard.S->RivalBotCount=1;Guard.S->BeginnerRivalPercent=15;const FString Bot(TEXT("bot-000001"));FBYMSimulation S;if(!Load(*this,S,nullptr))return false;
    TestTrue(TEXT("The configured beginner reservation remains active"),Flag(Own(S,Bot),TEXT("beginnerRival")));const double Twigs=Wallet(S,TEXT("twigs"),Bot);
    const auto Reply=Decode(S.Execute(Bot,TEXT("build"),BuildRequest(1,1)));TestFalse(TEXT("Railgun cannot bypass beginner command restrictions"),Flag(Reply,TEXT("ok")));
    TestTrue(TEXT("The beginner policy explicitly rejects the advanced purchase"),String(Reply,TEXT("error")).Contains(TEXT("beginner"))||String(Reply,TEXT("error")).Contains(TEXT("Beginner")));
    TestEqual(TEXT("Refusal preserves the beginner wallet"),Wallet(S,TEXT("twigs"),Bot),Twigs);TestEqual(TEXT("Beginner remains Town Hall one"),Number(TypeBuilding(Own(S,Bot),14),TEXT("level")),1.);TestEqual(TEXT("No Railgun is granted to the starter cohort"),CountType(Own(S,Bot),118),0);return true;
}
}
#endif
