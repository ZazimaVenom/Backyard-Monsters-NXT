#include "BYMUILayoutTestFixture.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "BYMPlayerController.h"
#include "Engine/World.h"
#include "Framework/Application/SlateApplication.h"
#include "Layout/Geometry.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "UObject/Package.h"
#include "UObject/UObjectGlobals.h"
#include "Widgets/SWidget.h"
#include "../../../BackyardMMO/Private/Tests/BYMChaosTestFixture.h"

namespace BYMUILayoutTests
{
    using FGeometryMap=TMap<const SWidget*,FGeometry>;
    bool Ready(FAutomationTestBase&,const BYMUIAutomation::FFixture&);
    FGeometryMap Layout(const BYMUIAutomation::FFixture&,const FVector2D&,float,double&);
    const FGeometry* ProbeGeometry(FAutomationTestBase&,const BYMUIAutomation::FFixture&,const FGeometryMap&,const TCHAR*);
    bool Inside(const FGeometry&,const FGeometry&,double);
}
namespace BYMChaosUI
{
    using namespace BYMChaosTests;
    bool Contained(FAutomationTestBase& Test,const BYMUIAutomation::FFixture& Fixture,const TArray<FString>& Names)
    {
        using namespace BYMUILayoutTests;
        if(!Ready(Test,Fixture))return false;
        for(float DPI:{1.f,1.5f,2.f})for(const FVector2D Size:{FVector2D(1920,1080),FVector2D(800,600),FVector2D(640,360),FVector2D(720,1280)})
        {
            double Clock=0;const auto Geometry=Layout(Fixture,Size,DPI,Clock);
            const auto Body=ProbeGeometry(Test,Fixture,Geometry,TEXT("Body"));if(!Body)return false;
            for(const auto& Name:Names)
            {const auto Probe=ProbeGeometry(Test,Fixture,Geometry,*Name);if(!Probe)return false;Test.TestTrue(Name+TEXT(" remains inside the clipped dialog body"),Inside(*Probe,*Body,2.));}
        }
        return true;
    }
    IMPLEMENT_SIMPLE_AUTOMATION_TEST(FChaosNativeUI,"BackyardMMO.UI.ChaosOriginalTabsQuotesAndInfernoNavigation",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
    bool FChaosNativeUI::RunTest(const FString& Parameters)
    {
        if(!TestTrue(TEXT("Slate is initialized"),FSlateApplication::IsInitialized()))return false;
        FSettingsGuard Guard;const auto Save=Fixture(*this);FBYMSimulation Host;if(!Save||!Load(*this,Host,Save))return false;
        const FName Name=MakeUniqueObjectName(GetTransientPackage(),UWorld::StaticClass(),TEXT("BYMChaosUIWorld"));
        UWorld* World=UWorld::CreateWorld(EWorldType::Editor,false,Name,GetTransientPackage(),true);
        if(!TestNotNull(TEXT("Native presentation world exists"),World))return false;
        ON_SCOPE_EXIT{World->DestroyWorld(false);if(World->IsRooted())World->RemoveFromRoot();};
        FActorSpawnParameters Spawn;Spawn.ObjectFlags=RF_Transient;
        auto Controller=World->SpawnActor<ABYMPlayerController>(ABYMPlayerController::StaticClass(),FTransform::Identity,Spawn);
        if(!TestNotNull(TEXT("Real controller enriches the source assets"),Controller))return false;
        auto Enriched=[&](){return Controller->EnrichSnapshotForAutomation(Host.Snapshot(Owner,Owner));};
        for(const TCHAR* Tab:{TEXT("Factory"),TEXT("Lab")})
        {
            const auto UI=BYMUIAutomation::BuildChaosFixture(Enriched(),FName(Tab));
            if(!Contained(*this,UI,{TEXT("ChaosLabTab"),TEXT("ChaosFactoryTab"),TEXT("ChaosContent"),TEXT("ChaosActions")}))return false;
            for(const TCHAR* Type:{TEXT("decoy"),TEXT("jars"),TEXT("vacuum")})
                TestTrue(TEXT("Original weapon row exists: ")+FString(Type),UI.Probes.Contains(FName(*(TEXT("ChaosWeapon_")+FString(Type)))));
        }
        const FString Before=Enriched();const auto Research=BYMUIAutomation::BuildChaosFixture(Before,TEXT("chaosResearch"));
        if(!Contained(*this,Research,{TEXT("ChaosConfirmActions")}))return false;
        TestTrue(TEXT("Current native research quote is usable"),Flag(Decode(Research.ReadState()),TEXT("quoteCurrent")));
        auto Stale=Decode(Before);const auto State=Child(Child(Stale,TEXT("home")),TEXT("chaos"));State->SetNumberField(TEXT("revision"),Num(State,TEXT("revision"))+1);
        Research.UpdateSnapshot(Encode(Stale));Research.InvokePrimaryAction();
        TestTrue(TEXT("Changed host revision cannot submit a stale purchase"),Research.ObservedAction->IsEmpty());
        Research.UpdateSnapshot(Before);Research.InvokePrimaryAction();
        if(!TestTrue(TEXT("Native confirmation dispatches research"),Research.ObservedAction->StartsWith(TEXT("chaosResearch:"))))return false;
        TestTrue(TEXT("Actual host accepts native research payload"),Accepted(Host.Execute(Owner,TEXT("chaosResearch"),Research.ObservedAction->Mid(14))));
        const auto Cavern=BYMUIAutomation::BuildInfernoFixture(Enriched());
        if(!Contained(*this,Cavern,{TEXT("InfernoContent"),TEXT("InfernoActions"),TEXT("InfernoEnter"),TEXT("InfernoReturn")}))return false;
        return true;
    }
}
#endif
