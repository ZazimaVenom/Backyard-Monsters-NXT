#include "BYMSimulation.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "BYMChaosTestFixture.h"
namespace BYMInfernoStoreCombatTests
{
using namespace BYMChaosTests;
struct FCombatSettings
{
    FSettingsGuard Base; UBYMSettings* S = GetMutableDefault<UBYMSettings>();
    const float Movement = S->MonsterMovementMultiplier, Damage = S->CombatDamageMultiplier;
    FCombatSettings() { S->MonsterMovementMultiplier = .01f; S->CombatDamageMultiplier = 1.; }
    ~FCombatSettings() { S->MonsterMovementMultiplier = Movement; S->CombatDamageMultiplier = Damage; }
};
FObject Battle(const FObject& Save) { const FArray A = Array(Save, TEXT("battles")); return A.IsEmpty() ? FObject() : A[0]->AsObject(); }
FObject Troop(const FObject& Save) { const FArray A = Array(Battle(Save), TEXT("troops")); return A.IsEmpty() ? FObject() : A[0]->AsObject(); }
FObject FirstShot(const FObject& Save)
{ const FArray A = Array(Child(Battle(Save), TEXT("infernoTowerState")), TEXT("projectiles")); return A.IsEmpty() ? FObject() : A[0]->AsObject(); }
void Step(FBYMSimulation& S) { S.Tick(Num(Snapshot(S), TEXT("now")) + .05, .05f); }
FObject DefenseFixture(FAutomationTestBase& T, bool bBuyBoost)
{
    FObject Save = Fixture(T); if (!Save) return nullptr;
    FObject Secondary = SavedInferno(Save); FArray Buildings = Array(Secondary, TEXT("buildings"));
    Buildings.Add(MakeShared<FJsonValueObject>(MakeBuilding(Building(Secondary, 14), TEXT("store-inferno-blast"), 130, 1, 6000, 60, 50)));
    Secondary->SetArrayField(TEXT("buildings"), Buildings);
    // Inferno PvP now has a real authoritative route. Give the rival its own
    // legitimately unlocked secondary yard and paid Inferno army fixture.
    SavedYard(Save, Other)->SetObjectField(TEXT("infernoProgress"), Clone(Child(SavedYard(Save), TEXT("infernoProgress"))));
    FObject AttackingYard = Clone(Secondary); AttackingYard->SetStringField(TEXT("id"), TEXT("inferno:") + Other);
    AttackingYard->SetStringField(TEXT("ownerId"), Other); AttackingYard->SetStringField(TEXT("name"), Other);
    FArray AttackingBuildings = Array(AttackingYard, TEXT("buildings"));
    AttackingBuildings.Add(MakeShared<FJsonValueObject>(MakeBuilding(Building(Secondary, 14), TEXT("store-test-flinger"), 5, 1, 4000, 50, 2)));
    AttackingBuildings.Add(MakeShared<FJsonValueObject>(MakeBuilding(Building(Secondary, 14), TEXT("store-test-compound"), 128, 1, 4000, 60, 20)));
    AttackingYard->SetArrayField(TEXT("buildings"), AttackingBuildings); Child(AttackingYard, TEXT("army"))->SetNumberField(TEXT("IC1"), 1);
    Child(Save, TEXT("inferno"))->SetArrayField(TEXT("yards"), FArray{MakeShared<FJsonValueObject>(Secondary), MakeShared<FJsonValueObject>(AttackingYard)});
    FBYMSimulation Setup; if (!Load(T, Setup, Save)) return nullptr;
    const double Shiny = Num(Child(SavedYard(Setup.Serialize()), TEXT("economy")), TEXT("shiny"));
    if (bBuyBoost)
    {
        FObject P = Obj(); P->SetStringField(TEXT("yard"), FString(TEXT("inferno:")) + Owner);
        P->SetStringField(TEXT("code"), TEXT("TODI")); P->SetNumberField(TEXT("revision"), 0);
        P->SetNumberField(TEXT("maxPrice"), 600); P->SetNumberField(TEXT("expiresAt"), 0);
        if (!T.TestTrue(TEXT("Real Inferno Tower Overdrive purchase succeeds without Store12"), Do(Setup, TEXT("shopBuy"), P))) return nullptr;
        T.TestEqual(TEXT("TODI charges only the primary account"), Num(Child(SavedYard(Setup.Serialize()), TEXT("economy")), TEXT("shiny")), Shiny - 600.);
        T.TestEqual(TEXT("TODI leaves the secondary saved Shiny wallet empty"), Num(Child(SavedInferno(Setup.Serialize()), TEXT("economy")), TEXT("shiny")), 0.);
    }
    FObject P = Obj(); P->SetStringField(TEXT("target"), TEXT("inferno:") + Owner); P->SetNumberField(TEXT("acceptedShieldUntil"), 0);
    if (!T.TestTrue(TEXT("A real Inferno neighbour invasion provides a committed battle identity"), Accepted(Setup.Execute(Other, TEXT("infernoMapInvade"), Encode(P))))) return nullptr;
    P = Obj(); P->SetStringField(TEXT("yard"), TEXT("inferno:") + Other); P->SetStringField(TEXT("type"), TEXT("IC1")); P->SetNumberField(TEXT("count"), 1); P->SetNumberField(TEXT("acceptedShieldUntil"), 0);
    P->SetNumberField(TEXT("x"), 0); P->SetNumberField(TEXT("y"), 0);
    if (!T.TestTrue(TEXT("A real deployment pays for the incoming monster"), Accepted(Setup.Execute(Other, TEXT("deploy"), Encode(P))))) return nullptr;
    Save = Setup.Serialize();
    // Only position the already committed Rascal to isolate the authored
    // projectile flight. Realm ownership and battle metadata remain untouched.
    FObject Unit = Troop(Save);
    Unit->SetStringField(TEXT("target"), TEXT("store-inferno-blast")); Unit->SetNumberField(TEXT("x"), 64.75); Unit->SetNumberField(TEXT("y"), 51.75);
    Unit->SetNumberField(TEXT("attackCooldown"), 60.);
    // Surface ownership must not lend its TOD timer to the secondary defense.
    FObject Boosts = Child(Child(Child(SavedYard(Save), TEXT("economy")), TEXT("storePurchases")), TEXT("timedBoosts"));
    FArray Expiries = Array(Boosts, TEXT("expires")); Expiries[6] = MakeShared<FJsonValueNumber>(Num(Snapshot(Setup), TEXT("now")) + 86400.);
    Boosts->SetArrayField(TEXT("expires"), Expiries); return Save;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMInfernoTowerOverdriveTest,"BackyardMMO.Inferno.StoreCombat.OwnedTowerOverdrivePurchaseDamageAndPersistence",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMInfernoTowerOverdriveTest::RunTest(const FString& Parameters)
{
    FCombatSettings Settings;
    for (bool bBoosted : {false, true})
    {
        const FObject Save = DefenseFixture(*this, bBoosted); if (!Save) return false;
        FBYMSimulation S; if (!Load(*this, S, Save)) return false;
        FObject View = Child(Snapshot(S, Owner, FString(TEXT("inferno:")) + Owner), TEXT("battle"));
        TestEqual(TEXT("Battle view reads the owned Inferno timer, never the surface TOD"), Flag(View, TEXT("defenderTowerBoost")), bBoosted);
        TestEqual(TEXT("Unsupported Inferno monster boosts stay absent"), Num(View, TEXT("defenderStoreCombatMask")), 0.);
        const double Before = Num(Troop(S.Serialize()), TEXT("hp")); FObject Shot;
        for (int32 I = 0; I < 100 && !Shot; ++I) { Step(S); Shot = FirstShot(S.Serialize()); }
        if (!TestTrue(TEXT("Original Inferno Blast Tower launches a real projectile"), Shot.IsValid())) return false;
        TestEqual(TEXT("Original twenty damage receives exactly twenty-five-percent TODI bonus"), Num(Shot, TEXT("damage")), bBoosted ? 25. : 20.);
        const FObject Flying = S.Serialize(); FBYMSimulation Reload; if (!Load(*this, Reload, Flying)) return false;
        for (int32 I = 0; I < 40 && Num(Troop(Reload.Serialize()), TEXT("hp")) == Before; ++I) Step(Reload);
        // PROJECTILE.Move detonates within speed5 of its target rather than
        // snapping to the target center. This authored flight reaches integer
        // splash distance3 with radius30: floor(20*27/30)=18, floor(25*27/30)=22.
        // Targeting.DealLinearAEDamage applies that falloff after launch damage.
        TestEqual(TEXT("Reloaded projectile applies original integer splash falloff once"), Num(Troop(Reload.Serialize()), TEXT("hp")), Before - (bBoosted ? 22. : 18.));
    }
    return true;
}
}
#endif
