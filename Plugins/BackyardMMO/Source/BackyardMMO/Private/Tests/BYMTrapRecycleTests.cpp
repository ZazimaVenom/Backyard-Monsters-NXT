#include "BYMSimulation.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "BYMTrapTestFixture.h"
namespace BYMTrapTests
{
inline FObject RecycleRequest(const FObject& BuildingObject)
{
    FObject Request=Obj();Request->SetStringField(TEXT("building"),String(BuildingObject,TEXT("id")));
    Request->SetObjectField(TEXT("expectedRefund"),Clone(Child(Child(BuildingObject,TEXT("trap")),TEXT("recycleRefund"))));return Request;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMTrapRecycleAuthorityTest,"BackyardMMO.Traps.CompletedRecycleHalfCostAuthorityAndReplay",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMTrapRecycleAuthorityTest::RunTest(const FString& Parameters)
{
    FSettingsGuard Guard;
    for(const int32 Type:{24,117})
    {
        FObject Save=Homes(*this);FBYMSimulation S;if(!Save||!Load(*this,S,Save)||!FinishBuild(*this,S,Type,1,1))return false;
        const FObject Built=TypeBuilding(Own(S),Type),Info=Child(Built,TEXT("trap")),Before=Clone(Child(Own(S),TEXT("resources")));
        if(!TestTrue(TEXT("Owner can recycle a completed unspent trap"),Flag(Info,TEXT("canRecycle"))))return false;
        const double Half=Type==24?500.:25000.;
        for(const TCHAR* Resource:{TEXT("twigs"),TEXT("pebbles"),TEXT("putty")})
        {
            TestEqual(TEXT("Source recycling returns half each paid resource"),Number(Child(Info,TEXT("recycleRefund")),Resource),Half);
            TestEqual(TEXT("Nominal owner quote keeps the source half-cost value"),Number(Child(Info,TEXT("recycleNominalRefund")),Resource),Half);
        }
        TestEqual(TEXT("Recycling cannot invent Goo for a trap that cost no Goo"),Number(Child(Info,TEXT("recycleRefund")),TEXT("goo")),0.);
        const FString Request=Encode(RecycleRequest(Built));
        TestFalse(TEXT("Another account cannot recycle the owner's trap"),Accepted(S.Execute(Other,TEXT("recycleTrap"),Request)));
        FObject Bad=RecycleRequest(Built);Child(Bad,TEXT("expectedRefund"))->SetNumberField(TEXT("twigs"),Half+1);
        TestFalse(TEXT("Host rejects an altered refund confirmation"),Accepted(S.Execute(Owner,TEXT("recycleTrap"),Encode(Bad))));
        Bad=RecycleRequest(Built);Bad->SetStringField(TEXT("building"),String(TypeBuilding(Own(S),14),TEXT("id")));
        TestFalse(TEXT("Trap recycling cannot remove the Town Hall"),Accepted(S.Execute(Owner,TEXT("recycleTrap"),Encode(Bad))));
        if(!TestTrue(TEXT("Exact owner refund confirmation recycles once"),Accepted(S.Execute(Owner,TEXT("recycleTrap"),Request))))return false;
        for(const TCHAR* Resource:{TEXT("twigs"),TEXT("pebbles"),TEXT("putty")})
            TestEqual(TEXT("The actual wallet receives exactly the quoted half-cost refund"),Number(Child(Own(S),TEXT("resources")),Resource),Number(Before,Resource)+Half);
        TestEqual(TEXT("The recycled completed trap is removed immediately"),CountType(Own(S),Type),0);
        TestFalse(TEXT("Replay cannot refund the same trap twice"),Accepted(S.Execute(Owner,TEXT("recycleTrap"),Request)));
        FBYMSimulation Reload;if(!Load(*this,Reload,S.Serialize()))return false;
        TestEqual(TEXT("Host save reload cannot restore a recycled trap"),CountType(Own(Reload),Type),0);
        TestFalse(TEXT("Replay after host reload also cannot grant a second refund"),Accepted(Reload.Execute(Owner,TEXT("recycleTrap"),Request)));
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMTrapRecycleCapTest,"BackyardMMO.Traps.RecycleStorageCapStaleQuoteAndConstructionCancellation",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMTrapRecycleCapTest::RunTest(const FString& Parameters)
{
    FSettingsGuard Guard;FObject Save=Homes(*this);FBYMSimulation Seed;if(!Save||!Load(*this,Seed,Save)||!FinishBuild(*this,Seed,24,1,1))return false;
    const double Capacity=Number(Own(Seed),TEXT("storageCapacity"));
    const FString OldQuote=Encode(RecycleRequest(TypeBuilding(Own(Seed),24)));Save=Seed.Serialize();const auto Wallet=Child(Yard(Save,Owner),TEXT("resources"));
    Wallet->SetNumberField(TEXT("twigs"),Capacity-100.);Wallet->SetNumberField(TEXT("pebbles"),Capacity);Wallet->SetNumberField(TEXT("putty"),Capacity-250.);
    FBYMSimulation S;if(!Load(*this,S,Save))return false;const auto Built=TypeBuilding(Own(S),24),Info=Child(Built,TEXT("trap")),Quote=Child(Info,TEXT("recycleRefund"));
    TestEqual(TEXT("Twigs refund is bounded by actual remaining storage"),Number(Quote,TEXT("twigs")),100.);
    TestEqual(TEXT("A full Pebble store quotes zero refund"),Number(Quote,TEXT("pebbles")),0.);
    TestEqual(TEXT("Putty independently uses its remaining storage"),Number(Quote,TEXT("putty")),250.);
    TestEqual(TEXT("Nominal half-cost remains distinct from a storage-capped quote"),Number(Child(Info,TEXT("recycleNominalRefund")),TEXT("pebbles")),500.);
    TestFalse(TEXT("An earlier refund confirmation cannot silently lose resources after capacity changes"),Accepted(S.Execute(Owner,TEXT("recycleTrap"),OldQuote)));
    if(!TestTrue(TEXT("Fresh exact capacity quote permits recycling"),Accepted(S.Execute(Owner,TEXT("recycleTrap"),Encode(RecycleRequest(Built))))))return false;
    for(const TCHAR* Resource:{TEXT("twigs"),TEXT("pebbles"),TEXT("putty")})TestEqual(TEXT("Recycling never overflows storage"),Number(Child(Own(S),TEXT("resources")),Resource),Capacity);
    const auto Before=Clone(Child(Own(S),TEXT("resources")));
    if(!TestTrue(TEXT("A new Heavy Trap can start normal worker construction"),Accepted(S.Execute(Owner,TEXT("build"),BuildRequest(117,1,1)))))return false;
    const auto Unfinished=TypeBuilding(Own(S),117);
    TestFalse(TEXT("Unfinished trap cannot use completed recycling"),Flag(Child(Unfinished,TEXT("trap")),TEXT("canRecycle")));
    TestFalse(TEXT("A client cannot bypass the unfinished trap recycling rule"),Accepted(S.Execute(Owner,TEXT("recycleTrap"),Encode(RecycleRequest(Unfinished)))));
    FObject Cancel=Obj();Cancel->SetStringField(TEXT("building"),String(Unfinished,TEXT("id")));Cancel->SetStringField(TEXT("job"),String(Unfinished,TEXT("jobId")));
    if(!TestTrue(TEXT("Existing job-identity cancellation remains available for unfinished traps"),Accepted(S.Execute(Owner,TEXT("cancelConstruction"),Encode(Cancel)))))return false;
    for(const TCHAR* Resource:{TEXT("twigs"),TEXT("pebbles"),TEXT("putty")})TestEqual(TEXT("Unfinished cancellation preserves the original full-cost refund"),Number(Child(Own(S),TEXT("resources")),Resource),Number(Before,Resource));
    TestFalse(TEXT("Cancelled trap construction cannot be refunded twice"),Accepted(S.Execute(Owner,TEXT("cancelConstruction"),Encode(Cancel))));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMTrapRecycleBattleTest,"BackyardMMO.Traps.UnderAttackTrapCannotBeRecycled",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMTrapRecycleBattleTest::RunTest(const FString& Parameters)
{
    FSettingsGuard Guard;FObject Save=CombatBase(*this);FBYMSimulation S;if(!Save||!Load(*this,S,Save))return false;
    const FString Quote=Encode(RecycleRequest(TypeBuilding(Own(S,Other),24)));
    if(!TestTrue(TEXT("A real invasion starts before defender's stale recycling click arrives"),Accepted(S.Execute(Owner,TEXT("invade"),TEXT("{\"target\":\"lab-defender\"}")))))return false;
    TestFalse(TEXT("An active defender's trap cannot be recycled away during combat"),Accepted(S.Execute(Other,TEXT("recycleTrap"),Quote)));
    TestTrue(TEXT("Rejected busy recycling leaves the armed trap intact"),HasHidden(S));
    TestFalse(TEXT("Owner metadata withdraws recycling availability while attacked"),Flag(Child(TypeBuilding(Own(S,Other),24),TEXT("trap")),TEXT("canRecycle")));
    return true;
}
}
#endif
