#include "BYMSimulation.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "BYMChampionTestFixture.h"
#include "BYMExperience.h"
namespace BYMAdminGrantTests
{
using namespace BYMChampionTests;
struct FGrantSettings : BYMChampionTests::FSettingsGuard
{
    const int32 PriorStarting=S->StartingResources,PriorShiny=S->StartingShiny;
    FGrantSettings(){S->StartingResources=0;S->StartingShiny=0;}
    ~FGrantSettings(){S->StartingResources=PriorStarting;S->StartingShiny=PriorShiny;}
};
inline bool Create(FAutomationTestBase& T,FBYMSimulation& S)
{
    FString Error;if(!BYMChampionTests::Load(T,S,nullptr))return false;
    if(!S.AddPlayer(Owner,TEXT("Grant Owner"),Error)||!S.AddPlayer(Other,TEXT("Offline Target"),Error)){T.AddError(Error);return false;}return true;
}
inline FObject State(const FBYMSimulation& S,const FString& Id=Owner){return Yard(S.Serialize(),Id);}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMAdminGrantSuccessTest,"BackyardMMO.AdminGrants.AllSixKindsCommitExactBalancesAndSurviveReload",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMAdminGrantSuccessTest::RunTest(const FString& Parameters)
{
    FGrantSettings Guard;FBYMSimulation S;if(!Create(*this,S))return false;
    const TCHAR* Kinds[6]={TEXT("giveshiny"),TEXT("giveresource"),TEXT("giveresources"),TEXT("givemonster"),TEXT("givexp"),TEXT("giverp")};
    const TCHAR* Items[6]={TEXT(""),TEXT("pebbles"),TEXT(""),TEXT("c1"),TEXT(""),TEXT("")};
    int32 Commits=0;FObject Saved;FString Result,Error;
    for(int32 I=0;I<6;++I)
    {
        const int64 Amount=I==3?2:25;
        const bool Ok=S.GrantAdmin(Owner,Kinds[I],Items[I],Amount,[&](FString&){++Commits;Saved=S.Serialize();return true;},Result,Error);
        TestTrue(FString(TEXT("Committed grant: "))+Kinds[I],Ok);TestTrue(TEXT("Successful grant has an exact result description"),!Result.IsEmpty());TestTrue(TEXT("Successful grant clears errors"),Error.IsEmpty());
        TestEqual(TEXT("Each valid grant makes exactly one save attempt"),Commits,I+1);
    }
    const auto Y=State(S);TestEqual(TEXT("Shiny balance receives the exact grant"),Number(Child(Y,TEXT("economy")),TEXT("shiny")),25.);
    TestEqual(TEXT("Single resource and all-resource grants combine once"),Number(Child(Y,TEXT("resources")),TEXT("pebbles")),50.);
    for(const TCHAR* Type:{TEXT("twigs"),TEXT("putty"),TEXT("goo")})TestEqual(TEXT("All-resource grant awards the same requested amount of each"),Number(Child(Y,TEXT("resources")),Type),25.);
    TestEqual(TEXT("Ordinary unlocked monsters enter ready stock"),Number(Child(Y,TEXT("army")),TEXT("C1")),2.);
    TestEqual(TEXT("Grant does not alter monster research level"),Number(Child(Y,TEXT("monsterLevels")),TEXT("C1")),1.);
    TestEqual(TEXT("Experience is earned player XP, not a Town Hall level"),Number(Y,TEXT("earnedExperience")),25.);
    TestEqual(TEXT("Ranking grant affects RP independently of XP"),Number(Y,TEXT("rp")),25.);
    TestEqual(TEXT("Unrelated account is untouched"),Number(Child(State(S,Other),TEXT("economy")),TEXT("shiny")),0.);
    FBYMSimulation Reload;if(!BYMChampionTests::Load(*this,Reload,Saved))return false;
    TestEqual(TEXT("Committed Shiny survives host reload"),Number(Child(State(Reload),TEXT("economy")),TEXT("shiny")),25.);
    TestEqual(TEXT("Committed ready monsters survive host reload"),Number(Child(State(Reload),TEXT("army")),TEXT("C1")),2.);
    TestEqual(TEXT("Committed RP survives host reload"),Number(State(Reload),TEXT("rp")),25.);
    TestTrue(TEXT("Offline account uses the same authoritative transaction"),Reload.GrantAdmin(Other,TEXT("giveshiny"),TEXT(""),100,[&](FString&){Saved=Reload.Serialize();return true;},Result,Error));
    TestEqual(TEXT("Offline target receives the grant without a session"),Number(Child(Yard(Saved,Other),TEXT("economy")),TEXT("shiny")),100.);
    TestFalse(TEXT("Gameplay commands cannot invoke the local host grant API"),Accepted(S.Execute(Owner,TEXT("giveshiny"),TEXT("{\"amount\":1000}"))));
    TestFalse(TEXT("A forged generic administrative gameplay request is rejected"),Accepted(S.Execute(Owner,TEXT("GrantAdmin"),TEXT("{\"kind\":\"givexp\",\"amount\":1000}"))));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMAdminGrantRollbackTest,"BackyardMMO.AdminGrants.SaveFailureRollsBackEveryKindWithoutWorldReload",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMAdminGrantRollbackTest::RunTest(const FString& Parameters)
{
    FGrantSettings Guard;FBYMSimulation S;if(!Create(*this,S))return false;
    const TCHAR* Kinds[6]={TEXT("giveshiny"),TEXT("giveresource"),TEXT("giveresources"),TEXT("givemonster"),TEXT("givexp"),TEXT("giverp")};
    const TCHAR* Items[6]={TEXT(""),TEXT("goo"),TEXT(""),TEXT("C1"),TEXT(""),TEXT("")};
    FString Result,Error;int32 Commits=0;
    for(int32 I=0;I<6;++I)
    {
        const FString Before=Encode(S.Serialize());bool SawCandidate=false;
        TestFalse(TEXT("Disk failure prevents grant success"),S.GrantAdmin(Owner,Kinds[I],Items[I],I==3?1:25,[&](FString& E){++Commits;SawCandidate=Encode(S.Serialize())!=Before;E=TEXT("simulated disk full");return false;},Result,Error));
        TestTrue(TEXT("The synchronous saver saw the candidate grant before deciding"),SawCandidate);
        TestTrue(TEXT("Original save failure remains visible to the host"),Error.Contains(TEXT("simulated disk full")));
        TestTrue(TEXT("Failure explicitly reports a rolled-back grant"),Error.Contains(TEXT("rolled back")));
        TestTrue(TEXT("Failed grant cannot retain a success description"),Result.IsEmpty());
        TestEqual(TEXT("Exact world state is unchanged after per-target rollback"),Encode(S.Serialize()),Before);
        TestEqual(TEXT("A valid grant attempts one save even when storage fails"),Commits,I+1);
    }
    TestFalse(TEXT("Failed new-species entry is removed instead of retained as zero"),Child(State(S),TEXT("army"))->HasField(TEXT("C1")));
    TestTrue(TEXT("Host can retry after the underlying save problem is resolved"),S.GrantAdmin(Owner,TEXT("givemonster"),TEXT("C1"),2,[](FString&){return true;},Result,Error));
    const FString ExistingBefore=Encode(S.Serialize());
    TestFalse(TEXT("Failure on existing species also rolls back"),S.GrantAdmin(Owner,TEXT("givemonster"),TEXT("C1"),1,[](FString& E){E=TEXT("disk failure");return false;},Result,Error));
    TestEqual(TEXT("Rollback preserves an existing inventory entry and exact count"),Encode(S.Serialize()),ExistingBefore);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMAdminGrantValidationTest,"BackyardMMO.AdminGrants.RejectInvalidTargetsTypesAmountsBeforeSaving",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMAdminGrantValidationTest::RunTest(const FString& Parameters)
{
    FGrantSettings Guard;FBYMSimulation S;if(!Create(*this,S))return false;FString Result,Error;int32 Commits=0;
    auto Commit=[&](FString&){++Commits;return true;};const FString Before=Encode(S.Serialize());
    for(const int64 Amount:{-1LL,0LL,1000000001LL,9223372036854775807LL})
        TestFalse(TEXT("Whole-amount cap is enforced again by the native transaction"),S.GrantAdmin(Owner,TEXT("giveshiny"),TEXT(""),Amount,Commit,Result,Error));
    TestFalse(TEXT("Missing account yard cannot be granted currency"),S.GrantAdmin(TEXT("missing"),TEXT("giveshiny"),TEXT(""),1,Commit,Result,Error));
    TestFalse(TEXT("Unknown native grant kind cannot mutate arbitrary game fields"),S.GrantAdmin(Owner,TEXT("setadmin"),TEXT(""),1,Commit,Result,Error));
    TestFalse(TEXT("Unexpected item is not ignored by a scalar grant"),S.GrantAdmin(Owner,TEXT("giveshiny"),TEXT("twigs"),1,Commit,Result,Error));
    for(const TCHAR* Item:{TEXT("shiny"),TEXT("wood"),TEXT("1"),TEXT(""),TEXT("twigs goo")})
        TestFalse(TEXT("Resource identity must be one of the four original banks"),S.GrantAdmin(Owner,TEXT("giveresource"),Item,1,Commit,Result,Error));
    for(const TCHAR* Item:{TEXT("G1"),TEXT("G5"),TEXT("IC1"),TEXT("C16"),TEXT("C17"),TEXT("C18"),TEXT("C19"),TEXT("C01"),TEXT("C2"),TEXT(""),TEXT("Pokey")})
        TestFalse(TEXT("Monster grant cannot invent a champion, event unit or locked unlock"),S.GrantAdmin(Owner,TEXT("givemonster"),Item,1,Commit,Result,Error));
    TestEqual(TEXT("Invalid native requests never call persistence"),Commits,0);
    TestEqual(TEXT("Every rejected request leaves the exact world unchanged"),Encode(S.Serialize()),Before);
    Guard.S->RivalBotCount=1;FBYMSimulation Bots;if(!BYMChampionTests::Load(*this,Bots,nullptr))return false;
    TestFalse(TEXT("Rival bots are not registered human grant targets"),Bots.GrantAdmin(TEXT("bot-000001"),TEXT("giveshiny"),TEXT(""),1,Commit,Result,Error));
    TestEqual(TEXT("A bot-target rejection does not call persistence"),Commits,0);return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMAdminGrantLimitsTest,"BackyardMMO.AdminGrants.ExactSaveCapsAtomicResourceBatchAndFreeHousing",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMAdminGrantLimitsTest::RunTest(const FString& Parameters)
{
    FGrantSettings Guard;FBYMSimulation S;if(!Create(*this,S))return false;FString Result,Error;int32 Commits=0;
    auto Commit=[&](FString&){++Commits;return true;};
    TestTrue(TEXT("Exactly one billion Shiny is representable and grantable from zero"),S.GrantAdmin(Owner,TEXT("giveshiny"),TEXT(""),1000000000,Commit,Result,Error));
    TestEqual(TEXT("Shiny reaches the exact saved upper bound"),Number(Child(State(S),TEXT("economy")),TEXT("shiny")),1000000000.);
    TestFalse(TEXT("Overflow is rejected instead of silently clipping the grant"),S.GrantAdmin(Owner,TEXT("giveshiny"),TEXT(""),1,Commit,Result,Error));
    auto Save=S.Serialize();auto Y=Yard(Save,Owner);const double Capacity=Number(Own(S),TEXT("storageCapacity"));
    Child(Y,TEXT("resources"))->SetNumberField(TEXT("putty"),Capacity-1.);
    Y->SetNumberField(TEXT("earnedExperience"),static_cast<double>(BYMExperience::MaximumPoints-1));Y->SetNumberField(TEXT("rp"),-1000000000.);
    if(!BYMChampionTests::Load(*this,S,Save))return false;
    const FString Before=Encode(S.Serialize());const int32 BeforeCommits=Commits;
    TestFalse(TEXT("One full bank rejects the complete all-four grant"),S.GrantAdmin(Owner,TEXT("giveresources"),TEXT(""),2,Commit,Result,Error));
    TestEqual(TEXT("An unfittable four-bank grant has zero partial resource changes"),Encode(S.Serialize()),Before);
    TestEqual(TEXT("Capacity rejection never attempts persistence"),Commits,BeforeCommits);
    TestTrue(TEXT("Exactly fitting all-four grant succeeds atomically"),S.GrantAdmin(Owner,TEXT("giveresources"),TEXT(""),1,Commit,Result,Error));
    TestEqual(TEXT("Tightest bank reaches exact storage capacity"),Number(Child(State(S),TEXT("resources")),TEXT("putty")),Capacity);
    TestFalse(TEXT("XP refuses an award larger than its exact remaining saved range"),S.GrantAdmin(Owner,TEXT("givexp"),TEXT(""),2,Commit,Result,Error));
    TestTrue(TEXT("XP can reach its exact integer-safe saved maximum"),S.GrantAdmin(Owner,TEXT("givexp"),TEXT(""),1,Commit,Result,Error));
    TestEqual(TEXT("XP is not silently saturated below the reported amount"),Number(State(S),TEXT("earnedExperience")),static_cast<double>(BYMExperience::MaximumPoints));
    TestTrue(TEXT("A positive RP grant handles an existing negative ladder balance"),S.GrantAdmin(Owner,TEXT("giverp"),TEXT(""),1000000000,Commit,Result,Error));
    TestEqual(TEXT("Ranking addition is exact across negative-to-zero"),Number(State(S),TEXT("rp")),0.);
    TestTrue(TEXT("RP reaches the original saved maximum exactly"),S.GrantAdmin(Owner,TEXT("giverp"),TEXT(""),1000000000,Commit,Result,Error));
    TestFalse(TEXT("Ranking overflow cannot wrap or silently clip"),S.GrantAdmin(Owner,TEXT("giverp"),TEXT(""),1,Commit,Result,Error));
    const int32 Pokeys=static_cast<int32>(Number(Own(S),TEXT("housingCapacity")))/10;
    TestTrue(TEXT("Source-level Pokeys exactly fill currently free Housing"),S.GrantAdmin(Owner,TEXT("givemonster"),TEXT("C1"),Pokeys,Commit,Result,Error));
    TestFalse(TEXT("One more monster is rejected when Housing is full"),S.GrantAdmin(Owner,TEXT("givemonster"),TEXT("C1"),1,Commit,Result,Error));
    TestEqual(TEXT("Housing rejection retains exact ready count"),Number(Child(State(S),TEXT("army")),TEXT("C1")),static_cast<double>(Pokeys));
    FBYMSimulation Reload;TestTrue(TEXT("All exact-cap values still load through production save validation"),BYMChampionTests::Load(*this,Reload,S.Serialize()));return true;
}
}
#endif
