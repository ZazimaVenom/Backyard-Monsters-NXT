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

// These checks need a real Unreal Editor/Slate session. The portable discovery
// harness executes gameplay and input bodies separately, without claiming UI paint.
namespace BYMUILayoutTests
{
    using FGeometryMap=TMap<const SWidget*,FGeometry>;
    bool Ready(FAutomationTestBase&,const BYMUIAutomation::FFixture&);
    FGeometryMap Layout(const BYMUIAutomation::FFixture&,const FVector2D&,float,double&);
    const FGeometry* ProbeGeometry(FAutomationTestBase&,const BYMUIAutomation::FFixture&,const FGeometryMap&,const TCHAR*);
    bool Inside(const FGeometry&,const FGeometry&,double);
}
namespace BYMTrapUI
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
    double Wallet(FBYMSimulation& Sim,const FString& Owner,const TCHAR* Resource)
    {return Number(Child(Child(Read(Sim.Snapshot(Owner,Owner)),TEXT("home")),TEXT("resources")),Resource);}
    void Advance(FBYMSimulation& Sim,const FString& Owner)
    {double Now=Number(Read(Sim.Snapshot(Owner,Owner)),TEXT("now"));for(int32 I=0;I<20;++I){Now+=10.;Sim.Tick(Now,1.f);}}
    bool Geometry(FAutomationTestBase& Test,const BYMUIAutomation::FFixture& Fixture,bool bCards,bool bRecycle=false)
    {
        using namespace BYMUILayoutTests;if(!Ready(Test,Fixture))return false;
        for(float DPI:{1.f,1.5f,2.f})for(const FVector2D Viewport:{FVector2D(1920,1080),FVector2D(800,600),FVector2D(640,360),FVector2D(720,1280)})
        {
            double Time=0;const auto Bounds=Layout(Fixture,Viewport,DPI,Time);
            const auto Frame=ProbeGeometry(Test,Fixture,Bounds,TEXT("Frame")),Body=ProbeGeometry(Test,Fixture,Bounds,TEXT("Body"));
            if(!Frame||!Body)return false;
            if(bCards)
            {
                const auto Grid=ProbeGeometry(Test,Fixture,Bounds,TEXT("BuildGrid")),Pager=ProbeGeometry(Test,Fixture,Bounds,TEXT("BuildPager"));
                if(!Grid||!Pager)return false;Test.TestTrue(TEXT("Defensive pager fits the clipping body"),Inside(*Pager,*Body,2.));
                for(int32 Type:{24,117})
                {
                    const FString CardName=FString::Printf(TEXT("BuildCard%d"),Type),ArtName=FString::Printf(TEXT("BuildArt%d"),Type);
                    const auto Card=ProbeGeometry(Test,Fixture,Bounds,*CardName),Art=ProbeGeometry(Test,Fixture,Bounds,*ArtName);if(!Card||!Art)return false;
                    Test.TestTrue(TEXT("Both trap cards remain inside the original frame"),Inside(*Card,*Frame,2.));
                    Test.TestTrue(TEXT("Trap cards retain source 120x160 dimensions"),(FVector2D(Card->GetLocalSize())-FVector2D(120,160)).Size()<.01);
                    Test.TestTrue(TEXT("Original trap art remains inside its card"),Inside(*Art,*Card,1.));
                    const FVector2D Original=Fixture.Probes.FindChecked(FName(*ArtName))->GetDesiredSize();
                    const FVector2D Rendered=Art->LocalToAbsolute(Art->GetLocalSize())-Art->LocalToAbsolute(FVector2D::ZeroVector);
                    Test.TestTrue(TEXT("Original trap portrait aspect is preserved"),Original.Y>0&&Rendered.Y>0&&FMath::IsNearlyEqual(Original.X/Original.Y,Rendered.X/Rendered.Y,.001));
                    Test.TestTrue(TEXT("Locked trap cards remain inspectable"),Fixture.Probes.FindChecked(FName(*CardName))->IsEnabled());
                }
            }
            else
            {
                for(const TCHAR* Name:{bRecycle?TEXT("TrapRecycleScroll"):TEXT("BlueprintScroll"),bRecycle?TEXT("TrapRecycleActions"):TEXT("BlueprintActions"),bRecycle?TEXT("TrapRecycleConfirm"):TEXT("BlueprintBuild")})
                {
                    const auto G=ProbeGeometry(Test,Fixture,Bounds,Name);if(!G)return false;
                    Test.TestTrue(TEXT("Trap dialog footer/details remain inside clipping body"),Inside(*G,*Body,2.));
                    Test.TestTrue(TEXT("Trap dialog controls remain inside original frame"),Inside(*G,*Frame,2.));
                }
            }
        }
        return true;
    }
    IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMTrapNativeDiscoveryTest,"BackyardMMO.UI.TrapsActualHostDiscoveryPlacementAndRecycling",
        EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
    bool FBYMTrapNativeDiscoveryTest::RunTest(const FString& Parameters)
    {
        if(!TestTrue(TEXT("Native Slate initialized"),FSlateApplication::IsInitialized()))return false;
        UBYMSettings* Settings=GetMutableDefault<UBYMSettings>();const int32 BeforeBots=Settings->RivalBotCount,BeforeCells=Settings->YardCells;
        const float BeforeProduction=Settings->ResourceProductionMultiplier;Settings->RivalBotCount=0;Settings->YardCells=40;Settings->ResourceProductionMultiplier=0;
        ON_SCOPE_EXIT{Settings->RivalBotCount=BeforeBots;Settings->YardCells=BeforeCells;Settings->ResourceProductionMultiplier=BeforeProduction;};
        FBYMSimulation Fresh;FString Error;const FString Owner=TEXT("trap-native-owner"),Visitor=TEXT("trap-native-visitor");
        if(!TestTrue(TEXT("Real host initialized"),Fresh.Initialize(nullptr,Error))||!TestTrue(TEXT("Actual owner account added"),Fresh.AddPlayer(Owner,TEXT("Builder"),Error))
            ||!TestTrue(TEXT("Actual visitor added"),Fresh.AddPlayer(Visitor,TEXT("Visitor"),Error)))return false;
        const FName Name=MakeUniqueObjectName(GetTransientPackage(),UWorld::StaticClass(),TEXT("BYMTrapNativeWorld"));
        UWorld* World=UWorld::CreateWorld(EWorldType::Editor,false,Name,GetTransientPackage(),true);if(!TestNotNull(TEXT("Create test controller world"),World))return false;
        ON_SCOPE_EXIT{World->DestroyWorld(false);if(World->IsRooted())World->RemoveFromRoot();};
        FActorSpawnParameters Spawn;Spawn.ObjectFlags=RF_Transient;
        ABYMPlayerController* Controller=World->SpawnActor<ABYMPlayerController>(ABYMPlayerController::StaticClass(),FTransform::Identity,Spawn);
        if(!TestNotNull(TEXT("Spawn real controller"),Controller))return false;Controller->bAuthenticated=true;Controller->ApplySnapshotForAutomation(Fresh.Snapshot(Owner,Owner));
        const auto Cards=BYMUIAutomation::BuildConstructionFixture(Controller->SnapshotJsonForAutomation(),3,0);if(!Geometry(*this,Cards,true))return false;
        for(int32 Type:{24,117})
        {
            const auto Locked=BYMUIAutomation::BuildTrapFixture(Controller,Type);if(!Geometry(*this,Locked,false))return false;
            TestFalse(TEXT("Source Town Hall requirement disables Build for fresh account"),Locked.Probes.FindChecked(TEXT("BlueprintBuild"))->IsEnabled());
            TestTrue(TEXT("Locked player can read single-use trap behavior"),Text(Read(Locked.ReadState()),TEXT("rules")).Contains(TEXT("Single use")));
            Locked.InvokePrimaryAction();TestTrue(TEXT("Locked action cannot start placement"),Controller->PlacementMode.IsEmpty());
        }
        const auto Save=Fresh.Serialize(),Owned=Yard(Save,Owner),Hall=Building(Owned,14);if(!TestTrue(TEXT("Real fixture contains Town Hall"),Hall.IsValid()))return false;
        Hall->SetNumberField(TEXT("level"),4);Hall->SetNumberField(TEXT("targetLevel"),4);Hall->SetNumberField(TEXT("hp"),1);
        for(const TCHAR* Resource:{TEXT("twigs"),TEXT("pebbles"),TEXT("putty"),TEXT("goo")})Child(Owned,TEXT("resources"))->SetNumberField(Resource,100000);
        Child(Owned,TEXT("economy"))->SetArrayField(TEXT("mushrooms"),TArray<TSharedPtr<FJsonValue>>());
        FBYMSimulation Sim;if(!TestTrue(TEXT("Valid progressed owner save loads"),Sim.Initialize(Save,Error))){AddError(Error);return false;}
        FString LastOperation,LastPayload,LastReply;int32 Commands=0;
        Controller->CommandDispatchForAutomation=[&](const FString& Operation,const FString& Payload)
        {++Commands;LastOperation=Operation;LastPayload=Payload;LastReply=Sim.Execute(Owner,Operation,Payload);};
        ON_SCOPE_EXIT{Controller->CommandDispatchForAutomation=nullptr;};
        auto Acknowledge=[&]()
        {const auto R=Read(LastReply);Controller->ClientCommandResult_Implementation(LastOperation,Flag(R,TEXT("ok")),Text(R,Flag(R,TEXT("ok"))?TEXT("message"):TEXT("error")));};
        for(int32 Type:{24,117})
        {
            Controller->ApplySnapshotForAutomation(Sim.Snapshot(Owner,Owner));const auto Dialog=BYMUIAutomation::BuildTrapFixture(Controller,Type);
            TestTrue(TEXT("Progressed source gate enables actual Build action"),Dialog.Probes.FindChecked(TEXT("BlueprintBuild"))->IsEnabled());
            Dialog.InvokePrimaryAction();TestEqual(TEXT("Actual native Build enters normal placement"),Controller->PlacementMode,FString(TEXT("build")));
            const double Before=Wallet(Sim,Owner,TEXT("twigs"));Controller->PermitNextCommandForAutomation();Dialog.InvokeTargetAction(FVector2D(Type==24?1:3,1));
            TestEqual(TEXT("Actual board click dispatches build"),LastOperation,FString(TEXT("build")));TestTrue(TEXT("Host accepts actual placement payload"),Flag(Read(LastReply),TEXT("ok")));
            TestEqual(TEXT("Actual trap debit equals original source price"),Wallet(Sim,Owner,TEXT("twigs")),Before-(Type==24?1000.:50000.));
            Acknowledge();TestEqual(TEXT("Accepted trap retains repeat placement cursor"),Controller->PlacementMode,FString(TEXT("build")));
            Dialog.UpdateSnapshot(Sim.Snapshot(Owner,Owner));const int32 BeforeBusy=Commands;Controller->PermitNextCommandForAutomation();Dialog.InvokeTargetAction(FVector2D(5,1));
            TestEqual(TEXT("Current host availability prevents another premature command"),Commands,BeforeBusy);
            if(Type==24)TestEqual(TEXT("Temporary worker use retains the affordable trap cursor"),Controller->PlacementMode,FString(TEXT("build")));
            else TestTrue(TEXT("Insufficient funds for another Heavy Trap end repeated placement"),Controller->PlacementMode.IsEmpty());
            TestFalse(TEXT("Visitor never receives concealed construction"),Building(Child(Read(Sim.Snapshot(Visitor,Owner)),TEXT("yard")),Type).IsValid());
            Advance(Sim,Owner);Dialog.UpdateSnapshot(Sim.Snapshot(Owner,Owner));const auto Placed=BYMUIAutomation::BuildTrapFixture(Controller,Type,true);
            TestTrue(TEXT("Owner sees armed status"),Text(Read(Placed.ReadState()),TEXT("status")).Contains(TEXT("Armed")));
            TestTrue(TEXT("Completed trap retains owner move action"),Placed.Probes.FindChecked(TEXT("TrapMove"))->IsEnabled());
            TestTrue(TEXT("Completed trap exposes quote-bound recycle action"),Placed.Probes.FindChecked(TEXT("TrapRecycle"))->IsEnabled());
            Controller->CancelPlacement();Acknowledge();TestTrue(TEXT("Delayed successful acknowledgment never resurrects cancelled cursor"),Controller->PlacementMode.IsEmpty());
        }
        Controller->ApplySnapshotForAutomation(Sim.Snapshot(Owner,Owner));const auto Recycle=BYMUIAutomation::BuildTrapFixture(Controller,24,true,true);
        if(!Geometry(*this,Recycle,false,true))return false;
        TestTrue(TEXT("Recycle confirmation displays authoritative refund"),Text(Read(Recycle.ReadState()),TEXT("refund")).Contains(TEXT("50%")));
        const double BeforeRecycle=Wallet(Sim,Owner,TEXT("twigs"));Recycle.InvokeCancelAction();TestEqual(TEXT("Back keeps the building selected"),Text(Read(Recycle.ReadState()),TEXT("popup")),FString(TEXT("Building")));
        TestEqual(TEXT("Opening/backing out of recycle spends nothing"),Wallet(Sim,Owner,TEXT("twigs")),BeforeRecycle);
        const auto Confirm=BYMUIAutomation::BuildTrapFixture(Controller,24,true,true);Controller->PermitNextCommandForAutomation();Confirm.InvokePrimaryAction();
        TestEqual(TEXT("Actual native confirmation uses dedicated trap command"),LastOperation,FString(TEXT("recycleTrap")));TestTrue(TEXT("Host accepts exact actual refund quote"),Flag(Read(LastReply),TEXT("ok")));
        const auto Quote=Child(Read(LastPayload),TEXT("expectedRefund"));TestEqual(TEXT("Refund matches the shown quote exactly"),Wallet(Sim,Owner,TEXT("twigs")),BeforeRecycle+Number(Quote,TEXT("twigs")));
        TestFalse(TEXT("Replay cannot refund removed trap twice"),Flag(Read(Sim.Execute(Owner,LastOperation,LastPayload)),TEXT("ok")));Acknowledge();
        TestFalse(TEXT("Other trap remains concealed"),Building(Child(Read(Sim.Snapshot(Visitor,Owner)),TEXT("yard")),117).IsValid());
        return true;
    }
}
#endif
