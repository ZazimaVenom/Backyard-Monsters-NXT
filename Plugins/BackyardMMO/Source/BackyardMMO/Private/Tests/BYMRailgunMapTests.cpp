#include "BYMSimulation.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "BYMRailgunTestFixture.h"
namespace BYMRailgunMapTests
{
using namespace BYMRailgunTests;
const FString SiteId(TEXT("cell-47-21")),SiteYard(TEXT("map-cell-47-21")),BonusId(TEXT("cell-51-23"));
FObject Selected(FBYMSimulation& S,const FString& Cell)
{
    const auto P=Obj();P->SetStringField(TEXT("selected"),Cell);P->SetNumberField(TEXT("radius"),1);
    return Child(Child(Decode(S.Execute(Owner,TEXT("mapView"),Encode(P))),TEXT("map")),TEXT("selected"));
}
FObject Visible(const FBYMSimulation& S){return Child(Decode(S.Snapshot(Owner,SiteYard)),TEXT("yard"));}
FObject LiveBattle(const FBYMSimulation& S){return Child(Decode(S.Snapshot(Owner,SiteYard)),TEXT("battle"));}
void Claim(const FObject& Save,const FObject& Public)
{
    const auto World=Child(Save,TEXT("worldMap")),Cell=Obj();const FString Id=String(Public,TEXT("id"));
    Cell->SetStringField(TEXT("id"),Id);Cell->SetStringField(TEXT("yard"),String(Public,TEXT("yardId")));Cell->SetStringField(TEXT("parent"),String(Public,TEXT("parentId")));Cell->SetStringField(TEXT("owner"),Other);
    for(const TCHAR* Key:{TEXT("x"),TEXT("y"),TEXT("kind"),TEXT("level")})Cell->SetNumberField(Key,Number(Public,Key));
    Cell->SetNumberField(TEXT("revision"),1);Cell->SetNumberField(TEXT("shieldUntil"),0);Cell->SetNumberField(TEXT("destroyedUntil"),0);Cell->SetBoolField(TEXT("homeDefense"),false);
    auto Cells=Array(World,TEXT("cells"));Cells.Add(MakeShared<FJsonValueObject>(Cell));World->SetArrayField(TEXT("cells"),Cells);
    const auto Site=Obj(),Resources=Obj();Site->SetStringField(TEXT("cell"),Id);Site->SetStringField(TEXT("buildingEncoding"),TEXT("source-delta-v1"));Site->SetArrayField(TEXT("buildings"),FArray());Site->SetObjectField(TEXT("army"),Obj());Site->SetNumberField(TEXT("lastEconomy"),Number(Yard(Save,Other),TEXT("lastEconomy")));
    for(const TCHAR* Key:{TEXT("twigs"),TEXT("pebbles"),TEXT("putty"),TEXT("goo")})Resources->SetNumberField(Key,0);Site->SetObjectField(TEXT("resources"),Resources);
    auto Sites=Array(World,TEXT("sites"));Sites.Add(MakeShared<FJsonValueObject>(Site));World->SetArrayField(TEXT("sites"),Sites);
}
FObject Enabled(FAutomationTestBase& T)
{
    auto Save=Homes(T,6);if(!Save)return nullptr;
    for(const FString& Id:{Owner,Other})
    {
        const auto Y=Yard(Save,Id);TypeBuilding(Y,14)->SetNumberField(TEXT("hp"),200000);
        auto Buildings=Array(Y,TEXT("buildings"));Buildings.Add(MakeShared<FJsonValueObject>(Building(Id+TEXT("-map-room"),11,110,1,10000,2)));Y->SetArrayField(TEXT("buildings"),Buildings);
        const auto Flinger=TypeBuilding(Y,5);Flinger->SetNumberField(TEXT("level"),5);Flinger->SetNumberField(TEXT("targetLevel"),5);Flinger->SetNumberField(TEXT("hp"),56000);Child(Y,TEXT("army"))->SetNumberField(TEXT("C12"),10);Child(Y,TEXT("monsterLevels"))->SetNumberField(TEXT("C12"),4);
    }
    return Save;
}
bool Deploy(FAutomationTestBase& T,FBYMSimulation& S)
{
    const auto Y=Visible(S),P=Obj();P->SetStringField(TEXT("type"),TEXT("C12"));P->SetNumberField(TEXT("count"),1);
    const int32 MinX=static_cast<int32>(Number(Y,TEXT("minX"))),MinY=static_cast<int32>(Number(Y,TEXT("minY"))),MaxX=static_cast<int32>(Number(Y,TEXT("maxX"))),MaxY=static_cast<int32>(Number(Y,TEXT("maxY")));
    for(int32 X=MinX;X<MaxX;++X)for(const int32 Edge:{MinY,MaxY-1}){P->SetNumberField(TEXT("x"),X);P->SetNumberField(TEXT("y"),Edge);if(Accepted(S.Execute(Owner,TEXT("deploy"),Encode(P))))return true;}
    T.AddError(TEXT("Authored Railgun map site has no accepted ordinary deployment edge."));return false;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMRailgunAuthoredMapTest,"BackyardMMO.Railgun.AuthoredOutpostStrongholdBonusAndLegacyCooldownMigration",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMRailgunAuthoredMapTest::RunTest(const FString& Parameters)
{
    BYMRailgunTests::FSettingsGuard Guard;auto Save=Enabled(*this);if(!Save)return false;FBYMSimulation Source;if(!Load(*this,Source,Save))return false;
    const auto Resource=Selected(Source,SiteId),Stronghold=Selected(Source,BonusId);
    if(!TestTrue(TEXT("Original resources_30 cell and nearby level50Stronghold resolve from shipped world"),Resource.IsValid()&&Stronghold.IsValid()))return false;
    TestEqual(TEXT("Fixture uses an authored resource outpost"),Number(Resource,TEXT("kind")),102.);TestEqual(TEXT("Fixture uses the real source level30layout"),Number(Resource,TEXT("level")),30.);TestEqual(TEXT("Nearby authored Stronghold is source level50"),Number(Stronghold,TEXT("level")),50.);
    Save=Source.Serialize();Claim(Save,Resource);Claim(Save,Stronghold);FBYMSimulation Owned;if(!Load(*this,Owned,Save))return false;
    const auto Quote=Selected(Owned,SiteId);TestEqual(TEXT("Same-owner nearby Stronghold supplies the source30percenttowerbonus"),Number(Quote,TEXT("towerBonus")),30.);
    const auto Attack=Obj();Attack->SetStringField(TEXT("cell"),SiteId);Attack->SetStringField(TEXT("expectedOwner"),String(Quote,TEXT("ownerId")));Attack->SetNumberField(TEXT("expectedRevision"),Number(Quote,TEXT("attackRevision")));Attack->SetObjectField(TEXT("maxCost"),Clone(Child(Quote,TEXT("attackCost"))));
    if(!TestTrue(TEXT("Genuine quoted map invasion starts"),Accepted(Owned.Execute(Owner,TEXT("mapInvade"),Encode(Attack))))||!Deploy(*this,Owned))return false;
    const auto YardView=Visible(Owned),Rail=Find(Array(YardView,TEXT("buildings")),TEXT("source-1376"));
    if(!TestTrue(TEXT("Original resources_30 actually contains source Railgun1376 without modified templates"),Rail.IsValid()&&Number(Rail,TEXT("type"))==118.))return false;
    TestEqual(TEXT("Source Railgun is leveltwo"),Number(Rail,TEXT("level")),2.);
    Save=Owned.Serialize();const auto B=SavedBattle(Save),U=Troop(B);Position(U,Number(Rail,TEXT("x"))+4.75,Number(Rail,TEXT("y"))-3.25);U->SetStringField(TEXT("target"),TEXT("source-1376"));
    const FString TargetId=String(U,TEXT("id"));const double InitialHP=Number(U,TEXT("hp"));const auto State=Obj();State->SetNumberField(TEXT("version"),1);FArray States;
    for(const auto& V:Array(YardView,TEXT("buildings")))
    {
        const auto Building=V->AsObject();const FString Id=String(Building,TEXT("id"));
        if(Number(Building,TEXT("type"))==118.)
        {
            const auto Row=Obj();Row->SetStringField(TEXT("building"),Id);Row->SetNumberField(TEXT("level"),Number(Building,TEXT("level")));Row->SetNumberField(TEXT("fireTicks"),Id==TEXT("source-1376")?1:320);Row->SetNumberField(TEXT("accumulator"),0);Row->SetStringField(TEXT("target"),Id==TEXT("source-1376")?TargetId:FString());Row->SetBoolField(TEXT("hasTargets"),Id==TEXT("source-1376"));Row->SetNumberField(TEXT("aimFrame"),0);States.Add(MakeShared<FJsonValueObject>(Row));
        }
        else if(Number(Building,TEXT("type"))!=25.) Child(B,TEXT("defenseCooldown"))->SetNumberField(Id,60);
    }
    State->SetArrayField(TEXT("states"),States);B->SetObjectField(TEXT("railgunState"),State);
    FBYMSimulation Live;if(!Load(*this,Live,Save))return false;SmallStep(Live);
    TestEqual(TEXT("Authored Railgun uses the same dedicated beam path"),Events(LiveBattle(Live),TEXT("railgunFire")),1);
    TestTrue(TEXT("Actual source leveltwo shot receives the nearby Stronghold multiplier"),FMath::Abs(Number(Troop(LiveBattle(Live)),TEXT("hp"))-(InitialHP-780.))<.000001);
    FBYMSimulation Reload;if(!Load(*this,Reload,Live.Serialize()))return false;TestEqual(TEXT("Active authored-site reload retains beam damage exactly"),Number(Troop(LiveBattle(Reload)),TEXT("hp")),Number(Troop(LiveBattle(Live)),TEXT("hp")));TestEqual(TEXT("Authored-site reload does not replay the fired beam event"),Events(LiveBattle(Reload),TEXT("railgunFire")),0);
    auto Legacy=Clone(Save);const auto Old=SavedBattle(Legacy);Old->RemoveField(TEXT("railgunState"));Child(Old,TEXT("defenseCooldown"))->SetNumberField(TEXT("source-1376"),.5);
    FBYMSimulation Migrated;if(!Load(*this,Migrated,Legacy))return false;
    TestFalse(TEXT("Migrated legacy Railgun does not retain a duplicate generic cooldown"),Child(SavedBattle(Migrated.Serialize()),TEXT("defenseCooldown"))->HasField(TEXT("source-1376")));
    SmallStep(Migrated,18);TestEqual(TEXT("Legacy half-second remainder plus source aim wait is preserved"),Events(LiveBattle(Migrated),TEXT("railgunFire")),0);
    SmallStep(Migrated);TestEqual(TEXT("Legacy remainder expires into one source-cadence shot without resetting to160ticks"),Events(LiveBattle(Migrated),TEXT("railgunFire")),1);
    TestTrue(TEXT("Original outpost Railgun remains a permanent saved structure"),Find(Array(Visible(Migrated),TEXT("buildings")),TEXT("source-1376")).IsValid());
    // Stage the original site's health at its exact capture boundary, then let
    // the real deployed battle settlement transfer ownership and normal repair.
    auto CaptureSave=Live.Serialize();FObject CapturedSite;
    for(const auto& V:Array(Child(CaptureSave,TEXT("worldMap")),TEXT("sites")))if(String(V->AsObject(),TEXT("cell"))==SiteId)CapturedSite=V->AsObject();
    if(!TestTrue(TEXT("The attacked original site has a durable source-delta record"),CapturedSite.IsValid()))return false;
    FArray DamageRows;for(const auto& V:Array(YardView,TEXT("buildings")))
    {
        const auto SourceRow=V->AsObject(),Row=Obj();Row->SetStringField(TEXT("id"),String(SourceRow,TEXT("id")));
        for(const TCHAR* Key:{TEXT("x"),TEXT("y")})Row->SetNumberField(Key,Number(SourceRow,Key));
        Row->SetNumberField(TEXT("hp"),Number(SourceRow,TEXT("hp"))*.10);Row->SetBoolField(TEXT("repairing"),false);DamageRows.Add(MakeShared<FJsonValueObject>(Row));
    }
    CapturedSite->SetArrayField(TEXT("buildings"),DamageRows);FBYMSimulation Capture;if(!Load(*this,Capture,CaptureSave))return false;
    TestEqual(TEXT("Original Railguns contribute correctly to the ninety-percent capture objective"),Number(Selected(Capture,SiteId),TEXT("destructionPercent")),90.);
    if(!TestTrue(TEXT("The real deployed invasion settles through the host"),Accepted(Capture.Execute(Owner,TEXT("retreat"),TEXT("{}")))))return false;
    TestEqual(TEXT("Ninety-percent source damage transfers the outpost to the actual attacker"),String(Selected(Capture,SiteId),TEXT("ownerId")),Owner);
    TestEqual(TEXT("Capture keeps both permanent original Railguns"),CountType(Visible(Capture),118),2);
    const auto Repair=Obj();Repair->SetStringField(TEXT("cell"),SiteId);
    TestFalse(TEXT("The displaced owner cannot repair the captured Railguns"),Accepted(Capture.Execute(Other,TEXT("mapRepair"),Encode(Repair))));
    if(!TestTrue(TEXT("New owner starts ordinary source outpost repair"),Accepted(Capture.Execute(Owner,TEXT("mapRepair"),Encode(Repair)))))return false;
    const auto Repairing=Find(Array(Visible(Capture),TEXT("buildings")),TEXT("source-1376"));
    TestEqual(TEXT("Source outpost repair initially restores one quarter of Railgun health"),Number(Repairing,TEXT("hp")),8600.);
    TestTrue(TEXT("Captured Railgun follows ordinary ongoing repair"),Flag(Repairing,TEXT("repairing")));
    FBYMSimulation Restart;if(!Load(*this,Restart,Capture.Serialize()))return false;
    TestEqual(TEXT("Actual captured ownership persists across host restart"),String(Selected(Restart,SiteId),TEXT("ownerId")),Owner);
    TestEqual(TEXT("Both source Railguns remain permanent after capture, repair and restart"),CountType(Visible(Restart),118),2);
    Elapse(Restart,7200);const auto Finished=Find(Array(Visible(Restart),TEXT("buildings")),TEXT("source-1376"));
    TestEqual(TEXT("Normal timed repair restores original level-two Railgun health"),Number(Finished,TEXT("hp")),34400.);
    TestFalse(TEXT("Completed source Railgun repair releases its repair state"),Flag(Finished,TEXT("repairing")));return true;
}
}
#endif
