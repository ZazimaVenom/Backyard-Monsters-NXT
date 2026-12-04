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
namespace BYMInfernoMapUI
{
    FString Encode(const TSharedRef<FJsonObject>& O){FString S;FJsonSerializer::Serialize(O,TJsonWriterFactory<>::Create(&S));return S;}
    IMPLEMENT_SIMPLE_AUTOMATION_TEST(FInfernoMapNativeUI,"BackyardMMO.UI.InfernoNeighbourMapListAndAttack",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
    bool FInfernoMapNativeUI::RunTest(const FString& Parameters)
    {
        using namespace BYMUILayoutTests;if(!TestTrue(TEXT("Slate initialized"),FSlateApplication::IsInitialized()))return false;
        const FString Snapshot=TEXT("{\"selfId\":\"owner\",\"now\":1000,\"home\":{},\"inferno\":{\"unlocked\":true,\"canEnter\":true},\"yard\":{\"id\":\"owner\"}}");
        const auto Response=MakeShared<FJsonObject>(),Map=MakeShared<FJsonObject>();Map->SetStringField(TEXT("ownYardId"),TEXT("inferno:owner"));
        TArray<TSharedPtr<FJsonValue>> Rows;
        for(int32 I=0;I<17;++I)
        {
            const auto E=MakeShared<FJsonObject>();E->SetStringField(TEXT("id"),FString::Printf(TEXT("entry%d"),I));E->SetStringField(TEXT("kind"),I==0?TEXT("home"):I<8?TEXT("wild"):TEXT("rival"));
            E->SetStringField(TEXT("ownerId"),I==0?TEXT("owner"):TEXT("rival"));E->SetStringField(TEXT("name"),TEXT("Moloch ")+FString::ChrN(48,TEXT('W')));
            E->SetNumberField(TEXT("level"),45);E->SetNumberField(TEXT("templateId"),214+I%21);E->SetNumberField(TEXT("x"),260+I*65);E->SetNumberField(TEXT("y"),200+I*45);
            E->SetBoolField(TEXT("canScout"),true);E->SetBoolField(TEXT("canInvade"),I>0);Rows.Add(MakeShared<FJsonValueObject>(E));
        }
        Map->SetArrayField(TEXT("entries"),Rows);Response->SetObjectField(TEXT("infernoMap"),Map);
        for(const FName Variant:{FName(TEXT("Map")),FName(TEXT("List")),FName(TEXT("LastPage")),FName(TEXT("Attack"))})
        {
            const auto UI=BYMUIAutomation::BuildInfernoMapFixture(Snapshot,Encode(Response),Variant,TEXT("entry1"));if(!Ready(*this,UI))return false;
            for(float DPI:{1.f,1.5f,2.f})for(const FVector2D Size:{FVector2D(1920,1080),FVector2D(800,600),FVector2D(640,360),FVector2D(720,1280)})
            {
                double Clock=0;const auto Geometry=Layout(UI,Size,DPI,Clock);const auto Body=ProbeGeometry(*this,UI,Geometry,TEXT("Body"));if(!Body)return false;
                const TArray<FString> Names=Variant==TEXT("Attack")?TArray<FString>{TEXT("InfernoMapAttackActions")}:TArray<FString>{TEXT("InfernoMapTabs"),TEXT("InfernoMapContent"),TEXT("InfernoMapSelection"),TEXT("InfernoMapActions")};
                for(const FString& Key:Names){const auto P=ProbeGeometry(*this,UI,Geometry,*Key);if(!P)return false;TestTrue(Key+TEXT(" is contained"),Inside(*P,*Body,2.));}
            }
            if(Variant==TEXT("List"))for(int32 I=0;I<7;++I)TestTrue(TEXT("Seven bounded source list rows"),UI.Probes.Contains(FName(*FString::Printf(TEXT("InfernoMapRow_%d"),I))));
            if(Variant==TEXT("LastPage")){TestTrue(TEXT("Partial last page keeps first card"),UI.Probes.Contains(TEXT("InfernoMapRow_0")));TestFalse(TEXT("Partial page does not stretch to fill seven slots"),UI.Probes.Contains(TEXT("InfernoMapRow_2")));}
            if(Variant==TEXT("Attack"))
            {
                Rows[1]->AsObject()->SetNumberField(TEXT("templateId"),234);UI.InvokeTextAction(Encode(Response));UI.InvokePrimaryAction();
                TestTrue(TEXT("Replacement template cannot receive stale attack confirmation"),UI.ObservedAction->IsEmpty());
            }
        }
        return true;
    }
}
#endif
