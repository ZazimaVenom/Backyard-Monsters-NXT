#include "BYMSimulation.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "BYMInfernoMapTestFixture.h"
#include "BYMExperience.h"
namespace BYMInfernoMapTests
{
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMInfernoMapDiscovery, "BackyardMMO.Inferno.Map.OnDemandPersonalBandsAndRouting", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FBYMInfernoMapDiscovery::RunTest(const FString& Parameters)
{
    (void)Parameters; FSettingsGuard Guard; FObject Save = TwoOwners(*this); if (!Save) return false;
    FBYMSimulation Sim; if (!Load(*this, Sim, Save)) return false;
    const FObject First = Map(Sim); if (!TestTrue(TEXT("Owned Inferno unlocks its source map"), Flag(First, TEXT("available")))) return false;
    TestEqual(TEXT("Home, seven camps and one actual unlocked neighbour"), Array(First, TEXT("entries")).Num(), 9);
    TestFalse(TEXT("Peaceful yard snapshot never replicates the neighbour list"), Snapshot(Sim)->HasField(TEXT("infernoMap")));
    TestEqual(TEXT("Opening map does not instantiate or persist authored camps"), Array(Child(Sim.Serialize(), TEXT("infernoMap")), TEXT("camps")).Num(), 0);
    const FObject UnknownRival = Entry(First, TEXT("rival"));
    TestFalse(TEXT("Migration grace is never fabricated as historical last seen"), UnknownRival && UnknownRival->HasField(TEXT("lastSeen")));
    Sim.SetPlayerOnline(Other, true); const FObject OnlineRival = Entry(Map(Sim), TEXT("rival"));
    TestTrue(TEXT("Connected human is live on the Inferno list"), Flag(OnlineRival, TEXT("online")));
    TestEqual(TEXT("Live timestamp is current host observation"), Num(OnlineRival, TEXT("lastSeen")), Num(Snapshot(Sim), TEXT("now")));
    Sim.SetPlayerOnline(Other, false); const FObject OfflineRival = Entry(Map(Sim), TEXT("rival"));
    TestFalse(TEXT("Disconnected human is shown offline"), Flag(OfflineRival, TEXT("online")));
    TestEqual(TEXT("Observed last seen remains after disconnection"), Num(OfflineRival, TEXT("lastSeen")), Num(OnlineRival, TEXT("lastSeen")));
    const FObject Wild = Entry(First, TEXT("wild")); if (!Wild) return false;
    TestEqual(TEXT("Source wild camp uses red pin"), Str(Wild, TEXT("pinColor")), FString(TEXT("red")));
    TestTrue(TEXT("Own personal camp can be scouted"), Do(Sim, TEXT("infernoMapScout"), Request(Wild)));
    TestFalse(TEXT("Another account cannot scout this player's personal camp"), Accepted(Sim.Execute(Other, TEXT("infernoMapScout"), Encode(Request(Wild)))));
    const FObject View = Snapshot(Sim, Owner, Str(Wild, TEXT("id")));
    TestEqual(TEXT("Scouting presents the authored camp"), Str(Child(View, TEXT("yard")), TEXT("id")), Str(Wild, TEXT("id")));
    TestEqual(TEXT("Inferno army remains the private owned yard"), Str(View, TEXT("armyYardId")), Realm());
    TestEqual(TEXT("Account identity remains primary"), Str(View, TEXT("selfId")), Owner);
    TestEqual(TEXT("Personal camp is not a ranked account"), Array(Decode(Sim.Ladder(0)), TEXT("entries")).Num(), 2);
    Save = Sim.Serialize(); SavedInferno(Save)->SetNumberField(TEXT("earnedExperience"), BYMExperience::Threshold(20));
    FBYMSimulation Advanced; if (!Load(*this, Advanced, Save)) return false; const FObject High = Map(Advanced), HighWild = Entry(High, TEXT("wild"));
    TestEqual(TEXT("Level 21+ chooses the last authored seven-camp band"), Num(High, TEXT("band")), 2.);
    TestTrue(TEXT("Final authored band begins at template 228"), Num(HighWild, TEXT("templateId")) >= 228.);
    TestFalse(TEXT("Previously visited lower-band id cannot bypass progression"), Do(Advanced, TEXT("infernoMapScout"), Request(Wild)));
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMInfernoMapPersistence, "BackyardMMO.Inferno.Map.SparseDamageRespawnGenerationAndMalformedSave", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FBYMInfernoMapPersistence::RunTest(const FString& Parameters)
{
    (void)Parameters; FSettingsGuard Guard; FBYMSimulation Sim; const FObject Seed = TwoOwners(*this); if (!Seed || !Load(*this, Sim, Seed)) return false;
    const FObject Wild = Entry(Map(Sim), TEXT("wild")); if (!Wild || !Do(Sim, TEXT("infernoMapScout"), Request(Wild))) return false;
    const FObject PublicYard = Child(Snapshot(Sim, Owner, Str(Wild, TEXT("id"))), TEXT("yard")), Hall = Building(PublicYard, 14);
    FObject Save = Sim.Serialize(), Camp = WildSave(Save), Mutable = Child(Camp, TEXT("state")), Damage = Obj();
    Damage->SetStringField(TEXT("id"), Str(Hall, TEXT("id"))); Damage->SetNumberField(TEXT("hp"), Num(Hall, TEXT("hp")) - 1); Damage->SetNumberField(TEXT("stored"), 0);
    Mutable->SetArrayField(TEXT("buildings"), FArray{MakeShared<FJsonValueObject>(Damage)});
    FBYMSimulation Damaged; if (!Load(*this, Damaged, Save)) return false;
    TestTrue(TEXT("Damaged authored camp can be resumed"), Do(Damaged, TEXT("infernoMapScout"), Request(Wild)));
    TestEqual(TEXT("Failed invasion damage survives host save"), Num(Building(Child(Snapshot(Damaged, Owner, Str(Wild, TEXT("id"))), TEXT("yard")), 14), TEXT("hp")), Num(Hall, TEXT("hp")) - 1);
    Save = Damaged.Serialize(); Camp = WildSave(Save); Mutable = Child(Camp, TEXT("state")); Array(Mutable, TEXT("buildings"))[0]->AsObject()->SetNumberField(TEXT("hp"), 0);
    const double DefeatedAt = Num(Snapshot(Damaged), TEXT("now")); Camp->SetNumberField(TEXT("destroyedAt"), DefeatedAt);
    FBYMSimulation Defeated; if (!Load(*this, Defeated, Save)) return false;
    Defeated.Tick(DefeatedAt + 3600., 0); TestFalse(TEXT("Exact one-hour boundary remains defeated"), Do(Defeated, TEXT("infernoMapScout"), Request(Wild)));
    Defeated.Tick(DefeatedAt + 3600.01, 0); TestFalse(TEXT("Old generation cannot select rebuilt camp"), Do(Defeated, TEXT("infernoMapScout"), Request(Wild)));
    const FObject Rebuilt = Entry(Map(Defeated), TEXT("wild")); TestEqual(TEXT("Respawn increments generation once"), Num(Rebuilt, TEXT("generation")), 2.);
    TestTrue(TEXT("Fresh map quote scouts the rebuilt camp"), Do(Defeated, TEXT("infernoMapScout"), Request(Rebuilt)));
    TestEqual(TEXT("Respawn restores original Under Hall"), Num(Building(Child(Snapshot(Defeated, Owner, Str(Wild, TEXT("id"))), TEXT("yard")), 14), TEXT("hp")), Num(Hall, TEXT("hp")));
    for (const TSharedPtr<FJsonValue>& Invalid : FArray{MakeShared<FJsonValueNull>(), MakeShared<FJsonValueString>(TEXT("bad")), MakeShared<FJsonValueNumber>(12)})
    { FObject Bad = Clone(Save); Bad->SetArrayField(TEXT("battles"), FArray{Invalid}); FBYMSimulation Reject; FString Error; TestFalse(TEXT("Malformed battle never asserts during camp restoration"), Reject.Initialize(Bad, Error)); }
    FObject Overflow = Clone(Save); WildSave(Overflow)->SetNumberField(TEXT("generation"), MAX_int32); FBYMSimulation Saturated;
    if (!Load(*this, Saturated, Overflow)) return false; Saturated.Tick(DefeatedAt + 3601., 0);
    const FObject Last = Entry(Map(Saturated), TEXT("wild")); TestEqual(TEXT("Maximum camp generation never overflows"), Num(Last, TEXT("generation")), static_cast<double>(MAX_int32));
    TestTrue(TEXT("Maximum generation can respawn safely"), Do(Saturated, TEXT("infernoMapScout"), Request(Last)));
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMInfernoMapPvP, "BackyardMMO.Inferno.Map.PvPPrimaryRankingIndependentShieldAndSave", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FBYMInfernoMapPvP::RunTest(const FString& Parameters)
{
    (void)Parameters; FSettingsGuard Guard; FObject Save = TwoOwners(*this); if (!Save) return false; const double Epoch = Num(SavedYard(Save), TEXT("lastEconomy"));
    SavedYard(Save)->SetNumberField(TEXT("rp"), 123); SavedYard(Save)->SetNumberField(TEXT("wins"), 7); SavedYard(Save)->SetNumberField(TEXT("losses"), 4);
    SavedYard(Save)->SetNumberField(TEXT("shieldUntil"), Epoch + 9999.); SavedYard(Save, Other)->SetNumberField(TEXT("shieldUntil"), Epoch + 9999.);
    FBYMSimulation Sim; if (!Load(*this, Sim, Save)) return false; const FObject Rival = Entry(Map(Sim), TEXT("rival")); if (!Rival) return false;
    TestTrue(TEXT("Surface protection does not block independent Inferno invasion"), Do(Sim, TEXT("infernoMapInvade"), Request(Rival)));
    FObject Surface = Obj(); Surface->SetStringField(TEXT("target"), Other);
    TestFalse(TEXT("A secondary invasion blocks a concurrent surface invasion"), Do(Sim, TEXT("invade"), Surface));
    const FObject View = Snapshot(Sim); TestEqual(TEXT("Raid private home is the committed Inferno army"), Str(Child(View, TEXT("home")), TEXT("id")), Realm());
    TestEqual(TEXT("Public role names the authenticated owner"), Str(Child(View, TEXT("battle")), TEXT("attackerOwnerId")), Owner);
    TestTrue(TEXT("Native UI sees actual attacker role"), Flag(Child(View, TEXT("battle")), TEXT("isAttacker")));
    TestEqual(TEXT("Inferno HUD displays the primary ranking"), Num(Child(View, TEXT("home")), TEXT("rp")), 123.);
    TestEqual(TEXT("Inferno HUD retains primary wins"), Num(Child(View, TEXT("home")), TEXT("wins")), 7.);
    TestEqual(TEXT("Inferno HUD retains primary losses"), Num(Child(View, TEXT("home")), TEXT("losses")), 4.);
    if (!Deploy(*this, Sim)) return false;
    Save = Sim.Serialize(); TestEqual(TEXT("Paid Inferno reserve consumed"), Num(Child(SavedInferno(Save), TEXT("army")), TEXT("IC1")), 4.);
    FBYMSimulation Resumed; if (!Load(*this, Resumed, Save)) return false;
    const FObject Return = Retreat(Resumed); TestTrue(TEXT("Contested retreat succeeds"), Flag(Return, TEXT("ok"))); TestEqual(TEXT("Retreat returns to own Inferno"), Str(Return, TEXT("viewYardId")), Realm());
    const FObject End = Resumed.Serialize();
    TestEqual(TEXT("Defender's primary account earns ranking win"), Num(SavedYard(End, Other), TEXT("wins")), 1.);
    TestEqual(TEXT("Secondary yard never becomes separate ranked winner"), Num(SavedInferno(End, Other), TEXT("wins")), 0.);
    TestEqual(TEXT("Defending Inferno receives the configured one-hour shield"), Num(SavedInferno(End, Other), TEXT("shieldUntil")), Num(Snapshot(Resumed), TEXT("now")) + Guard.S->ShieldSeconds);
    TestEqual(TEXT("Surface shield is unchanged"), Num(SavedYard(End, Other), TEXT("shieldUntil")), Epoch + 9999.);
    FBYMSimulation Reload; return Load(*this, Reload, End);
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMInfernoMapLootSettlement, "BackyardMMO.Inferno.Map.FatalLootOnceCapacityAndPrimaryIsolation", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FBYMInfernoMapLootSettlement::RunTest(const FString& Parameters)
{
    (void)Parameters; FSettingsGuard Guard; FObject Save = TwoOwners(*this); if (!Save) return false;
    for (const TCHAR* Resource : CanonicalResources) Child(SavedInferno(Save), TEXT("resources"))->SetNumberField(Resource, 0);
    FBYMSimulation Sim; if (!Load(*this, Sim, Save)) return false;
    const FObject Rival = Entry(Map(Sim), TEXT("rival")); if (!Rival || !Do(Sim, TEXT("infernoMapInvade"), Request(Rival)) || !Deploy(*this, Sim)) return false;
    Save = Sim.Serialize(); FObject B = Battle(Save), Unit = Array(B, TEXT("troops"))[0]->AsObject();
    const FObject Hall = Building(SavedInferno(Save, Other), 14); Hall->SetNumberField(TEXT("hp"), 1);
    Unit->SetNumberField(TEXT("x"), Num(Hall, TEXT("x"))); Unit->SetNumberField(TEXT("y"), Num(Hall, TEXT("y")));
    Unit->SetStringField(TEXT("target"), Str(Hall, TEXT("id"))); Unit->SetNumberField(TEXT("attackCooldown"), 0);
    const int32 Level = static_cast<int32>(Num(Child(B, TEXT("infernoMapBattle")), TEXT("lootLevel")));
    const int32 Percent = 100 + 3 * FMath::Max(0, 20 - Level);
    const double PrimaryWallet = Num(Child(SavedYard(Save), TEXT("resources")), TEXT("twigs"));
    FBYMSimulation Strike; if (!Load(*this, Strike, Save)) return false;
    double At = Num(Snapshot(Strike), TEXT("now")); for (int32 I = 0; I < 20 && !Array(Strike.Serialize(), TEXT("battles")).IsEmpty(); ++I) { At += .05; Strike.Tick(At, .05f); }
    FObject End = Strike.Serialize();
    if (!TestEqual(TEXT("Fatal original strike ends the Under Hall objective"), Array(End, TEXT("battles")).Num(), 0)) return false;
    TestEqual(TEXT("Hall destruction debits ten percent without a duplicate hit"), Num(Child(SavedInferno(End, Other), TEXT("resources")), TEXT("twigs")), 9000.);
    TestEqual(TEXT("Non-MR3 source Magma destruction is halved"), Num(Child(SavedInferno(End, Other), TEXT("resources")), TEXT("goo")), 9500.);
    TestEqual(TEXT("Low-level loot bonus uses captured attack level"), Num(Child(SavedInferno(End), TEXT("resources")), TEXT("twigs")), static_cast<double>(1000 * Percent / 100));
    TestEqual(TEXT("End-of-battle payout never duplicates hit loot"), Num(Child(SavedInferno(End), TEXT("resources")), TEXT("goo")), static_cast<double>(500 * Percent / 100));
    TestEqual(TEXT("Loot cannot credit the surface resource wallet"), Num(Child(SavedYard(End), TEXT("resources")), TEXT("twigs")), PrimaryWallet);
    TestEqual(TEXT("Primary account earns the Inferno PvP victory"), Num(SavedYard(End), TEXT("wins")), 1.);
    FBYMSimulation Reload; if (!Load(*this, Reload, End)) return false;
    TestEqual(TEXT("Restart cannot replay the destruction award"), Num(Child(SavedInferno(Reload.Serialize()), TEXT("resources")), TEXT("twigs")), static_cast<double>(1000 * Percent / 100));
    FObject FullSave = Clone(Save); for (const TCHAR* Resource : CanonicalResources) Child(SavedInferno(FullSave), TEXT("resources"))->SetNumberField(Resource, 17500);
    FBYMSimulation Full; if (!Load(*this, Full, FullSave)) return false; At = Num(Snapshot(Full), TEXT("now"));
    for (int32 I = 0; I < 20 && !Array(Full.Serialize(), TEXT("battles")).IsEmpty(); ++I) { At += .05; Full.Tick(At, .05f); }
    const FObject FullEnd = Full.Serialize();
    TestEqual(TEXT("Full store still debits the defender's original destruction loss"), Num(Child(SavedInferno(FullEnd, Other), TEXT("resources")), TEXT("twigs")), 9000.);
    TestEqual(TEXT("Original Inferno storage capacity clamps actual credit"), Num(Child(SavedInferno(FullEnd), TEXT("resources")), TEXT("twigs")), 17500.);
    TestEqual(TEXT("Storage overflow cannot grant phantom loot experience"), Num(SavedInferno(FullEnd), TEXT("earnedExperience")), 0.);
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMInfernoMapBeginnerMigration, "BackyardMMO.Inferno.Map.BeginnerMigrationClearsPersonalCampsAndLinks", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FBYMInfernoMapBeginnerMigration::RunTest(const FString& Parameters)
{
    (void)Parameters; FSettingsGuard Guard; FObject Save = TwoOwners(*this); if (!Save) return false;
    SavedYard(Save)->SetBoolField(TEXT("bot"), true); SavedInferno(Save)->SetBoolField(TEXT("bot"), true);
    SavedYard(Save)->SetNumberField(TEXT("nextDecision"), Num(SavedYard(Save), TEXT("lastEconomy")) + 100000.);
    Guard.S->RivalBotCount = 1; FBYMSimulation Sim; if (!Load(*this, Sim, Save)) return false;
    const FObject Wild = Entry(Map(Sim), TEXT("wild")); if (!Wild || !Do(Sim, TEXT("infernoMapScout"), Request(Wild))) return false;
    TestEqual(TEXT("Progressed bot has a persisted personal camp"), Array(Child(Sim.Serialize(), TEXT("infernoMap")), TEXT("camps")).Num(), 1);
    Guard.S->BeginnerRivalPercent = 100; Sim.Tick(Num(Snapshot(Sim), TEXT("now")) + .1, .1f);
    Save = Sim.Serialize(); TestFalse(TEXT("Permanent beginner loses progressed Inferno ownership"), SavedInferno(Save).IsValid());
    TestEqual(TEXT("Its private wild camp cannot remain orphaned"), Array(Child(Save, TEXT("infernoMap")), TEXT("camps")).Num(), 0);
    for (const auto& V : Array(Child(Save, TEXT("infernoMap")), TEXT("neighbours")))
    {
        const FObject N = V->AsObject(); TestFalse(TEXT("Beginner is removed from neighbour owner records"), Str(N, TEXT("owner")) == Owner);
        for (const auto& Peer : Array(N, TEXT("neighbours"))) TestFalse(TEXT("Other accounts lose links to the migrated beginner"), Peer->AsString() == Owner);
        TestFalse(TEXT("Old directed history cannot orphan migrated identities"), Child(N, TEXT("attacksTo"))->HasField(Owner));
    }
    FBYMSimulation Reload; return Load(*this, Reload, Save);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMInfernoMapCrossRealmAdmission, "BackyardMMO.Inferno.Map.CrossRealmPositiveControlAndMissingIdentitySave", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FBYMInfernoMapCrossRealmAdmission::RunTest(const FString& Parameters)
{
    (void)Parameters; FSettingsGuard Guard; FObject Save = TwoOwners(*this); if (!Save) return false;
    for (const FString& Account : {Owner, Other}) { SavedYard(Save, Account)->SetNumberField(TEXT("shieldUntil"), 0); Child(SavedYard(Save, Account), TEXT("army"))->SetNumberField(TEXT("C1"), 5); }
    Child(SavedInferno(Save, Other), TEXT("army"))->SetNumberField(TEXT("IC1"), 5);
    FBYMSimulation Sim; if (!Load(*this, Sim, Save)) return false;
    const FObject Rival = Entry(Map(Sim), TEXT("rival")); if (!Rival) return false;
    FObject Surface = Obj(); Surface->SetStringField(TEXT("target"), Other); Surface->SetNumberField(TEXT("acceptedShieldUntil"), 0);
    if (!TestTrue(TEXT("Control: same unshielded surface request is independently valid"), Do(Sim, TEXT("invade"), Surface))) return false;
    const FObject SurfaceBattle = Clone(Battle(Sim.Serialize()));
    const FObject BlockedInferno = Decode(Sim.Execute(Owner, TEXT("infernoMapInvade"), Encode(Request(Rival))));
    TestFalse(TEXT("Surface attacker cannot start Inferno battle"), Flag(BlockedInferno, TEXT("ok")));
    TestTrue(TEXT("Rejection specifically identifies battle occupancy"), Str(BlockedInferno, TEXT("error")).Contains(TEXT("current battle")));
    FObject OtherAttack = Obj(); OtherAttack->SetStringField(TEXT("target"), Realm()); OtherAttack->SetNumberField(TEXT("acceptedShieldUntil"), 0);
    TestFalse(TEXT("Surface defender cannot start its own Inferno attack"), Accepted(Sim.Execute(Other, TEXT("infernoMapInvade"), Encode(OtherAttack))));
    if (!Do(Sim, TEXT("retreat"), Obj()) || !Do(Sim, TEXT("infernoMapInvade"), Request(Rival))) return false;
    const FObject BlockedSurface = Decode(Sim.Execute(Owner, TEXT("invade"), Encode(Surface)));
    TestFalse(TEXT("Identical surface request is refused during Inferno invasion"), Flag(BlockedSurface, TEXT("ok")));
    TestEqual(TEXT("Surface rejection identifies battle occupancy, not protection"), Str(BlockedSurface, TEXT("error")), FString(TEXT("One of these players already has a yard in battle.")));
    FObject Reverse = Obj(); Reverse->SetStringField(TEXT("target"), Owner); Reverse->SetNumberField(TEXT("acceptedShieldUntil"), 0);
    TestFalse(TEXT("Another surface army cannot attack an Inferno-engaged account"), Accepted(Sim.Execute(Other, TEXT("invade"), Encode(Reverse))));
    Save = Sim.Serialize(); FObject Missing = Clone(Save), B = Battle(Missing); B->SetStringField(TEXT("attacker"), Owner); B->RemoveField(TEXT("infernoMapBattle"));
    FBYMSimulation Rejected; FString Error; TestFalse(TEXT("Primary army versus owned Inferno cannot omit realm identity"), Rejected.Initialize(Missing, Error));
    FObject Overlap = Clone(Save); FArray Battles = Array(Overlap, TEXT("battles")); Battles.Add(MakeShared<FJsonValueObject>(SurfaceBattle)); Overlap->SetArrayField(TEXT("battles"), Battles);
    TestFalse(TEXT("Saved concurrent cross-realm engagements are rejected independent of admission"), Rejected.Initialize(Overlap, Error));
    return true;
}

}
#endif
