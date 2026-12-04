#include "BYMSimulation.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "BYMChampionTestFixture.h"
namespace BYMChampionTests
{
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMChampionAcquisitionTest,"BackyardMMO.Champions.OriginalAcquisitionOwnershipAndEventLocks",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMChampionAcquisitionTest::RunTest(const FString& Parameters)
{
    FSettingsGuard Guard;FBYMSimulation NoCage;auto Save=Homes(*this,false,false);
    if(!Save||!Load(*this,NoCage,Save))return false;
    auto Request=Obj();Request->SetStringField(TEXT("type"),TEXT("G1"));Request->SetNumberField(TEXT("revision"),Number(Champions(NoCage),TEXT("revision")));
    TestFalse(TEXT("A forged raise cannot bypass the Champion Cage requirement"),Accepted(NoCage.Execute(Owner,TEXT("championRaise"),Encode(Request))));
    TestFalse(TEXT("An unknown account cannot raise a champion"),Accepted(NoCage.Execute(TEXT("not-an-account"),TEXT("championRaise"),Encode(Request))));
    FBYMSimulation S;Save=Homes(*this);if(!Save||!Load(*this,S,Save))return false;
    const double Before=Shiny(S);if(!Raise(*this,S,TEXT("G1")))return false;
    TestEqual(TEXT("Source raising is free"),Shiny(S),Before);
    TestEqual(TEXT("Raised source species is Gorgo"),String(Active(S),TEXT("type")),FString(TEXT("G1")));
    TestEqual(TEXT("New champion starts at source level one"),Number(Active(S),TEXT("level")),1.);
    TestEqual(TEXT("Gorgo has its original forty-thousand health"),Number(Active(S),TEXT("hp")),40000.);
    TestTrue(TEXT("Raise starts the source twenty-three-hour feeding clock"),FMath::Abs(Number(Active(S),TEXT("feedReadyAt"))-Now(S)-82800.)<.01);
    const FString FirstId=String(Active(S),TEXT("id"));TestFalse(TEXT("Persistent champion has a unique nonempty individual identity"),FirstId.IsEmpty());
    TestEqual(TEXT("Champion raising adds no ordinary G1 army stock"),Army(S,TEXT("G1")),0.);
    const auto OtherRaise=Child(Choice(S,TEXT("G2")),TEXT("raise"));
    TestFalse(TEXT("One basic champion may be active at a time"),Flag(OtherRaise,TEXT("allowed")));
    TestFalse(TEXT("Host rejects an attempted second active basic champion"),Accepted(Invoke(S,OtherRaise)));
    for(const TCHAR* Type:{TEXT("G4"),TEXT("G5")})
    {
        const auto Locked=Choice(S,Type);TestTrue(TEXT("Source event species remains visible in the locked catalog"),Locked.IsValid());
        TestFalse(TEXT("Event-only species has no invented ordinary acquisition route"),Flag(Locked,TEXT("trainable")));
        Request->SetStringField(TEXT("type"),Type);Request->SetNumberField(TEXT("revision"),Number(Champions(S),TEXT("revision")));
        TestFalse(TEXT("Forged event champion raise is rejected"),Accepted(S.Execute(Owner,TEXT("championRaise"),Encode(Request))));
    }
    TestEqual(TEXT("Rejected acquisitions preserve the original individual"),String(Active(S),TEXT("id")),FirstId);
    TestEqual(TEXT("Rejected acquisitions preserve the host wallet"),Shiny(S),Before);
    const auto WithoutJuicer=Homes(*this,true,true,4,false);FBYMSimulation Unavailable;
    if(!WithoutJuicer||!Load(*this,Unavailable,WithoutJuicer)||!Raise(*this,Unavailable))return false;
    TestFalse(TEXT("The source release route requires a usable Monster Juicer"),Accepted(Invoke(Unavailable,Action(Unavailable,TEXT("release")))));return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMChampionDietTest,"BackyardMMO.Champions.SourceDietsCooldownAndPaidQuoteReplay",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMChampionDietTest::RunTest(const FString& Parameters)
{
    FSettingsGuard Guard;const TCHAR* Types[3]={TEXT("G1"),TEXT("G2"),TEXT("G3")};
    const TCHAR* Foods[3]={TEXT("C2"),TEXT("C1"),TEXT("C3")};const int32 Counts[3]={8,15,10};
    for(int32 Species=0;Species<3;++Species)
    {
        FBYMSimulation S;const auto Save=Homes(*this);if(!Save||!Load(*this,S,Save)||!Raise(*this,S,Types[Species]))return false;
        const double InitialArmy=Army(S,Foods[Species]),InitialShiny=Shiny(S);const auto Early=Action(S,TEXT("feed"));
        TestFalse(TEXT("Ordinary monsters cannot feed a champion before the source cooldown"),Flag(Early,TEXT("allowed")));
        TestFalse(TEXT("Forging an early ordinary-feed request cannot consume food"),Accepted(Invoke(S,Early)));
        TestEqual(TEXT("Early rejected feed consumes no trained monster"),Army(S,Foods[Species]),InitialArmy);
        Until(S,Number(Active(S),TEXT("feedReadyAt")));
        TestFalse(TEXT("The source feeding boundary remains strict until the timestamp passes"),Flag(Action(S,TEXT("feed")),TEXT("allowed")));
        Until(S,Number(Active(S),TEXT("feedReadyAt"))+1.);
        const auto Feed=Action(S,TEXT("feed"));
        TestEqual(TEXT("Host quote exposes the exact authored level-one diet"),Number(Child(Feed,TEXT("feeds")),Foods[Species]),static_cast<double>(Counts[Species]));
        if(!Do(*this,S,Feed,TEXT("Source monster feeding")))return false;
        TestEqual(TEXT("Only the exact ready diet is removed"),Army(S,Foods[Species]),InitialArmy-Counts[Species]);
        TestEqual(TEXT("Ordinary feeding does not spend Shiny"),Shiny(S),InitialShiny);
        TestEqual(TEXT("Source feeding advances one of three required feeds"),Number(Active(S),TEXT("feeds")),1.);
        TestFalse(TEXT("A used feed quote cannot be replayed"),Accepted(Invoke(S,Feed)));
        TestEqual(TEXT("Feed replay cannot remove a second diet"),Army(S,Foods[Species]),InitialArmy-Counts[Species]);
        Until(S,Number(Active(S),TEXT("feedReadyAt"))+1.);
        const auto Paid=Action(S,TEXT("feedShiny"));const double BeforePaid=Shiny(S),BeforeFood=Army(S,Foods[Species]);
        TestEqual(TEXT("Original level-one paid feed costs twenty-six Shiny"),Number(Paid,TEXT("shiny")),26.);
        auto Tampered=Clone(Child(Paid,TEXT("payload")));Tampered->SetNumberField(TEXT("quoteShiny"),0);
        TestFalse(TEXT("Changing the displayed quote cannot force a free paid feed"),Accepted(Invoke(S,Paid,Owner,Tampered)));
        TestEqual(TEXT("Forged quote causes no wallet mutation"),Shiny(S),BeforePaid);
        TestFalse(TEXT("Another account cannot use this champion's paid quote"),Accepted(Invoke(S,Paid,Other)));
        if(!Do(*this,S,Paid,TEXT("Source Shiny feeding")))return false;
        TestEqual(TEXT("Host deducts the original paid feed once"),Shiny(S),BeforePaid-26.);
        TestEqual(TEXT("Paid feeding substitutes Shiny without consuming trained monsters"),Army(S,Foods[Species]),BeforeFood);
        TestFalse(TEXT("Paid feed quote replay is rejected"),Accepted(Invoke(S,Paid)));
        TestEqual(TEXT("Paid replay cannot debit a second time"),Shiny(S),BeforePaid-26.);
        Until(S,Number(Active(S),TEXT("feedReadyAt"))+1.);if(!Do(*this,S,Action(S,TEXT("feed")),TEXT("Third source feeding")))return false;
        TestEqual(TEXT("Third feed evolves the individual to level two"),Number(Active(S),TEXT("level")),2.);
        TestEqual(TEXT("Evolution resets the level's feed progress"),Number(Active(S),TEXT("feeds")),0.);
        TestEqual(TEXT("Evolution fully heals to the new authored maximum"),Number(Active(S),TEXT("hp")),Number(Active(S),TEXT("maxHp")));
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMChampionEvolveBonusTest,"BackyardMMO.Champions.AllSixLevelsOriginalEarlyEvolutionAndBonusTiers",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMChampionEvolveBonusTest::RunTest(const FString& Parameters)
{
    FSettingsGuard Guard;FBYMSimulation S;const auto Save=Homes(*this);if(!Save||!Load(*this,S,Save)||!Raise(*this,S))return false;
    const double Health[6]={40000,80000,120000,140000,160000,200000};const int32 Feeds[5]={3,6,9,12,15},Cost[5]={26,44,75,111,136};
    for(int32 Level=1;Level<6;++Level)
    {
        const auto Evolve=Action(S,TEXT("evolve"));const double Before=Shiny(S),Expected=2.*Cost[Level-1]*Feeds[Level-1];
        TestEqual(TEXT("Original feed count is exposed for this attained level"),Number(Active(S),TEXT("feedRequired")),static_cast<double>(Feeds[Level-1]));
        TestEqual(TEXT("Instant evolution costs twice the remaining source feeds"),Number(Evolve,TEXT("shiny")),Expected);
        if(!Do(*this,S,Evolve,TEXT("Source instant evolution")))return false;
        TestEqual(TEXT("Early evolution debits its source price once"),Shiny(S),Before-Expected);
        TestEqual(TEXT("Early evolution advances exactly one level"),Number(Active(S),TEXT("level")),static_cast<double>(Level+1));
        TestEqual(TEXT("Each source Gorgo level has the authored health"),Number(Active(S),TEXT("hp")),Health[Level]);
        TestFalse(TEXT("An old evolution quote cannot buy an additional level"),Accepted(Invoke(S,Evolve)));
    }
    const double BonusHP[3]={212500,227500,250000};
    for(int32 Tier=0;Tier<3;++Tier)
    {
        const auto Paid=Action(S,TEXT("feedShiny"));const double Before=Shiny(S);
        TestEqual(TEXT("Early maximum-level bonus costs double the original bonus feeding price"),Number(Paid,TEXT("shiny")),272.);
        if(!Do(*this,S,Paid,TEXT("Source early food bonus")))return false;
        TestEqual(TEXT("Bonus advances a single tier"),Number(Active(S),TEXT("bonus")),static_cast<double>(Tier+1));
        TestEqual(TEXT("Food bonuses use original cumulative max-health table"),Number(Active(S),TEXT("maxHp")),BonusHP[Tier]);
        TestEqual(TEXT("Paid bonus is charged once"),Shiny(S),Before-272.);
        TestFalse(TEXT("Paid bonus replay is rejected"),Accepted(Invoke(S,Paid)));
    }
    TestFalse(TEXT("Source third bonus tier cannot be purchased again while early"),Flag(Action(S,TEXT("feedShiny")),TEXT("allowed")));
    TestFalse(TEXT("Source level six has no invented seventh evolution"),Flag(Action(S,TEXT("evolve")),TEXT("allowed")));
    Until(S,Number(Active(S),TEXT("feedReadyAt"))+1.);const double BeforeFood=Army(S,TEXT("C10"));
    if(!Do(*this,S,Action(S,TEXT("feed")),TEXT("Maximum bonus maintenance feeding")))return false;
    TestEqual(TEXT("Feeding a hungry maximum bonus maintains tier three"),Number(Active(S),TEXT("bonus")),3.);
    TestEqual(TEXT("Source maximum bonus maintenance consumes ten authored C10 monsters"),Army(S,TEXT("C10")),BeforeFood-10.);
    Until(S,Number(Active(S),TEXT("feedReadyAt"))+86401.);
    TestEqual(TEXT("Starvation removes a bonus tier without deleting an attained level"),Number(Active(S),TEXT("bonus")),2.);
    TestEqual(TEXT("Starvation never lowers the attained champion level"),Number(Active(S),TEXT("level")),6.);return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMChampionFrozenLifecycleTest,"BackyardMMO.Champions.FreezeThawNameClockAndUniqueRecreation",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMChampionFrozenLifecycleTest::RunTest(const FString& Parameters)
{
    FSettingsGuard Guard;FBYMSimulation S;const auto Save=Homes(*this);if(!Save||!Load(*this,S,Save)||!Raise(*this,S))return false;
    auto Rename=Action(S,TEXT("rename")),Payload=Clone(Child(Rename,TEXT("payload")));Payload->SetStringField(TEXT("name"),TEXT("1234567890123"));
    TestFalse(TEXT("Names beyond the source twelve-character limit are rejected"),Accepted(Invoke(S,Rename,Owner,Payload)));
    Payload->SetStringField(TEXT("name"),TEXT("My Gorgo"));if(!Do(*this,S,Rename,TEXT("Source champion naming"),Payload))return false;
    const FString OriginalId=String(Active(S),TEXT("id"));const double Remaining=Number(Active(S),TEXT("feedReadyAt"))-Now(S);
    if(!Do(*this,S,Action(S,TEXT("freeze")),TEXT("Source champion freezing")))return false;
    TestFalse(TEXT("Freezing removes the active basic champion"),Active(S).IsValid());
    TestFalse(TEXT("A frozen champion must be thawed before the source release route"),Accepted(Invoke(S,FrozenAction(S,TEXT("release"),TEXT("G1")))));
    TestEqual(TEXT("Frozen individual retains its own name"),String(Frozen(S,TEXT("G1")),TEXT("name")),FString(TEXT("My Gorgo")));
    const auto Duplicate=Child(Choice(S,TEXT("G1")),TEXT("raise"));TestFalse(TEXT("A frozen species cannot be raised again"),Accepted(Invoke(S,Duplicate)));
    Elapse(S,1000.);if(!Raise(*this,S,TEXT("G2")))return false;
    TestFalse(TEXT("Another active basic champion prevents thawing"),Accepted(Invoke(S,FrozenAction(S,TEXT("thaw"),TEXT("G1")))));
    if(!Do(*this,S,Action(S,TEXT("freeze")),TEXT("Freezing a different source species"))||!Raise(*this,S,TEXT("G3")))return false;
    if(!Do(*this,S,Action(S,TEXT("freeze")),TEXT("Freezing all ordinary source species")))return false;
    TestEqual(TEXT("The Chamber has no invented single-slot frozen limit"),Array(Champions(S),TEXT("frozen")).Num(),3);
    if(!Do(*this,S,FrozenAction(S,TEXT("thaw"),TEXT("G1")),TEXT("Source champion thawing")))return false;
    TestEqual(TEXT("Thaw restores the same individual rather than creating a duplicate"),String(Active(S),TEXT("id")),OriginalId);
    TestTrue(TEXT("Frozen feeding time is paused and restored as remaining duration"),FMath::Abs(Number(Active(S),TEXT("feedReadyAt"))-Now(S)-Remaining)<.01);
    const auto Release=Action(S,TEXT("release"));if(!Do(*this,S,Release,TEXT("Source champion release")))return false;
    if(!Raise(*this,S,TEXT("G1")))return false;
    TestTrue(TEXT("Release and recreate assigns a new persistent identity"),String(Active(S),TEXT("id"))!=OriginalId);
    TestFalse(TEXT("A stale release quote cannot remove the recreated champion"),Accepted(Invoke(S,Release)));
    TestEqual(TEXT("Recreated source champion begins again at level one"),Number(Active(S),TEXT("level")),1.);return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMChampionBuildingsTest,"BackyardMMO.Champions.OriginalCageAndChamberPaidConstructionRequirements",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMChampionBuildingsTest::RunTest(const FString& Parameters)
{
    FSettingsGuard Guard;FBYMSimulation Low;auto Save=Homes(*this,false,false,3);if(!Save||!Load(*this,Low,Save))return false;
    const FString CageRequest(TEXT("{\"type\":114,\"x\":2,\"y\":2}")),ChamberRequest(TEXT("{\"type\":119,\"x\":16,\"y\":2}"));
    TestFalse(TEXT("The source Cage requires Town Hall four"),Accepted(Low.Execute(Owner,TEXT("build"),CageRequest)));
    TestFalse(TEXT("The source Chamber requires Town Hall four"),Accepted(Low.Execute(Owner,TEXT("build"),ChamberRequest)));
    Save=Homes(*this,false,false);FBYMSimulation S;if(!Save||!Load(*this,S,Save))return false;
    TestFalse(TEXT("The Champion Chamber additionally requires a completed Cage"),Accepted(S.Execute(Owner,TEXT("build"),ChamberRequest)));
    const TCHAR* Resources[3]={TEXT("twigs"),TEXT("pebbles"),TEXT("putty")};const double Costs[3]={500000.,500000.,250000.};
    for(int32 Index=0;Index<2;++Index)
    {
        const int32 Type=Index==0?114:119;double Before[3];for(int32 R=0;R<3;++R)Before[R]=Number(Child(Own(S),TEXT("resources")),Resources[R]);
        const FString Result=S.Execute(Owner,TEXT("build"),Index==0?CageRequest:ChamberRequest);
        if(!TestTrue(TEXT("Real host construction starts for the original champion building: ")+Result,Accepted(Result)))return false;
        const auto Started=BuildingType(Own(S),Type);if(!TestTrue(TEXT("Champion building uses the ordinary paid worker lifecycle"),Started.IsValid()))return false;
        TestEqual(TEXT("Construction does not grant an immediately completed building"),Number(Started,TEXT("level")),0.);
        TestTrue(TEXT("Source construction duration remains exactly one day before host multiplier"),FMath::Abs(Number(Started,TEXT("workRemaining"))-86400.*Guard.S->ConstructionTimeMultiplier)<.1);
        for(int32 R=0;R<3;++R)TestEqual(TEXT("Champion building deducts exact original material cost"),Number(Child(Own(S),TEXT("resources")),Resources[R]),Before[R]-Costs[R]);
        TestFalse(TEXT("Construction cannot bypass the source one-building quota"),Accepted(S.Execute(Owner,TEXT("build"),Index==0?TEXT("{\"type\":114,\"x\":2,\"y\":20}"):TEXT("{\"type\":119,\"x\":16,\"y\":20}"))));
        Elapse(S,86400.*Guard.S->ConstructionTimeMultiplier+180.);
        TestEqual(TEXT("Ordinary worker completion finishes the source champion building"),Number(BuildingType(Own(S),Type),TEXT("level")),1.);
        TestEqual(TEXT("Completed champion building uses the original source health"),Number(BuildingType(Own(S),Type),TEXT("hp")),Index==0?10000.:16000.);
        if(Index==0&&!Raise(*this,S))return false;
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMChampionReadyFoodAndBusyTest,"BackyardMMO.Champions.PendingTrainingIsNotFoodAndBattleManagementIsLocked",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMChampionReadyFoodAndBusyTest::RunTest(const FString& Parameters)
{
    FSettingsGuard Guard;auto Save=RaisedSave(*this,TEXT("G2"));if(!Save)return false;
    Child(Yard(Save,Owner),TEXT("army"))->SetNumberField(TEXT("C1"),0.);
    FBYMSimulation S;if(!Load(*this,S,Save))return false;Until(S,Number(Active(S),TEXT("feedReadyAt"))+1.);
    auto Request=Obj();Request->SetStringField(TEXT("building"),String(BuildingType(Own(S),13),TEXT("id")));Request->SetStringField(TEXT("type"),TEXT("C1"));Request->SetNumberField(TEXT("count"),15);
    if(!TestTrue(TEXT("Normal paid Hatchery order creates future champion food"),Accepted(S.Execute(Owner,TEXT("train"),Encode(Request)))))return false;
    const double Before=Shiny(S);const auto Feed=Action(S,TEXT("feed"));
    TestFalse(TEXT("Queued monsters are not treated as healthy housed food"),Flag(Feed,TEXT("allowed")));
    TestFalse(TEXT("A forged feed cannot consume pending Hatchery creatures"),Accepted(Invoke(S,Feed)));
    TestEqual(TEXT("Rejected pending-food request leaves the ready army at zero"),Army(S,TEXT("C1")),0.);
    TestEqual(TEXT("Rejected pending-food request does not spend Shiny"),Shiny(S),Before);
    if(!TestTrue(TEXT("Champion-owning player starts a real invasion"),Accepted(S.Execute(Owner,TEXT("invade"),TEXT("{\"target\":\"lab-defender\"}")))))return false;
    for(const TCHAR* Kind:{TEXT("feedShiny"),TEXT("evolve"),TEXT("rename"),TEXT("freeze"),TEXT("release")})
    {
        const auto Locked=Action(S,Kind);TestFalse(TEXT("Host marks champion management busy while invading"),Flag(Locked,TEXT("allowed")));
        TestFalse(TEXT("Forged management action is rejected during the active invasion"),Accepted(Invoke(S,Locked)));
    }
    TestEqual(TEXT("Busy paid commands cannot debit the host wallet"),Shiny(S),Before);
    TestEqual(TEXT("Busy release cannot remove the owned champion"),String(Active(S),TEXT("type")),FString(TEXT("G2")));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMChampionBeginnerExclusionTest,"BackyardMMO.Champions.PermanentBeginnerRivalsNeverAcquireChampions",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMChampionBeginnerExclusionTest::RunTest(const FString& Parameters)
{
    FSettingsGuard Guard;Guard.S->RivalBotCount=20;Guard.S->BeginnerRivalPercent=15;
    FBYMSimulation S;if(!Load(*this,S,nullptr))return false;int32 Count=0;
    for(const auto& V:Array(S.Serialize(),TEXT("yards")))
    {
        const auto Y=V->AsObject();if(Number(Y,TEXT("beginnerVersion"))!=1.)continue;++Count;
        const FString Id=String(Y,TEXT("id"));const auto State=Champions(S,Id);auto Request=Obj();Request->SetStringField(TEXT("type"),TEXT("G1"));Request->SetNumberField(TEXT("revision"),Number(State,TEXT("revision")));
        TestFalse(TEXT("Permanent beginner role rejects champion acquisition through the shared validator"),Accepted(S.Execute(Id,TEXT("championRaise"),Encode(Request))));
        TestFalse(TEXT("Beginner rival has no active champion"),Child(State,TEXT("active")).IsValid());
        TestEqual(TEXT("Beginner rival has no frozen champions"),Array(State,TEXT("frozen")).Num(),0);
    }
    TestEqual(TEXT("Default fifteen-percent protection preserves three of twenty rivals"),Count,3);return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMChampionBeginnerMigrationTest,"BackyardMMO.Champions.AdvancedBotChampionMigratesToProtectedBeginner",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMChampionBeginnerMigrationTest::RunTest(const FString& Parameters)
{
    FSettingsGuard Guard;Guard.S->RivalBotCount=1;Guard.S->BeginnerRivalPercent=0;FBYMSimulation Seed;if(!Load(*this,Seed,nullptr))return false;
    const FString Bot(TEXT("bot-000001"));auto Save=Seed.Serialize();const auto BotYard=Yard(Save,Bot);SetTown(BotYard,4);AddBuilding(BotYard,TEXT("bot-champion-cage"),114,2,2,10000);
    Child(BotYard,TEXT("economy"))->SetArrayField(TEXT("mushrooms"),FArray());
    FBYMSimulation Advanced;if(!Load(*this,Advanced,Save))return false;auto Request=Obj();Request->SetStringField(TEXT("type"),TEXT("G1"));Request->SetNumberField(TEXT("revision"),Number(Champions(Advanced,Bot),TEXT("revision")));
    if(!TestTrue(TEXT("Advanced bot acquires its own individual through the shared host validator"),Accepted(Advanced.Execute(Bot,TEXT("championRaise"),Encode(Request)))))return false;
    TestEqual(TEXT("Actual advanced bot champion is persisted before role migration"),Array(SavedChampions(Advanced.Serialize(),Bot),TEXT("entries")).Num(),1);
    Save=Advanced.Serialize();Guard.S->BeginnerRivalPercent=100;FBYMSimulation Protected;if(!Load(*this,Protected,Save))return false;
    TestEqual(TEXT("New beginner role clears the advanced bot champion without giving it to another account"),Array(SavedChampions(Protected.Serialize(),Bot),TEXT("entries")).Num(),0);
    TestFalse(TEXT("Migrated beginner has no champion resident or deployment"),Active(Protected,Bot).IsValid());
    TestFalse(TEXT("Beginner migration removes the advanced Champion Cage"),BuildingType(Yard(Protected.Serialize(),Bot),114).IsValid());
    Request->SetNumberField(TEXT("revision"),Number(Champions(Protected,Bot),TEXT("revision")));
    TestFalse(TEXT("Migrated beginner cannot re-acquire its old champion"),Accepted(Protected.Execute(Bot,TEXT("championRaise"),Encode(Request))));return true;
}
}
#endif
