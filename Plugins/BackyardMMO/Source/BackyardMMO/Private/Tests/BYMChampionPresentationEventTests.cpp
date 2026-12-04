#include "BYMSimulation.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "BYMChampionTestFixture.h"
namespace BYMChampionPresentationTests
{
using namespace BYMChampionTests;
inline FArray Receipts(const FBYMSimulation& S)
{ return Array(Champions(S),TEXT("presentationEvents")); }
inline FObject Receipt(const FBYMSimulation& S,int32 Index)
{ const FArray Entries=Receipts(S); return Entries.IsValidIndex(Index)?Entries[Index]->AsObject():FObject(); }

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMChampionFoodPresentationEventTest,"BackyardMMO.Champions.PresentationFoodReceiptUsesConsumedPreEvolutionArmy",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMChampionFoodPresentationEventTest::RunTest(const FString& Parameters)
{
    BYMChampionTests::FSettingsGuard Guard; auto Save=RaisedSave(*this,TEXT("G3")); if(!Save)return false;
    // The third normal meal evolves Fomor, but its consumed Bolt army has its
    // independently researched level and the pre-evolution diet.
    SavedChampion(Save)->SetNumberField(TEXT("feeds"),2);
    Child(Yard(Save,Owner),TEXT("monsterLevels"))->SetNumberField(TEXT("C3"),6);
    FBYMSimulation S; if(!BYMChampionTests::Load(*this,S,Save))return false;
    TestEqual(TEXT("Reload starts without historical cosmetic receipts"),Receipts(S).Num(),0);
    const auto Early=Action(S,TEXT("feed"));
    TestFalse(TEXT("A rejected early feed produces no walk"),Accepted(Invoke(S,Early)));
    TestEqual(TEXT("Rejected early feeding does not append a receipt"),Receipts(S).Num(),0);
    Until(S,Number(Active(S),TEXT("feedReadyAt"))+1.);
    const double FoodBefore=Army(S,TEXT("C3")),MoneyBefore=Shiny(S); const auto Feed=Action(S,TEXT("feed"));
    if(!Do(*this,S,Feed,TEXT("Feed Fomor's third original meal")))return false;
    TestEqual(TEXT("The paid diet is consumed immediately, before animation"),Army(S,TEXT("C3")),FoodBefore-10.);
    TestEqual(TEXT("Normal feeding does not spend Shiny"),Shiny(S),MoneyBefore);
    TestEqual(TEXT("Economy evolves immediately rather than awaiting local walkers"),Number(Active(S),TEXT("level")),2.);
    if(!TestEqual(TEXT("One accepted normal meal emits one grouped receipt"),Receipts(S).Num(),1))return false;
    const FObject E=Receipt(S,0); const FArray Food=Array(E,TEXT("food"));
    TestEqual(TEXT("The receipt represents ordinary monster feeding"),String(E,TEXT("kind")),FString(TEXT("feed")));
    TestEqual(TEXT("Receipt captures the pre-evolution champion level"),Number(E,TEXT("level")),1.);
    TestEqual(TEXT("Persistent individual remains the recipient after evolving"),String(E,TEXT("champion")),String(Active(S),TEXT("id")));
    TestTrue(TEXT("Event has a unique replay identity"),!String(E,TEXT("id")).IsEmpty());
    TestTrue(TEXT("Event carries the authoritative accepted-command clock"),FMath::Abs(Number(E,TEXT("at"))-Now(S))<.001);
    TestTrue(TEXT("Champion travel speed uses the source 27-times clock"),FMath::Abs(Number(E,TEXT("sourceSpeedPixelsPerSecond"))-32.4)<.00001);
    TestFalse(TEXT("Level-one Fomor is grounded"),Flag(E,TEXT("flying")));
    if(!TestEqual(TEXT("Level-one Fomor's diet has one source species"),Food.Num(),1))return false;
    const FObject Item=Food[0]->AsObject();
    TestEqual(TEXT("Original diet species is Bolt"),String(Item,TEXT("type")),FString(TEXT("C3")));
    TestEqual(TEXT("Receipt keeps exactly ten consumed Bolts"),Number(Item,TEXT("count")),10.);
    TestEqual(TEXT("Food uses its attained research level"),Number(Item,TEXT("level")),6.);
    TestTrue(TEXT("Food walk uses source move speed at its attained level"),FMath::Abs(Number(Item,TEXT("speed"))-57.6)<.00001);
    TestEqual(TEXT("Giblet quantity source is attained Bolt Goo cost, not a payout"),Number(Item,TEXT("goo")),2400.);
    TestEqual(TEXT("Food targets the actual owned Cage"),String(Child(E,TEXT("target")),TEXT("building")),Owner+TEXT("-cage"));
    TestTrue(TEXT("Missing visible food can spawn from captured original Housing origins"),Array(E,TEXT("housing")).Num()>0);
    const FString AcceptedId=String(E,TEXT("id"));
    TestFalse(TEXT("Replaying an accepted quote cannot append another receipt"),Accepted(Invoke(S,Feed)));
    TestEqual(TEXT("Repeated snapshots and rejected replay retain one receipt"),Receipts(S).Num(),1);
    TestEqual(TEXT("A repeated snapshot preserves the same receipt identity"),String(Receipt(S,0),TEXT("id")),AcceptedId);
    Until(S,Number(Active(S),TEXT("feedReadyAt"))+1.);
    TestEqual(TEXT("Previous meal presentation expires while waiting for the next source meal"),Receipts(S).Num(),0);
    if(!Do(*this,S,Action(S,TEXT("feedShiny")),TEXT("Paid feeding has no consumed monster walkers")))return false;
    TestEqual(TEXT("Shiny feeding does not invent sacrificial monsters"),Receipts(S).Num(),0);
    TestEqual(TEXT("Shiny feeding leaves ready monster stock unchanged"),Army(S,TEXT("C3")),FoodBefore-10.);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMChampionJourneyPresentationEventTest,"BackyardMMO.Champions.PresentationFreezeThawReleaseAreImmediateOrderedAndUnique",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMChampionJourneyPresentationEventTest::RunTest(const FString& Parameters)
{
    BYMChampionTests::FSettingsGuard Guard; FBYMSimulation S; const auto Save=Homes(*this);
    if(!Save||!BYMChampionTests::Load(*this,S,Save)||!Raise(*this,S,TEXT("G3")))return false;
    if(!Do(*this,S,Action(S,TEXT("evolve")),TEXT("Evolve Fomor to two"))||!Do(*this,S,Action(S,TEXT("evolve")),TEXT("Evolve Fomor to three")))return false;
    TestEqual(TEXT("Raising and evolution do not invent source transition effects"),Receipts(S).Num(),0);
    const FString Individual=String(Active(S),TEXT("id")); const double Money=Shiny(S),At=Now(S);
    const auto Freeze=Action(S,TEXT("freeze"));
    if(!Do(*this,S,Freeze,TEXT("Freeze flying Fomor")))return false;
    TestFalse(TEXT("Frozen economic state is committed before the walk finishes"),Active(S).IsValid());
    TestEqual(TEXT("Frozen roster owns the same unique champion immediately"),String(Frozen(S),TEXT("id")),Individual);
    TestFalse(TEXT("Another player cannot use the frozen champion quote"),Accepted(Invoke(S,FrozenAction(S,TEXT("thaw")),Other)));
    TestEqual(TEXT("Failed cross-account commands emit no extra event"),Receipts(S).Num(),1);
    if(!Do(*this,S,FrozenAction(S,TEXT("thaw")),TEXT("Thaw before the prior cosmetic walk completes")))return false;
    TestEqual(TEXT("Thaw immediately restores the original active champion"),String(Active(S),TEXT("id")),Individual);
    const auto Release=Action(S,TEXT("release")); if(!Do(*this,S,Release,TEXT("Release restored Fomor through original Juicer")))return false;
    TestFalse(TEXT("Release is committed before the Juicer walk finishes"),Active(S).IsValid());
    TestEqual(TEXT("Release grants no invented Shiny refund"),Shiny(S),Money);
    if(!TestEqual(TEXT("Rapid freeze, thaw and release preserve three ordered receipts"),Receipts(S).Num(),3))return false;
    const TCHAR* Kinds[3]={TEXT("freeze"),TEXT("thaw"),TEXT("release")};
    const int32 Sources[3]={114,119,114},Targets[3]={119,114,9}; TSet<FString> Ids;
    for(int32 I=0;I<3;++I)
    {
        const FObject E=Receipt(S,I); const FString Identity=String(E,TEXT("id"));
        TestEqual(TEXT("Equal-timestamp receipts retain successful command order"),String(E,TEXT("kind")),FString(Kinds[I]));
        TestEqual(TEXT("Every route retains its original individual"),String(E,TEXT("champion")),Individual);
        TestEqual(TEXT("Same-timestamp events keep the authoritative accepted time"),Number(E,TEXT("at")),At);
        TestEqual(TEXT("Captured source structure has its real original type"),Number(Child(E,TEXT("source")),TEXT("type")),static_cast<double>(Sources[I]));
        TestEqual(TEXT("Captured destination structure has its real original type"),Number(Child(E,TEXT("target")),TEXT("type")),static_cast<double>(Targets[I]));
        TestTrue(TEXT("Flying evolution is retained on all lifecycle journeys"),Flag(E,TEXT("flying")));
        TestEqual(TEXT("Journeys cannot create a fake food diet"),Array(E,TEXT("food")).Num(),0);
        TestTrue(TEXT("Each command gets a distinct fresh event identity"),!Identity.IsEmpty()&&!Ids.Contains(Identity)); Ids.Add(Identity);
    }
    if(!Raise(*this,S,TEXT("G3")))return false;
    TestTrue(TEXT("Recreated same-species champion has a different persistent identity"),String(Active(S),TEXT("id"))!=Individual);
    TestEqual(TEXT("A recreated champion does not rewrite its predecessor's event"),String(Receipt(S,2),TEXT("champion")),Individual);
    TestFalse(TEXT("Stale release cannot delete the new same-species champion"),Accepted(Invoke(S,Release)));
    TestFalse(TEXT("Stale freeze cannot freeze the new individual"),Accepted(Invoke(S,Freeze)));
    TestEqual(TEXT("Rejected stale operations leave the cosmetic queue unchanged"),Receipts(S).Num(),3);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMChampionPresentationPrivacyTest,"BackyardMMO.Champions.PresentationOwnerHomeOnlyAndNoBattleOrSavedHistory",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMChampionPresentationPrivacyTest::RunTest(const FString& Parameters)
{
    BYMChampionTests::FSettingsGuard Guard; FBYMSimulation S; const auto Save=Homes(*this);
    if(!Save||!BYMChampionTests::Load(*this,S,Save)||!Raise(*this,S)||!Do(*this,S,Action(S,TEXT("freeze")),TEXT("Queue private freeze presentation")))return false;
    const FString EventId=String(Receipt(S,0),TEXT("id"));
    const FString Scout=S.Snapshot(Owner,Other),Visitor=S.Snapshot(Other,Owner);
    TestEqual(TEXT("Owner scouting a rival gets no unseen home transition history"),Array(Child(Decode(Scout),TEXT("champions")),TEXT("presentationEvents")).Num(),0);
    TestFalse(TEXT("Owner's hidden home journey identity is absent from scouting bytes"),Scout.Contains(EventId));
    TestFalse(TEXT("A visitor cannot receive another owner's private journey identity"),Visitor.Contains(EventId));
    TestFalse(TEXT("Public yard data never carries the transition array"),Own(S)->HasField(TEXT("presentationEvents")));
    TestFalse(TEXT("The private home summary does not duplicate transition receipts"),Child(OwnSnapshot(S),TEXT("home"))->HasField(TEXT("presentationEvents")));
    TestFalse(TEXT("Ladder does not contain private transition history"),S.Ladder(0).Contains(EventId));
    const FObject Committed=S.Serialize();
    TestFalse(TEXT("Transient walks are not written into the authoritative saved world"),Encode(Committed).Contains(EventId));
    TestFalse(TEXT("Champion save schema contains no presentation array"),SavedChampions(Committed)->HasField(TEXT("presentationEvents")));
    FBYMSimulation Reload; if(!BYMChampionTests::Load(*this,Reload,Committed))return false;
    TestEqual(TEXT("Host reload begins quiet rather than replaying historical animations"),Receipts(Reload).Num(),0);
    TestEqual(TEXT("Reload retains frozen economic ownership"),String(Frozen(Reload),TEXT("id")),String(Frozen(S),TEXT("id")));
    if(!Do(*this,Reload,FrozenAction(Reload,TEXT("thaw")),TEXT("Thaw after host reload")))return false;
    TestTrue(TEXT("New host receipts never reuse pre-reload event identities"),String(Receipt(Reload,0),TEXT("id"))!=EventId);
    if(!TestTrue(TEXT("Privacy fixture starts a real host invasion"),Accepted(S.Execute(Owner,TEXT("invade"),TEXT("{\"target\":\"lab-defender\"}")))))return false;
    TestEqual(TEXT("An attacking player's own-home snapshot suppresses old journeys"),Receipts(S).Num(),0);
    TestEqual(TEXT("Viewed invasion snapshot has no hidden home journey history"),Array(Child(Decode(S.Snapshot(Owner,Other)),TEXT("champions")),TEXT("presentationEvents")).Num(),0);
    TestFalse(TEXT("Unknown session owner gets no event identity"),S.Snapshot(TEXT("unknown-account"),Owner).Contains(EventId));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMChampionPresentationBoundsTest,"BackyardMMO.Champions.PresentationBoundedHistoryExpiryAndNoContinuousEvents",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMChampionPresentationBoundsTest::RunTest(const FString& Parameters)
{
    BYMChampionTests::FSettingsGuard Guard; FBYMSimulation S; const auto Save=Homes(*this);
    if(!Save||!BYMChampionTests::Load(*this,S,Save)||!Raise(*this,S))return false;
    FString First; TSet<FString> AllIds;
    for(int32 I=0;I<24;++I)
    {
        const auto Quote=(I%2)==0?Action(S,TEXT("freeze")):FrozenAction(S,TEXT("thaw"));
        if(!Do(*this,S,Quote,TEXT("Rapid bounded lifecycle command")))return false;
        const FArray Current=Receipts(S); const FString Identity=String(Current.Last()->AsObject(),TEXT("id"));
        if(I==0)First=Identity;
        TestTrue(TEXT("Every successful command gets one non-reused event identity"),!Identity.IsEmpty()&&!AllIds.Contains(Identity));AllIds.Add(Identity);
        TestEqual(TEXT("Retained owner history never exceeds sixteen receipts"),Current.Num(),FMath::Min(16,I+1));
    }
    TestFalse(TEXT("The oldest rapid receipt is removed when the queue fills"),Encode(Champions(S)).Contains(First));
    const FString Last=String(Receipt(S,15),TEXT("id"));
    const double FoodBefore=Army(S,TEXT("C2")),MoneyBefore=Shiny(S); const FString Individual=String(Active(S),TEXT("id"));
    Elapse(S,119.);
    TestEqual(TEXT("Quiet host ticks do not append movement-frame events"),Receipts(S).Num(),16);
    TestEqual(TEXT("Quiet snapshots retain the same last command receipt"),String(Receipt(S,15),TEXT("id")),Last);
    Elapse(S,1.);
    TestEqual(TEXT("History expires at the exact 120-second boundary"),Receipts(S).Num(),0);
    TestEqual(TEXT("Cosmetic expiry cannot refund or consume monsters"),Army(S,TEXT("C2")),FoodBefore);
    TestEqual(TEXT("Cosmetic expiry cannot modify the host wallet"),Shiny(S),MoneyBefore);
    TestEqual(TEXT("Cosmetic expiry does not remove the champion individual"),String(Active(S),TEXT("id")),Individual);
    if(!Do(*this,S,Action(S,TEXT("freeze")),TEXT("First transition after expiry")))return false;
    TestEqual(TEXT("Only a new accepted command restarts the bounded stream"),Receipts(S).Num(),1);
    TestTrue(TEXT("Post-expiry command does not reuse any earlier identity"),!AllIds.Contains(String(Receipt(S,0),TEXT("id"))));
    return true;
}
}
#endif
