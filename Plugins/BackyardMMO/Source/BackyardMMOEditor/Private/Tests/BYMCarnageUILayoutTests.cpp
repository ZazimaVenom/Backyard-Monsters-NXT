#include "BYMUILayoutTestFixture.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Dom/JsonObject.h"
#include "Framework/Application/SlateApplication.h"
#include "Layout/Geometry.h"
#include "Misc/AutomationTest.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Widgets/SWidget.h"

namespace BYMUILayoutTests
{
    using FGeometryMap=TMap<const SWidget*,FGeometry>;
    bool Ready(FAutomationTestBase&,const BYMUIAutomation::FFixture&);
    FGeometryMap Layout(const BYMUIAutomation::FFixture&,const FVector2D&,float,double&);
    const FGeometry* ProbeGeometry(FAutomationTestBase&,const BYMUIAutomation::FFixture&,const FGeometryMap&,const TCHAR*);
    bool Inside(const FGeometry&,const FGeometry&,double);
}
namespace BYMCarnageUI
{
    using FObject=TSharedPtr<FJsonObject>;
    FObject Read(const FString& Json){FObject O;FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Json),O);return O;}
    FString Encode(const FObject& O){FString S;FJsonSerializer::Serialize(O.ToSharedRef(),TJsonWriterFactory<>::Create(&S));return S;}
    FObject Child(const FObject& O,const TCHAR* Key){const FObject* V=nullptr;return O&&O->TryGetObjectField(Key,V)&&V?*V:nullptr;}
    FString Text(const FObject& O,const TCHAR* Key){FString V;if(O)O->TryGetStringField(Key,V);return V;}
    bool Flag(const FObject& O,const TCHAR* Key){bool V=false;if(O)O->TryGetBoolField(Key,V);return V;}
    FObject Fixture()
    {
        const auto S=Read(TEXT(R"({"selfId":"owner","ownYardId":"owner","now":1000,"yard":{"id":"owner"},"home":{},"inferno":{},"events":{"code":"creatureCarnage","now":1000,"start":900,"end":2000,"nextStart":3000,"startLabel":"Host Monday 00:00","endLabel":"Host Sunday 00:00","nextStartLabel":"Host next Monday 00:00","calendarEnabled":true,"active":true,"completedStages":0,"enrolled":true,"canParticipate":true,"vorgAvailable":false,"vorgUnlocked":false,"presentation":{"start":{"texture":"popups/front_page/fp_event1start.v2.jpg"},"rewardPortrait":{"texture":"popups/monster16.v2.png"}}}})"));
        TArray<TSharedPtr<FJsonValue>> Entries;
        for(int32 Stage=1;Stage<=10;++Stage)
        {
            const auto E=MakeShared<FJsonObject>();E->SetNumberField(TEXT("stage"),Stage);E->SetNumberField(TEXT("level"),10+Stage);
            E->SetStringField(TEXT("target"),TEXT("carnage:owner:900:")+FString::FromInt(Stage));E->SetNumberField(TEXT("runStart"),900);
            E->SetNumberField(TEXT("generation"),1);E->SetNumberField(TEXT("attackerShieldUntil"),1500);E->SetBoolField(TEXT("current"),Stage==1);
            E->SetBoolField(TEXT("canScout"),Stage==1);E->SetBoolField(TEXT("canInvade"),Stage==1);Entries.Add(MakeShared<FJsonValueObject>(E));
        }
        Child(S,TEXT("events"))->SetArrayField(TEXT("entries"),Entries);return S;
    }
    bool CheckBounds(FAutomationTestBase& Test,const BYMUIAutomation::FFixture& Fixture,const TArray<FString>& Names)
    {
        using namespace BYMUILayoutTests;if(!Ready(Test,Fixture))return false;
        for(float DPI:{1.f,1.5f,2.f})for(const FVector2D Viewport:{FVector2D(1920,1080),FVector2D(800,600),FVector2D(640,360),FVector2D(720,1280)})
        {
            double Time=0;const auto Bounds=Layout(Fixture,Viewport,DPI,Time);const auto Frame=ProbeGeometry(Test,Fixture,Bounds,TEXT("Frame")),Body=ProbeGeometry(Test,Fixture,Bounds,TEXT("Body"));
            if(!Frame||!Body)return false;
            for(const FString& Name:Names)
            {
                const auto G=ProbeGeometry(Test,Fixture,Bounds,*Name);if(!G)return false;
                Test.TestTrue(TEXT("Event content and fixed actions fit original frame"),Inside(*G,*Frame,2.));
                Test.TestTrue(TEXT("Event content and fixed actions fit clipped body"),Inside(*G,*Body,2.));
            }
        }
        return true;
    }
    IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMCarnageNativeWindowTest,"BackyardMMO.UI.CreatureCarnageOriginalArtBoundsAndNativeConsent",
        EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
    bool FBYMCarnageNativeWindowTest::RunTest(const FString& Parameters)
    {
        if(!TestTrue(TEXT("Slate initialized"),FSlateApplication::IsInitialized()))return false;
        const auto S=Fixture();const auto Event=BYMUIAutomation::BuildCarnageFixture(Encode(S));
        if(!CheckBounds(*this,Event,{TEXT("CarnageContent"),TEXT("CarnageStageList"),TEXT("CarnageActions"),TEXT("CarnageScout"),TEXT("CarnageAttack")}))return false;
        TestTrue(TEXT("Ten source event stages remain individually selectable"),Event.Probes.Contains(TEXT("CarnageStage_1"))&&Event.Probes.Contains(TEXT("CarnageStage_10")));
        TestTrue(TEXT("Date labels come from host snapshot"),Text(Read(Event.ReadState()),TEXT("schedule")).Contains(TEXT("Host Monday")));
        Event.InvokeScoutAction(TEXT("1"));TestTrue(TEXT("Native scout dispatch uses event operation"),Event.ObservedAction->StartsWith(TEXT("eventScout:")));
        const auto Confirm=BYMUIAutomation::BuildCarnageFixture(Encode(S),TEXT("Attack"),1);
        if(!CheckBounds(*this,Confirm,{TEXT("CarnageContent"),TEXT("CarnageActions"),TEXT("CarnageConfirm")}))return false;
        TestTrue(TEXT("Current host quote enables native attack"),Confirm.Probes.FindChecked(TEXT("CarnageConfirm"))->IsEnabled());
        Confirm.InvokePrimaryAction();TestTrue(TEXT("Native confirmation dispatches exact event invasion"),Confirm.ObservedAction->StartsWith(TEXT("eventInvade:")));
        const auto Request=Read(Confirm.ObservedAction->Mid(FString(TEXT("eventInvade:")).Len()));
        TestEqual(TEXT("Native request retains quoted target"),Text(Request,TEXT("target")),FString(TEXT("carnage:owner:900:1")));
        TestFalse(TEXT("Native request never sets reward entitlement"),Request->HasField(TEXT("vorgUnlocked")));
        const auto Stale=BYMUIAutomation::BuildCarnageFixture(Encode(S),TEXT("Attack"),1);Child(S,TEXT("events"))->SetNumberField(TEXT("now"),2000);Stale.UpdateSnapshot(Encode(S));
        TestFalse(TEXT("Host event end disables native attack"),Stale.Probes.FindChecked(TEXT("CarnageConfirm"))->IsEnabled());
        Stale.InvokePrimaryAction();TestTrue(TEXT("Expired quote sends no attack"),Stale.ObservedAction->IsEmpty());
        Child(S,TEXT("events"))->SetNumberField(TEXT("now"),1000);
        const auto Cancel=BYMUIAutomation::BuildCarnageFixture(Encode(S),TEXT("Attack"),1);Cancel.InvokeCancelAction();Cancel.InvokePrimaryAction();
        TestTrue(TEXT("Cancelled consent cannot dispatch"),Cancel.ObservedAction->IsEmpty());
        const auto Menu=BYMUIAutomation::BuildCarnageFixture(Encode(S),TEXT("Menu"));
        if(!CheckBounds(*this,Menu,{TEXT("MenuEvents"),TEXT("MenuLeave"),TEXT("MenuExit"),TEXT("Actions")}))return false;
        return true;
    }
}
#endif
