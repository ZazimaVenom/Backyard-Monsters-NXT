#include "BYMUILayoutTestFixture.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Dom/JsonObject.h"
#include "Framework/Application/SlateApplication.h"
#include "Layout/Geometry.h"
#include "Misc/AutomationTest.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"
#include "Widgets/Input/SEditableTextBox.h"
#include "Widgets/SWidget.h"

namespace BYMUILayoutTests
{
    using FGeometryMap=TMap<const SWidget*,FGeometry>;
    bool Ready(FAutomationTestBase&,const BYMUIAutomation::FFixture&);
    FGeometryMap Layout(const BYMUIAutomation::FFixture&,const FVector2D&,float,double&);
    const FGeometry* ProbeGeometry(FAutomationTestBase&,const BYMUIAutomation::FFixture&,const FGeometryMap&,const TCHAR*);
    bool Inside(const FGeometry&,const FGeometry&,double);
}
namespace
{
    FString AdminFixtureJson(int32 Online)
    {
        const auto State=MakeShared<FJsonObject>();State->SetBoolField(TEXT("ok"),true);State->SetNumberField(TEXT("online"),Online);
        State->SetNumberField(TEXT("maxPlayers"),100);State->SetNumberField(TEXT("bots"),1000);State->SetNumberField(TEXT("accounts"),250);
        State->SetNumberField(TEXT("uptime"),5432);State->SetNumberField(TEXT("nextSaveIn"),1543);State->SetBoolField(TEXT("joinsLocked"),false);
        TArray<TSharedPtr<FJsonValue>> Players,Events;
        for(int32 I=0;I<Online;++I)
        {
            const auto Row=MakeShared<FJsonObject>();Row->SetStringField(TEXT("username"),FString::Printf(TEXT("LongPlayerName_%09d"),I));
            Row->SetNumberField(TEXT("connectedSeconds"),100+I);Players.Add(MakeShared<FJsonValueObject>(Row));
        }
        for(int32 I=1;I<=240;++I)
        {
            const auto Row=MakeShared<FJsonObject>();Row->SetNumberField(TEXT("sequence"),I);Row->SetNumberField(TEXT("time"),1700000000+I);
            Row->SetStringField(TEXT("category"),I%2?TEXT("player"):TEXT("bot"));Row->SetStringField(TEXT("actor"),TEXT("LongPlayerName_000000001"));
            Row->SetStringField(TEXT("message"),TEXT("Completed an invasion and returned to their yard. ")+FString::ChrN(400,TEXT('W')));
            Events.Add(MakeShared<FJsonValueObject>(Row));
        }
        State->SetArrayField(TEXT("players"),Players);State->SetArrayField(TEXT("events"),Events);State->SetNumberField(TEXT("latestSequence"),240);
        FString Json;FJsonSerializer::Serialize(State,TJsonWriterFactory<>::Create(&Json));return Json;
    }
    FString AdminString(const FString& Json,const TCHAR* Key)
    {
        TSharedPtr<FJsonObject> State;FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Json),State);
        FString Result;if(State)State->TryGetStringField(Key,Result);return Result;
    }
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMAdminWindowLayoutTest,"BackyardMMO.UI.HostAdminWindowLayoutAndLiveInput",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMAdminWindowLayoutTest::RunTest(const FString& Parameters)
{
    using namespace BYMUILayoutTests;
    if(!TestTrue(TEXT("Native Slate is initialized"),FSlateApplication::IsInitialized()))return false;
    const auto Remote=BYMUIAutomation::BuildAdminFixture(AdminFixtureJson(2),false);
    TestFalse(TEXT("Remote menu has no admin entry"),Remote.Probes.Contains(FName(TEXT("MenuAdmin"))));
    Remote.InvokeScoutAction(TEXT("ban Someone"));TestTrue(TEXT("Ineligible fixture cannot dispatch a command"),Remote.ObservedAction->IsEmpty());
    const auto Fixture=BYMUIAutomation::BuildAdminFixture(AdminFixtureJson(2),true);
    if(!Ready(*this,Fixture))return false;
    for(const float DPI:{1.f,1.5f,2.f})for(const FVector2D Viewport:{FVector2D(2048,1105),FVector2D(1280,720),FVector2D(800,600),FVector2D(640,360),FVector2D(720,1280)})
    {
        double Time=0.;const auto Geometry=Layout(Fixture,Viewport,DPI,Time);
        const auto Frame=ProbeGeometry(*this,Fixture,Geometry,TEXT("Frame"));const auto Body=ProbeGeometry(*this,Fixture,Geometry,TEXT("Body"));if(!Frame||!Body)return false;
        const FGeometry Root=FGeometry::MakeRoot(Viewport/DPI,FSlateLayoutTransform(DPI));
        TestTrue(TEXT("Full original-art frame fits the viewport"),Inside(*Frame,Root,2.));
        for(const TCHAR* Name:{TEXT("AdminCounter"),TEXT("AdminFilters"),TEXT("AdminFeed"),TEXT("AdminRoster"),TEXT("AdminInput"),TEXT("AdminRun"),TEXT("AdminShortcuts")})
        {
            const auto G=ProbeGeometry(*this,Fixture,Geometry,Name);if(!G)return false;
            TestTrue(FString(Name)+TEXT(" stays inside the clipping body"),Inside(*G,*Body,2.));
            TestTrue(FString(Name)+TEXT(" retains positive layout space"),G->GetLocalSize().X>0&&G->GetLocalSize().Y>0);
        }
    }
    const auto Input=StaticCastSharedPtr<SEditableTextBox>(Fixture.Probes.FindChecked(FName(TEXT("AdminInput"))));
    Input->SetText(FText::FromString(TEXT("tempban Player 60 Being reviewed")));
    const auto OriginalInput=Input.Get();Fixture.InvokeCancelAction();Fixture.UpdateSnapshot(AdminFixtureJson(50));
    TestTrue(TEXT("Online counter remains live while feed is paused"),AdminString(Fixture.ReadState(),TEXT("counter")).Contains(TEXT("50 / 100")));
    TestTrue(TEXT("Bots are separately labelled"),AdminString(Fixture.ReadState(),TEXT("counter")).Contains(TEXT("Rival bots:")));
    TestEqual(TEXT("Snapshot update preserves unfinished command"),Input->GetText().ToString(),FString(TEXT("tempban Player 60 Being reviewed")));
    TestTrue(TEXT("Snapshot update preserves the actual input widget"),Fixture.Probes.FindChecked(FName(TEXT("AdminInput"))).Get()==OriginalInput);
    Fixture.InvokePrimaryAction();TestEqual(TEXT("Run invokes the actual command helper"),*Fixture.ObservedAction,FString(TEXT("tempban Player 60 Being reviewed")));
    TestTrue(TEXT("Accepted input is cleared"),Input->GetText().IsEmpty());
    Fixture.InvokeTargetAction(FVector2D(-1,0));TestEqual(TEXT("History recalls the last command"),Input->GetText().ToString(),*Fixture.ObservedAction);
    Fixture.InvokeScoutAction(FString::ChrN(513,TEXT('x')));TestTrue(TEXT("Oversized commands display an error"),AdminString(Fixture.ReadState(),TEXT("result")).Contains(TEXT("512")));
    Fixture.InvokePageAction(3);TestTrue(TEXT("Filter changes keep the live counter"),AdminString(Fixture.ReadState(),TEXT("counter")).Contains(TEXT("50 / 100")));
    return true;
}
#endif
