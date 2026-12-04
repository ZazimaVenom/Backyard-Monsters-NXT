#include "BYMUILayoutTestFixture.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Framework/Application/SlateApplication.h"
#include "Layout/Geometry.h"
#include "Misc/AutomationTest.h"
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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMMenuExitVisibilityTest,"BackyardMMO.UI.MenuExitAndLogoutRemainVisible",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMMenuExitVisibilityTest::RunTest(const FString& Parameters)
{
    using namespace BYMUILayoutTests;
    if(!TestTrue(TEXT("Native Slate is initialized"),FSlateApplication::IsInitialized()))return false;
    for(const bool Host:{false,true})for(const bool Pending:{false,true})for(const bool SaveFailed:{false,true})
    {
        const auto Fixture=BYMUIAutomation::BuildMenuFixture(Host,Pending,SaveFailed);
        if(!Ready(*this,Fixture)||!TestTrue(TEXT("Menu fixture intercepts only travel/quit side effects"),Fixture.ObservedAction.IsValid()))return false;
        for(const float DPI:{1.f,1.25f,1.5f,2.f})for(const FVector2D Viewport:{FVector2D(2048,1105),FVector2D(1280,720),FVector2D(800,600),FVector2D(640,360),FVector2D(720,1280)})
        {
            double Time=0.;const auto Geometry=Layout(Fixture,Viewport,DPI,Time);
            const auto Frame=ProbeGeometry(*this,Fixture,Geometry,TEXT("Frame"));
            const auto Body=ProbeGeometry(*this,Fixture,Geometry,TEXT("Body"));
            if(!Frame||!Body)return false;
            if(SaveFailed)
            {
                const auto Error=ProbeGeometry(*this,Fixture,Geometry,TEXT("MenuError"));if(!Error)return false;
                TestTrue(TEXT("A failed exit save stays visible inside the menu"),Inside(*Error,*Body,2.));
            }
            const FGeometry Root=FGeometry::MakeRoot(Viewport/DPI,FSlateLayoutTransform(DPI));
            TestTrue(TEXT("Complete menu frame fits the screen"),Inside(*Frame,Root,2.));
            for(const TCHAR* Name:{TEXT("MenuInformation"),TEXT("MenuReturn"),TEXT("MenuStore"),TEXT("MenuLeave"),TEXT("MenuExit")})
            {
                const FGeometry* G=ProbeGeometry(*this,Fixture,Geometry,Name);if(!G)return false;
                TestTrue(FString(Name)+TEXT(" remains inside the actual clipping body"),Inside(*G,*Body,2.));
                TestTrue(FString(Name)+TEXT(" retains nonzero local space"),G->GetLocalSize().X>0&&G->GetLocalSize().Y>0);
            }
            const auto Leave=ProbeGeometry(*this,Fixture,Geometry,TEXT("MenuLeave"));
            const auto Exit=ProbeGeometry(*this,Fixture,Geometry,TEXT("MenuExit"));
            if(Leave&&Exit)
                TestTrue(TEXT("Exit has its own visible row beneath logout"),Exit->LocalToAbsolute(FVector2D::ZeroVector).Y>=Leave->LocalToAbsolute(Leave->GetLocalSize()).Y-.5);
        }
        TestTrue(TEXT("Exit remains enabled while waiting for commands"),Fixture.Probes.FindChecked(FName(TEXT("MenuExit")))->IsEnabled());
        TestTrue(TEXT("Log out/stop host remains enabled while waiting for commands"),Fixture.Probes.FindChecked(FName(TEXT("MenuLeave")))->IsEnabled());
        Fixture.InvokePrimaryAction();TestEqual(TEXT("Actual menu exit helper selects engine quit"),*Fixture.ObservedAction,FString(TEXT("exitGame")));
        Fixture.ObservedAction->Reset();Fixture.InvokeCancelAction();
        TestEqual(TEXT("Actual leave helper retains return-to-menu route"),*Fixture.ObservedAction,FString(TEXT("leaveServer")));
    }
    return true;
}
#endif
