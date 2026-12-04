#include "BYMSimulation.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "BYMChaosTestFixture.h"
#include "BYMChaosCombatRules.h"
#include "BYMCatapultRules.h"

namespace BYMChaosCombatTests
{
using namespace BYMChaosTests;
inline FObject Battle(const FBYMSimulation& S){return Child(Snapshot(S,Owner,Other),TEXT("battle"));}
inline FObject Effects(const FBYMSimulation& S){return Child(Battle(S),TEXT("chaosCombat"));}
inline FObject Quote(const FBYMSimulation& S){return Child(Battle(S),TEXT("chaosLaunch"));}
inline FObject LaunchRequest(const FBYMSimulation& S,double X,double Y)
{
    FObject Q=Quote(S),P=Obj();for(const TCHAR* Key:{TEXT("battle"),TEXT("type"),TEXT("stockId")})P->SetStringField(Key,Str(Q,Key));
    for(const TCHAR* Key:{TEXT("level"),TEXT("revision")})P->SetNumberField(Key,Num(Q,Key));P->SetNumberField(TEXT("x"),X);P->SetNumberField(TEXT("y"),Y);return P;
}
inline void Advance(FBYMSimulation& S,double Seconds)
{double Clock=Num(Snapshot(S),TEXT("now"));for(int32 I=0;I<FMath::CeilToInt(Seconds*10);++I){Clock+=.1;S.Tick(Clock,.1f);}}
inline bool Prepared(FAutomationTestBase& T,FBYMSimulation& S,const FString& Type,bool Tower=false)
{
    FObject Save=Fixture(T);if(!Save)return false;FObject Enemy=SavedYard(Save,Other),OwnerYard=SavedYard(Save);
    FObject Template=Building(Enemy,13);FArray Buildings;
    Buildings.Add(MakeShared<FJsonValueObject>(MakeBuilding(Template,TEXT("enemy-town"),14,6,200000,40,40)));
    Buildings.Add(MakeShared<FJsonValueObject>(MakeBuilding(Template,TEXT("enemy-remote"),9,3,64000,80,80)));
    if(Tower)Buildings.Add(MakeShared<FJsonValueObject>(MakeBuilding(Template,TEXT("enemy-sniper"),21,1,6000,6,2)));
    Enemy->SetArrayField(TEXT("buildings"),Buildings);Enemy->SetArrayField(TEXT("hatcheries"),FArray());Enemy->SetArrayField(TEXT("queue"),FArray());
    for(const TCHAR* R:CanonicalResources)Child(Enemy,TEXT("resources"))->SetNumberField(R,1000000);
    FObject Army=Obj();Army->SetNumberField(TEXT("C1"),25);OwnerYard->SetObjectField(TEXT("army"),Army);
    if(!Load(T,S,Save))return false;
    if(!T.TestTrue(TEXT("Actual paid Chaos research completes"),Do(S,TEXT("chaosResearchInstant"),StartRequest(S,Type,true))))return false;
    if(!T.TestTrue(TEXT("Actual paid Chaos production grants one stock identity"),Do(S,TEXT("chaosProduceInstant"),StartRequest(S,Type,false))))return false;
    FObject P=Obj();P->SetStringField(TEXT("target"),Other);
    return T.TestTrue(TEXT("Actual invasion begins with normal army"),Do(S,TEXT("invade"),P));
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMChaosCombatMathTest,"BackyardMMO.Chaos.Combat.SourceGeometryAndDamage",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMChaosCombatMathTest::RunTest(const FString& Parameters)
{
    TestFalse(TEXT("Stronghold overrides ApplyJar as a no-op"),BYMChaosCombatRules::Jarable(138));
    TestFalse(TEXT("Bunker is not a BTOWER"),BYMChaosCombatRules::Jarable(22));
    TestFalse(TEXT("Ground-only Railgun cannot acquire hose"),BYMChaosCombatRules::CanShootHose(118));
    TestTrue(TEXT("Sniper can acquire hose"),BYMChaosCombatRules::CanShootHose(21));
    TestEqual(TEXT("Source range floor at blast edge"),BYMChaosCombatRules::LinearDamage(1000.,250.,250.),200.);
    TestEqual(TEXT("Outside source blast has no damage"),BYMChaosCombatRules::LinearDamage(1000.,251.,250.),0.);
    TestEqual(TEXT("Distance is truncated before source falloff"),BYMChaosCombatRules::LinearDamage(1000.,10.9,250.),960.);
    TestEqual(TEXT("Railgun self-shot includes x3 before truncation"),BYMChaosCombatRules::ShotDamage(101.,50.,100.,1.25,118),284.);
    TestEqual(TEXT("Jar sixty-percent boundary remains pristine"),BYMChaosCombatRules::CrackFrame(1200.,2000.),0);
    TestEqual(TEXT("Jar below thirty-percent uses second crack"),BYMChaosCombatRules::CrackFrame(599.,2000.),2);
    TestTrue(TEXT("Source ellipse admits central footprint"),BYMCatapultRules::BuildingAdmission(FVector2D(0,0),FVector2D(0,0),200.,70.));
    TestFalse(TEXT("Source ellipse is not a doubled radius"),BYMCatapultRules::BuildingAdmission(FVector2D(8,0),FVector2D(0,0),200.,70.));return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMChaosLaunchAuthorityTest,"BackyardMMO.Chaos.Combat.StockAuthorityAndReplay",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMChaosLaunchAuthorityTest::RunTest(const FString& Parameters)
{
    FSettingsGuard Guard;FBYMSimulation S;if(!Prepared(*this,S,TEXT("decoy")))return false;
    FObject P=LaunchRequest(S,37,40),Bad=Clone(P);const FString Stock=Str(Quote(S),TEXT("stockId"));
    Bad->SetStringField(TEXT("stockId"),TEXT("forged"));TestFalse(TEXT("Forged stock rejected"),Do(S,TEXT("chaosDeploy"),Bad));
    TestFalse(TEXT("Defender cannot launch attacker's stock"),Accepted(S.Execute(Other,TEXT("chaosDeploy"),Encode(P))));
    Bad=Clone(P);Bad->SetNumberField(TEXT("x"),-10000);TestFalse(TEXT("Off-yard launch rejected"),Do(S,TEXT("chaosDeploy"),Bad));
    TestEqual(TEXT("Rejected launch preserves stock identity"),Str(Quote(S),TEXT("stockId")),Stock);
    if(!TestTrue(TEXT("Valid original weapon launch succeeds"),Do(S,TEXT("chaosDeploy"),P)))return false;
    TestTrue(TEXT("Stock consumed exactly once"),Str(Quote(S),TEXT("stockId")).IsEmpty());
    TestFalse(TEXT("Replayed launch rejected"),Do(S,TEXT("chaosDeploy"),P));
    TestFalse(TEXT("Original fuse does not explode immediately"),Flag(Effects(S),TEXT("exploded")));
    Advance(S,9.);TestFalse(TEXT("Original ten-second fuse still pending"),Flag(Effects(S),TEXT("exploded")));
    FObject Save=S.Serialize();FBYMSimulation Restored;if(!Load(*this,Restored,Save))return false;
    Advance(Restored,1.2);TestTrue(TEXT("Restored remaining fuse explodes once"),Flag(Effects(Restored),TEXT("exploded")));
    const FObject After=Restored.Serialize();const double HP=Num(Building(SavedYard(After,Other),14),TEXT("hp"));
    TestTrue(TEXT("Blast damages original nearby building"),HP<200000.);
    FBYMSimulation Again;if(!Load(*this,Again,After))return false;Advance(Again,1.);
    TestEqual(TEXT("Processed explosion does not replay after another restore"),Num(Building(SavedYard(Again.Serialize(),Other),14),TEXT("hp")),HP);return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMChaosJarAuthorityTest,"BackyardMMO.Chaos.Combat.JarLandingImmunityAndSelfDamage",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMChaosJarAuthorityTest::RunTest(const FString& Parameters)
{
    FSettingsGuard Guard;FBYMSimulation S;if(!Prepared(*this,S,TEXT("jars"),true))return false;
    FObject P=LaunchRequest(S,70,70);TestFalse(TEXT("No eligible towers does not spend stock"),Do(S,TEXT("chaosDeploy"),P));
    P=LaunchRequest(S,8,4);if(!TestTrue(TEXT("Source tower overlap accepted"),Do(S,TEXT("chaosDeploy"),P)))return false;
    if(!TestEqual(TEXT("One tower receives a jar"),Array(Effects(S),TEXT("jars")).Num(),1))return false;
    Advance(S,1.);TestEqual(TEXT("Jar does not decay without targets"),Num(Array(Effects(S),TEXT("jars"))[0]->AsObject(),TEXT("hp")),2000.);
    FObject Deploy=Obj();Deploy->SetStringField(TEXT("type"),TEXT("C1"));Deploy->SetNumberField(TEXT("count"),1);Deploy->SetNumberField(TEXT("x"),1);Deploy->SetNumberField(TEXT("y"),1);
    if(!TestTrue(TEXT("Deploy a real target for the jarred tower"),Do(S,TEXT("deploy"),Deploy)))return false;
    Advance(S,3.);TestTrue(TEXT("Tower spends normal shots against its jar"),Num(Array(Effects(S),TEXT("jars"))[0]->AsObject(),TEXT("hp"))<2000.);
    TestEqual(TEXT("Jarred building remains unharmed"),Num(Building(SavedYard(S.Serialize(),Other),21),TEXT("hp")),6000.);
    FBYMSimulation Restored;TestTrue(TEXT("Live jar state round trips strict host validation"),Load(*this,Restored,S.Serialize()));return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMChaosVacuumAuthorityTest,"BackyardMMO.Chaos.Combat.VacuumRealRateAndResourceLedger",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMChaosVacuumAuthorityTest::RunTest(const FString& Parameters)
{
    FSettingsGuard Guard;FBYMSimulation S;if(!Prepared(*this,S,TEXT("vacuum")))return false;
    FObject P=LaunchRequest(S,0,0);if(!TestTrue(TEXT("Vacuum auto-targets live Town Hall"),Do(S,TEXT("chaosDeploy"),P)))return false;
    Advance(S,1.);const FObject Effect=Effects(S);const double Loot=Num(Effect,TEXT("lootTotal"));
    TestTrue(TEXT("Level1 loot rate is25000 per second, not per full duration"),Loot>24000.&&Loot<=26000.);
    FObject Save=S.Serialize();FBYMSimulation Restored;if(!Load(*this,Restored,Save))return false;
    TestEqual(TEXT("Reload does not replay credited resource transfers"),Num(Effects(Restored),TEXT("lootTotal")),Loot);
    Advance(Restored,1.);TestTrue(TEXT("Restored resource clock continues once"),Num(Effects(Restored),TEXT("lootTotal"))>Loot+24000.);
    const FObject State=Child(Array(Restored.Serialize(),TEXT("battles"))[0]->AsObject(),TEXT("chaosCombatState"));
    double Sum=0;for(const TCHAR* R:CanonicalResources){TestEqual(TEXT("Player-yard debit equals credit"),Num(Child(State,TEXT("debited")),R),Num(Child(State,TEXT("loot")),R));Sum+=Num(Child(State,TEXT("loot")),R);}
    TestEqual(TEXT("Four resource amounts equal captured running total"),Sum,Num(State,TEXT("lootTotal")));return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMChaosAerialBurstTest,"BackyardMMO.Chaos.Combat.AerialJarBurstClockAndReload",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMChaosAerialBurstTest::RunTest(const FString& Parameters)
{
    FSettingsGuard Guard;FBYMSimulation Seed;if(!Prepared(*this,Seed,TEXT("jars"),true))return false;
    FObject Save=Seed.Serialize(),Tower=Building(SavedYard(Save,Other),21);Tower->SetNumberField(TEXT("type"),115);Tower->SetNumberField(TEXT("hp"),15000);
    Child(SavedYard(Save),TEXT("monsterLevels"))->SetNumberField(TEXT("C14"),1);Child(SavedYard(Save),TEXT("army"))->SetNumberField(TEXT("C14"),1);
    FBYMSimulation S;if(!Load(*this,S,Save))return false;
    if(!TestTrue(TEXT("Aerial tower admits a jar"),Do(S,TEXT("chaosDeploy"),LaunchRequest(S,8,4))))return false;
    FObject Deploy=Obj();Deploy->SetStringField(TEXT("type"),TEXT("C14"));Deploy->SetNumberField(TEXT("count"),1);Deploy->SetNumberField(TEXT("x"),1);Deploy->SetNumberField(TEXT("y"),1);
    if(!TestTrue(TEXT("A real flying target is deployed"),Do(S,TEXT("deploy"),Deploy)))return false;
    Advance(S,1.5);FBYMSimulation Reload;if(!Load(*this,Reload,S.Serialize()))return false;Advance(Reload,.3);
    const FArray Jars=Array(Effects(Reload),TEXT("jars"));if(!TestEqual(TEXT("Jar remains active through first burst"),Jars.Num(),1))return false;
    TestEqual(TEXT("Aerial level1 fires four200-damage shots in its source burst"),Num(Jars[0]->AsObject(),TEXT("hp")),1200.);
    Advance(Reload,.8);TestEqual(TEXT("Second source burst continues through saved clock"),Num(Array(Effects(Reload),TEXT("jars"))[0]->AsObject(),TEXT("hp")),400.);
    TestEqual(TEXT("Jarred aerial building has taken no troop damage"),Num(Building(SavedYard(Reload.Serialize(),Other),115),TEXT("hp")),15000.);return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMChaosBotLaunchTest,"BackyardMMO.Chaos.Combat.BotConsumesManufacturedStockThroughAuthority",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMChaosBotLaunchTest::RunTest(const FString& Parameters)
{
    FSettingsGuard Guard;FBYMSimulation Seed;if(!Prepared(*this,Seed,TEXT("decoy")))return false;
    FObject Save=Seed.Serialize();SavedYard(Save)->SetBoolField(TEXT("bot"),true);SavedInferno(Save)->SetBoolField(TEXT("bot"),true);
    GetMutableDefault<UBYMSettings>()->RivalBotCount=1;FBYMSimulation S;if(!Load(*this,S,Save))return false;
    const FString Stock=Str(Quote(S),TEXT("stockId"));if(!TestFalse(TEXT("Rival starts with actual manufactured stock"),Stock.IsEmpty()))return false;
    Advance(S,6.);TestTrue(TEXT("Normal rival decision launches its available stock"),Flag(Effects(S),TEXT("used")));
    TestTrue(TEXT("Rival stock is consumed, never copied"),Str(Quote(S),TEXT("stockId")).IsEmpty());
    const FObject SavedBattle=Array(S.Serialize(),TEXT("battles"))[0]->AsObject();
    TestEqual(TEXT("Launch keeps the actual manufacturing grant identity"),Str(Child(SavedBattle,TEXT("chaosCombatState")),TEXT("stockId")),Stock);return true;
}

}
#endif
