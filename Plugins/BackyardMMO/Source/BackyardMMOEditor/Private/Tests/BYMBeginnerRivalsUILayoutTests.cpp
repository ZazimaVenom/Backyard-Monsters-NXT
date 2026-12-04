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
#include "Serialization/JsonWriter.h"
#include "UObject/Package.h"
#include "UObject/UObjectGlobals.h"
#include "Widgets/SWidget.h"

namespace BYMUILayoutTests
{
    using FGeometryMap=TMap<const SWidget*,FGeometry>;
    bool Ready(FAutomationTestBase&,const BYMUIAutomation::FFixture&);
    FGeometryMap Layout(const BYMUIAutomation::FFixture&,const FVector2D&,float,double&);
    const FGeometry* ProbeGeometry(FAutomationTestBase&,const BYMUIAutomation::FFixture&,const FGeometryMap&,const TCHAR*);
    bool Inside(const FGeometry&,const FGeometry&,double);
}
namespace BYMBeginnerRivalsUI
{
    using FObject=TSharedPtr<FJsonObject>;
    FObject Read(const FString& Json){FObject O;FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Json),O);return O;}
    FString Text(const FObject& O,const TCHAR* Key){FString V;if(O)O->TryGetStringField(Key,V);return V;}
    double Number(const FObject& O,const TCHAR* Key){double V=0;if(O)O->TryGetNumberField(Key,V);return V;}
    bool Flag(const FObject& O,const TCHAR* Key){bool V=false;if(O)O->TryGetBoolField(Key,V);return V;}
    TArray<TSharedPtr<FJsonValue>> Rows(const FObject& O)
    {const TArray<TSharedPtr<FJsonValue>>* V=nullptr;return O&&O->TryGetArrayField(TEXT("entries"),V)&&V?*V:TArray<TSharedPtr<FJsonValue>>();}
    bool Geometry(FAutomationTestBase& Test,const BYMUIAutomation::FFixture& Fixture)
    {
        using namespace BYMUILayoutTests;if(!Ready(Test,Fixture))return false;
        for(float DPI:{1.f,1.5f,2.f})for(const FVector2D Viewport:{FVector2D(1920,1080),FVector2D(800,600),FVector2D(640,360),FVector2D(720,1280)})
        {
            double Time=0;const auto Bounds=Layout(Fixture,Viewport,DPI,Time);
            const auto Frame=ProbeGeometry(Test,Fixture,Bounds,TEXT("Frame")),Body=ProbeGeometry(Test,Fixture,Bounds,TEXT("Body"));
            if(!Frame||!Body)return false;
            for(const TCHAR* Name:{TEXT("RivalsFilters"),TEXT("RivalsAll"),TEXT("RivalsBeginner"),TEXT("RivalsDescription"),TEXT("RivalsList"),TEXT("RivalsPager"),TEXT("RivalsPrevious"),TEXT("RivalsNext"),TEXT("RivalsRefresh")})
            {
                const auto G=ProbeGeometry(Test,Fixture,Bounds,Name);if(!G)return false;
                Test.TestTrue(TEXT("Rivals control fits clipping body: ")+FString(Name),Inside(*G,*Body,2.));
                Test.TestTrue(TEXT("Rivals control fits original frame: ")+FString(Name),Inside(*G,*Frame,2.));
            }
        }
        return true;
    }
    IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMBeginnerRivalsNativeTest,"BackyardMMO.UI.BeginnerRivalsActualHostDiscoveryAndScout",
        EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
    bool FBYMBeginnerRivalsNativeTest::RunTest(const FString& Parameters)
    {
        if(!TestTrue(TEXT("Native Slate initialized"),FSlateApplication::IsInitialized()))return false;
        UBYMSettings* Settings=GetMutableDefault<UBYMSettings>();const int32 BeforeBots=Settings->RivalBotCount,BeforePercent=Settings->BeginnerRivalPercent;
        Settings->RivalBotCount=400;Settings->BeginnerRivalPercent=15;
        ON_SCOPE_EXIT{Settings->RivalBotCount=BeforeBots;Settings->BeginnerRivalPercent=BeforePercent;};
        FBYMSimulation Sim;FString Error;const FString Owner=TEXT("beginner-ui-player");
        if(!TestTrue(TEXT("Real host initialized"),Sim.Initialize(nullptr,Error))||!TestTrue(TEXT("Real player joined"),Sim.AddPlayer(Owner,TEXT("New player"),Error)))return false;
        const FName Name=MakeUniqueObjectName(GetTransientPackage(),UWorld::StaticClass(),TEXT("BYMRivalsNativeWorld"));
        UWorld* World=UWorld::CreateWorld(EWorldType::Editor,false,Name,GetTransientPackage(),true);
        if(!TestNotNull(TEXT("Create native controller world"),World))return false;
        ON_SCOPE_EXIT{World->DestroyWorld(false);if(World->IsRooted())World->RemoveFromRoot();};
        FActorSpawnParameters Spawn;Spawn.ObjectFlags=RF_Transient;
        ABYMPlayerController* Controller=World->SpawnActor<ABYMPlayerController>(ABYMPlayerController::StaticClass(),FTransform::Identity,Spawn);
        if(!TestNotNull(TEXT("Spawn actual player controller"),Controller))return false;
        Controller->bAuthenticated=true;Controller->ApplySnapshotForAutomation(Sim.Snapshot(Owner,Owner));
        const FString All=Sim.Ladder(0,false),Beginner=Sim.Ladder(0,true);
        const auto AllUI=BYMUIAutomation::BuildRivalsFixture(Controller,All);
        if(!Geometry(*this,AllUI))return false;
        const auto BeginnerUI=BYMUIAutomation::BuildRivalsFixture(Controller,Beginner,true);
        if(!Geometry(*this,BeginnerUI))return false;
        TestEqual(TEXT("Beginner first page stays bounded"),Rows(Read(Beginner)).Num(),50);
        TestTrue(TEXT("Two-page host beginner list permits Next"),BeginnerUI.Probes.FindChecked(TEXT("RivalsNext"))->IsEnabled());
        TestFalse(TEXT("Beginner first page disables Previous"),BeginnerUI.Probes.FindChecked(TEXT("RivalsPrevious"))->IsEnabled());
        const auto Second=BYMUIAutomation::BuildRivalsFixture(Controller,Sim.Ladder(1,true),true);
        TestEqual(TEXT("Second beginner page has remaining ten bots"),Rows(Read(Sim.Ladder(1,true))).Num(),10);
        TestTrue(TEXT("Second page permits Previous"),Second.Probes.FindChecked(TEXT("RivalsPrevious"))->IsEnabled());
        TestFalse(TEXT("Second page disables Next"),Second.Probes.FindChecked(TEXT("RivalsNext"))->IsEnabled());
        int32 Requests=0,RequestedPage=-1,Views=0;bool RequestedFilter=false;FString Pending,Viewed;
        Controller->LadderDispatchForAutomation=[&](int32 Page,bool Filter){++Requests;RequestedPage=Page;RequestedFilter=Filter;Pending=Sim.Ladder(Page,Filter);};
        const auto UI=BYMUIAutomation::BuildRivalsFixture(Controller,All);
        UI.InvokePrimaryAction();TestEqual(TEXT("One tab click sends one query"),Requests,1);TestTrue(TEXT("Actual controller requests beginner filter"),RequestedFilter);
        TestEqual(TEXT("Filter starts at first page"),RequestedPage,0);TestFalse(TEXT("Old all-rivals list is hidden immediately"),Flag(Read(UI.ReadState()),TEXT("matches")));
        UI.UpdateSnapshot(All);TestFalse(TEXT("Late all-rivals reply cannot populate beginner tab"),Flag(Read(UI.ReadState()),TEXT("matches")));
        UI.UpdateSnapshot(Pending);TestTrue(TEXT("Matching host reply is accepted"),Flag(Read(UI.ReadState()),TEXT("matches")));
        UI.InvokePageAction(1);TestTrue(TEXT("Paging retains beginner filter"),RequestedFilter);UI.UpdateSnapshot(Pending);
        TestEqual(TEXT("Actual host returns ten second-page entries"),Rows(Read(UI.ReadState())).Num(),10);
        const FString Target=Text(Rows(Read(UI.ReadState()))[0]->AsObject(),TEXT("id"));
        Controller->ViewYardDispatchForAutomation=[&](const FString& Id)
        {
            ++Views;const auto Request=MakeShared<FJsonObject>();Request->SetStringField(TEXT("target"),Id);
            FString Json;FJsonSerializer::Serialize(Request,TJsonWriterFactory<>::Create(&Json));
            if(Flag(Read(Sim.Execute(Owner,TEXT("inspect"),Json)),TEXT("ok")))Viewed=Id;
        };
        UI.InvokeScoutAction(TEXT("not-on-this-page"));TestEqual(TEXT("Unknown page selection sends no scout"),Views,0);
        Controller->SelectedBuilding=TEXT("old-selection");UI.InvokeScoutAction(Target);
        TestEqual(TEXT("One actual Scout action views selected host yard"),Views,1);TestEqual(TEXT("Host accepted that exact beginner yard"),Viewed,Target);
        TestTrue(TEXT("Scouting clears old selection"),Controller->SelectedBuilding.IsEmpty());TestTrue(TEXT("Scout closes rankings"),Text(Read(UI.ReadState()),TEXT("popup")).IsEmpty());
        UI.InvokeCancelAction();TestFalse(TEXT("All tab clears beginner filter"),RequestedFilter);TestEqual(TEXT("All tab resets page"),RequestedPage,0);
        Settings->RivalBotCount=0;FBYMSimulation Empty;if(!TestTrue(TEXT("Zero-bot host initializes"),Empty.Initialize(nullptr,Error)))return false;
        const auto EmptyUI=BYMUIAutomation::BuildRivalsFixture(Controller,Empty.Ladder(0,true),true);
        if(!Geometry(*this,EmptyUI))return false;
        TestTrue(TEXT("Empty filter explains absence of beginner rivals"),Text(Read(EmptyUI.ReadState()),TEXT("emptyText")).Contains(TEXT("No beginner rivals")));
        TestFalse(TEXT("Empty filter disables Next"),EmptyUI.Probes.FindChecked(TEXT("RivalsNext"))->IsEnabled());
        Controller->LadderDispatchForAutomation=nullptr;Controller->ViewYardDispatchForAutomation=nullptr;
        return true;
    }
}
#endif
