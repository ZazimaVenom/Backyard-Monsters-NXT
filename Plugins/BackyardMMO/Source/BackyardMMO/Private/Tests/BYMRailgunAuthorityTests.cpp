#include "BYMSimulation.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "BYMRailgunTestFixture.h"
namespace BYMRailgunTests
{
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMRailgunEconomyTest,"BackyardMMO.Railgun.AllEightOriginalCostsGatesAndPaidWork",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMRailgunEconomyTest::RunTest(const FString& Parameters)
{
    FSettingsGuard Guard;auto Save=Homes(*this,4);if(!Save)return false;FBYMSimulation Locked;if(!Load(*this,Locked,Save))return false;
    const double BeforeLocked=Wallet(Locked,TEXT("twigs"));TestFalse(TEXT("Original Railgun is locked below Town Hall five"),Accepted(Locked.Execute(Owner,TEXT("build"),BuildRequest(1,1))));
    TestEqual(TEXT("Rejected locked purchase has no debit"),Wallet(Locked,TEXT("twigs")),BeforeLocked);
    SetTown(Yard(Save,Owner),5);FBYMSimulation S;if(!Load(*this,S,Save))return false;
    // Exact YARD_PROPS record118 costs, independent of the loaded catalog.
    const int64 Costs[8][3]={{2000000,2400000,1600000},{3600000,4320000,2880000},{6480000,7776000,5184000},{11664000,13996800,9331200},{16995200,18194240,16796160},{20220000,24202000,19000000},{25000000,25000000,22000000},{27000000,27000000,26500000}};
    const double Seconds[8]={43200,86400,172800,345600,518400,691200,864000,1209600};
    const double Health[8]={17640,34400,45000,58000,75500,90000,100000,110000};
    const int32 Town[8]={5,6,7,7,8,9,10,10};const TCHAR* Resources[3]={TEXT("twigs"),TEXT("pebbles"),TEXT("putty")};
    FString Id;
    for(int32 Level=1;Level<=8;++Level)
    {
        Save=S.Serialize();const auto GateSave=Clone(Save);SetTown(Yard(GateSave,Owner),Town[Level-1]-1);
        // This negative branch models a yard that never reached TH5. Do not
        // retain the paid Vorg fallback granted by the real TH5 progression
        // save while fabricating a TH4 gate fixture. The paid path retains its
        // original event entitlement; production downgrade validation stays strict.
        if(Town[Level-1]-1<5)GateSave->RemoveField(TEXT("events"));
        FBYMSimulation Gate;if(!Load(*this,Gate,GateSave))return false;
        TestFalse(TEXT("Each source level enforces its authored Town Hall requirement"),Accepted(Gate.Execute(Owner,Level==1?TEXT("build"):TEXT("upgrade"),Level==1?BuildRequest(1,1):Request(Id))));
        SetTown(Yard(Save,Owner),Town[Level-1]);FBYMSimulation Ready;if(!Load(*this,Ready,Save))return false;
        const double Goo=Wallet(Ready,TEXT("goo"));double Before[3];for(int32 I=0;I<3;++I)Before[I]=Wallet(Ready,Resources[I]);
        const FString Reply=Ready.Execute(Owner,Level==1?TEXT("build"):TEXT("upgrade"),Level==1?BuildRequest(1,1):Request(Id));
        if(!TestTrue(TEXT("Host starts the real paid Railgun level: ")+Reply,Accepted(Reply)))return false;
        const auto Started=TypeBuilding(Own(Ready),118);if(!TestTrue(TEXT("Owned Railgun exists as paid work"),Started.IsValid()))return false;Id=String(Started,TEXT("id"));
        for(int32 I=0;I<3;++I)TestEqual(TEXT("Original per-level Railgun cost is deducted once"),Wallet(Ready,Resources[I]),Before[I]-static_cast<double>(Costs[Level-1][I]));
        TestEqual(TEXT("All eight Railgun levels cost no Goo"),Wallet(Ready,TEXT("goo")),Goo);
        TestEqual(TEXT("Paid work retains the attained level until completion"),Number(Started,TEXT("level")),static_cast<double>(Level-1));
        TestEqual(TEXT("Paid work targets the next original level"),Number(Started,TEXT("targetLevel")),static_cast<double>(Level));
        TestTrue(TEXT("Original duration respects only the configured host time multiplier"),FMath::Abs(Number(Started,TEXT("workRemaining"))-Seconds[Level-1]*.01)<.01);
        TestFalse(TEXT("Upgrade replay cannot debit an occupied worker job twice"),Accepted(Ready.Execute(Owner,TEXT("upgrade"),Request(Id))));
        TestFalse(TEXT("Another account cannot upgrade this Railgun"),Accepted(Ready.Execute(Other,TEXT("upgrade"),Request(Id))));
        Elapse(Ready,Seconds[Level-1]*.01+180.);const auto Completed=TypeBuilding(Own(Ready),118);
        TestEqual(TEXT("Normal worker completion attains the purchased level"),Number(Completed,TEXT("level")),static_cast<double>(Level));
        TestEqual(TEXT("Completion restores the authored Railgun health"),Number(Completed,TEXT("hp")),Health[Level-1]);
        TestEqual(TEXT("Railgun keeps the four-cell native placement footprint"),Number(Completed,TEXT("size")),4.);
        if(!Load(*this,S,Ready.Serialize()))return false;
    }
    TestFalse(TEXT("No invented ninth Railgun upgrade is accepted"),Accepted(S.Execute(Owner,TEXT("upgrade"),Request(Id))));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMRailgunQuotaCancelTest,"BackyardMMO.Railgun.SourceQuantitiesCancellationAndOwnership",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMRailgunQuotaCancelTest::RunTest(const FString& Parameters)
{
    FSettingsGuard Guard;auto Save=Homes(*this,5);FBYMSimulation S;if(!Save||!Load(*this,S,Save))return false;
    if(!TestTrue(TEXT("Real Railgun construction starts"),Accepted(S.Execute(Owner,TEXT("build"),BuildRequest(1,1)))))return false;
    const auto Started=TypeBuilding(Own(S),118);const FString Id=String(Started,TEXT("id"));
    const auto Cancel=Obj();Cancel->SetStringField(TEXT("building"),Id);Cancel->SetStringField(TEXT("job"),String(Started,TEXT("jobId")));
    const double BeforeCancel=Wallet(S,TEXT("twigs")),Refund=Number(Child(Started,TEXT("cancelRefund")),TEXT("twigs"));
    TestFalse(TEXT("Other account cannot cancel the owned Railgun job"),Accepted(S.Execute(Other,TEXT("cancelConstruction"),Encode(Cancel))));
    TestFalse(TEXT("Missing job identity cannot cancel the paid work"),Accepted(S.Execute(Owner,TEXT("cancelConstruction"),Request(Id))));
    const auto Stale=Clone(Cancel);Stale->SetStringField(TEXT("job"),TEXT("stale-railgun-work"));
    TestFalse(TEXT("Stale job identity cannot cancel the current paid work"),Accepted(S.Execute(Owner,TEXT("cancelConstruction"),Encode(Stale))));
    TestTrue(TEXT("Owner can cancel its unfinished Railgun through the ordinary lifecycle"),Accepted(S.Execute(Owner,TEXT("cancelConstruction"),Encode(Cancel))));
    TestEqual(TEXT("Cancellation returns exactly its quoted storage-capped Twig refund"),Wallet(S,TEXT("twigs")),BeforeCancel+Refund);
    TestFalse(TEXT("Cancellation replay cannot create resources"),Accepted(S.Execute(Owner,TEXT("cancelConstruction"),Encode(Cancel))));
    for(int32 I=0;I<2;++I){if(!TestTrue(TEXT("Town Hall five buys its two original Railgun slots"),Accepted(S.Execute(Owner,TEXT("build"),BuildRequest(1+I*5,1)))))return false;Elapse(S,700);}
    TestFalse(TEXT("Town Hall five cannot build a third Railgun"),Accepted(S.Execute(Owner,TEXT("build"),BuildRequest(11,1))));
    Save=S.Serialize();SetTown(Yard(Save,Owner),6);FBYMSimulation Third;if(!Load(*this,Third,Save))return false;
    TestTrue(TEXT("Town Hall six unlocks the third original Railgun slot"),Accepted(Third.Execute(Owner,TEXT("build"),BuildRequest(11,1))));Elapse(Third,700);
    TestFalse(TEXT("Source maximum remains three Railguns"),Accepted(Third.Execute(Owner,TEXT("build"),BuildRequest(16,1))));
    TestEqual(TEXT("Quantity survives save and reload"),CountType(Own(Third),118),3);return true;
}
}
#endif
