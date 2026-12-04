#include "BYMUILayoutTestFixture.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Dom/JsonObject.h"
#include "Framework/Application/SlateApplication.h"
#include "Layout/Geometry.h"
#include "Misc/AutomationTest.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Widgets/SWidget.h"

// Native Slate geometry and input checks; these require an Unreal Editor.
// Fixtures supply host-shaped records. Runtime authority/refund tests separately
// exercise real simulation quotes, mutations and save reloads.
namespace BYMUILayoutTests
{
    using FGeometryMap=TMap<const SWidget*,FGeometry>;
    bool Ready(FAutomationTestBase&,const BYMUIAutomation::FFixture&);
    FGeometryMap Layout(const BYMUIAutomation::FFixture&,const FVector2D&,float,double&);
    const FGeometry* ProbeGeometry(FAutomationTestBase&,const BYMUIAutomation::FFixture&,const FGeometryMap&,const TCHAR*);
    bool Inside(const FGeometry&,const FGeometry&,double);
}
namespace BYMRecycleInfernoMissionUI
{
    using FObject=TSharedPtr<FJsonObject>;
    FObject Read(const FString& Json){FObject O;FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Json),O);return O;}
    FString Encode(const FObject& O){FString S;FJsonSerializer::Serialize(O.ToSharedRef(),TJsonWriterFactory<>::Create(&S));return S;}
    FObject Child(const FObject& O,const TCHAR* Key){const FObject* V=nullptr;return O&&O->TryGetObjectField(Key,V)&&V?*V:nullptr;}
    FString Text(const FObject& O,const TCHAR* Key){FString V;if(O)O->TryGetStringField(Key,V);return V;}
    bool Flag(const FObject& O,const TCHAR* Key){bool V=false;if(O)O->TryGetBoolField(Key,V);return V;}
    TArray<TSharedPtr<FJsonValue>> Rows(const FObject& O,const TCHAR* Key)
    {const TArray<TSharedPtr<FJsonValue>>* V=nullptr;return O&&O->TryGetArrayField(Key,V)&&V?*V:TArray<TSharedPtr<FJsonValue>>();}
    FObject Fixture(bool Inferno)
    {
        const auto S=Read(TEXT(R"({"selfId":"owner","ownYardId":"owner","now":1000,"yard":{"id":"owner","buildings":[{"id":"building-1","type":13,"level":2,"hp":100,"maxHp":100,"name":"Hatchery","texture":"buildingthumbs/13.1.png","recycle":{"canRecycle":true,"reason":"","storedLost":123,"quote":{"building":"building-1","type":13,"level":2,"resourceDomain":"overworld","refund":{"twigs":20,"pebbles":30,"putty":40,"goo":50},"nominalRefund":{"twigs":20,"pebbles":30,"putty":40,"goo":50},"unlockRefund":{"twigs":0,"pebbles":0,"putty":0,"goo":0},"unlockNominalRefund":{"twigs":0,"pebbles":0,"putty":0,"goo":0},"unlockType":"","unlockJob":"","queueLost":[{"id":"queue-1","type":"C1","count":2}],"garrisonLost":{"C1":3},"storedLossLimit":1000,"housingAfter":1000,"storageAfter":2000}}}]},"home":{"missions":{"available":true,"yardId":"owner","resourceDomain":"overworld","readyCount":1,"entries":[{"id":"quest-1","yardId":"owner","resourceDomain":"overworld","visible":true,"state":1,"canClaim":true,"requiresPartial":false,"token":"quote-1","name":"Completed quest","description":"Build the required completed structures in your yard.","iconTexture":"source_client/shapes/2035.png","imageTexture":"buildingthumbs/13.1.png","xp":120,"rewards":{"twigs":100,"pebbles":100,"putty":100,"goo":100,"shiny":0}}]}},"catalog":{"monsters":[{"id":"C1","name":"Pokey"}]}})"));
        if(Inferno)
        {
            S->SetStringField(TEXT("ownYardId"),TEXT("inferno:owner"));const auto Y=Child(S,TEXT("yard"));
            Y->SetStringField(TEXT("id"),TEXT("inferno:owner"));Y->SetStringField(TEXT("ownerId"),TEXT("owner"));Y->SetBoolField(TEXT("inferno"),true);
            const auto M=Child(Child(S,TEXT("home")),TEXT("missions"));M->SetStringField(TEXT("yardId"),TEXT("inferno:owner"));M->SetStringField(TEXT("resourceDomain"),TEXT("inferno"));
            const auto E=Rows(M,TEXT("entries"))[0]->AsObject();E->SetStringField(TEXT("yardId"),TEXT("inferno:owner"));E->SetStringField(TEXT("resourceDomain"),TEXT("inferno"));
            Child(Child(Rows(Y,TEXT("buildings"))[0]->AsObject(),TEXT("recycle")),TEXT("quote"))->SetStringField(TEXT("resourceDomain"),TEXT("inferno"));
        }
        return S;
    }
    bool Geometry(FAutomationTestBase& Test,const BYMUIAutomation::FFixture& Fixture,bool Recycle)
    {
        using namespace BYMUILayoutTests;if(!Ready(Test,Fixture))return false;
        for(float DPI:{1.f,1.5f,2.f})for(const FVector2D Viewport:{FVector2D(1920,1080),FVector2D(800,600),FVector2D(640,360),FVector2D(720,1280)})
        {
            double Time=0;const auto Bounds=Layout(Fixture,Viewport,DPI,Time);
            const auto Frame=ProbeGeometry(Test,Fixture,Bounds,TEXT("Frame")),Body=ProbeGeometry(Test,Fixture,Bounds,TEXT("Body"));if(!Frame||!Body)return false;
            for(const TCHAR* Name:{Recycle?TEXT("BuildingRecycleScroll"):TEXT("MissionContent"),Recycle?TEXT("BuildingRecycleActions"):TEXT("Actions"),Recycle?TEXT("BuildingRecycleConfirm"):TEXT("MissionCollect")})
            {
                const auto G=ProbeGeometry(Test,Fixture,Bounds,Name);if(!G)return false;
                Test.TestTrue(TEXT("Scrollable details and pinned actions fit original frame"),Inside(*G,*Frame,2.));
                Test.TestTrue(TEXT("Action stays inside clipped dialog body at every DPI"),Inside(*G,*Body,2.));
            }
        }
        return true;
    }
    IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMCompletedRecycleNativeConsentTest,"BackyardMMO.UI.CompletedBuildingRecycleNativeConsentAndBounds",
        EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
    bool FBYMCompletedRecycleNativeConsentTest::RunTest(const FString& Parameters)
    {
        if(!TestTrue(TEXT("Slate initialized"),FSlateApplication::IsInitialized()))return false;
        for(bool Inferno:{false,true})
        {
            const auto S=Fixture(Inferno);const auto Dialog=BYMUIAutomation::BuildBuildingRecycleFixture(Encode(S),TEXT("building-1"));
            if(!Geometry(*this,Dialog,true))return false;
            TestTrue(TEXT("Valid authoritative quote enables confirmation"),Dialog.Probes.FindChecked(TEXT("BuildingRecycleConfirm"))->IsEnabled());
            TestTrue(TEXT("Every training loss is disclosed"),Text(Read(Dialog.ReadState()),TEXT("loss")).Contains(TEXT("Paid training resources are not refunded")));
            TestTrue(TEXT("Garrison loss is disclosed"),Text(Read(Dialog.ReadState()),TEXT("loss")).Contains(TEXT("Garrison permanently lost")));
            TestTrue(TEXT("Correct wallet names"),Text(Read(Dialog.ReadState()),TEXT("refund")).Contains(Inferno?TEXT("Bones"):TEXT("Twigs")));
            Dialog.InvokePrimaryAction();TestTrue(TEXT("Actual native action emits dedicated recycle command"),Dialog.ObservedAction->StartsWith(TEXT("recycleBuilding:")));
            const auto Request=Read(Dialog.ObservedAction->Mid(FString(TEXT("recycleBuilding:")).Len()));
            TestEqual(TEXT("Actual action binds selected identity"),Text(Request,TEXT("building")),FString(TEXT("building-1")));
            TestTrue(TEXT("Entire visible quote included"),Child(Request,TEXT("expectedQuote")).IsValid());
            const auto Cancelled=BYMUIAutomation::BuildBuildingRecycleFixture(Encode(S),TEXT("building-1"));Cancelled.InvokeCancelAction();Cancelled.InvokePrimaryAction();
            TestTrue(TEXT("Backing out cannot dispatch removal"),Cancelled.ObservedAction->IsEmpty());
            const auto Production=BYMUIAutomation::BuildBuildingRecycleFixture(Encode(S),TEXT("building-1"));
            const auto Recycle=Child(Rows(Child(S,TEXT("yard")),TEXT("buildings"))[0]->AsObject(),TEXT("recycle"));
            Recycle->SetNumberField(TEXT("storedLost"),900);Production.UpdateSnapshot(Encode(S));
            TestTrue(TEXT("Production within the disclosed maximum does not race consent"),Flag(Read(Production.ReadState()),TEXT("current")));
            TestTrue(TEXT("Live stored amount refreshes without changing disclosed ceiling"),Text(Read(Production.ReadState()),TEXT("loss")).Contains(TEXT("Currently stored: 900")));
            Recycle->SetNumberField(TEXT("storedLost"),1001);Production.UpdateSnapshot(Encode(S));Production.InvokePrimaryAction();
            TestTrue(TEXT("Loss above the confirmed ceiling cannot dispatch"),Production.ObservedAction->IsEmpty());Recycle->SetNumberField(TEXT("storedLost"),123);
            const auto Stale=BYMUIAutomation::BuildBuildingRecycleFixture(Encode(S),TEXT("building-1"));
            const auto B=Rows(Child(S,TEXT("yard")),TEXT("buildings"))[0]->AsObject();Child(Child(B,TEXT("recycle")),TEXT("quote"))->SetStringField(TEXT("unlockJob"),TEXT("replacement"));
            Stale.UpdateSnapshot(Encode(S));TestFalse(TEXT("Changed job invalidates consent"),Flag(Read(Stale.ReadState()),TEXT("current")));
            TestFalse(TEXT("Changed quote disables native button"),Stale.Probes.FindChecked(TEXT("BuildingRecycleConfirm"))->IsEnabled());
            Stale.InvokePrimaryAction();TestTrue(TEXT("Stale consent sends nothing"),Stale.ObservedAction->IsEmpty());
        }
        return true;
    }
    IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMInfernoMissionNativeConsentTest,"BackyardMMO.UI.InfernoMissionRealmRewardsAndNativeConsent",
        EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
    bool FBYMInfernoMissionNativeConsentTest::RunTest(const FString& Parameters)
    {
        if(!TestTrue(TEXT("Slate initialized"),FSlateApplication::IsInitialized()))return false;
        for(bool Inferno:{false,true})
        {
            const auto S=Fixture(Inferno);const auto Dialog=BYMUIAutomation::BuildMissionFixture(Encode(S),TEXT("Info"),TEXT("quest-1"));
            if(!Geometry(*this,Dialog,false))return false;const auto State=Read(Dialog.ReadState());
            TestTrue(TEXT("Own yard has its realm quests"),Flag(State,TEXT("visible")));
            TestEqual(TEXT("Original realm reward name"),Text(State,TEXT("resource")),FString(Inferno?TEXT("Bones"):TEXT("Twigs")));
            TestEqual(TEXT("Original frame2 reward illustration"),Text(State,TEXT("texture")),FString(Inferno?TEXT("source_client/shapes/2035.png"):TEXT("source_client/shapes/2026.png")));
            TestEqual(TEXT("Original realm-specific dock border"),Text(State,TEXT("border")),FString(Inferno?TEXT("source_client/shapes/1921.png"):TEXT("source_client/shapes/1919.png")));
            Dialog.InvokePrimaryAction();TestTrue(TEXT("Native collection dispatches claim"),Dialog.ObservedAction->StartsWith(TEXT("missionClaim:")));
            const auto Request=Read(Dialog.ObservedAction->Mid(FString(TEXT("missionClaim:")).Len()));
            TestEqual(TEXT("Claim routes to quoted owned yard"),Text(Request,TEXT("yard")),FString(Inferno?TEXT("inferno:owner"):TEXT("owner")));
            const auto E=Rows(Child(Child(S,TEXT("home")),TEXT("missions")),TEXT("entries"))[0]->AsObject();
            E->SetBoolField(TEXT("requiresPartial"),true);E->SetStringField(TEXT("monsterType"),TEXT("C1"));E->SetNumberField(TEXT("nominalMonsters"),10);E->SetNumberField(TEXT("acceptedMonsters"),2);E->SetNumberField(TEXT("lostMonsters"),8);
            const auto Partial=BYMUIAutomation::BuildMissionFixture(Encode(S),TEXT("Partial"),TEXT("quest-1"));if(!Geometry(*this,Partial,false))return false;
            E->SetStringField(TEXT("yardId"),TEXT("changed-yard"));Partial.UpdateSnapshot(Encode(S));Partial.InvokePrimaryAction();
            TestFalse(TEXT("Cross-yard partial consent is invalidated"),Flag(Read(Partial.ReadState()),TEXT("current")));
            TestTrue(TEXT("Stale partial claim cannot dispatch"),Partial.ObservedAction->IsEmpty());
        }
        return true;
    }
}
#endif
