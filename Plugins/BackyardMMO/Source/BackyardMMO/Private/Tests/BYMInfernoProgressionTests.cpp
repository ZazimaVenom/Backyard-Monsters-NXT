#include "BYMSimulation.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "BYMChaosTestFixture.h"

namespace BYMInfernoProgressionTests
{
using namespace BYMChaosTests;
FObject Base(FAutomationTestBase& Test, int32 Portal = 0, int32 Completed = 0)
{
    FBYMSimulation Seed; FString Error;
    if (!Seed.Initialize(nullptr, Error) || !Seed.AddPlayer(Owner, Owner, Error) || !Seed.AddPlayer(Other, Other, Error))
    { Test.AddError(Error); return nullptr; }
    FObject Save = Seed.Serialize(); const double Epoch = Num(Snapshot(Seed), TEXT("now")) + 600.;
    for (const auto& V : Array(Save, TEXT("yards")))
    {
        FObject Yard = V->AsObject(); Yard->SetNumberField(TEXT("lastEconomy"), Epoch); Yard->SetNumberField(TEXT("shieldUntil"), 0);
        Child(Yard, TEXT("economy"))->SetArrayField(TEXT("mushrooms"), FArray());
    }
    FObject Yard = SavedYard(Save), Hall = Building(Yard, 14);
    Hall->SetNumberField(TEXT("level"), 5); Hall->SetNumberField(TEXT("targetLevel"), 5); Hall->SetNumberField(TEXT("hp"), 94000);
    FObject Army = Obj(); Army->SetNumberField(TEXT("C1"), 10); Yard->SetObjectField(TEXT("army"), Army);
    FObject Progress = Obj(); Progress->SetNumberField(TEXT("schema"), 1); Progress->SetNumberField(TEXT("portalLevel"), Portal);
    Progress->SetNumberField(TEXT("portalNextAt"), 0); Progress->SetNumberField(TEXT("descentCompleted"), Completed); Yard->SetObjectField(TEXT("infernoProgress"), Progress);
    return Save;
}
FObject Status(const FBYMSimulation& Sim) { return Child(Snapshot(Sim), TEXT("inferno")); }
FObject Stage(int32 Number) { FObject P = Obj(); P->SetNumberField(TEXT("stage"), Number); return P; }
FObject Site(const FObject& Save)
{ const FArray Values = Array(Child(Save, TEXT("inferno")), TEXT("sites")); return Values.IsEmpty() ? FObject() : Values[0]->AsObject(); }
FObject Battle(const FObject& Save)
{ const FArray Values = Array(Save, TEXT("battles")); return Values.IsEmpty() ? FObject() : Values[0]->AsObject(); }
FObject SourceState(const FObject& Save, const FString& Id)
{ for (const auto& V : Array(Site(Save), TEXT("buildings"))) if (Str(V->AsObject(), TEXT("id")) == Id) return V->AsObject(); return nullptr; }
bool Deploy(FAutomationTestBase& Test, FBYMSimulation& Sim)
{
    const FObject Yard = Child(Snapshot(Sim), TEXT("yard")); FObject P = Obj(); P->SetStringField(TEXT("type"), TEXT("C1")); P->SetNumberField(TEXT("count"), 1);
    const int32 MinX = static_cast<int32>(Num(Yard, TEXT("minX"))), MinY = static_cast<int32>(Num(Yard, TEXT("minY")));
    const int32 MaxX = static_cast<int32>(Num(Yard, TEXT("maxX"))), MaxY = static_cast<int32>(Num(Yard, TEXT("maxY")));
    for (int32 X = MinX; X < MaxX; ++X) for (const int32 Y : {MinY, MaxY - 1})
    { P->SetNumberField(TEXT("x"), X); P->SetNumberField(TEXT("y"), Y); if (Do(Sim, TEXT("deploy"), P)) return true; }
    Test.AddError(TEXT("No valid Descent deployment edge.")); return false;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMInfernoEmergence, "BackyardMonstersNXT.Inferno.EmergenceTimingAndDurableWave", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FBYMInfernoEmergence::RunTest(const FString& Parameters)
{
    using namespace BYMInfernoProgressionTests; (void)Parameters; FSettingsGuard Guard;
    FObject Save = Base(*this); if (!Save) return false; FBYMSimulation Sim; if (!Load(*this, Sim, Save)) return false;
    FObject RuinedSave = Clone(Save);
    for (const auto& Value : Array(SavedYard(RuinedSave), TEXT("buildings"))) Value->AsObject()->SetNumberField(TEXT("hp"), 0);
    FBYMSimulation Ruined; if (!Load(*this, Ruined, RuinedSave)) return false;
    TestTrue(TEXT("Original first Cavern still appears in a ruined yard"), Do(Ruined, TEXT("infernoEmerge"), Obj()));
    TestEqual(TEXT("Ruined-yard reveal saves only the first stage"), Num(Status(Ruined), TEXT("portalLevel")), 1.);
    TestFalse(TEXT("First reveal suppresses the wave below ten percent health"), Ruined.HasActiveBattles());
    const double Epoch = Num(Snapshot(Sim), TEXT("now"));
    TestFalse(TEXT("No free Inferno entry before emergence and Descent"), Do(Sim, TEXT("infernoEnter"), Obj()));
    TestTrue(TEXT("TH5 can acknowledge first original emergence"), Do(Sim, TEXT("infernoEmerge"), Obj()));
    TestEqual(TEXT("Portal advances before defense outcome"), Num(Status(Sim), TEXT("portalLevel")), 1.);
    TestEqual(TEXT("Original twelve-hour intermission"), Num(Status(Sim), TEXT("portalNextAt")), Epoch + 43200.);
    Save = Sim.Serialize(); FObject SavedBattle = Battle(Save);
    if (!SavedBattle) { AddError(TEXT("Emergence did not create a real authoritative battle.")); return false; }
    TestEqual(TEXT("Three-second source warning"), Num(SavedBattle, TEXT("startedAt")), Epoch + 3.);
    TestTrue(TEXT("Original wave contains real monsters"), !Array(SavedBattle, TEXT("troops")).IsEmpty());
    FBYMSimulation Reloaded; if (!Load(*this, Reloaded, Save)) return false;
    TestEqual(TEXT("Entire wave survives host reload"), Array(Battle(Reloaded.Serialize()), TEXT("troops")).Num(), Array(SavedBattle, TEXT("troops")).Num());
    TestFalse(TEXT("Cannot duplicate active emergence"), Do(Reloaded, TEXT("infernoEmerge"), Obj()));
    Reloaded.Tick(Num(SavedBattle, TEXT("endsAt")) + 1., .1f);
    TestFalse(TEXT("Cannot bypass twelve-hour intermission after defense"), Do(Reloaded, TEXT("infernoEmerge"), Obj()));
    TestEqual(TEXT("No duplicate account or ranking identity"), Array(Reloaded.Serialize(), TEXT("yards")).Num(), 2);
    TestTrue(TEXT("Raider cleared after battle"), Array(Child(Reloaded.Serialize(), TEXT("inferno")), TEXT("raiders")).IsEmpty());
    FObject Corrupt = Clone(Save); FArray Troops = Array(Battle(Corrupt), TEXT("troops")); Troops.RemoveAt(0);
    Battle(Corrupt)->SetArrayField(TEXT("troops"), Troops); Battle(Corrupt)->SetNumberField(TEXT("deployed"), Troops.Num());
    FString Error; FBYMSimulation Rejected; TestFalse(TEXT("Partial or duplicated source wave rejected"), Rejected.Initialize(Corrupt, Error));
    Corrupt = Clone(Save); Corrupt->SetArrayField(TEXT("battles"), FArray());
    FBYMSimulation Orphan; TestFalse(TEXT("Orphan emergence cannot silently discard an active source wave"), Orphan.Initialize(Corrupt, Error));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMInfernoSequence, "BackyardMonstersNXT.Inferno.SequentialDescentRetainsCampDamage", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FBYMInfernoSequence::RunTest(const FString& Parameters)
{
    using namespace BYMInfernoProgressionTests; (void)Parameters; FSettingsGuard Guard;
    FObject Save = Base(*this, 5, 0); if (!Save) return false; FBYMSimulation Sim; if (!Load(*this, Sim, Save)) return false;
    TestFalse(TEXT("Five emergence stages do not grant free Under Hall"), Do(Sim, TEXT("infernoEnter"), Obj()));
    TestFalse(TEXT("Cannot skip to the last Moloch camp"), Do(Sim, TEXT("infernoInvade"), Stage(13)));
    TestTrue(TEXT("Current source camp can be scouted"), Do(Sim, TEXT("infernoScout"), Stage(1)));
    Save = Sim.Serialize(); FObject Camp = Site(Save); if (!Camp) { AddError(TEXT("No durable camp.")); return false; }
    TestEqual(TEXT("Complete authored first camp retained"), Array(Camp, TEXT("buildings")).Num(), 242);
    const FString View = Str(Camp, TEXT("id")); const FObject Public = Child(Snapshot(Sim, Owner, View), TEXT("yard"));
    const FObject Hall = Building(Public, 14); if (!Hall) { AddError(TEXT("Original Under Hall is absent.")); return false; }
    const double DamagedHP = Num(Hall, TEXT("hp")) - 17.; SourceState(Save, Str(Hall, TEXT("id")))->SetNumberField(TEXT("hp"), DamagedHP);
    FBYMSimulation Reloaded; if (!Load(*this, Reloaded, Save)) return false;
    TestEqual(TEXT("Failed-camp damage survives reload"), Num(Building(Child(Snapshot(Reloaded, Owner, View), TEXT("yard")), 14), TEXT("hp")), DamagedHP);
    TestEqual(TEXT("Damage alone grants no completed depth"), Num(Status(Reloaded), TEXT("descentCompleted")), 0.);
    FObject Bad = Clone(Save); FArray States = Array(Site(Bad), TEXT("buildings")); States.RemoveAt(0); Site(Bad)->SetArrayField(TEXT("buildings"), States);
    FString Error; FBYMSimulation Missing; TestFalse(TEXT("Missing authored camp state rejected"), Missing.Initialize(Bad, Error));
    Bad = Clone(Save); Child(SavedYard(Bad), TEXT("infernoProgress"))->SetNumberField(TEXT("descentCompleted"), 1);
    FBYMSimulation Stale; TestFalse(TEXT("Camp from a different progression stage rejected"), Stale.Initialize(Bad, Error));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMInfernoCapture, "BackyardMonstersNXT.Inferno.FinalUnderHallVictoryCreatesOriginalYard", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FBYMInfernoCapture::RunTest(const FString& Parameters)
{
    using namespace BYMInfernoProgressionTests; (void)Parameters; FSettingsGuard Guard;
    FObject Save = Base(*this, 5, 12); if (!Save) return false; FBYMSimulation Sim; if (!Load(*this, Sim, Save)) return false;
    TestTrue(TEXT("Final real Descent battle starts"), Do(Sim, TEXT("infernoInvade"), Stage(13)));
    if (!Deploy(*this, Sim)) return false;
    const FObject PublicHall = Building(Child(Snapshot(Sim), TEXT("yard")), 14);
    Save = Sim.Serialize(); const FString HallId = Str(PublicHall, TEXT("id")); FObject HallState = SourceState(Save, HallId);
    HallState->SetNumberField(TEXT("hp"), 1.);
    FObject Troop = Array(Battle(Save), TEXT("troops"))[0]->AsObject(); Troop->SetNumberField(TEXT("x"), Num(PublicHall, TEXT("x")));
    Troop->SetNumberField(TEXT("y"), Num(PublicHall, TEXT("y"))); Troop->SetStringField(TEXT("target"), HallId); Troop->SetNumberField(TEXT("attackCooldown"), 0);
    FBYMSimulation Resumed; if (!Load(*this, Resumed, Save)) return false;
    const double Now = Num(Snapshot(Resumed), TEXT("now")); Resumed.Tick(Now + .1, .1f);
    TestEqual(TEXT("Host combat, not a free unlock command, completes Descent"), Num(Status(Resumed), TEXT("descentCompleted")), 13.);
    TestTrue(TEXT("Inferno unlocked only after the final Under Hall dies"), Flag(Status(Resumed), TEXT("unlocked")));
    TestTrue(TEXT("Owned Inferno can now be entered"), Do(Resumed, TEXT("infernoEnter"), Obj()));
    const FObject FinalSave = Resumed.Serialize(), Yard = SavedInferno(FinalSave);
    if (!Yard) { AddError(TEXT("Inferno yard was not created.")); return false; }
    TestEqual(TEXT("Original five starting buildings"), Array(Yard, TEXT("buildings")).Num(), 5);
    TestEqual(TEXT("Under Hall starts at Level 1"), Num(Building(Yard, 14), TEXT("level")), 1.);
    const FObject Resources = Child(Yard, TEXT("resources")); const double Expected[4] = {59168, 60090, 59849, 55864};
    for (int32 I = 0; I < 4; ++I) TestEqual(TEXT("Supplied original first Inferno wallet"), Num(Resources, CanonicalResources[I]), Expected[I]);
    TestEqual(TEXT("Independent original storage capacity"), Num(Child(Status(Resumed), TEXT("capacity")), TEXT("twigs")), 70000.);
    TestEqual(TEXT("No extra account in the world"), Array(FinalSave, TEXT("yards")).Num(), 2);
    TestEqual(TEXT("Secondary Shiny has no independent saved balance"), Num(Child(Yard, TEXT("economy")), TEXT("shiny")), 0.);
    TestEqual(TEXT("Inferno starts with only its native Spurtz unlock"), Num(Child(Yard, TEXT("monsterLevels")), TEXT("IC1")), 1.);
    FBYMSimulation Reloaded; if (!Load(*this, Reloaded, FinalSave)) return false;
    TestTrue(TEXT("Original starter yard survives strict reload"), Flag(Status(Reloaded), TEXT("unlocked")));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMInfernoHousingDefense, "BackyardMonstersNXT.Inferno.HousingDefendersAreOwnedAndPersistent", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FBYMInfernoHousingDefense::RunTest(const FString& Parameters)
{
    using namespace BYMInfernoProgressionTests; (void)Parameters; FSettingsGuard Guard;
    FObject Save = Base(*this, 5, 5); if (!Save) return false; FBYMSimulation Sim; if (!Load(*this, Sim, Save)) return false;
    TestTrue(TEXT("Sixth authored camp with Spurtz defenders starts"), Do(Sim, TEXT("infernoInvade"), Stage(6)));
    if (!Deploy(*this, Sim)) return false;
    const FObject House = Building(Child(Snapshot(Sim), TEXT("yard")), 128); if (!House) { AddError(TEXT("Original Inferno Housing missing.")); return false; }
    Save = Sim.Serialize(); FObject Troop = Array(Battle(Save), TEXT("troops"))[0]->AsObject();
    const FString HallId = Str(Building(Child(Snapshot(Sim), TEXT("yard")), 14), TEXT("id"));
    for (const auto& Value : Array(Site(Save), TEXT("buildings")))
    {
        const FObject State = Value->AsObject(); const FString Id = Str(State, TEXT("id"));
        if (Id != Str(House, TEXT("id")) && Id != HallId) State->SetNumberField(TEXT("hp"), 0);
    }
    Troop->SetNumberField(TEXT("x"), Num(House, TEXT("x")) + 12.); Troop->SetNumberField(TEXT("y"), Num(House, TEXT("y")) + 4.); Troop->SetStringField(TEXT("target"), TEXT(""));
    FBYMSimulation Resumed; if (!Load(*this, Resumed, Save)) return false;
    const double Now = Num(Snapshot(Resumed), TEXT("now"));
    for (int32 I = 1; I <= 16; ++I) Resumed.Tick(Now + I * .05, .05f);
    Save = Resumed.Serialize(); const FObject SavedBattle = Battle(Save); const FArray Defenders = Array(SavedBattle, TEXT("defenders"));
    TestTrue(TEXT("Housing actually deploys its source trained army"), !Defenders.IsEmpty());
    for (const auto& Value : Defenders)
    { TestTrue(TEXT("Inferno defenders carry their own domain marker"), Flag(Value->AsObject(), TEXT("infernoHousing"))); TestEqual(TEXT("Camp six defends with its authored species"), Str(Value->AsObject(), TEXT("type")), FString(TEXT("IC1"))); }
    TestTrue(TEXT("Release and target clocks persist"), !Array(SavedBattle, TEXT("infernoHousing")).IsEmpty());
    const FObject PublicBattle = Child(Snapshot(Resumed), TEXT("battle"));
    TestTrue(TEXT("Public battle includes Compound defense presentation"), !Array(PublicBattle, TEXT("infernoHousing")).IsEmpty());
    for (const auto& Value : Array(PublicBattle, TEXT("infernoHousing")))
    {
        const FObject State = Value->AsObject();
        TestFalse(TEXT("Compound release clocks remain host private"), State->HasField(TEXT("releaseRemaining")));
        TestFalse(TEXT("Compound target bookkeeping remains host private"), State->HasField(TEXT("targets")));
    }
    FBYMSimulation Reloaded; if (!Load(*this, Reloaded, Save)) return false;
    TestEqual(TEXT("Reload retains exact dispatched defender count"), Array(Battle(Reloaded.Serialize()), TEXT("defenders")).Num(), Defenders.Num());
    FObject Invalid = Clone(Save); if (!Defenders.IsEmpty()) Array(Battle(Invalid), TEXT("defenders"))[0]->AsObject()->SetStringField(TEXT("type"), TEXT("C1"));
    FString Error; FBYMSimulation WrongSpecies; TestFalse(TEXT("Overworld monster cannot be smuggled into Inferno Housing"), WrongSpecies.Initialize(Invalid, Error));
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMInfernoMultipleHousing, "BackyardMonstersNXT.Inferno.DestroyedCompoundPreservesOtherResidents", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FBYMInfernoMultipleHousing::RunTest(const FString& Parameters)
{
    using namespace BYMInfernoProgressionTests; (void)Parameters; FSettingsGuard Guard;
    FObject Save = Base(*this, 5, 9); if (!Save) return false; FBYMSimulation Sim; if (!Load(*this, Sim, Save)) return false;
    if (!TestTrue(TEXT("Tenth authored camp starts"), Do(Sim, TEXT("infernoInvade"), Stage(10))) || !Deploy(*this, Sim)) return false;
    const double Now = Num(Snapshot(Sim), TEXT("now")); Sim.Tick(Now + .1, .1f);
    Save = Sim.Serialize(); const FArray Houses = Array(Battle(Save), TEXT("infernoHousing"));
    if (!TestEqual(TEXT("Both original Compounds retain independent housing"), Houses.Num(), 2)) return false;
    const FString LostHouse = Str(Houses[0]->AsObject(), TEXT("building"));
    FObject First = Obj(), Second = Obj(); First->SetNumberField(TEXT("IC7"), 2); First->SetNumberField(TEXT("IC5"), 2);
    Second->SetNumberField(TEXT("IC7"), 1); Second->SetNumberField(TEXT("IC5"), 3);
    Houses[0]->AsObject()->SetObjectField(TEXT("residents"), First); Houses[1]->AsObject()->SetObjectField(TEXT("residents"), Second);
    SourceState(Save, LostHouse)->SetNumberField(TEXT("hp"), 0);
    FBYMSimulation Resumed; if (!Load(*this, Resumed, Save)) return false;
    Resumed.Tick(Now + .2, .1f); const FObject After = Resumed.Serialize(), Stock = Child(Site(After), TEXT("army"));
    TestEqual(TEXT("Destroyed Compound removes only its own Sabnox"), Num(Stock, TEXT("IC7")), 1.);
    TestEqual(TEXT("Other Compound keeps its own Balthazars"), Num(Stock, TEXT("IC5")), 3.);
    FBYMSimulation Reloaded; if (!Load(*this, Reloaded, After)) return false;
    TestEqual(TEXT("Other-house residents survive server reload"), Num(Child(Site(Reloaded.Serialize()), TEXT("army")), TEXT("IC5")), 3.);
    FObject Invalid = Clone(After);
    for (const auto& Value : Array(Battle(Invalid), TEXT("infernoHousing")))
        if (Str(Value->AsObject(), TEXT("building")) != LostHouse) Child(Value->AsObject(), TEXT("residents"))->SetNumberField(TEXT("IC5"), 4);
    FString Error; FBYMSimulation Corrupt;
    TestFalse(TEXT("Housing cannot duplicate army stock on reload"), Corrupt.Initialize(Invalid, Error));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMInfernoWaveUnits, "BackyardMonstersNXT.Inferno.EmergenceUsesRawSourceExperiencePoints", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FBYMInfernoWaveUnits::RunTest(const FString& Parameters)
{
    using namespace BYMInfernoProgressionTests; (void)Parameters; FSettingsGuard Guard;
    FObject SeedSave = Base(*this); if (!SeedSave) return false; FBYMSimulation Seed;
    if (!Load(*this, Seed, SeedSave)) return false;
    SeedSave = Seed.Serialize(); const double BaseValue = Num(SavedYard(SeedSave), TEXT("baseValue"));
    const double Points[] = {1000000.,1000001.,3000001.,6000001.,15000001.,50000001.};
    const double Strength[] = {.4,.5,.6,.7,.8,.9};
    for (int32 I = 0; I < 6; ++I)
    {
        FObject Save = Clone(SeedSave); SavedYard(Save)->SetNumberField(TEXT("earnedExperience"), Points[I] - BaseValue);
        FBYMSimulation Sim; if (!Load(*this, Sim, Save)) return false;
        if (!TestTrue(TEXT("Due emergence begins"), Do(Sim, TEXT("infernoEmerge"), Obj()))) return false;
        const FObject Metadata = Child(Battle(Sim.Serialize()), TEXT("infernoBattle"));
        TestEqual(TEXT("Raw internal XP sum is not divided for display"), Num(Metadata, TEXT("wavePoints")), Points[I]);
        TestEqual(TEXT("Original strict point threshold scales the wave"), Num(Metadata, TEXT("waveStrength")), Strength[I]);
    }
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMInfernoBotCollection, "BackyardMonstersNXT.Inferno.BotBanksAllCollectorsAndStillBuilds", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FBYMInfernoBotCollection::RunTest(const FString& Parameters)
{
    using namespace BYMInfernoProgressionTests; (void)Parameters; FSettingsGuard Guard;
    FObject Save = Fixture(*this); if (!Save) return false;
    FObject OwnerYard = SavedYard(Save), InfernoYard = SavedInferno(Save);
    OwnerYard->SetBoolField(TEXT("bot"), true); OwnerYard->SetNumberField(TEXT("decisions"), 2); OwnerYard->SetNumberField(TEXT("nextDecision"), 0);
    InfernoYard->SetBoolField(TEXT("bot"), true);
    FArray Buildings = Array(InfernoYard, TEXT("buildings")); const FObject Template = Buildings[0]->AsObject();
    FObject Bones = MakeBuilding(Template, TEXT("bot-bone-collector"), 1, 1, 500, 44, 2);
    FObject Coal = MakeBuilding(Template, TEXT("bot-coal-collector"), 2, 1, 500, 50, 2);
    Bones->SetNumberField(TEXT("stored"), 100); Coal->SetNumberField(TEXT("stored"), 100);
    Buildings.Add(MakeShared<FJsonValueObject>(Bones)); Buildings.Add(MakeShared<FJsonValueObject>(Coal)); InfernoYard->SetArrayField(TEXT("buildings"), Buildings);
    for (const TCHAR* Resource : CanonicalResources) Child(InfernoYard, TEXT("resources"))->SetNumberField(Resource, 10000);
    Guard.S->RivalBotCount = 1;
    FBYMSimulation Sim; if (!Load(*this, Sim, Save)) return false;
    const double Now = Num(Snapshot(Sim), TEXT("now")); Sim.Tick(Now + 1., 1.f);
    const FObject Result = SavedInferno(Sim.Serialize());
    TestEqual(TEXT("Bot banks its ready Bone collector"), Num(Building(Result, 1), TEXT("stored")), 0.);
    TestEqual(TEXT("Bot also banks its ready Coal collector"), Num(Building(Result, 2), TEXT("stored")), 0.);
    const FObject Sulfur = Building(Result, 3);
    TestTrue(TEXT("Ready collectors do not starve paid Inferno construction"), Sulfur && Num(Sulfur, TEXT("workRemaining")) > 0);
    TestEqual(TEXT("Secondary yard does not increase the active bot count"), Sim.GetActiveRivalCount(), 1);
    FBYMSimulation Reloaded; if (!Load(*this, Reloaded, Sim.Serialize())) return false;
    return true;
}
#endif
