#include "BYMUILayoutTestFixture.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "BYMPlayerController.h"
#include "BYMSimulation.h"
#include "BYMSettings.h"
#include "Dom/JsonValue.h"
#include "Engine/World.h"
#include "Framework/Application/SlateApplication.h"
#include "Layout/Geometry.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "UObject/Package.h"
#include "UObject/UObjectGlobals.h"
#include "Widgets/SWidget.h"

// These are real Editor/Slate tests. Portable checks execute the host and input
// helpers separately, without treating substitute services as native geometry.
namespace BYMUILayoutTests
{
    using FGeometryMap=TMap<const SWidget*,FGeometry>;
    bool Ready(FAutomationTestBase&,const BYMUIAutomation::FFixture&);
    FGeometryMap Layout(const BYMUIAutomation::FFixture&,const FVector2D&,float,double&);
    const FGeometry* ProbeGeometry(FAutomationTestBase&,const BYMUIAutomation::FFixture&,const FGeometryMap&,const TCHAR*);
    bool Inside(const FGeometry&,const FGeometry&,double);
}
namespace BYMRailgunUI
{
    using FObject=TSharedPtr<FJsonObject>;
    FObject Read(const FString& Json){FObject O;FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Json),O);return O;}
    FObject Child(const FObject& O,const TCHAR* Key){const FObject* V=nullptr;return O&&O->TryGetObjectField(Key,V)&&V?*V:nullptr;}
    FString Text(const FObject& O,const TCHAR* Key){FString V;if(O)O->TryGetStringField(Key,V);return V;}
    double Number(const FObject& O,const TCHAR* Key){double V=0;if(O)O->TryGetNumberField(Key,V);return V;}
    bool Flag(const FObject& O,const TCHAR* Key){bool V=false;if(O)O->TryGetBoolField(Key,V);return V;}
    TArray<TSharedPtr<FJsonValue>> Rows(const FObject& O,const TCHAR* Key)
    {const TArray<TSharedPtr<FJsonValue>>* V=nullptr;return O&&O->TryGetArrayField(Key,V)&&V?*V:TArray<TSharedPtr<FJsonValue>>();}
    FObject Yard(const FObject& Save,const FString& Id)
    {for(const auto& V:Rows(Save,TEXT("yards")))if(Text(V->AsObject(),TEXT("id"))==Id)return V->AsObject();return nullptr;}
    FObject Building(const FObject& Y,int32 Type)
    {for(const auto& V:Rows(Y,TEXT("buildings")))if(Number(V->AsObject(),TEXT("type"))==Type)return V->AsObject();return nullptr;}
    double Wallet(FBYMSimulation& Sim,const FString& Owner)
    {return Number(Child(Child(Read(Sim.Snapshot(Owner,Owner)),TEXT("home")),TEXT("resources")),TEXT("twigs"));}
    void FinishWork(FBYMSimulation& Sim,const FString& Owner)
    {
        for(int32 I=0;I<4;++I)
        {
            const auto State=Read(Sim.Snapshot(Owner,Owner)),Tower=Building(Child(State,TEXT("yard")),118);
            const double Now=Number(State,TEXT("now")),Ready=FMath::Max(Number(Tower,TEXT("workReadyAt")),Number(Tower,TEXT("repairReadyAt")));
            if(Ready<=0)return;Sim.Tick(FMath::Max(Now+1.,Ready+1.),1.f);
        }
    }
    bool Geometry(FAutomationTestBase& Test,const BYMUIAutomation::FFixture& Fixture,bool bCards,bool bPlaced=false)
    {
        using namespace BYMUILayoutTests;if(!Ready(Test,Fixture))return false;
        for(float DPI:{1.f,1.5f,2.f})for(const FVector2D Viewport:{FVector2D(1920,1080),FVector2D(800,600),FVector2D(640,360),FVector2D(720,1280)})
        {
            double Time=0;const auto Bounds=Layout(Fixture,Viewport,DPI,Time);
            const auto Frame=ProbeGeometry(Test,Fixture,Bounds,TEXT("Frame")),Body=ProbeGeometry(Test,Fixture,Bounds,TEXT("Body"));
            if(!Frame||!Body)return false;
            if(bCards)
            {
                const auto Card=ProbeGeometry(Test,Fixture,Bounds,TEXT("BuildCard118")),Art=ProbeGeometry(Test,Fixture,Bounds,TEXT("BuildArt118")),Pager=ProbeGeometry(Test,Fixture,Bounds,TEXT("BuildPager"));
                if(!Card||!Art||!Pager)return false;
                Test.TestTrue(TEXT("Railgun card fits original frame"),Inside(*Card,*Frame,2.));
                Test.TestTrue(TEXT("Railgun retains source120x160 card size"),(FVector2D(Card->GetLocalSize())-FVector2D(120,160)).Size()<.01);
                Test.TestTrue(TEXT("Original Railgun portrait stays in card"),Inside(*Art,*Card,1.));
                Test.TestTrue(TEXT("Defensive pager remains in body"),Inside(*Pager,*Body,2.));
                const FVector2D Original=Fixture.Probes.FindChecked(TEXT("BuildArt118"))->GetDesiredSize();
                const FVector2D Rendered=Art->LocalToAbsolute(Art->GetLocalSize())-Art->LocalToAbsolute(FVector2D::ZeroVector);
                Test.TestTrue(TEXT("Railgun portrait retains original aspect"),Original.Y>0&&Rendered.Y>0&&FMath::IsNearlyEqual(Original.X/Original.Y,Rendered.X/Rendered.Y,.001));
                Test.TestTrue(TEXT("Locked Railgun card remains inspectable"),Fixture.Probes.FindChecked(TEXT("BuildCard118"))->IsEnabled());
            }
            else
            {
                const auto Scroll=ProbeGeometry(Test,Fixture,Bounds,bPlaced?TEXT("RailgunBuildingScroll"):TEXT("BlueprintScroll"));
                if(!Scroll)return false;Test.TestTrue(TEXT("Railgun details stay within scrolling body"),Inside(*Scroll,*Body,2.));
                if(!bPlaced)for(const TCHAR* Name:{TEXT("BlueprintActions"),TEXT("BlueprintBuild")})
                {
                    const auto G=ProbeGeometry(Test,Fixture,Bounds,Name);if(!G)return false;
                    Test.TestTrue(TEXT("Build footer remains visible outside scroll"),Inside(*G,*Body,2.));
                }
                Test.TestTrue(TEXT("Railgun stats are present in actual widget tree"),Fixture.Probes.Contains(TEXT("RailgunStats")));
                Test.TestTrue(TEXT("Railgun targeting help is present in actual widget tree"),Fixture.Probes.Contains(TEXT("RailgunRules")));
                if(bPlaced)Test.TestTrue(TEXT("Railgun upgrade remains available in scrolling details"),Fixture.Probes.Contains(TEXT("RailgunUpgrade")));
            }
        }
        return true;
    }
    IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMRailgunNativeDiscoveryTest,"BackyardMMO.UI.RailgunActualHostDiscoveryPlacementAndUpgrade",
        EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
    bool FBYMRailgunNativeDiscoveryTest::RunTest(const FString& Parameters)
    {
        if(!TestTrue(TEXT("Native Slate initialized"),FSlateApplication::IsInitialized()))return false;
        UBYMSettings* Settings=GetMutableDefault<UBYMSettings>();const int32 BeforeBots=Settings->RivalBotCount,BeforeCells=Settings->YardCells;
        const float BeforeProduction=Settings->ResourceProductionMultiplier,BeforeConstruction=Settings->ConstructionTimeMultiplier;
        Settings->RivalBotCount=0;Settings->YardCells=40;Settings->ResourceProductionMultiplier=0;Settings->ConstructionTimeMultiplier=.01f;
        ON_SCOPE_EXIT{Settings->RivalBotCount=BeforeBots;Settings->YardCells=BeforeCells;Settings->ResourceProductionMultiplier=BeforeProduction;Settings->ConstructionTimeMultiplier=BeforeConstruction;};
        FBYMSimulation Fresh;FString Error;const FString Owner=TEXT("railgun-native-owner"),Visitor=TEXT("railgun-native-visitor");
        if(!TestTrue(TEXT("Real host initializes"),Fresh.Initialize(nullptr,Error))||!TestTrue(TEXT("Owner account added"),Fresh.AddPlayer(Owner,TEXT("Builder"),Error))
            ||!TestTrue(TEXT("Visitor account added"),Fresh.AddPlayer(Visitor,TEXT("Visitor"),Error)))return false;
        const FName Name=MakeUniqueObjectName(GetTransientPackage(),UWorld::StaticClass(),TEXT("BYMRailgunNativeWorld"));
        UWorld* World=UWorld::CreateWorld(EWorldType::Editor,false,Name,GetTransientPackage(),true);if(!TestNotNull(TEXT("Create test controller world"),World))return false;
        ON_SCOPE_EXIT{World->DestroyWorld(false);if(World->IsRooted())World->RemoveFromRoot();};
        FActorSpawnParameters Spawn;Spawn.ObjectFlags=RF_Transient;
        ABYMPlayerController* Controller=World->SpawnActor<ABYMPlayerController>(ABYMPlayerController::StaticClass(),FTransform::Identity,Spawn);
        if(!TestNotNull(TEXT("Spawn real controller"),Controller))return false;Controller->bAuthenticated=true;Controller->ApplySnapshotForAutomation(Fresh.Snapshot(Owner,Owner));
        const auto Cards=BYMUIAutomation::BuildConstructionFixture(Controller->SnapshotJsonForAutomation(),3,0);if(!Geometry(*this,Cards,true))return false;
        const auto Locked=BYMUIAutomation::BuildRailgunFixture(Controller);if(!Geometry(*this,Locked,false))return false;
        TestFalse(TEXT("Fresh account cannot build a Railgun"),Locked.Probes.FindChecked(TEXT("BlueprintBuild"))->IsEnabled());
        TestTrue(TEXT("Locked card describes ground-only targeting"),Text(Read(Locked.ReadState()),TEXT("rules")).Contains(TEXT("cannot hit flying")));
        TestTrue(TEXT("Locked card shows original base damage"),Text(Read(Locked.ReadState()),TEXT("stats")).Contains(TEXT("400")));
        Locked.InvokePrimaryAction();TestTrue(TEXT("Locked action cannot enter placement"),Controller->PlacementMode.IsEmpty());
        const auto Save=Fresh.Serialize(),Owned=Yard(Save,Owner),Hall=Building(Owned,14);if(!TestTrue(TEXT("Real save contains Town Hall"),Hall.IsValid()))return false;
        Hall->SetNumberField(TEXT("level"),10);Hall->SetNumberField(TEXT("targetLevel"),10);Hall->SetNumberField(TEXT("hp"),1);
        for(const TCHAR* Resource:{TEXT("twigs"),TEXT("pebbles"),TEXT("putty"),TEXT("goo")})Child(Owned,TEXT("resources"))->SetNumberField(Resource,500000000);
        Child(Owned,TEXT("economy"))->SetArrayField(TEXT("mushrooms"),TArray<TSharedPtr<FJsonValue>>());
        FBYMSimulation Sim;if(!TestTrue(TEXT("Progressed host save loads"),Sim.Initialize(Save,Error))){AddError(Error);return false;}
        FString LastOperation,LastPayload,LastReply;int32 Commands=0;
        Controller->CommandDispatchForAutomation=[&](const FString& Operation,const FString& Payload)
        {++Commands;LastOperation=Operation;LastPayload=Payload;LastReply=Sim.Execute(Owner,Operation,Payload);};
        ON_SCOPE_EXIT{Controller->CommandDispatchForAutomation=nullptr;};
        auto Acknowledge=[&]()
        {const auto R=Read(LastReply);Controller->ClientCommandResult_Implementation(LastOperation,Flag(R,TEXT("ok")),Text(R,Flag(R,TEXT("ok"))?TEXT("message"):TEXT("error")));};
        Controller->ApplySnapshotForAutomation(Sim.Snapshot(Owner,Owner));const auto Blueprint=BYMUIAutomation::BuildRailgunFixture(Controller);
        TestTrue(TEXT("Ready Railgun enables actual Build"),Blueprint.Probes.FindChecked(TEXT("BlueprintBuild"))->IsEnabled());
        const double Before=Wallet(Sim,Owner);Blueprint.InvokePrimaryAction();Controller->PermitNextCommandForAutomation();Blueprint.InvokeTargetAction(FVector2D(1,1));
        TestEqual(TEXT("Actual board click dispatches construction"),LastOperation,FString(TEXT("build")));if(!TestTrue(TEXT("Host accepts actual native Railgun placement"),Flag(Read(LastReply),TEXT("ok")))){AddError(LastReply);return false;}
        TestEqual(TEXT("Native placement pays original Twigs price"),Wallet(Sim,Owner),Before-2000000.);Acknowledge();
        TestTrue(TEXT("Railgun keeps normal one-building placement behavior"),Controller->PlacementMode.IsEmpty());
        FinishWork(Sim,Owner);Controller->ApplySnapshotForAutomation(Sim.Snapshot(Owner,Owner));const auto Placed=BYMUIAutomation::BuildRailgunFixture(Controller,true);
        if(!Geometry(*this,Placed,false,true))return false;
        TestTrue(TEXT("Native details enable paid upgrade"),Placed.Probes.FindChecked(TEXT("RailgunUpgrade"))->IsEnabled());
        TestTrue(TEXT("Native details show next source damage"),Text(Read(Placed.ReadState()),TEXT("next")).Contains(TEXT("600")));
        const auto Current=Building(Child(Read(Controller->SnapshotJsonForAutomation()),TEXT("yard")),118);const double UpgradePrice=Number(Child(Current,TEXT("upgradeCosts")),TEXT("twigs"));
        const double BeforeUpgrade=Wallet(Sim,Owner);Controller->PermitNextCommandForAutomation();Placed.InvokePrimaryAction();
        TestEqual(TEXT("Native Upgrade dispatches ordinary host operation"),LastOperation,FString(TEXT("upgrade")));TestTrue(TEXT("Host accepts native paid upgrade"),Flag(Read(LastReply),TEXT("ok")));
        TestEqual(TEXT("Upgrade pays host-shown price exactly"),Wallet(Sim,Owner),BeforeUpgrade-UpgradePrice);
        TestFalse(TEXT("Upgrade replay cannot charge twice"),Flag(Read(Sim.Execute(Owner,LastOperation,LastPayload)),TEXT("ok")));Acknowledge();Placed.UpdateSnapshot(Sim.Snapshot(Owner,Owner));
        const int32 BeforeBusy=Commands;Controller->PermitNextCommandForAutomation();Placed.InvokePrimaryAction();TestEqual(TEXT("Busy upgrade is not resent by native action"),Commands,BeforeBusy);
        FinishWork(Sim,Owner);Placed.UpdateSnapshot(Sim.Snapshot(Owner,Owner));TestTrue(TEXT("Actual live next-level stats refresh"),Text(Read(Placed.ReadState()),TEXT("stats")).Contains(TEXT("600")));
        Controller->ApplySnapshotForAutomation(Sim.Snapshot(Visitor,Owner));const auto Visiting=BYMUIAutomation::BuildRailgunFixture(Controller,true);
        TestFalse(TEXT("Visitor cannot invoke owner's upgrade"),Flag(Read(Visiting.ReadState()),TEXT("canUpgrade")));TestFalse(TEXT("Visitor has no upgrade control"),Visiting.Probes.Contains(TEXT("RailgunUpgrade")));
        const int32 BeforeVisitor=Commands;Visiting.InvokePrimaryAction();TestEqual(TEXT("Visitor action sends no mutation"),Commands,BeforeVisitor);
        return true;
    }
}
#endif
