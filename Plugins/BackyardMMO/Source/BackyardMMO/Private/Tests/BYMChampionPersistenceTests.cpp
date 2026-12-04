#include "BYMSimulation.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "BYMChampionTestFixture.h"
namespace BYMChampionTests
{
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMChampionHealingSaveTest,"BackyardMMO.Champions.ServerOwnedHealthFiveSecondRecoveryAndPaidHealing",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMChampionHealingSaveTest::RunTest(const FString& Parameters)
{
    FSettingsGuard Guard;auto Save=RaisedSave(*this);if(!Save)return false;
    auto C=SavedChampion(Save);if(!TestTrue(TEXT("Host world save retains a distinct champion individual"),C.IsValid()))return false;
    C->SetNumberField(TEXT("hp"),10000.);C->SetNumberField(TEXT("healAccumulator"),0.);const double Origin=Number(C,TEXT("lastAdvance"));
    FBYMSimulation S;if(!Load(*this,S,Save))return false;
    TestEqual(TEXT("Restart retains damaged champion health without an immortal full heal"),Number(Active(S),TEXT("hp")),10000.);
    TestFalse(TEXT("A damaged champion cannot enter the freezer"),Accepted(Invoke(S,Action(S,TEXT("freeze")))));
    Until(S,Origin+4.);TestEqual(TEXT("Source passive recovery waits for its five-second tick"),Number(Active(S),TEXT("hp")),10000.);
    Until(S,Origin+5.);TestEqual(TEXT("Source healing uses truncated integer health per five seconds"),Number(Active(S),TEXT("hp")),10055.);
    Until(S,Origin+7.);const auto Partial=S.Serialize();FBYMSimulation Reload;if(!Load(*this,Reload,Partial))return false;
    TestEqual(TEXT("Reload preserves the partially recovered health"),Number(Active(Reload),TEXT("hp")),10055.);
    Until(S,Origin+10.);Until(Reload,Origin+10.);
    TestEqual(TEXT("Restarted recovery matches uninterrupted source ticks"),Number(Active(Reload),TEXT("hp")),Number(Active(S),TEXT("hp")));
    Save=Reload.Serialize();C=SavedChampion(Save);C->SetNumberField(TEXT("hp"),39900.);C->SetNumberField(TEXT("healAccumulator"),0.);
    FBYMSimulation Small;if(!Load(*this,Small,Save))return false;
    const auto Heal=Action(Small,TEXT("heal"));const double Before=Shiny(Small);
    TestEqual(TEXT("Champion healing does not apply the unrelated five-minute free-store rule"),Number(Heal,TEXT("shiny")),1.);
    if(!Do(*this,Small,Heal,TEXT("Source paid champion healing")))return false;
    TestEqual(TEXT("Paid healing charges the exact original time cost"),Shiny(Small),Before-1.);
    TestEqual(TEXT("Paid healing restores the actual host-owned individual"),Number(Active(Small),TEXT("hp")),40000.);
    TestFalse(TEXT("A paid healing quote cannot be replayed"),Accepted(Invoke(Small,Heal)));
    TestEqual(TEXT("Paid healing replay causes no second charge"),Shiny(Small),Before-1.);
    TestFalse(TEXT("A fully healed champion has no paid-heal purchase"),Flag(Action(Small,TEXT("heal")),TEXT("allowed")));return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMChampionFrozenPersistenceTest,"BackyardMMO.Champions.FrozenSaveClockSurvivesDestroyedChamberAndRestart",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMChampionFrozenPersistenceTest::RunTest(const FString& Parameters)
{
    FSettingsGuard Guard;FBYMSimulation S;const auto Initial=Homes(*this);if(!Initial||!Load(*this,S,Initial)||!Raise(*this,S,TEXT("G3")))return false;
    if(!Do(*this,S,Action(S,TEXT("evolve")),TEXT("Source champion evolution before freezing")))return false;
    const FString Id=String(Active(S),TEXT("id"));const double HPBefore=Number(Active(S),TEXT("hp"));
    Elapse(S,100.);const double Remaining=Number(Active(S),TEXT("feedReadyAt"))-Now(S);
    if(!Do(*this,S,Action(S,TEXT("freeze")),TEXT("Source freezing before restart")))return false;
    auto Save=S.Serialize();
    TestTrue(TEXT("Frozen persisted feeding timer is remaining duration, not an absolute timestamp"),FMath::Abs(Number(SavedChampion(Save),TEXT("feedReadyAt"))-Remaining)<.01);
    BuildingType(Yard(Save,Owner),119)->SetNumberField(TEXT("hp"),0.);
    FBYMSimulation Reload;if(!Load(*this,Reload,Save))return false;
    TestEqual(TEXT("Destroyed Chamber cannot delete the saved champion"),String(Frozen(Reload),TEXT("id")),Id);
    TestEqual(TEXT("Frozen champion health survives the destroyed Chamber"),Number(Frozen(Reload),TEXT("hp")),HPBefore);
    TestFalse(TEXT("A destroyed Chamber cannot thaw its protected champion"),Accepted(Invoke(Reload,FrozenAction(Reload,TEXT("thaw")))));
    Elapse(Reload,1000.);
    TestEqual(TEXT("Frozen individual does not starve while offline or waiting"),Number(Frozen(Reload),TEXT("level")),2.);
    TestTrue(TEXT("Frozen feeding clock remains paused across elapsed server time"),FMath::Abs(Number(Frozen(Reload),TEXT("feedReadyAt"))-Remaining)<.01);
    Save=Reload.Serialize();BuildingType(Yard(Save,Owner),119)->SetNumberField(TEXT("hp"),16000.);
    FBYMSimulation Repaired;if(!Load(*this,Repaired,Save))return false;
    if(!Do(*this,Repaired,FrozenAction(Repaired,TEXT("thaw")),TEXT("Thaw after host repair and restart")))return false;
    TestEqual(TEXT("Restart and thaw retain the same unique individual"),String(Active(Repaired),TEXT("id")),Id);
    TestEqual(TEXT("Thaw preserves progression rather than recreating level one"),Number(Active(Repaired),TEXT("level")),2.);
    TestTrue(TEXT("Thaw resumes exactly the frozen feeding duration"),FMath::Abs(Number(Active(Repaired),TEXT("feedReadyAt"))-Now(Repaired)-Remaining)<.01);return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMChampionSaveValidationTest,"BackyardMMO.Champions.OptionalSaveMigrationAndStrictIndividualValidation",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMChampionSaveValidationTest::RunTest(const FString& Parameters)
{
    FSettingsGuard Guard;auto Save=RaisedSave(*this);if(!Save)return false;
    {const auto Legacy=Clone(Save);Yard(Legacy,Owner)->RemoveField(TEXT("champions"));Yard(Legacy,Other)->RemoveField(TEXT("champions"));FBYMSimulation S;if(!Load(*this,S,Legacy))return false;TestFalse(TEXT("Older native world saves migrate with no invented champion ownership"),Active(S).IsValid());TestEqual(TEXT("World schema is preserved for existing server saves"),Number(S.Serialize(),TEXT("schema")),Number(Save,TEXT("schema")));}
    {const auto Bad=Clone(Save);SavedChampions(Bad)->SetNumberField(TEXT("version"),2);TestTrue(TEXT("An unknown champion save version is rejected"),Rejected(Bad));}
    {const auto Bad=Clone(Save);SavedChampions(Bad)->SetNumberField(TEXT("revision"),-1);TestTrue(TEXT("Negative champion quote revisions are rejected"),Rejected(Bad));}
    for(const double Level:{0.,7.,1.5}){const auto Bad=Clone(Save);SavedChampion(Bad)->SetNumberField(TEXT("level"),Level);TestTrue(TEXT("Impossible or fractional champion levels are rejected"),Rejected(Bad));}
    for(const double Health:{-1.,40001.}){const auto Bad=Clone(Save);SavedChampion(Bad)->SetNumberField(TEXT("hp"),Health);TestTrue(TEXT("Champion health must fit its attained source maximum"),Rejected(Bad));}
    for(const double Feeds:{-1.,3.,1.5}){const auto Bad=Clone(Save);SavedChampion(Bad)->SetNumberField(TEXT("feeds"),Feeds);TestTrue(TEXT("Impossible source level-one feed progress is rejected"),Rejected(Bad));}
    for(const double Bonus:{-1.,1.,4.}){const auto Bad=Clone(Save);SavedChampion(Bad)->SetNumberField(TEXT("bonus"),Bonus);TestTrue(TEXT("Food bonus cannot be forged before source level six"),Rejected(Bad));}
    for(const double Accumulator:{-1.,5.,100.}){const auto Bad=Clone(Save);SavedChampion(Bad)->SetNumberField(TEXT("healAccumulator"),Accumulator);TestTrue(TEXT("Passive recovery remainder must fit one source tick"),Rejected(Bad));}
    for(const TCHAR* Type:{TEXT("G4"),TEXT("G5"),TEXT("C1"),TEXT("unknown")}){const auto Bad=Clone(Save);SavedChampion(Bad)->SetStringField(TEXT("type"),Type);TestTrue(TEXT("Saved ownership cannot invent ordinary ownership of event species"),Rejected(Bad));}
    {const auto Bad=Clone(Save);SavedChampion(Bad)->SetStringField(TEXT("id"),TEXT(""));TestTrue(TEXT("Champion individuals need a persistent identity"),Rejected(Bad));}
    {const auto Bad=Clone(Save);SavedChampion(Bad)->SetStringField(TEXT("name"),TEXT("1234567890123"));TestTrue(TEXT("Stored champion names obey the source length limit"),Rejected(Bad));}
    {const auto Bad=Clone(Save);auto Entries=Array(SavedChampions(Bad),TEXT("entries"));Entries.Add(Entries[0]);SavedChampions(Bad)->SetArrayField(TEXT("entries"),Entries);TestTrue(TEXT("Duplicate individual identities are rejected"),Rejected(Bad));}
    {const auto Bad=Clone(Save);auto Entries=Array(SavedChampions(Bad),TEXT("entries"));const auto Second=Clone(Entries[0]->AsObject());Second->SetStringField(TEXT("id"),TEXT("second-gorgo"));Second->SetBoolField(TEXT("frozen"),true);Second->SetNumberField(TEXT("feedReadyAt"),82800.);Entries.Add(MakeShared<FJsonValueObject>(Second));SavedChampions(Bad)->SetArrayField(TEXT("entries"),Entries);TestTrue(TEXT("A second frozen individual of the same species is rejected"),Rejected(Bad));}
    {const auto Bad=Clone(Save);auto Entries=Array(SavedChampions(Bad),TEXT("entries"));const auto Second=Clone(Entries[0]->AsObject());Second->SetStringField(TEXT("id"),TEXT("second-active"));Second->SetStringField(TEXT("type"),TEXT("G2"));Second->SetNumberField(TEXT("hp"),12000.);Entries.Add(MakeShared<FJsonValueObject>(Second));SavedChampions(Bad)->SetArrayField(TEXT("entries"),Entries);TestTrue(TEXT("A save cannot restore two active basic champions"),Rejected(Bad));}
    {const auto Bad=Clone(Save);SavedChampion(Bad)->SetBoolField(TEXT("frozen"),true);SavedChampion(Bad)->SetNumberField(TEXT("feedReadyAt"),82801.);TestTrue(TEXT("Frozen feeding remainder cannot exceed its source duration"),Rejected(Bad));}
    FBYMSimulation Valid;if(!Load(*this,Valid,Save))return false;TestEqual(TEXT("Validation of rejected copies leaves the original save intact"),Number(Active(Valid),TEXT("hp")),40000.);return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMChampionStarvationTest,"BackyardMMO.Champions.StarvationDropsOnlyFeedProgressAndKeepsIndividual",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMChampionStarvationTest::RunTest(const FString& Parameters)
{
    FSettingsGuard Guard;FBYMSimulation S;const auto Save=Homes(*this);if(!Save||!Load(*this,S,Save)||!Raise(*this,S))return false;
    Until(S,Number(Active(S),TEXT("feedReadyAt"))+1.);if(!Do(*this,S,Action(S,TEXT("feed")),TEXT("Source feeding before starvation")))return false;
    const FString Id=String(Active(S),TEXT("id"));const double Deadline=Number(Active(S),TEXT("feedReadyAt"))+86400.;
    Until(S,Deadline);TestEqual(TEXT("The exact starvation deadline does not remove progress before it passes"),Number(Active(S),TEXT("feeds")),1.);
    Until(S,Deadline+1.);TestEqual(TEXT("Passing the original deadline drops one completed feed"),Number(Active(S),TEXT("feeds")),0.);
    TestEqual(TEXT("Starvation cannot remove an attained source level"),Number(Active(S),TEXT("level")),1.);
    TestEqual(TEXT("Starvation cannot delete or recreate the owned champion"),String(Active(S),TEXT("id")),Id);
    Until(S,Number(Active(S),TEXT("feedReadyAt"))+1.);if(!Do(*this,S,Action(S,TEXT("feed")),TEXT("First feeding after starvation")))return false;
    Until(S,Number(Active(S),TEXT("feedReadyAt"))+1.);if(!Do(*this,S,Action(S,TEXT("feed")),TEXT("Second feeding after starvation")))return false;
    Elapse(S,1000000.);TestEqual(TEXT("A long offline observation loses one feed rather than simulating repeated Flash ticks"),Number(Active(S),TEXT("feeds")),1.);
    TestTrue(TEXT("Observed starvation resets the full source twenty-three-hour timer"),FMath::Abs(Number(Active(S),TEXT("feedReadyAt"))-Now(S)-82800.)<.01);
    Elapse(S,1000000.);TestEqual(TEXT("Repeated starvation clamps progress at zero"),Number(Active(S),TEXT("feeds")),0.);return true;
}
}
#endif
