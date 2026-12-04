#include "BYMUILayoutTestFixture.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "BYMPlayerController.h"
#include "BYMCatapultRules.h"
#include "../../../BackyardMMO/Private/Tests/BYMCatapultTestFixture.h"
#include "Engine/World.h"
#include "Framework/Application/SlateApplication.h"
#include "Layout/Geometry.h"
#include "Misc/ScopeExit.h"
#include "UObject/Package.h"
#include "UObject/UObjectGlobals.h"
#include "Widgets/SWidget.h"
#include "Widgets/Text/STextBlock.h"

namespace BYMUILayoutTests
{
    using FGeometryMap=TMap<const SWidget*,FGeometry>;
    bool Ready(FAutomationTestBase&,const BYMUIAutomation::FFixture&);
    FGeometryMap Layout(const BYMUIAutomation::FFixture&,const FVector2D&,float,double&);
    const FGeometry* ProbeGeometry(FAutomationTestBase&,const BYMUIAutomation::FFixture&,const FGeometryMap&,const TCHAR*);
    bool Inside(const FGeometry&,const FGeometry&,double);
}
namespace BYMCatapultUI
{
    using namespace BYMCatapultTests;
    bool Geometry(FAutomationTestBase& Test,const BYMUIAutomation::FFixture& Fixture)
    {
        using namespace BYMUILayoutTests;
        if(!Ready(Test,Fixture))return false;
        for(float DPI:{1.f,1.5f,2.f})for(const FVector2D Viewport:{FVector2D(1920,1080),FVector2D(800,600),FVector2D(640,360),FVector2D(720,1280)})
        {
            double Time=0;const auto Bounds=Layout(Fixture,Viewport,DPI,Time);
            const auto Frame=ProbeGeometry(Test,Fixture,Bounds,TEXT("Frame")),Body=ProbeGeometry(Test,Fixture,Bounds,TEXT("Body"));
            const auto Panel=ProbeGeometry(Test,Fixture,Bounds,TEXT("CatapultOriginalPanel"));if(!Frame||!Body||!Panel)return false;
            for(const TCHAR* Name:{TEXT("CatapultOriginalPanel"),TEXT("CatapultDetails"),TEXT("CatapultStatus")})
            {
                const auto G=ProbeGeometry(Test,Fixture,Bounds,Name);if(!G)return false;
                Test.TestTrue(TEXT("Catapult control fits the clipping body: ")+FString(Name),Inside(*G,*Body,2.));
                Test.TestTrue(TEXT("Catapult control fits the original frame: ")+FString(Name),Inside(*G,*Frame,2.));
            }
            for(int32 Index=0;Index<BYMCatapultRules::AmmoCount;++Index)
            {
                const FString Id=BYMCatapultRules::All()[Index].Id;
                const auto Card=ProbeGeometry(Test,Fixture,Bounds,*(TEXT("CatapultItem_")+Id));
                const auto Art=ProbeGeometry(Test,Fixture,Bounds,*(TEXT("CatapultArt_")+Id));if(!Card||!Art)return false;
                Test.TestTrue(TEXT("Every original ammunition card fits its original popup"),Inside(*Card,*Panel,1.));
                Test.TestTrue(TEXT("Source ammunition remains 60 by 60"),FMath::IsNearlyEqual(static_cast<double>(Card->GetLocalSize().X),60.,.01)&&FMath::IsNearlyEqual(static_cast<double>(Card->GetLocalSize().Y),60.,.01));
                Test.TestTrue(TEXT("Original ammunition portrait keeps its square aspect"),FMath::IsNearlyEqual(static_cast<double>(Art->GetLocalSize().X/Art->GetLocalSize().Y),1.,.001));
            }
            const auto Small=ProbeGeometry(Test,Fixture,Bounds,TEXT("CatapultItem_pb0")),Huge=ProbeGeometry(Test,Fixture,Bounds,TEXT("CatapultItem_pb3"));
            if(!Small||!Huge)return false;
            Test.TestTrue(TEXT("Original ammunition order is right to left"),Small->LocalToAbsolute(FVector2D::ZeroVector).X>Huge->LocalToAbsolute(FVector2D::ZeroVector).X);
        }
        return true;
    }

    IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMCatapultNativeInputTest,"BackyardMMO.UI.CatapultActualHostSelectionAndFractionalTarget",
        EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
    bool FBYMCatapultNativeInputTest::RunTest(const FString& Parameters)
    {
        if(!TestTrue(TEXT("Native Slate is initialized"),FSlateApplication::IsInitialized()))return false;
        BYMCatapultTests::FSettingsGuard Settings;
        FBYMSimulation Simulation;if(!StartBattle(*this,Simulation))return false;
        const FName Name=MakeUniqueObjectName(GetTransientPackage(),UWorld::StaticClass(),TEXT("BYMCatapultNativeWorld"));
        UWorld* World=UWorld::CreateWorld(EWorldType::Editor,false,Name,GetTransientPackage(),true);
        if(!TestNotNull(TEXT("Create native Catapult controller world"),World))return false;
        ON_SCOPE_EXIT{World->DestroyWorld(false);if(World->IsRooted())World->RemoveFromRoot();};
        FActorSpawnParameters Spawn;Spawn.ObjectFlags=RF_Transient;
        ABYMPlayerController* Controller=World->SpawnActor<ABYMPlayerController>(ABYMPlayerController::StaticClass(),FTransform::Identity,Spawn);
        if(!TestNotNull(TEXT("Spawn real player controller"),Controller))return false;
        Controller->bAuthenticated=true;Controller->ApplySnapshotForAutomation(Simulation.Snapshot(Owner,Other));
        const auto Dialog=BYMUIAutomation::BuildCatapultFixture(Controller);
        if(!Geometry(*this,Dialog))return false;
        TestEqual(TEXT("All eleven original ammunition choices are exposed"),Number(Decode(Dialog.ReadState()),TEXT("offerCount")),11.);
        for(int32 Index=0;Index<BYMCatapultRules::AmmoCount;++Index)
        {
            const FString Id=BYMCatapultRules::All()[Index].Id;
            TestTrue(TEXT("Funded level-four host enables ammunition: ")+Id,Dialog.Probes.FindChecked(FName(*(TEXT("CatapultItem_")+Id)))->IsEnabled());
            const auto Label=StaticCastSharedPtr<STextBlock>(Dialog.Probes.FindChecked(FName(*(TEXT("CatapultName_")+Id))));
            TestFalse(TEXT("Every original Small/Medium/Large/Huge label exists"),Label->GetText().IsEmpty());
        }
        const auto Entry=BYMUIAutomation::BuildCatapultFixture(Controller,TEXT("Entry"));
        if(!BYMUILayoutTests::Ready(*this,Entry))return false;Entry.InvokePrimaryAction();
        TestEqual(TEXT("Actual invasion tray opens Catapult selector"),String(Decode(Entry.ReadState()),TEXT("popup")),FString(TEXT("Catapult")));
        FString LastOperation,LastPayload,LastReply;int32 Commands=0;
        Controller->CommandDispatchForAutomation=[&](const FString& Op,const FString& Payload)
        {++Commands;LastOperation=Op;LastPayload=Payload;LastReply=Simulation.Execute(Owner,Op,Payload);};
        auto Acknowledge=[&]()
        {const auto Result=Decode(LastReply);Controller->ClientCommandResult_Implementation(LastOperation,Flag(Result,TEXT("ok")),String(Result,Flag(Result,TEXT("ok"))?TEXT("message"):TEXT("error")));};
        const FString BeforeArm=Simulation.Snapshot(Owner,Other);const double TwigsBefore=Wallet(Simulation,TEXT("twigs"));
        Controller->PermitNextCommandForAutomation();Dialog.InvokePrimaryAction();
        TestEqual(TEXT("Actual native choice emits actual controller arm command"),LastOperation,FString(TEXT("catapultArm")));
        TestTrue(TEXT("The host accepts that exact native payload"),Accepted(LastReply));
        TestEqual(TEXT("Selecting ammunition spends nothing"),Wallet(Simulation,TEXT("twigs")),TwigsBefore);
        TestFalse(TEXT("Clicking ammunition alone cannot enter targeting"),Controller->IsCatapultTargeting());
        Dialog.UpdateSnapshot(BeforeArm);Acknowledge();
        TestFalse(TEXT("Reliable success plus stale unarmed snapshot cannot enter targeting"),Controller->IsCatapultTargeting());
        Dialog.UpdateSnapshot(Simulation.Snapshot(Owner,Other));
        TestTrue(TEXT("Fresh matching host arm enters actual target mode"),Controller->IsCatapultTargeting());
        TestFalse(TEXT("Original one-second guard blocks early target click"),Controller->CanTargetCatapult(FVector2D(42.125,42.375)));
        const int32 BeforeEarlyClick=Commands;Dialog.InvokeTargetAction(FVector2D(42.125,42.375));
        TestEqual(TEXT("Early target click sends no fire command"),Commands,BeforeEarlyClick);
        Advance(Simulation,1.1);
        Dialog.UpdateSnapshot(Simulation.Snapshot(Owner,Other));Controller->PermitNextCommandForAutomation();
        TestTrue(TEXT("Shared source admission admits fractional building target"),Controller->CanTargetCatapult(FVector2D(42.125,42.375)));
        TestFalse(TEXT("Target outside actual yard is invalid"),Controller->CanTargetCatapult(FVector2D(-100,-100)));
        Dialog.InvokeTargetAction(FVector2D(42.125,42.375));
        TestEqual(TEXT("Actual terrain click emits host fire command"),LastOperation,FString(TEXT("catapultFire")));
        TestEqual(TEXT("Native target X retains fractional precision"),Number(Decode(LastPayload),TEXT("x")),42.125);
        TestEqual(TEXT("Native target Y retains fractional precision"),Number(Decode(LastPayload),TEXT("y")),42.375);
        TestTrue(TEXT("Actual host accepts selected fractional target"),Accepted(LastReply));
        TestEqual(TEXT("Only firing charges selected resource"),Wallet(Simulation,TEXT("twigs")),TwigsBefore-10000.);
        const FString Replay=LastPayload;Acknowledge();Dialog.UpdateSnapshot(Simulation.Snapshot(Owner,Other));
        TestFalse(TEXT("Successful fire clears targeting"),Controller->IsCatapultTargeting());
        TestFalse(TEXT("Host rejects replay of the exact fired command"),Accepted(Simulation.Execute(Owner,TEXT("catapultFire"),Replay)));
        const auto After=BYMUIAutomation::BuildCatapultFixture(Controller);
        for(const TCHAR* Id:{TEXT("tw0"),TEXT("tw1"),TEXT("tw2")})
        {
            TestFalse(TEXT("Using one Twig consumes the complete Twig family"),After.Probes.FindChecked(FName(*(FString(TEXT("CatapultItem_"))+Id)))->IsEnabled());
            TestTrue(TEXT("Used card keeps an enabled explanatory tooltip wrapper"),After.Probes.FindChecked(FName(*(FString(TEXT("CatapultTooltip_"))+Id)))->IsEnabled());
        }
        TestTrue(TEXT("Unused Pebble remains available"),After.Probes.FindChecked(FName(TEXT("CatapultItem_pb0")))->IsEnabled());
        const auto Cancelled=BYMUIAutomation::BuildCatapultFixture(Controller,TEXT("Dialog"),TEXT("pb0"));
        const double PebblesBefore=Wallet(Simulation,TEXT("pebbles"));Controller->PermitNextCommandForAutomation();Cancelled.InvokePrimaryAction();
        TestTrue(TEXT("Host arms Pebble choice"),Accepted(LastReply));
        const FString StalePebbleArm=Simulation.Snapshot(Owner,Other);
        Cancelled.InvokeCancelAction();Acknowledge();Controller->PermitNextCommandForAutomation();
        Cancelled.UpdateSnapshot(Simulation.Snapshot(Owner,Other));
        TestFalse(TEXT("ESC before arm snapshot cannot resurrect target mode"),Controller->IsCatapultTargeting());
        TestEqual(TEXT("Cancelled pending selection emits identity-bound cancel"),LastOperation,FString(TEXT("catapultCancel")));
        TestTrue(TEXT("Host accepts cancellation"),Accepted(LastReply));Acknowledge();Cancelled.UpdateSnapshot(Simulation.Snapshot(Owner,Other));
        TestEqual(TEXT("Cancelling spends no Pebbles"),Wallet(Simulation,TEXT("pebbles")),PebblesBefore);
        TestFalse(TEXT("Cancelling does not use the resource family"),Flag(Offer(Simulation,TEXT("pb0")),TEXT("used")));
        Controller->PermitNextCommandForAutomation();const auto Again=BYMUIAutomation::BuildCatapultFixture(Controller,TEXT("Dialog"),TEXT("pb0"));Again.InvokePrimaryAction();
        Acknowledge();Again.UpdateSnapshot(StalePebbleArm);
        TestFalse(TEXT("Delayed previous same-item arm never revives a cancelled identity"),Controller->IsCatapultTargeting());
        Again.UpdateSnapshot(Simulation.Snapshot(Owner,Other));
        TestTrue(TEXT("Cancelled ammunition can be armed again"),Controller->IsCatapultTargeting());
        Controller->ReturnHome();TestFalse(TEXT("One Home action clears local Catapult targeting"),Controller->IsCatapultTargeting());
        Controller->PermitNextCommandForAutomation();Controller->FlushCatapultForAutomation();
        TestEqual(TEXT("Home sends retreat directly, without consuming its slot on cancel"),LastOperation,FString(TEXT("retreat")));
        TestTrue(TEXT("Host accepts the one-click return"),Accepted(LastReply));Acknowledge();Again.UpdateSnapshot(Simulation.Snapshot(Owner,Owner));
        TestFalse(TEXT("Finished battle cannot retain any Catapult selection"),Controller->HasCatapultSelection());
        Controller->CommandDispatchForAutomation=nullptr;
        // Source levels and host reasons flow through the same native selector.
        FBYMSimulation Locked;if(!StartBattle(*this,Locked,1))return false;
        Controller->ApplySnapshotForAutomation(Locked.Snapshot(Owner,Other));
        const auto LockedUI=BYMUIAutomation::BuildCatapultFixture(Controller,TEXT("Dialog"),TEXT("pb0"));
        if(!Geometry(*this,LockedUI))return false;
        TestFalse(TEXT("Level-one Catapult cannot arm Pebbles"),LockedUI.Probes.FindChecked(FName(TEXT("CatapultItem_pb0")))->IsEnabled());
        TestTrue(TEXT("Locked details display the authoritative explanation"),String(Decode(LockedUI.ReadState()),TEXT("description")).Contains(String(Offer(Locked,TEXT("pb0")),TEXT("reason"))));
        const auto Putty=BYMUIAutomation::BuildCatapultFixture(Controller,TEXT("Dialog"),TEXT("pu0"));
        TestTrue(TEXT("Putty native description reflects actual 20 percent damage reduction"),String(Decode(Putty.ReadState()),TEXT("description")).Contains(TEXT("20% damage reduction")));
        FBYMSimulation Poor;const auto PoorSave=Base(*this,4);if(!PoorSave)return false;
        Child(Yard(PoorSave,Owner),TEXT("resources"))->SetNumberField(TEXT("pebbles"),9999);
        if(!Load(*this,Poor,PoorSave)||!TestTrue(TEXT("Fund-limited host begins an actual invasion"),Accepted(Poor.Execute(Owner,TEXT("invade"),TEXT("{\"target\":\"lab-defender\"}")))))return false;
        Controller->ApplySnapshotForAutomation(Poor.Snapshot(Owner,Other));
        const auto Unaffordable=BYMUIAutomation::BuildCatapultFixture(Controller,TEXT("Dialog"),TEXT("pb0"));
        TestFalse(TEXT("Host wallet below price disables the native ammunition choice"),Unaffordable.Probes.FindChecked(FName(TEXT("CatapultItem_pb0")))->IsEnabled());
        TestTrue(TEXT("Unaffordable choice explains the host resource shortage"),String(Decode(Unaffordable.ReadState()),TEXT("description")).Contains(String(Offer(Poor,TEXT("pb0")),TEXT("reason"))));
        Controller->ApplySnapshotForAutomation(Simulation.Snapshot(Owner,Owner));
        const auto BuildingDetails=BYMUIAutomation::BuildCatapultFixture(Controller,TEXT("Building"));
        TestTrue(TEXT("Home Catapult retains ordinary four-level building upgrade control"),BuildingDetails.Probes.Contains(FName(TEXT("CatapultBuildingUpgrade"))));
        return true;
    }
}
#endif
