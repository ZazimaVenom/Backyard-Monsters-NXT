#include "BYMSimulation.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "BYMCatapultTestFixture.h"
#include "BYMCatapultRules.h"

namespace BYMCatapultTests
{
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMCatapultConstructionTest,"BackyardMMO.Catapult.SourceConstructionAllFourLevels",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMCatapultConstructionTest::RunTest(const FString& Parameters)
{
    FSettingsGuard Guard;FObject Save=Base(*this,-1);if(!Save)return false;FObject Y=Yard(Save,Owner),Town=TypeBuilding(Y,14);
    Town->SetNumberField(TEXT("level"),2);Town->SetNumberField(TEXT("targetLevel"),2);Town->SetNumberField(TEXT("hp"),8800);
    FBYMSimulation S;if(!Load(*this,S,Save))return false;
    FObject P=Obj();P->SetNumberField(TEXT("type"),51);P->SetNumberField(TEXT("x"),70);P->SetNumberField(TEXT("y"),70);
    TestFalse(TEXT("Source Town Hall3 gate is enforced before placement"),Accepted(S.Execute(Owner,TEXT("build"),Encode(P))));
    const int32 Costs[]={75000,128600,257200,514400},Seconds[]={5400,10800,21600,43200},Health[]={4000,8000,16000,32000};
    FString Id;
    for(int32 Level=1;Level<=4;++Level)
    {
        Save=S.Serialize();Y=Yard(Save,Owner);Town=TypeBuilding(Y,14);
        Town->SetNumberField(TEXT("level"),Level+2);Town->SetNumberField(TEXT("targetLevel"),Level+2);Town->SetNumberField(TEXT("hp"),Level==1?20000:(Level==2?42000:(Level==3?94000:200000)));
        if(!Load(*this,S,Save))return false;S.Tick(Number(Y,TEXT("lastEconomy")),0);
        FObject Command=Level==1?Clone(P):Obj();if(Level>1)Command->SetStringField(TEXT("building"),Id);
        const double Twig=Wallet(S,TEXT("twigs")),Pebble=Wallet(S,TEXT("pebbles")),Putty=Wallet(S,TEXT("putty"));
        if(!TestTrue(TEXT("Actual paid Catapult construction/upgrade starts"),Accepted(S.Execute(Owner,Level==1?TEXT("build"):TEXT("upgrade"),Encode(Command)))))return false;
        FObject B=TypeBuilding(OwnYard(S),51);if(!TestTrue(TEXT("The Catapult is present in the actual yard"),B.IsValid()))return false;Id=String(B,TEXT("id"));
        TestEqual(TEXT("Original Twigs price charged"),Wallet(S,TEXT("twigs")),Twig-Costs[Level-1]);
        TestEqual(TEXT("Original Pebbles price charged"),Wallet(S,TEXT("pebbles")),Pebble-Costs[Level-1]);
        TestEqual(TEXT("Original Putty price charged"),Wallet(S,TEXT("putty")),Putty-Costs[Level-1]);
        TestEqual(TEXT("Full original work duration"),Number(B,TEXT("workRemaining")),static_cast<double>(Seconds[Level-1]));
        TestEqual(TEXT("Paid work does not grant its target level early"),Number(B,TEXT("level")),static_cast<double>(Level-1));
        const double Ready=Number(B,TEXT("workReadyAt"));TestTrue(TEXT("An assigned worker has a real completion deadline"),Ready>Number(Snapshot(S),TEXT("now")));
        S.Tick(Ready-.001,0);TestEqual(TEXT("Not completed before worker deadline"),Number(TypeBuilding(OwnYard(S),51),TEXT("level")),static_cast<double>(Level-1));
        S.Tick(Ready,0);B=TypeBuilding(OwnYard(S),51);
        TestEqual(TEXT("Worker completes attained Catapult level"),Number(B,TEXT("level")),static_cast<double>(Level));
        TestEqual(TEXT("New Catapult level receives original full health"),Number(B,TEXT("hp")),static_cast<double>(Health[Level-1]));
        FObject Second=Clone(P);Second->SetNumberField(TEXT("x"),85);TestFalse(TEXT("Original one-Catapult limit holds"),Accepted(S.Execute(Owner,TEXT("build"),Encode(Second))));
        FBYMSimulation Restored;if(!Load(*this,Restored,S.Serialize()))return false;TestEqual(TEXT("Attained level survives actual serialization"),Number(TypeBuilding(Yard(Restored.Serialize(),Owner),51),TEXT("level")),static_cast<double>(Level));
    }
    FObject Upgrade=Obj();Upgrade->SetStringField(TEXT("building"),Id);TestFalse(TEXT("There is no fabricated fifth Catapult level"),Accepted(S.Execute(Owner,TEXT("upgrade"),Encode(Upgrade))));
    const FObject Mission=Find(Array(Child(Home(S),TEXT("missions")),TEXT("entries")),TEXT("C51"));
    if(!TestTrue(TEXT("Actual construction exposes the source Catapult quest"),Mission.IsValid()))return false;
    FObject Claim=Obj();Claim->SetStringField(TEXT("id"),TEXT("C51"));Claim->SetStringField(TEXT("token"),String(Mission,TEXT("token")));Claim->SetBoolField(TEXT("acceptPartial"),false);
    const double QuestBefore=Wallet(S,TEXT("twigs"));TestTrue(TEXT("Actual source C51 reward is claimable after construction"),Accepted(S.Execute(Owner,TEXT("missionClaim"),Encode(Claim))));
    TestEqual(TEXT("C51 awards original20000Twigs"),Wallet(S,TEXT("twigs")),QuestBefore+20000);TestFalse(TEXT("Catapult quest cannot pay twice"),Accepted(S.Execute(Owner,TEXT("missionClaim"),Encode(Claim))));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMCatapultAuthorityTest,"BackyardMMO.Catapult.OwnerPriceArmReplayAndNoEarlyPayment",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMCatapultAuthorityTest::RunTest(const FString& Parameters)
{
    FSettingsGuard Guard;FBYMSimulation S;if(!StartBattle(*this,S))return false;
    const double Before=Wallet(S,TEXT("twigs"));FObject P=Request(S,TEXT("tw0"));
    TestFalse(TEXT("Defender cannot operate attacker's Catapult"),Accepted(S.Execute(Other,TEXT("catapultArm"),Encode(P))));
    P->SetNumberField(TEXT("price"),9999);TestFalse(TEXT("Cheaper client quote is rejected"),Accepted(S.Execute(Owner,TEXT("catapultArm"),Encode(P))));
    P=Request(S,TEXT("tw0"));P->SetStringField(TEXT("battle"),TEXT("stale-battle"));TestFalse(TEXT("A stale battle identity is rejected"),Accepted(S.Execute(Owner,TEXT("catapultArm"),Encode(P))));
    FObject A=Arm(S,TEXT("tw0"));if(!TestTrue(TEXT("Real arm identity returned"),A&& !String(A,TEXT("id")).IsEmpty()))return false;
    const FString OldArm=String(A,TEXT("id"));TestEqual(TEXT("Arming has no charge"),Wallet(S,TEXT("twigs")),Before);
    P=FireRequest(S,TEXT("tw0"));TestFalse(TEXT("One-second source arming delay is host-enforced"),Accepted(S.Execute(Owner,TEXT("catapultFire"),Encode(P))));
    A=Arm(S,TEXT("tw1"));FObject Cancel=Obj();Cancel->SetStringField(TEXT("battle"),String(Battle(S),TEXT("id")));Cancel->SetStringField(TEXT("armId"),OldArm);
    TestFalse(TEXT("Stale cancel cannot replace a newer selection"),Accepted(S.Execute(Owner,TEXT("catapultCancel"),Encode(Cancel))));
    Cancel->SetStringField(TEXT("armId"),String(A,TEXT("id")));TestTrue(TEXT("Current arm can be canceled without spending"),Accepted(S.Execute(Owner,TEXT("catapultCancel"),Encode(Cancel))));
    TestEqual(TEXT("Cancel does not consume a resource or refund unspent funds"),Wallet(S,TEXT("twigs")),Before);
    A=Arm(S,TEXT("tw0"));S.Tick(Number(A,TEXT("readyAt"))+.001,0);P=FireRequest(S,TEXT("tw0"));
    FObject Bad=Clone(P);Bad->SetNumberField(TEXT("x"),-10000);TestFalse(TEXT("Off-yard target rejected"),Accepted(S.Execute(Owner,TEXT("catapultFire"),Encode(Bad))));
    Bad=Clone(P);Bad->SetNumberField(TEXT("x"),5);Bad->SetNumberField(TEXT("y"),5);TestFalse(TEXT("Empty source target cannot spend ammunition"),Accepted(S.Execute(Owner,TEXT("catapultFire"),Encode(Bad))));
    Bad=Clone(P);Bad->SetStringField(TEXT("x"),TEXT("42"));TestFalse(TEXT("Coordinates require finite numeric values"),Accepted(S.Execute(Owner,TEXT("catapultFire"),Encode(Bad))));
    TestTrue(TEXT("Valid armed shot launches"),Accepted(S.Execute(Owner,TEXT("catapultFire"),Encode(P))));
    TestEqual(TEXT("Exactly one source price charged"),Wallet(S,TEXT("twigs")),Before-10000);
    TestFalse(TEXT("Repeated fire cannot double-spend or relaunch"),Accepted(S.Execute(Owner,TEXT("catapultFire"),Encode(P))));
    TestEqual(TEXT("Replay preserves paid wallet"),Wallet(S,TEXT("twigs")),Before-10000);
    TestFalse(TEXT("Another tier of spent resource family is rejected"),Accepted(S.Execute(Owner,TEXT("catapultArm"),Encode(Request(S,TEXT("tw2"))))));
    TestTrue(TEXT("Independent unspent Pebbles family remains available"),Flag(Offer(S,TEXT("pb0")),TEXT("available")));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMCatapultAllAmmoTest,"BackyardMMO.Catapult.AllElevenPricesAndFamilyLevelGates",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMCatapultAllAmmoTest::RunTest(const FString& Parameters)
{
    FSettingsGuard Guard;
    for(int32 Level=1;Level<=4;++Level)
    {
        FBYMSimulation S;if(!StartBattle(*this,S,Level))return false;
        TestEqual(TEXT("Every source offer is represented"),Array(Catapult(S),TEXT("offers")).Num(),11);
        TestEqual(TEXT("Invasion captures actual attained Catapult level"),Number(Catapult(S),TEXT("level")),static_cast<double>(Level));
        for(int32 I=0;I<BYMCatapultRules::AmmoCount;++I)
        {
            const auto& Ammo=BYMCatapultRules::All()[I];const FObject O=Offer(S,Ammo.Id);
            TestEqual(TEXT("Host quote uses source price"),Number(O,TEXT("cost")),static_cast<double>(Ammo.Cost));
            TestEqual(TEXT("Offer uses the required source building level"),Number(O,TEXT("requiredLevel")),static_cast<double>(Ammo.RequiredLevel));
            TestEqual(TEXT("Original level gate controls arming"),Accepted(S.Execute(Owner,TEXT("catapultArm"),Encode(Request(S,Ammo.Id)))),Level>=Ammo.RequiredLevel);
        }
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMCatapultCaptureProtectionTest,"BackyardMMO.Catapult.CapturedLevelProtectionAndOwnerPrivacy",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMCatapultCaptureProtectionTest::RunTest(const FString& Parameters)
{
    FSettingsGuard Guard;FObject Save=Base(*this,3);if(!Save)return false;
    const double Future=Number(Yard(Save,Owner),TEXT("lastEconomy"))+3600;Yard(Save,Owner)->SetNumberField(TEXT("shieldUntil"),Future);
    TypeBuilding(Yard(Save,Owner),51)->SetNumberField(TEXT("hp"),1);
    FBYMSimulation S;if(!Load(*this,S,Save))return false;
    if(!TestTrue(TEXT("A real invasion captures source Catapult capability"),Accepted(S.Execute(Owner,TEXT("invade"),TEXT("{\"target\":\"lab-defender\"}")))))return false;
    TestEqual(TEXT("Source capture reads attained level even below50% health"),Number(Catapult(S),TEXT("level")),3.);
    TestEqual(TEXT("Preview does not break protection"),Number(Yard(S.Serialize(),Owner),TEXT("shieldUntil")),Future);
    Arm(S,TEXT("tw0"));TestEqual(TEXT("Selection does not break protection"),Number(Yard(S.Serialize(),Owner),TEXT("shieldUntil")),Future);
    Save=S.Serialize();TypeBuilding(Yard(Save,Owner),51)->SetNumberField(TEXT("level"),1);TypeBuilding(Yard(Save,Owner),51)->SetNumberField(TEXT("targetLevel"),1);
    FBYMSimulation Reload;if(!Load(*this,Reload,Save))return false;
    TestEqual(TEXT("Captured level survives later home-building edits"),Number(Catapult(Reload),TEXT("level")),3.);
    TestTrue(TEXT("Reload intentionally cancels stale armed selection"),String(Child(Catapult(Reload),TEXT("arm")),TEXT("id")).IsEmpty());
    const FObject Armed=Arm(Reload,TEXT("tw0"));
    if(!TestTrue(TEXT("Reloaded Catapult can be armed again"),Armed.IsValid()))return false;
    Reload.Tick(Number(Armed,TEXT("readyAt"))+.001,0);
    FObject Launch=FireRequest(Reload,TEXT("tw0"));const double BeforeLaunch=Wallet(Reload,TEXT("twigs"));
    TestFalse(TEXT("Ready ammunition cannot silently end an unconsented shield"),Accepted(Reload.Execute(Owner,TEXT("catapultFire"),Encode(Launch))));
    TestEqual(TEXT("Unconsented launch does not spend resources"),Wallet(Reload,TEXT("twigs")),BeforeLaunch);
    TestEqual(TEXT("Unconsented launch preserves protection"),Number(Yard(Reload.Serialize(),Owner),TEXT("shieldUntil")),Future);
    TestEqual(TEXT("Unconsented launch does not create a salvo"),Array(Battle(Reload),TEXT("bombardments")).Num(),0);
    Launch->SetNumberField(TEXT("acceptedShieldUntil"),Future);
    if(!TestTrue(TEXT("Host launches after source delay and explicit current shield consent"),Accepted(Reload.Execute(Owner,TEXT("catapultFire"),Encode(Launch)))))return false;
    TestEqual(TEXT("Consented launch charges exactly one original price"),Wallet(Reload,TEXT("twigs")),BeforeLaunch-10000.);
    TestEqual(TEXT("Actual launch alone removes attacker protection"),Number(Yard(Reload.Serialize(),Owner),TEXT("shieldUntil")),0.);
    const FObject PublicBattle=Child(Decode(Reload.Snapshot(Other,Other)),TEXT("battle"));
    TestFalse(TEXT("Defender cannot see private Catapult inventory or arming"),PublicBattle&&PublicBattle->HasField(TEXT("catapult")));
    TestFalse(TEXT("Defender cannot see private attack protection consent"),PublicBattle&&PublicBattle->HasField(TEXT("shieldConsentUntil")));
    TestEqual(TEXT("Launch produces one compact public visual record"),Array(Battle(Reload),TEXT("bombardments")).Num(),1);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMCatapultDamageTest,"BackyardMMO.Catapult.StaggeredImpactsAndSourceClassRounding",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMCatapultDamageTest::RunTest(const FString& Parameters)
{
    FSettingsGuard Guard;
    struct FCase{int32 Type,Level;double Health,Expected;const TCHAR* Item;};
    const FCase Cases[]={{14,6,200000,2400,TEXT("pb0")},{6,10,190000,24000,TEXT("pb0")},{17,4,18000,0,TEXT("tw0")},{17,4,18000,400,TEXT("pb1")},{22,1,10000,2000,TEXT("pb0")},{114,1,10000,0,TEXT("pb0")},{139,1,1,0,TEXT("pb0")}};
    for(const FCase& C:Cases)
    {
        FArray Enemy;Enemy.Add(MakeShared<FJsonValueObject>(Building(TEXT("primary"),C.Type,40,40,C.Health,C.Level)));
        Enemy.Add(MakeShared<FJsonValueObject>(Building(TEXT("remote"),C.Type==14?9:14,80,80,C.Type==14?64000:200000,C.Type==14?3:6)));
        FBYMSimulation S;if(!StartBattle(*this,S,4,Enemy)||!Fire(*this,S,C.Item))return false;
        TestEqual(TEXT("Launch does not apply immediate damage"),HP(S,TEXT("primary")),C.Health);
        Advance(S,1.2);TestEqual(TEXT("No impact precedes the source minimum fall time"),HP(S,TEXT("primary")),C.Health);
        Advance(S,2);const double Partial=C.Health-HP(S,TEXT("primary"));
        if(C.Expected>0)TestTrue(TEXT("Damage arrives in staggered particle impacts"),Partial>0&&Partial<C.Expected);
        Advance(S,3);TestEqual(TEXT("Final damage preserves each original per-impact class conversion"),C.Health-HP(S,TEXT("primary")),C.Expected);
        TestEqual(TEXT("Remote building outside captured source geometry is unharmed"),HP(S,TEXT("remote")),C.Type==14?64000.:200000.);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMCatapultGeometryTest,"BackyardMMO.Catapult.SourceGeometryAndDeterministicScatter",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMCatapultGeometryTest::RunTest(const FString& Parameters)
{
    TestEqual(TEXT("Source ellipse helper treats axis arguments as diameter"),BYMCatapultRules::EllipseEdgeSquared(0,200,160),10000.);
    const FVector2D Origin(0,0);
    // Along display horizontal, native grid points (a,-a) become source (40a,0).
    TestTrue(TEXT("Just inside squared-edge-sum boundary"),BYMCatapultRules::BuildingOverlap(FVector2D(2.6,-2.6),Origin,200,120));
    TestFalse(TEXT("Sum-of-radii inclusion would incorrectly include this point"),BYMCatapultRules::BuildingOverlap(FVector2D(3,-3),Origin,200,120));
    TestTrue(TEXT("Putty uses strict source Cartesian radius"),BYMCatapultRules::PuttyOverlap(Origin,FVector2D(3.749,0),150));
    TestFalse(TEXT("Putty exact circle edge is excluded"),BYMCatapultRules::PuttyOverlap(Origin,FVector2D(3.75,0),150));
    for(int32 I=0;I<BYMCatapultRules::AmmoCount;++I)
    {
        const auto& A=BYMCatapultRules::All()[I];
        for(int32 P=0;P<A.Particles;++P)
        {
            const auto V=BYMCatapultRules::Particle(1234567,A,P),Again=BYMCatapultRules::Particle(1234567,A,P);
            TestEqual(TEXT("Replay seed preserves particle X"),V.Offset.X,Again.Offset.X);TestEqual(TEXT("Replay seed preserves particle Y"),V.Offset.Y,Again.Offset.Y);
            TestEqual(TEXT("Replay seed preserves particle launch delay"),V.Delay,Again.Delay);
            TestTrue(TEXT("Source falling duration remains between.3 and.8 seconds"),V.Duration>=.3&&V.Duration<.8);
            TestTrue(TEXT("Source delay bounds preserved"),A.Resource==3?V.Delay==1:(V.Delay>=1&&V.Delay<5));
            TestTrue(TEXT("Source scatter remains within the ground diameter"),V.Offset.Size()<=A.Radius/40.+.000001);
        }
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMCatapultReloadTest,"BackyardMMO.Catapult.MidSalvoReloadNeverRebillsOrReplays",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMCatapultReloadTest::RunTest(const FString& Parameters)
{
    FSettingsGuard Guard;FBYMSimulation S;if(!StartBattle(*this,S)||!Fire(*this,S,TEXT("pb0")))return false;
    Advance(S,2.5);const double AtSave=HP(S,TEXT("primary")),Paid=Wallet(S,TEXT("pebbles"));
    if(!TestTrue(TEXT("Saved salvo has both processed and pending impacts"),AtSave<200000&&AtSave>197600))return false;
    FObject Save=S.Serialize();const FObject Extension=Child(SavedBattle(Save),TEXT("catapultState"));if(!TestTrue(TEXT("Actual host save contains the optional Catapult extension"),Extension.IsValid()))return false;
    FBYMSimulation Reload;if(!Load(*this,Reload,Clone(Save)))return false;
    TestEqual(TEXT("Reload preserves damage already done"),HP(Reload,TEXT("primary")),AtSave);
    TestEqual(TEXT("Reload never charges the paid salvo again"),Wallet(Reload,TEXT("pebbles")),Paid);
    Advance(S,4);Advance(Reload,4);
    TestEqual(TEXT("Continuous and resumed salvo have identical final HP"),HP(Reload,TEXT("primary")),HP(S,TEXT("primary")));
    TestEqual(TEXT("Exactly the original200 impacts have applied"),HP(Reload,TEXT("primary")),197600.);
    TestFalse(TEXT("Spent family cannot be armed again after reload"),Accepted(Reload.Execute(Owner,TEXT("catapultArm"),Encode(Request(Reload,TEXT("pb3"))))));
    Save=Reload.Serialize();FBYMSimulation Again;if(!Load(*this,Again,Save))return false;Advance(Again,8);TestEqual(TEXT("A second reload cannot repeat completed impacts"),HP(Again,TEXT("primary")),197600.);
    FObject Bad=Clone(Save);SavedBattle(Bad)->SetStringField(TEXT("catapultState"),TEXT("malformed"));TestTrue(TEXT("Wrong-type known Catapult extension is rejected"),Rejected(Bad));
    FObject Legacy=Base(*this,3);FBYMSimulation Old;if(!Load(*this,Old,Legacy))return false;Old.Execute(Owner,TEXT("invade"),TEXT("{\"target\":\"lab-defender\"}"));Legacy=Old.Serialize();SavedBattle(Legacy)->RemoveField(TEXT("catapultState"));
    FBYMSimulation Migrated;if(!Load(*this,Migrated,Legacy))return false;TestEqual(TEXT("Legacy active battle captures current attained source level"),Number(Catapult(Migrated),TEXT("level")),3.);TestEqual(TEXT("Legacy migration invents no historical launches"),Array(Battle(Migrated),TEXT("bombardments")).Num(),0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMCatapultPuttyTest,"BackyardMMO.Catapult.AllPuttyBuffsExpireWithoutRefreshAndCombineWithLab",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMCatapultPuttyTest::RunTest(const FString& Parameters)
{
    FSettingsGuard Guard;
    for(const TCHAR* Item:{TEXT("pu0"),TEXT("pu1"),TEXT("pu2"),TEXT("pu3")})
    {
        FObject Save=Base(*this,3);if(!Save)return false;SetPower(Yard(Save,Owner),TEXT("C7"),3);Child(Yard(Save,Owner),TEXT("army"))->SetNumberField(TEXT("C7"),5);
        Save=Deploy(*this,Save,TEXT("C7"));if(!Save)return false;Troop(SavedBattle(Save))->SetNumberField(TEXT("attackCooldown"),60);
        FBYMSimulation S;if(!Load(*this,S,Save))return false;
        const FObject Unit=Troop(Battle(S));const double X=Number(Unit,TEXT("x")),Y=Number(Unit,TEXT("y"));const auto* Ammo=BYMCatapultRules::Find(Item);
        const double Before=Wallet(S,TEXT("putty"));if(!Fire(*this,S,Item,X,Y))return false;
        TestEqual(TEXT("Putty charges its exact original tier price"),Wallet(S,TEXT("putty")),Before-Ammo->Cost);
        Advance(S,1.2);TestEqual(TEXT("Putty buff does not precede its first falling impact"),Number(Troop(Battle(S)),TEXT("puttyUntil")),0.);
        Advance(S,.7);FObject Buffed=Troop(Battle(S));const double Until=Number(Buffed,TEXT("puttyUntil"));
        TestTrue(TEXT("First particle installs actual temporary Putty effect"),Until>Number(Battle(S),TEXT("serverTime")));
        TestEqual(TEXT("Putty speed uses source active Enrage factor"),Number(Buffed,TEXT("puttySpeed")),Ammo->Speed);
        TestEqual(TEXT("Putty armor uses actual reduction rather than complementary stale tooltip"),Number(Buffed,TEXT("puttyArmor")),Ammo->Armor);
        TestTrue(TEXT("MonsterLab Bandito rate composes with Putty attack speed"),FMath::Abs(Number(Buffed,TEXT("attackInterval"))-std::trunc(24./Ammo->Speed)/72.)<.00001);
        Advance(S,1);TestEqual(TEXT("Other particles never extend the named Enrage component"),Number(Troop(Battle(S)),TEXT("puttyUntil")),Until);
        FBYMSimulation Reload;if(!Load(*this,Reload,S.Serialize()))return false;
        TestTrue(TEXT("Reload preserves remaining Putty lifetime on its rebased simulation clock"),FMath::Abs((Number(Troop(Battle(Reload)),TEXT("puttyUntil"))-Number(Battle(Reload),TEXT("serverTime")))-(Until-Number(Battle(S),TEXT("serverTime"))))<.00001);
        Advance(Reload,Ammo->Duration+1);TestEqual(TEXT("Temporary component removes active Putty after expiry"),Number(Troop(Battle(Reload)),TEXT("puttyUntil")),0.);
        TestTrue(TEXT("Expired Putty leaves independently researched Lab rate intact"),FMath::Abs(Number(Troop(Battle(Reload)),TEXT("attackInterval"))-60./72./2.5)<.00001);
        TestFalse(TEXT("Expiry does not refund or reset the spent Putty family"),Accepted(Reload.Execute(Owner,TEXT("catapultArm"),Encode(Request(Reload,TEXT("pu0"))))));
    }
    return true;
}


IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMCatapultPuttyOwnershipTest,"BackyardMMO.Catapult.PuttyAttackerOwnershipArmorAndUnchangedOutgoingDamage",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMCatapultPuttyOwnershipTest::RunTest(const FString& Parameters)
{
    FSettingsGuard Guard;FArray Enemy;FObject Bunker=Building(TEXT("primary"),22,40,40,10000);
    Child(Bunker,TEXT("garrison"))->SetNumberField(TEXT("C12"),1);Enemy.Add(MakeShared<FJsonValueObject>(Bunker));Enemy.Add(MakeShared<FJsonValueObject>(Building(TEXT("remote"),14,80,80,200000,6)));
    FObject Save=Base(*this,3,Enemy);if(!Save)return false;SetPower(Yard(Save,Owner),TEXT("C7"),3);SetPower(Yard(Save,Other),TEXT("C12"),0);Child(Yard(Save,Owner),TEXT("army"))->SetNumberField(TEXT("C7"),5);
    Save=Deploy(*this,Save,TEXT("C7"));if(!Save)return false;FObject A=Troop(SavedBattle(Save));A->SetNumberField(TEXT("x"),52);A->SetNumberField(TEXT("y"),43);A->SetNumberField(TEXT("attackCooldown"),60);
    FBYMSimulation Release;if(!Load(*this,Release,Save))return false;Advance(Release,1);Save=Release.Serialize();FObject D=Defender(SavedBattle(Save));
    if(!TestTrue(TEXT("Actual original Bunker releases a defensive DAVE"),D.IsValid()))return false;
    A=Troop(SavedBattle(Save));A->SetNumberField(TEXT("x"),53);A->SetNumberField(TEXT("y"),43);A->SetNumberField(TEXT("attackCooldown"),60);
    D->SetNumberField(TEXT("x"),52);D->SetNumberField(TEXT("y"),43);D->SetNumberField(TEXT("attackCooldown"),60);
    FBYMSimulation S;if(!Load(*this,S,Save)||!Fire(*this,S,TEXT("pu3"),53,43))return false;Advance(S,1.9);
    TestEqual(TEXT("Nearby attacking Bandito receives actual Putty armor"),Number(Troop(Battle(S)),TEXT("puttyArmor")),.9);
    TestEqual(TEXT("Nearby defensive CREATURES instance is excluded from CREEPS putty recipients"),Number(Defender(Battle(S)),TEXT("puttyArmor")),0.);
    Save=S.Serialize();A=Troop(SavedBattle(Save));D=Defender(SavedBattle(Save));
    A->SetNumberField(TEXT("x"),53);A->SetNumberField(TEXT("y"),43);A->SetNumberField(TEXT("attackCooldown"),0);A->SetStringField(TEXT("target"),FString());A->SetStringField(TEXT("targetCreep"),String(D,TEXT("id")));
    D->SetNumberField(TEXT("x"),52);D->SetNumberField(TEXT("y"),43);D->SetNumberField(TEXT("attackCooldown"),0);D->SetStringField(TEXT("target"),String(A,TEXT("id")));
    const double OwnHP=Number(A,TEXT("hp")),EnemyHP=Number(D,TEXT("hp"));FBYMSimulation Contact;if(!Load(*this,Contact,Save))return false;Advance(Contact,.1);
    TestTrue(TEXT("Source90percent armor reduces trained DAVE1700 strike to170"),FMath::Abs(OwnHP-Number(Troop(Battle(Contact)),TEXT("hp"))-170.)<.00001);
    TestEqual(TEXT("Putty has no outgoing damage multiplier: Bandito still strikes350"),EnemyHP-Number(Defender(Battle(Contact)),TEXT("hp")),350.);
    Save=Contact.Serialize();A=Troop(SavedBattle(Save));D=Defender(SavedBattle(Save));A->SetNumberField(TEXT("hp"),1);A->SetNumberField(TEXT("attackCooldown"),60);D->SetNumberField(TEXT("attackCooldown"),0);
    FBYMSimulation Dying;if(!Load(*this,Dying,Save))return false;Advance(Dying,.1);TestEqual(TEXT("A real second defender strike can kill a Putty-protected troop"),Number(Troop(Battle(Dying)),TEXT("hp")),0.);
    FBYMSimulation Restored;if(!Load(*this,Restored,Dying.Serialize()))return false;TestEqual(TEXT("Dead Putty recipient persists without resurrection or replay"),Number(Troop(Battle(Restored)),TEXT("hp")),0.);
    return true;
}


IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMCatapultMalformedTest,"BackyardMMO.Catapult.MalformedPaidSalvosCannotGrantDamageOrResetFamilies",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMCatapultMalformedTest::RunTest(const FString& Parameters)
{
    FSettingsGuard Guard;FBYMSimulation S;if(!StartBattle(*this,S)||!Fire(*this,S,TEXT("pb0")))return false;Advance(S,2.5);const FObject Original=S.Serialize();
    for(int32 Case=0;Case<19;++Case)
    {
        const FObject Save=Clone(Original),State=Child(SavedBattle(Save),TEXT("catapultState"));FArray Salvos=Array(State,TEXT("launches"));const FObject Launch=First(Salvos),Target=First(Array(Launch,TEXT("targets")));
        if(!TestTrue(TEXT("Malformed tests begin from a real paid target snapshot"),Target.IsValid()))return false;
        switch(Case)
        {
        case 0:State->SetNumberField(TEXT("version"),2);break;
        case 1:State->SetNumberField(TEXT("level"),5);break;
        case 2:State->SetNumberField(TEXT("used"),8);break;
        case 3:State->SetNumberField(TEXT("used"),0);break;
        case 4:Salvos.Add(MakeShared<FJsonValueObject>(Clone(Launch)));State->SetArrayField(TEXT("launches"),Salvos);break;
        case 5:Launch->SetNumberField(TEXT("paid"),9999);break;
        case 6:Launch->SetNumberField(TEXT("seed"),0);break;
        case 7:Launch->SetNumberField(TEXT("seed"),1.5);break;
        case 8:Launch->SetNumberField(TEXT("seed"),4294967296.);break;
        case 9:Launch->SetNumberField(TEXT("age"),-1);break;
        case 10:Launch->SetNumberField(TEXT("processed"),Number(Launch,TEXT("processed"))+1);break;
        case 11:Launch->SetNumberField(TEXT("multiplier"),101);break;
        case 12:Target->SetStringField(TEXT("id"),TEXT("missing-building"));break;
        case 13:Target->SetNumberField(TEXT("damage"),Number(Target,TEXT("damage"))+1);break;
        case 14:Target->SetNumberField(TEXT("x"),-1000);break;
        case 15:{FArray Targets=Array(Launch,TEXT("targets"));Targets.Add(MakeShared<FJsonValueObject>(Clone(Target)));Launch->SetArrayField(TEXT("targets"),Targets);break;}
        case 16:Launch->SetStringField(TEXT("item"),TEXT("unknown-ammo"));break;
        case 17:State->SetStringField(TEXT("putty"),TEXT("not-an-array"));break;
        default:Launch->SetNumberField(TEXT("processed"),201);break;
        }
        TestTrue(FString::Printf(TEXT("Malformed original paid salvo case%d is rejected"),Case),Rejected(Save));
    }
    FBYMSimulation Valid;TestTrue(TEXT("Unmodified actual paid salvo remains valid after hostile mutation tests"),Load(*this,Valid,Original));return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMCatapultDestroyedUpgradeTest,"BackyardMMO.Catapult.DestroyedUpgradingSiloAndFrozenPaidSave",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMCatapultDestroyedUpgradeTest::RunTest(const FString& Parameters)
{
    FSettingsGuard Guard;FArray Enemy;FObject Silo=Building(TEXT("primary"),6,40,40,1,3);
    Silo->SetNumberField(TEXT("targetLevel"),4);Silo->SetStringField(TEXT("jobId"),TEXT("paid-silo-upgrade"));Silo->SetNumberField(TEXT("workRemaining"),100);
    Enemy.Add(MakeShared<FJsonValueObject>(Silo));Enemy.Add(MakeShared<FJsonValueObject>(Building(TEXT("remote"),14,80,80,200000,6)));
    FObject Save=Base(*this,4,Enemy);if(!Save)return false;for(const auto& V:Array(Save,TEXT("yards")))V->AsObject()->RemoveField(TEXT("workerState"));
    FBYMSimulation S;if(!Load(*this,S,Save))return false;if(!TestTrue(TEXT("Invasion against paid upgrading Silo starts"),Accepted(S.Execute(Owner,TEXT("invade"),TEXT("{\"target\":\"lab-defender\"}")))))return false;
    if(!Fire(*this,S,TEXT("pb0")))return false;Advance(S,2);Save=S.Serialize();Silo=Find(Array(Yard(Save,Other),TEXT("buildings")),TEXT("primary"));
    TestEqual(TEXT("An actual source particle destroys the upgrading Silo"),Number(Silo,TEXT("hp")),0.);
    TestEqual(TEXT("Destruction retains attained original level"),Number(Silo,TEXT("level")),3.);TestTrue(TEXT("Paid upgrade retains its destruction setback"),Number(Silo,TEXT("workRemaining"))>=100);
    FBYMSimulation Reload;if(!Load(*this,Reload,Save))return false;Advance(Reload,6);TestEqual(TEXT("Reload cannot resurrect the destroyed target"),HP(Reload,TEXT("primary")),0.);
    FBYMSimulation Again;TestTrue(TEXT("Completed salvo and destroyed paid upgrade still serialize together"),Load(*this,Again,Reload.Serialize()));return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMCatapultRivalsTest,"BackyardMMO.Catapult.RivalsArmAndPayThroughOrdinaryCommands",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMCatapultRivalsTest::RunTest(const FString& Parameters)
{
    FSettingsGuard Guard;FBYMSimulation Seed;if(!StartBattle(*this,Seed))return false;FObject Save=Seed.Serialize(),Y=Yard(Save,Owner);
    Y->SetBoolField(TEXT("bot"),true);Y->SetNumberField(TEXT("layoutRevision"),1);Y->SetNumberField(TEXT("nextDecision"),0);Y->SetObjectField(TEXT("army"),Obj());
    Child(Y,TEXT("resources"))->SetNumberField(TEXT("twigs"),1000000);Child(Y,TEXT("resources"))->SetNumberField(TEXT("pebbles"),0);Child(Y,TEXT("resources"))->SetNumberField(TEXT("putty"),0);
    Guard.S->RivalBotCount=1;Guard.S->BotDecisionSeconds=1;FBYMSimulation S;if(!Load(*this,S,Save))return false;double Now=Number(Snapshot(S),TEXT("now"));S.Tick(Now+.01,1.f);
    const FObject A=Child(Catapult(S),TEXT("arm"));TestEqual(TEXT("Rival selects source tier within10percent wallet reserve"),String(A,TEXT("item")),FString(TEXT("tw1")));
    TestEqual(TEXT("Automated selection is unpaid until its original arming delay"),Wallet(S,TEXT("twigs")),1000000.);
    S.Tick(Now+1.1,1.f);TestEqual(TEXT("Rival pays actual100000Twigs through host command"),Wallet(S,TEXT("twigs")),900000.);
    TestEqual(TEXT("Rival creates one real public launch"),Array(Battle(S),TEXT("bombardments")).Num(),1);
    Advance(S,6);TestEqual(TEXT("Rival source salvo deals its real7000 damage"),HP(S,TEXT("primary")),193000.);
    TestEqual(TEXT("Rival never repeats the spent resource family"),Wallet(S,TEXT("twigs")),900000.);
    FBYMSimulation Reload;TestTrue(TEXT("Rival paid combat state uses ordinary persistence"),Load(*this,Reload,S.Serialize()));
    return true;
}


IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMCatapultPuttySnapshotTest,"BackyardMMO.Catapult.PuttySnapshotsLaunchRecipientsRatherThanImpactPositions",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMCatapultPuttySnapshotTest::RunTest(const FString& Parameters)
{
    FSettingsGuard Guard;FObject Save=Base(*this,3);if(!Save)return false;Save=Deploy(*this,Save,TEXT("C1"));if(!Save)return false;
    Troop(SavedBattle(Save))->SetNumberField(TEXT("attackCooldown"),60);FBYMSimulation S;if(!Load(*this,S,Save)||!Fire(*this,S,TEXT("pu0"),41.25,40.75))return false;
    const FString InitialId=String(Troop(Battle(S)),TEXT("id"));
    if(!TestTrue(TEXT("A real second troop can deploy after the Putty launch"),Accepted(S.Execute(Owner,TEXT("deploy"),TEXT("{\"type\":\"C1\",\"count\":1,\"x\":124,\"y\":23}")))))return false;
    Save=S.Serialize();FString LateId;
    for(const auto& V:Array(SavedBattle(Save),TEXT("troops")))
    {
        FObject T=V->AsObject();const bool Initial=String(T,TEXT("id"))==InitialId;if(!Initial)LateId=String(T,TEXT("id"));
        T->SetNumberField(TEXT("x"),Initial?90.:41.25);T->SetNumberField(TEXT("y"),Initial?90.:40.75);T->SetNumberField(TEXT("attackCooldown"),60);T->SetStringField(TEXT("target"),TEXT("primary"));
    }
    FBYMSimulation Resume;if(!Load(*this,Resume,Save))return false;Advance(Resume,2);
    const FArray Units=Array(Battle(Resume),TEXT("troops"));TestEqual(TEXT("Captured troop receives buff after moving outside original circle"),Number(Find(Units,InitialId),TEXT("puttyArmor")),.2);
    TestEqual(TEXT("Post-launch arrival receives no retroactive buff despite entering the circle"),Number(Find(Units,LateId),TEXT("puttyArmor")),0.);
    return true;
}

}
#endif
