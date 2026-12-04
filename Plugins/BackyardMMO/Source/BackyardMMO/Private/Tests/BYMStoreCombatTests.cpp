#include "BYMSimulation.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "BYMLabCombatFixture.h"
#include "BYMRailgunTestFixture.h"
#include "BYMCatapultTestFixture.h"

namespace BYMStoreCombatTests
{
using BYMLabCombatTests::FObject; using BYMLabCombatTests::FArray;
using BYMLabCombatTests::Owner; using BYMLabCombatTests::Other;
void Boost(const FObject& Save,const FString& Who,int32 Index,double Expiry)
{
    const FObject Purchase=BYMLabCombatTests::Child(BYMLabCombatTests::Child(BYMLabCombatTests::Yard(Save,Who),TEXT("economy")),TEXT("storePurchases"));
    FObject State=BYMLabCombatTests::Child(Purchase,TEXT("timedBoosts"));
    if(!State){State=BYMLabCombatTests::Obj();State->SetNumberField(TEXT("version"),1);Purchase->SetObjectField(TEXT("timedBoosts"),State);}
    FArray Values=BYMLabCombatTests::Array(State,TEXT("expires"));if(Values.IsEmpty())for(int32 I=0;I<8;++I)Values.Add(MakeShared<FJsonValueNumber>(0));
    Values[Index]=MakeShared<FJsonValueNumber>(Expiry);State->SetArrayField(TEXT("expires"),Values);
}
double SavedClock(const FObject& Save)
{double Clock=0;for(const auto& V:BYMLabCombatTests::Array(Save,TEXT("yards")))Clock=FMath::Max(Clock,BYMLabCombatTests::Number(V->AsObject(),TEXT("lastEconomy")));return Clock;}
bool Restore(FAutomationTestBase& T,FBYMSimulation& S,const FObject& Save)
{if(!BYMLabCombatTests::Load(T,S,Save))return false;if(Save)S.Tick(SavedClock(Save),0.f);return true;}
void Position(const FObject& T,double X,double Y)
{T->SetNumberField(TEXT("x"),X);T->SetNumberField(TEXT("y"),Y);}
FObject Event(const FObject& B,const TCHAR* Kind)
{for(const auto& V:BYMLabCombatTests::Array(B,TEXT("events")))if(BYMLabCombatTests::String(V->AsObject(),TEXT("kind"))==Kind)return V->AsObject();return nullptr;}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMStoreDustLabTest,"BackyardMMO.StoreCombat.MonsterDustDirectAndLabDamage",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMStoreDustLabTest::RunTest(const FString& Parameters)
{
    BYMLabCombatTests::FSettingsGuard Guard;FObject Save=BYMLabCombatTests::Fixture(*this,TEXT("C4"),3);if(!Save)return false;
    Boost(Save,Owner,3,SavedClock(Save)+1000);FBYMSimulation S;if(!Restore(*this,S,Save))return false;double Clock=BYMLabCombatTests::Number(BYMLabCombatTests::Snapshot(S),TEXT("now"));BYMLabCombatTests::Step(S,Clock);
    TestEqual(TEXT("MonsterDust increases direct430 damage by exactly25percent"),BYMLabCombatTests::HP(S,TEXT("primary")),462.5);
    TestEqual(TEXT("Fink source integer callback receives boosted preclamp damage"),BYMLabCombatTests::HP(S,TEXT("secondary")),463.);
    TestEqual(TEXT("Boost belongs to attacking account"),BYMLabCombatTests::Number(BYMLabCombatTests::Battle(S),TEXT("attackerStoreCombatMask")),1.);
    TestEqual(TEXT("Rival never inherits the attacker's boost"),BYMLabCombatTests::Number(BYMLabCombatTests::Battle(S),TEXT("defenderStoreCombatMask")),0.);
    const FObject Persisted=BYMLabCombatTests::Troop(BYMLabCombatTests::SavedBattle(S.Serialize()));
    TestFalse(TEXT("Derived creature Store authority is not duplicated in saves"),Persisted->HasField(TEXT("storeDamageUntil")));
    FBYMSimulation Reload;TestTrue(TEXT("Boosted ordinary and Lab state reloads"),Restore(*this,Reload,S.Serialize()));return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMStoreDustProjectileTest,"BackyardMMO.StoreCombat.LaunchedLabDamageSurvivesExpiryAndReload",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMStoreDustProjectileTest::RunTest(const FString& Parameters)
{
    BYMLabCombatTests::FSettingsGuard Guard;FObject Save=BYMLabCombatTests::Fixture(*this,TEXT("C12"),3);if(!Save)return false;
    Position(BYMLabCombatTests::Troop(BYMLabCombatTests::SavedBattle(Save)),34,40.5);Boost(Save,Owner,3,SavedClock(Save)+1000);
    FBYMSimulation S;if(!Restore(*this,S,Save))return false;double Clock=BYMLabCombatTests::Number(BYMLabCombatTests::Snapshot(S),TEXT("now"));BYMLabCombatTests::Step(S,Clock);Save=S.Serialize();
    const FArray Shots=BYMLabCombatTests::Array(BYMLabCombatTests::SavedBattle(Save),TEXT("labProjectiles"));if(!TestEqual(TEXT("Real DAVE launch retains twin projectiles"),Shots.Num(),2))return false;
    TestEqual(TEXT("Boost precedes per-projectile source truncation"),BYMLabCombatTests::Number(Shots[0]->AsObject(),TEXT("damage")),1062.);
    TestEqual(TEXT("Captured projectile strength includes Store modifier"),BYMLabCombatTests::Number(Shots[0]->AsObject(),TEXT("multiplier")),1.25);
    Boost(Save,Owner,3,SavedClock(Save)-1);BYMLabCombatTests::Troop(BYMLabCombatTests::SavedBattle(Save))->SetNumberField(TEXT("attackCooldown"),60);
    FBYMSimulation Expired;if(!Restore(*this,Expired,Save))return false;Clock=BYMLabCombatTests::Number(BYMLabCombatTests::Snapshot(Expired),TEXT("now"));BYMLabCombatTests::Step(Expired,Clock,6);
    TestEqual(TEXT("An expired Store boost does not erase already launched damage"),BYMLabCombatTests::HP(Expired,TEXT("primary")),0.);
    TestEqual(TEXT("Public mask expires independently from in-flight damage"),BYMLabCombatTests::Number(BYMLabCombatTests::Battle(Expired),TEXT("attackerStoreCombatMask")),0.);
    TestEqual(TEXT("Only two authoritative projectile impacts occur"),BYMLabCombatTests::Events(BYMLabCombatTests::Battle(Expired),TEXT("labImpact")),2);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMStoreHyperSpeedTest,"BackyardMMO.StoreCombat.HyperSpeedLabStackingMovementAndQueuedCooldown",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMStoreHyperSpeedTest::RunTest(const FString& Parameters)
{
    BYMLabCombatTests::FSettingsGuard Guard;FObject Initial=BYMLabCombatTests::Fixture(*this,TEXT("C7"),3);if(!Initial)return false;
    FObject Save=BYMLabCombatTests::Clone(Initial);Boost(Save,Owner,5,SavedClock(Save)+1000);FBYMSimulation Fast,Normal;
    if(!Restore(*this,Fast,Save)||!Restore(*this,Normal,Initial))return false;
    double Clock=BYMLabCombatTests::Number(BYMLabCombatTests::Snapshot(Fast),TEXT("now")),OrdinaryClock=BYMLabCombatTests::Number(BYMLabCombatTests::Snapshot(Normal),TEXT("now"));BYMLabCombatTests::Step(Fast,Clock);BYMLabCombatTests::Step(Normal,OrdinaryClock);
    const double OrdinaryInterval=BYMLabCombatTests::Number(BYMLabCombatTests::Troop(BYMLabCombatTests::Battle(Normal)),TEXT("attackInterval"));
    TestEqual(TEXT("HyperSpeed composes with Bandito Lab delay before integer ticks"),BYMLabCombatTests::Number(BYMLabCombatTests::Troop(BYMLabCombatTests::Battle(Fast)),TEXT("attackInterval")),std::trunc(OrdinaryInterval*72./1.5)/72.);
    Save=Fast.Serialize();const double Queued=BYMLabCombatTests::Number(BYMLabCombatTests::Troop(BYMLabCombatTests::SavedBattle(Save)),TEXT("attackCooldown"));
    Boost(Save,Owner,5,SavedClock(Save)-1);FBYMSimulation Expired;if(!Restore(*this,Expired,Save))return false;
    TestEqual(TEXT("Expiry/reload never resets an already queued attack"),BYMLabCombatTests::Number(BYMLabCombatTests::Troop(BYMLabCombatTests::SavedBattle(Expired.Serialize())),TEXT("attackCooldown")),Queued);
    Clock=BYMLabCombatTests::Number(BYMLabCombatTests::Snapshot(Expired),TEXT("now"));BYMLabCombatTests::Step(Expired,Clock);
    TestEqual(TEXT("Future attacks use ordinary Lab cadence after expiry"),BYMLabCombatTests::Number(BYMLabCombatTests::Troop(BYMLabCombatTests::Battle(Expired)),TEXT("attackInterval")),OrdinaryInterval);
    // Compare actual travel toward the same distant target in two real battles.
    Initial=BYMLabCombatTests::Fixture(*this,TEXT("C12"),0);if(!Initial)return false;Position(BYMLabCombatTests::Troop(BYMLabCombatTests::SavedBattle(Initial)),25,40);Save=BYMLabCombatTests::Clone(Initial);Boost(Save,Owner,5,SavedClock(Save)+1000);
    FBYMSimulation Walking,Running;if(!Restore(*this,Walking,Initial)||!Restore(*this,Running,Save))return false;
    Clock=BYMLabCombatTests::Number(BYMLabCombatTests::Snapshot(Walking),TEXT("now"));OrdinaryClock=BYMLabCombatTests::Number(BYMLabCombatTests::Snapshot(Running),TEXT("now"));BYMLabCombatTests::Step(Walking,Clock);BYMLabCombatTests::Step(Running,OrdinaryClock);
    const FObject A=BYMLabCombatTests::Troop(BYMLabCombatTests::Battle(Walking)),B=BYMLabCombatTests::Troop(BYMLabCombatTests::Battle(Running));
    const double DistanceA=FVector2D(BYMLabCombatTests::Number(A,TEXT("x"))-25,BYMLabCombatTests::Number(A,TEXT("y"))-40).Size();
    const double DistanceB=FVector2D(BYMLabCombatTests::Number(B,TEXT("x"))-25,BYMLabCombatTests::Number(B,TEXT("y"))-40).Size();
    TestTrue(TEXT("Movement receives exactly1.5 times source travel"),DistanceA>0&&FMath::Abs(DistanceB-DistanceA*1.5)<.000001);return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMStoreTowerAndArmorTest,"BackyardMMO.StoreCombat.TowerOverdriveTruncationAndBeastMode",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMStoreTowerAndArmorTest::RunTest(const FString& Parameters)
{
    BYMLabCombatTests::FSettingsGuard Guard;
    FArray Buildings=BYMLabCombatTests::DefaultBuildings();Position(Buildings[1]->AsObject(),60,60);Buildings[0]=MakeShared<FJsonValueObject>(BYMLabCombatTests::Building(TEXT("primary"),20,40,40,3000));
    FObject Save=BYMLabCombatTests::Fixture(*this,TEXT("C12"),0,Buildings);if(!Save)return false;
    Position(BYMLabCombatTests::Troop(BYMLabCombatTests::SavedBattle(Save)),39,40);BYMLabCombatTests::Troop(BYMLabCombatTests::SavedBattle(Save))->SetNumberField(TEXT("attackCooldown"),60);
    Boost(Save,Other,6,SavedClock(Save)+1000);Boost(Save,Owner,4,SavedClock(Save)+1000);
    const double Initial=BYMLabCombatTests::Number(BYMLabCombatTests::Troop(BYMLabCombatTests::SavedBattle(Save)),TEXT("hp"));FBYMSimulation S;if(!Restore(*this,S,Save))return false;
    double Clock=BYMLabCombatTests::Number(BYMLabCombatTests::Snapshot(S),TEXT("now"));BYMLabCombatTests::Step(S,Clock);
    TestTrue(TEXT("TOD precedes source integer truncation; MDOD reduces resulting18damage to12.6"),FMath::Abs(BYMLabCombatTests::Number(BYMLabCombatTests::Troop(BYMLabCombatTests::Battle(S)),TEXT("hp"))-(Initial-18.*.7))<.000001);
    TestTrue(TEXT("Rival tower boost is a compact presentation flag"),BYMLabCombatTests::Flag(BYMLabCombatTests::Battle(S),TEXT("defenderTowerBoost")));
    TestEqual(TEXT("Monster armor is not accidentally assigned to the rival"),BYMLabCombatTests::Number(BYMLabCombatTests::Battle(S),TEXT("defenderStoreCombatMask")),0.);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMStoreRailgunPuttyTest,"BackyardMMO.StoreCombat.RailgunFractionalOverdriveAndPaidPuttyArmorStack",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMStoreRailgunPuttyTest::RunTest(const FString& Parameters)
{
    BYMRailgunTests::FSettingsGuard Guard;FObject Save=BYMCatapultTests::Base(*this,3,BYMRailgunTests::EnemyBuildings());if(!Save)return false;
    BYMLabCombatTests::Child(BYMLabCombatTests::Yard(Save,Owner),TEXT("army"))->SetNumberField(TEXT("C12"),3);BYMLabCombatTests::Child(BYMLabCombatTests::Yard(Save,Owner),TEXT("monsterLevels"))->SetNumberField(TEXT("C12"),4);
    FBYMSimulation Seed;if(!BYMRailgunTests::Begin(*this,Seed,Save)||!BYMRailgunTests::DeployType(*this,Seed,TEXT("C12")))return false;
    Save=Seed.Serialize();BYMRailgunTests::Position(BYMLabCombatTests::Troop(BYMLabCombatTests::SavedBattle(Save)),5,5);FBYMSimulation Coated;if(!Restore(*this,Coated,Save))return false;
    if(!BYMCatapultTests::Fire(*this,Coated,TEXT("pu3"),5,5))return false;BYMCatapultTests::Advance(Coated,1.9);
    if(!TestEqual(TEXT("Armor fixture spent real Putty ammunition"),BYMLabCombatTests::Number(BYMLabCombatTests::Troop(BYMLabCombatTests::Battle(Coated)),TEXT("puttyArmor")),.9))return false;
    Save=Coated.Serialize();FObject Unit=BYMLabCombatTests::Troop(BYMLabCombatTests::SavedBattle(Save));BYMRailgunTests::Position(Unit,44.75,36.75);BYMRailgunTests::Clock(Save,1,BYMLabCombatTests::String(Unit,TEXT("id")));
    Boost(Save,Owner,4,SavedClock(Save)+1000);Boost(Save,Other,6,SavedClock(Save)+1000);const double Initial=BYMLabCombatTests::Number(Unit,TEXT("hp"));
    FBYMSimulation S;if(!Restore(*this,S,Save))return false;BYMRailgunTests::SmallStep(S);
    TestTrue(TEXT("500boosted railgun damage compounds90percent Putty and30percent BeastMode to35"),FMath::Abs(BYMLabCombatTests::Number(BYMLabCombatTests::Troop(BYMLabCombatTests::Battle(S)),TEXT("hp"))-(Initial-35.))<.000001);
    TestEqual(TEXT("Damage modifiers never duplicate the original beam"),BYMLabCombatTests::Events(BYMLabCombatTests::Battle(S),TEXT("railgunFire")),1);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMStoreBunkerOwnershipTest,"BackyardMMO.StoreCombat.BunkerUsesOwnMonsterBoostNotTowerOverdrive",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMStoreBunkerOwnershipTest::RunTest(const FString& Parameters)
{
    BYMLabCombatTests::FSettingsGuard Guard;FArray Buildings=BYMLabCombatTests::DefaultBuildings();Position(Buildings[1]->AsObject(),60,60);FObject Bunker=BYMLabCombatTests::Building(TEXT("primary"),22,40,40,10000);BYMLabCombatTests::Child(Bunker,TEXT("garrison"))->SetNumberField(TEXT("C1"),1);Buildings[0]=MakeShared<FJsonValueObject>(Bunker);
    FObject Save=BYMLabCombatTests::Base(*this,TEXT("C12"),0,Buildings);if(!Save)return false;BYMLabCombatTests::SetPower(BYMLabCombatTests::Yard(Save,Other),TEXT("C1"),0);Save=BYMLabCombatTests::Deploy(*this,Save,TEXT("C12"));if(!Save)return false;
    FObject Attacker=BYMLabCombatTests::Troop(BYMLabCombatTests::SavedBattle(Save));Position(Attacker,52,43);Attacker->SetNumberField(TEXT("attackCooldown"),60);
    FBYMSimulation Release;if(!Restore(*this,Release,Save))return false;double Clock=BYMLabCombatTests::Number(BYMLabCombatTests::Snapshot(Release),TEXT("now"));BYMLabCombatTests::Step(Release,Clock,10);Save=Release.Serialize();
    if(!TestTrue(TEXT("Original Bunker released an actual saved guard"),BYMLabCombatTests::Defender(BYMLabCombatTests::SavedBattle(Save)).IsValid()))return false;
    FObject Unit=BYMLabCombatTests::Defender(BYMLabCombatTests::SavedBattle(Save));Position(Unit,52,43);Unit->SetNumberField(TEXT("attackCooldown"),0);Unit->SetStringField(TEXT("target"),BYMLabCombatTests::String(BYMLabCombatTests::Troop(BYMLabCombatTests::SavedBattle(Save)),TEXT("id")));Position(BYMLabCombatTests::Troop(BYMLabCombatTests::SavedBattle(Save)),53,43);
    for(int32 Mode=0;Mode<3;++Mode)
    {
        FObject Branch=BYMLabCombatTests::Clone(Save);if(Mode>0)Boost(Branch,Other,Mode==1?6:3,SavedClock(Branch)+1000);
        const double Initial=BYMLabCombatTests::Number(BYMLabCombatTests::Troop(BYMLabCombatTests::SavedBattle(Branch)),TEXT("hp"));FBYMSimulation S;if(!Restore(*this,S,Branch))return false;Clock=BYMLabCombatTests::Number(BYMLabCombatTests::Snapshot(S),TEXT("now"));BYMLabCombatTests::Step(S,Clock);
        const double Expected=75.*(Mode==2?1.25:1.);
        TestTrue(TEXT("Released Pokey gets only its owner's MonsterDust; TOD never boosts Bunker attacks"),FMath::Abs(BYMLabCombatTests::Number(BYMLabCombatTests::Troop(BYMLabCombatTests::Battle(S)),TEXT("hp"))-(Initial-Expected))<.000001);
    }
    return true;
}

FObject ChampionContact(FAutomationTestBase& Test,const TCHAR* Type,int32 Level,double Health)
{
    FArray Buildings;Buildings.Add(MakeShared<FJsonValueObject>(BYMLabCombatTests::Building(TEXT("primary"),14,40,40,600000,10)));
    Buildings.Add(MakeShared<FJsonValueObject>(BYMLabCombatTests::Building(TEXT("remote"),1,4,80,500)));
    FObject Save=BYMLabCombatTests::Base(Test,TEXT("C1"),0,Buildings);if(!Save)return nullptr;
    const FObject State=BYMLabCombatTests::Obj(),C=BYMLabCombatTests::Obj();State->SetNumberField(TEXT("version"),1);State->SetNumberField(TEXT("revision"),1);
    C->SetStringField(TEXT("id"),TEXT("store-champion"));C->SetStringField(TEXT("type"),Type);C->SetStringField(TEXT("name"),TEXT("Champion"));
    C->SetNumberField(TEXT("level"),Level);C->SetNumberField(TEXT("feeds"),0);C->SetNumberField(TEXT("bonus"),0);C->SetNumberField(TEXT("hp"),Health);
    C->SetNumberField(TEXT("feedReadyAt"),82800);C->SetNumberField(TEXT("lastAdvance"),0);C->SetNumberField(TEXT("healAccumulator"),0);C->SetBoolField(TEXT("frozen"),false);
    FArray Entries;Entries.Add(MakeShared<FJsonValueObject>(C));State->SetArrayField(TEXT("entries"),Entries);BYMLabCombatTests::Yard(Save,Owner)->SetObjectField(TEXT("champions"),State);
    FBYMSimulation S;if(!Restore(Test,S,Save))return nullptr;
    if(!Test.TestTrue(TEXT("Store champion starts ordinary invasion"),BYMLabCombatTests::Accepted(S.Execute(Owner,TEXT("invade"),TEXT("{\"target\":\"lab-defender\"}")))))return nullptr;
    const FObject Active=BYMLabCombatTests::Child(BYMLabCombatTests::Child(BYMLabCombatTests::Decode(S.Snapshot(Owner,Other)),TEXT("champions")),TEXT("active"));
    const FObject P=BYMLabCombatTests::Clone(BYMLabCombatTests::Child(BYMLabCombatTests::Child(BYMLabCombatTests::Child(Active,TEXT("actions")),TEXT("deploy")),TEXT("payload")));
    if(!P)return nullptr;P->SetNumberField(TEXT("x"),124);P->SetNumberField(TEXT("y"),23);
    if(!Test.TestTrue(TEXT("Store champion uses real individual deployment"),BYMLabCombatTests::Accepted(S.Execute(Owner,TEXT("championDeploy"),BYMLabCombatTests::Encode(P)))))return nullptr;
    Save=S.Serialize();Position(BYMLabCombatTests::Troop(BYMLabCombatTests::SavedBattle(Save),Type),38.5,40);BYMLabCombatTests::Troop(BYMLabCombatTests::SavedBattle(Save),Type)->SetStringField(TEXT("target"),TEXT("primary"));return Save;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMStoreChampionTest,"BackyardMMO.StoreCombat.ChampionInheritedDamageAndHyperSpeedCadence",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMStoreChampionTest::RunTest(const FString& Parameters)
{
    BYMLabCombatTests::FSettingsGuard Guard;
    for(const TCHAR* Type:{TEXT("G1"),TEXT("G2")})
    {
        const bool Gorgo=FString(Type)==TEXT("G1");FObject Save=ChampionContact(*this,Type,1,Gorgo?40000.:12000.);if(!Save)return false;
        Boost(Save,Owner,3,SavedClock(Save)+1000);Boost(Save,Owner,5,SavedClock(Save)+1000);FBYMSimulation S;if(!Restore(*this,S,Save))return false;
        double Clock=BYMLabCombatTests::Number(BYMLabCombatTests::Snapshot(S),TEXT("now"));BYMLabCombatTests::Step(S,Clock);
        const double Strike=(Gorgo?1000.:3000.)*1.25;
        TestEqual(TEXT("Champion inherits MonsterBase damage modifier"),BYMLabCombatTests::HP(S,TEXT("primary")),600000.-Strike);
        BYMLabCombatTests::Step(S,Clock,5);TestEqual(TEXT("Champion source int56/1.5 delay produces second strike before ordinary cadence"),BYMLabCombatTests::HP(S,TEXT("primary")),600000.-Strike*2.);
        Save=S.Serialize();const double Pending=BYMLabCombatTests::Number(BYMLabCombatTests::Troop(BYMLabCombatTests::SavedBattle(Save)),TEXT("championCooldownTicks"));Boost(Save,Owner,5,SavedClock(Save)-1);
        FBYMSimulation Reload;if(!Restore(*this,Reload,Save))return false;
        TestEqual(TEXT("Champion queued cooldown survives Store expiry/reload unchanged"),BYMLabCombatTests::Number(BYMLabCombatTests::Troop(BYMLabCombatTests::SavedBattle(Reload.Serialize())),TEXT("championCooldownTicks")),Pending);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMStoreFomorLaunchTest,"BackyardMMO.StoreCombat.FomorLaunchSnapshotAndNestedExpiryClock",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMStoreFomorLaunchTest::RunTest(const FString& Parameters)
{
    BYMLabCombatTests::FSettingsGuard Guard;FObject Save=ChampionContact(*this,TEXT("G3"),3,20000);if(!Save)return false;
    Position(BYMLabCombatTests::Troop(BYMLabCombatTests::SavedBattle(Save)),33,40);Boost(Save,Owner,3,SavedClock(Save)+.05);
    FBYMSimulation S;if(!Restore(*this,S,Save))return false;double Clock=BYMLabCombatTests::Number(BYMLabCombatTests::Snapshot(S),TEXT("now"));BYMLabCombatTests::Step(S,Clock);Save=S.Serialize();
    const FArray Shots=BYMLabCombatTests::Array(BYMLabCombatTests::SavedBattle(Save),TEXT("championProjectiles"));if(!TestTrue(TEXT("Fomor launches before arrival"),!Shots.IsEmpty()))return false;
    TestEqual(TEXT("Source substep before0.05expiry captures boosted112.5damage"),BYMLabCombatTests::Number(Shots[0]->AsObject(),TEXT("damage")),112.5);
    TestEqual(TEXT("Public mask has expired at end of host0.1step"),BYMLabCombatTests::Number(BYMLabCombatTests::Battle(S),TEXT("attackerStoreCombatMask")),0.);
    Boost(Save,Owner,3,SavedClock(Save)-1);BYMLabCombatTests::Troop(BYMLabCombatTests::SavedBattle(Save))->SetNumberField(TEXT("championCooldownTicks"),8);Position(BYMLabCombatTests::Troop(BYMLabCombatTests::SavedBattle(Save)),110,90);
    FBYMSimulation Reload;if(!Restore(*this,Reload,Save))return false;Clock=BYMLabCombatTests::Number(BYMLabCombatTests::Snapshot(Reload),TEXT("now"));BYMLabCombatTests::Step(Reload,Clock,7);
    TestEqual(TEXT("Expired boost cannot alter an already launched Fomor fireball after reload"),BYMLabCombatTests::HP(Reload,TEXT("primary")),599887.5);return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMStoreHealerTest,"BackyardMMO.StoreCombat.ZafreetiSignedDamageAndArmorIndependentHealing",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMStoreHealerTest::RunTest(const FString& Parameters)
{
    BYMLabCombatTests::FSettingsGuard Guard;FObject Save=BYMLabCombatTests::Base(*this,TEXT("C15"),0);if(!Save)return false;
    const FObject Own=BYMLabCombatTests::Yard(Save,Owner);BYMLabCombatTests::Child(Own,TEXT("monsterLevels"))->SetNumberField(TEXT("C15"),1);BYMLabCombatTests::Child(Own,TEXT("army"))->SetNumberField(TEXT("C12"),10);BYMLabCombatTests::Child(Own,TEXT("monsterLevels"))->SetNumberField(TEXT("C12"),1);
    FBYMSimulation Seed;if(!Restore(*this,Seed,Save))return false;
    if(!TestTrue(TEXT("Healer boost test begins host invasion"),BYMLabCombatTests::Accepted(Seed.Execute(Owner,TEXT("invade"),TEXT("{\"target\":\"lab-defender\"}")))))return false;
    for(const TCHAR* Type:{TEXT("C15"),TEXT("C12")})if(!TestTrue(TEXT("Host deploys actual trained healer and fighter"),BYMLabCombatTests::Accepted(Seed.Execute(Owner,TEXT("deploy"),FString::Printf(TEXT("{\"type\":\"%s\",\"count\":1,\"x\":124,\"y\":23}"),Type)))))return false;
    Save=Seed.Serialize();FObject Healer=BYMLabCombatTests::Troop(BYMLabCombatTests::SavedBattle(Save),TEXT("C15")),Fighter=BYMLabCombatTests::Troop(BYMLabCombatTests::SavedBattle(Save),TEXT("C12"));
    Position(Healer,30,30);Position(Fighter,32,30);Fighter->SetNumberField(TEXT("hp"),4000);Fighter->SetNumberField(TEXT("attackCooldown"),60);BYMLabCombatTests::Child(Healer,TEXT("healer"))->SetNumberField(TEXT("frame"),0);
    Boost(Save,Owner,3,SavedClock(Save)+.05);Boost(Save,Owner,4,SavedClock(Save)+1000);Boost(Save,Owner,5,SavedClock(Save)+1000);
    FBYMSimulation S;if(!Restore(*this,S,Save))return false;double Clock=BYMLabCombatTests::Number(BYMLabCombatTests::Snapshot(S),TEXT("now"));BYMLabCombatTests::Step(S,Clock);Save=S.Serialize();
    const FArray Shots=BYMLabCombatTests::Array(BYMLabCombatTests::SavedBattle(Save),TEXT("healingProjectiles"));if(!TestTrue(TEXT("Zafreeti has a real pending healing projectile"),!Shots.IsEmpty()))return false;
    TestEqual(TEXT("MOD scales signed original damage into500healing"),BYMLabCombatTests::Number(Shots[0]->AsObject(),TEXT("amount")),500.);
    TestEqual(TEXT("Healing never applies at launch"),BYMLabCombatTests::Number(BYMLabCombatTests::Troop(BYMLabCombatTests::Battle(S),TEXT("C12")),TEXT("hp")),4000.);
    Boost(Save,Owner,3,SavedClock(Save)-1);BYMLabCombatTests::Child(BYMLabCombatTests::Troop(BYMLabCombatTests::SavedBattle(Save),TEXT("C15")),TEXT("healer"))->SetNumberField(TEXT("cooldownTicks"),20);
    FBYMSimulation Reload;if(!Restore(*this,Reload,Save))return false;Clock=BYMLabCombatTests::Number(BYMLabCombatTests::Snapshot(Reload),TEXT("now"));BYMLabCombatTests::Step(Reload,Clock,2);
    TestEqual(TEXT("Saved boosted healing survives expiry and ignores recipient BeastMode armor"),BYMLabCombatTests::Number(BYMLabCombatTests::Troop(BYMLabCombatTests::Battle(Reload),TEXT("C12")),TEXT("hp")),4500.);
    return true;
}

}
#endif
