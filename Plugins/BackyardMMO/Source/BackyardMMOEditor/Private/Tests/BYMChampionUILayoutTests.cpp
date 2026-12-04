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
#include "Widgets/Text/STextBlock.h"
#include "../../../BackyardMMO/Private/Tests/BYMChampionTestFixture.h"

namespace BYMUILayoutTests
{
    using FGeometryMap=TMap<const SWidget*,FGeometry>;
    bool Ready(FAutomationTestBase&,const BYMUIAutomation::FFixture&);
    FGeometryMap Layout(const BYMUIAutomation::FFixture&,const FVector2D&,float,double&);
    const FGeometry* ProbeGeometry(FAutomationTestBase&,const BYMUIAutomation::FFixture&,const FGeometryMap&,const TCHAR*);
    bool Inside(const FGeometry&,const FGeometry&,double);
}

namespace BYMChampionUI
{
    using namespace BYMChampionTests;
    bool Geometry(FAutomationTestBase& Test,const BYMUIAutomation::FFixture& Fixture,bool Confirm)
    {
        using namespace BYMUILayoutTests;
        for(float DPI:{1.f,1.5f,2.f})for(const FVector2D Viewport:{FVector2D(1920,1080),FVector2D(800,600),FVector2D(640,360),FVector2D(720,1280)})
        {
            double Time=0.;const auto Arranged=Layout(Fixture,Viewport,DPI,Time);
            const auto Frame=ProbeGeometry(Test,Fixture,Arranged,TEXT("Frame")),Body=ProbeGeometry(Test,Fixture,Arranged,TEXT("Body"));
            if(!Frame||!Body)return false;
            const TArray<FString> Names=Confirm?TArray<FString>{TEXT("ChampionScroll"),TEXT("ChampionFooter"),TEXT("ChampionBack"),TEXT("ChampionConfirm")}
                :TArray<FString>{TEXT("ChampionScroll"),TEXT("ChampionFooter"),TEXT("ChampionBuilding"),TEXT("ChampionDone"),TEXT("ChampionTab_0"),TEXT("ChampionTab_1"),TEXT("ChampionTab_2"),TEXT("ChampionTab_3")};
            for(const FString& Name:Names)
            {
                const auto G=ProbeGeometry(Test,Fixture,Arranged,*Name);if(!G)return false;
                Test.TestTrue(Name+TEXT(" stays inside the real clipped body at this viewport and DPI"),Inside(*G,*Body,2.));
                Test.TestTrue(Name+TEXT(" stays inside the original artwork frame"),Inside(*G,*Frame,2.));
            }
        }
        return true;
    }
    IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMChampionNativeUI,"BackyardMMO.UI.ChampionOriginalLifecycleAndConsent",
        EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
    bool FBYMChampionNativeUI::RunTest(const FString& Parameters)
    {
        using namespace BYMUILayoutTests;
        if(!TestTrue(TEXT("Slate is initialized"),FSlateApplication::IsInitialized()))return false;
        BYMChampionTests::FSettingsGuard Guard;const auto Save=Homes(*this);FBYMSimulation Simulation;
        if(!Save||!BYMChampionTests::Load(*this,Simulation,Save))return false;
        const FName WorldName=MakeUniqueObjectName(GetTransientPackage(),UWorld::StaticClass(),TEXT("BYMChampionUIWorld"));
        UWorld* World=UWorld::CreateWorld(EWorldType::Editor,false,WorldName,GetTransientPackage(),true);
        if(!TestNotNull(TEXT("Native UI enrichment world exists"),World))return false;
        ON_SCOPE_EXIT{World->DestroyWorld(false);if(World->IsRooted())World->RemoveFromRoot();};
        FActorSpawnParameters Spawn;Spawn.ObjectFlags=RF_Transient;
        ABYMPlayerController* Controller=World->SpawnActor<ABYMPlayerController>(ABYMPlayerController::StaticClass(),FTransform::Identity,Spawn);
        if(!TestNotNull(TEXT("Real controller supplies locally enriched champion artwork"),Controller))return false;
        auto Enriched=[&](){return Controller->EnrichSnapshotForAutomation(Simulation.Snapshot(Owner,Owner));};
        auto Invoke=[&](const BYMUIAutomation::FFixture& Fixture,const FString& Operation)
        {
            Fixture.InvokePrimaryAction();if(!TestTrue(TEXT("Native action sends ")+Operation,Fixture.ObservedAction&&Fixture.ObservedAction->StartsWith(Operation+TEXT(":"))))return false;
            const FString Reply=Simulation.Execute(Owner,Operation,Fixture.ObservedAction->Mid(Operation.Len()+1));
            return TestTrue(TEXT("Real host accepts native champion payload: ")+Reply,Accepted(Reply));
        };
        const auto Choices=BYMUIAutomation::BuildChampionFixture(Enriched(),TEXT("Choices"));
        if(!Ready(*this,Choices)||!Geometry(*this,Choices,false))return false;
        TestEqual(TEXT("All five original species are inspectable"),Number(Decode(Choices.ReadState()),TEXT("choiceCount")),5.);
        for(const TCHAR* Type:{TEXT("G1"),TEXT("G2"),TEXT("G3"),TEXT("G4"),TEXT("G5")})
            TestTrue(TEXT("Native choice exists: ")+FString(Type),Choices.Probes.Contains(FName(*(TEXT("ChampionChoice_")+FString(Type)))));
        for(const TCHAR* Type:{TEXT("G4"),TEXT("G5")})
            TestFalse(TEXT("Original event species cannot be raised through ordinary Cage UI"),Choices.Probes.FindChecked(FName(*(TEXT("ChampionAction_raise_")+FString(Type))))->IsEnabled());
        const auto RaiseUI=BYMUIAutomation::BuildChampionFixture(Enriched(),TEXT("raise"),TEXT("G1"));
        if(!Ready(*this,RaiseUI)||!Geometry(*this,RaiseUI,true)||!Invoke(RaiseUI,TEXT("championRaise")))return false;
        for(const TCHAR* Page:{TEXT("Stats"),TEXT("Evolution"),TEXT("Chamber")})
        {
            const auto Fixture=BYMUIAutomation::BuildChampionFixture(Enriched(),Page);
            if(!Ready(*this,Fixture)||!Geometry(*this,Fixture,false))return false;
        }
        const FString Id=String(Active(Simulation),TEXT("id"));
        const FString Before=Enriched();const auto Stale=BYMUIAutomation::BuildChampionFixture(Before,TEXT("evolve"),Id);
        TestTrue(TEXT("A real host evolution quote can be reviewed"),Flag(Decode(Stale.ReadState()),TEXT("quoteCurrent")));
        auto Changed=Decode(Before);const auto State=Child(Changed,TEXT("champions"));State->SetNumberField(TEXT("revision"),Number(State,TEXT("revision"))+1);
        Stale.UpdateSnapshot(Encode(Changed));TestFalse(TEXT("Native confirm disables stale revision"),Stale.Probes.FindChecked(FName(TEXT("ChampionConfirm")))->IsEnabled());
        Stale.InvokePrimaryAction();TestTrue(TEXT("Stale consent never sends a replacement operation"),Stale.ObservedAction->IsEmpty());
        Stale.UpdateSnapshot(Before);Stale.InvokeCancelAction();TestFalse(TEXT("Back clears the quote"),Flag(Decode(Stale.ReadState()),TEXT("quoteCurrent")));
        TestTrue(TEXT("Back spends nothing"),Stale.ObservedAction->IsEmpty());
        Until(Simulation,Number(Active(Simulation),TEXT("feedReadyAt"))+1.);
        const auto Feed=BYMUIAutomation::BuildChampionFixture(Enriched(),TEXT("feed"),Id);
        if(!Ready(*this,Feed)||!Geometry(*this,Feed,true)||!Invoke(Feed,TEXT("championFeed")))return false;
        const auto Rename=BYMUIAutomation::BuildChampionFixture(Enriched(),TEXT("rename"),Id);
        if(!Ready(*this,Rename)||!Geometry(*this,Rename,true))return false;
        Rename.InvokeTextAction(TEXT("1234567890123"));TestFalse(TEXT("Thirteen characters disable native name confirmation"),Rename.Probes.FindChecked(FName(TEXT("ChampionConfirm")))->IsEnabled());
        Rename.InvokePrimaryAction();TestTrue(TEXT("Invalid rename emits no command"),Rename.ObservedAction->IsEmpty());
        Rename.InvokeTextAction(FString());TestTrue(TEXT("Blank name restores the original species name"),Rename.Probes.FindChecked(FName(TEXT("ChampionConfirm")))->IsEnabled());
        Rename.InvokeTextAction(TEXT("My champion"));Rename.UpdateSnapshot(Enriched());
        TestEqual(TEXT("Ordinary host snapshot preserves unfinished rename draft"),String(Decode(Rename.ReadState()),TEXT("draft")),FString(TEXT("My champion")));
        if(!Invoke(Rename,TEXT("championRename")))return false;
        TestEqual(TEXT("Name belongs to the server champion record"),String(Active(Simulation),TEXT("name")),FString(TEXT("My champion")));
        const auto Freeze=BYMUIAutomation::BuildChampionFixture(Enriched(),TEXT("freeze"),Id);
        if(!Ready(*this,Freeze)||!Invoke(Freeze,TEXT("championFreeze")))return false;
        const auto Chamber=BYMUIAutomation::BuildChampionFixture(Enriched(),TEXT("Chamber"));
        if(!Ready(*this,Chamber)||!Geometry(*this,Chamber,false))return false;
        TestEqual(TEXT("Frozen champion appears in native Chamber roster"),Number(Decode(Chamber.ReadState()),TEXT("frozenCount")),1.);
        const auto Thaw=BYMUIAutomation::BuildChampionFixture(Enriched(),TEXT("thaw"),Id);
        if(!Ready(*this,Thaw)||!Invoke(Thaw,TEXT("championThaw")))return false;
        const auto Release=BYMUIAutomation::BuildChampionFixture(Enriched(),TEXT("release"),Id);
        if(!Ready(*this,Release)||!Geometry(*this,Release,true))return false;
        const auto Terms=StaticCastSharedPtr<STextBlock>(Release.Probes.FindChecked(FName(TEXT("ChampionTerms"))));
        TestTrue(TEXT("Irreversible release is stated before consent"),Terms->GetText().ToString().Contains(TEXT("cannot be undone")));
        if(!Invoke(Release,TEXT("championRelease")))return false;
        TestFalse(TEXT("Confirmed release removes only the chosen server champion"),Active(Simulation).IsValid());
        return true;
    }
}
#endif
