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
namespace BYMChaosMissionUI
{
    using FObject=TSharedPtr<FJsonObject>;
    FObject Read(const FString& Json){FObject O;FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Json),O);return O;}
    FString Encode(const FObject& O){FString S;FJsonSerializer::Serialize(O.ToSharedRef(),TJsonWriterFactory<>::Create(&S));return S;}
    FObject Child(const FObject& O,const TCHAR* Key){const FObject* V=nullptr;return O&&O->TryGetObjectField(Key,V)&&V?*V:nullptr;}
    FString Text(const FObject& O,const TCHAR* Key){FString V;if(O)O->TryGetStringField(Key,V);return V;}
    bool Flag(const FObject& O,const TCHAR* Key){bool V=false;if(O)O->TryGetBoolField(Key,V);return V;}
    FObject Entry(const FObject& S)
    {
        const auto M=Child(Child(S,TEXT("home")),TEXT("missions"));const TArray<TSharedPtr<FJsonValue>>* Entries=nullptr;
        return M&&M->TryGetArrayField(TEXT("entries"),Entries)&&Entries&&Entries->Num()>0?(*Entries)[0]->AsObject():nullptr;
    }
    FObject Fixture()
    {
        return Read(TEXT(R"({"selfId":"owner","ownYardId":"owner","now":1000,"yard":{"id":"owner"},"home":{"chaos":{"definitions":{"vacuum":{"name":"Loot-O-Tron 5000"}}},"missions":{"available":true,"yardId":"owner","resourceDomain":"surface","readyCount":1,"entries":[{"id":"SW7","yardId":"owner","resourceDomain":"surface","visible":true,"state":1,"canClaim":true,"requiresPartial":false,"token":"quote-1","name":"Loot-O-Tron 5000","description":"Research your Chaos weapon and collect one free finished weapon.","hint":"Visit the Chaos Lab to research this weapon.","imageTexture":"siegebuttons/vacuum.png","weaponType":"vacuum","weaponLevel":5,"nominalWeapons":1,"acceptedWeapons":1,"weaponReason":"","rules":{"siege_vacuum_level":1},"xp":0,"rewards":{"twigs":0,"pebbles":0,"putty":0,"goo":0,"shiny":0,"weaponType":"vacuum","weaponCount":1}}]}}})"));
    }
    IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMChaosMissionNativeRewardNavigationTest,"BackyardMMO.UI.ChaosMissionWeaponRewardNavigationAndBounds",
        EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
    bool FBYMChaosMissionNativeRewardNavigationTest::RunTest(const FString& Parameters)
    {
        using namespace BYMUILayoutTests;if(!TestTrue(TEXT("Slate initialized"),FSlateApplication::IsInitialized()))return false;
        const auto S=Fixture();const auto Dialog=BYMUIAutomation::BuildMissionFixture(Encode(S),TEXT("Info"),TEXT("SW7"));
        if(!Ready(*this,Dialog))return false;
        for(float DPI:{1.f,1.5f,2.f})for(const FVector2D Viewport:{FVector2D(1920,1080),FVector2D(800,600),FVector2D(640,360),FVector2D(720,1280)})
        {
            double Time=0;const auto Bounds=Layout(Dialog,Viewport,DPI,Time);const auto Frame=ProbeGeometry(*this,Dialog,Bounds,TEXT("Frame")),Body=ProbeGeometry(*this,Dialog,Bounds,TEXT("Body"));
            if(!Frame||!Body)return false;
            for(const TCHAR* Name:{TEXT("MissionContent"),TEXT("MissionWeaponReward"),TEXT("Actions"),TEXT("MissionCollect")})
            {
                const auto G=ProbeGeometry(*this,Dialog,Bounds,Name);if(!G)return false;
                TestTrue(TEXT("Reward and pinned collect remain inside original frame"),Inside(*G,*Frame,2.));
                TestTrue(TEXT("Reward and pinned collect remain inside clipped body"),Inside(*G,*Body,2.));
            }
        }
        TestTrue(TEXT("Weapon reward shown instead of empty resource strip"),Text(Read(Dialog.ReadState()),TEXT("weaponReward")).Contains(TEXT("1 × Loot-O-Tron 5000")));
        TestTrue(TEXT("Current research level is visible"),Text(Read(Dialog.ReadState()),TEXT("weaponReward")).Contains(TEXT("Level 5")));
        Entry(S)->SetNumberField(TEXT("weaponLevel"),8);Dialog.UpdateSnapshot(Encode(S));
        TestTrue(TEXT("Host research refresh updates displayed reward level"),Text(Read(Dialog.ReadState()),TEXT("weaponReward")).Contains(TEXT("Level 8")));
        Entry(S)->SetBoolField(TEXT("canClaim"),false);Entry(S)->SetStringField(TEXT("weaponReason"),TEXT("Deploy the stocked weapon before collecting."));Dialog.UpdateSnapshot(Encode(S));
        TestFalse(TEXT("Occupied factory disables native collection"),Dialog.Probes.FindChecked(TEXT("MissionCollect"))->IsEnabled());
        Dialog.InvokePrimaryAction();TestTrue(TEXT("Blocked native reward action sends no command"),Dialog.ObservedAction->IsEmpty());
        for(bool Research:{true,false})
        {
            const auto Navigation=BYMUIAutomation::BuildMissionFixture(Encode(S),TEXT("Info"),TEXT("SW7"));
            Navigation.InvokeTextAction(Research?TEXT("lab"):TEXT("factory"));const auto State=Read(Navigation.ReadState());
            TestEqual(TEXT("Navigation opens original native Chaos dialog"),Text(State,TEXT("popup")),FString(TEXT("Chaos")));
            TestEqual(TEXT("Navigation retains quest weapon"),Text(State,TEXT("selectedWeapon")),FString(TEXT("vacuum")));
            TestEqual(TEXT("Navigation selects requested building tab"),Flag(State,TEXT("research")),Research);
            TestTrue(TEXT("Viewing a building never purchases or grants a weapon"),Navigation.ObservedAction->IsEmpty());
        }
        Entry(S)->SetBoolField(TEXT("canClaim"),true);Dialog.UpdateSnapshot(Encode(S));Dialog.InvokePrimaryAction();
        TestTrue(TEXT("Claim uses existing authenticated mission operation"),Dialog.ObservedAction->StartsWith(TEXT("missionClaim:")));
        const auto Request=Read(Dialog.ObservedAction->Mid(FString(TEXT("missionClaim:")).Len()));
        TestEqual(TEXT("Claim carries host token"),Text(Request,TEXT("token")),FString(TEXT("quote-1")));
        TestFalse(TEXT("Native client does not prescribe rewarded weapon level"),Request->HasField(TEXT("weaponLevel")));
        return true;
    }
}
#endif
