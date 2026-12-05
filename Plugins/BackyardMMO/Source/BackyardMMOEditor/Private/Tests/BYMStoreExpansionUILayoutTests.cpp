#include "BYMUILayoutTestFixture.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "BYMPlayerController.h"
#include "BYMSettings.h"
#include "BYMSimulation.h"
#include "Dom/JsonObject.h"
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
#include "Widgets/Text/STextBlock.h"

// Reuse the native multi-paint geometry harness, not an HTML or layout mirror.
namespace BYMUILayoutTests
{
    using FGeometryMap=TMap<const SWidget*,FGeometry>;
    bool Ready(FAutomationTestBase&,const BYMUIAutomation::FFixture&);
    FGeometryMap Layout(const BYMUIAutomation::FFixture&,const FVector2D&,float,double&);
    const FGeometry* ProbeGeometry(FAutomationTestBase&,const BYMUIAutomation::FFixture&,const FGeometryMap&,const TCHAR*);
    bool Inside(const FGeometry&,const FGeometry&,double);
}

namespace BYMStoreExpansionUI
{
    using FObject=TSharedPtr<FJsonObject>;
    FObject Decode(const FString& Text){FObject O;FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text),O);return O;}
    FString Encode(const FObject& O){FString Text;FJsonSerializer::Serialize(O.ToSharedRef(),TJsonWriterFactory<>::Create(&Text));return Text;}
    FObject Child(const FObject& O,const TCHAR* K){const FObject* P=nullptr;return O&&O->TryGetObjectField(K,P)&&P?*P:FObject();}
    double Num(const FObject& O,const TCHAR* K){double V=0;if(O)O->TryGetNumberField(K,V);return V;}
    FString Str(const FObject& O,const TCHAR* K){FString V;if(O)O->TryGetStringField(K,V);return V;}
    bool Flag(const FObject& O,const TCHAR* K){bool V=false;return O&&O->TryGetBoolField(K,V)&&V;}
    FObject Product(const FObject& Snapshot,const FString& Code)
    {
        const FObject Shop=Child(Child(Snapshot,TEXT("home")),TEXT("shop"));const TArray<TSharedPtr<FJsonValue>>* Rows=nullptr;
        if(Shop&&Shop->TryGetArrayField(TEXT("products"),Rows))for(const auto& Row:*Rows)if(Str(Row->AsObject(),TEXT("code"))==Code)return Row->AsObject();
        return nullptr;
    }

    IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMStoreExpansionNativeTest,"BackyardMMO.UI.StoreOriginalProductsQuotesAndOverdrive",
        EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
    bool FBYMStoreExpansionNativeTest::RunTest(const FString& Parameters)
    {
        using namespace BYMUILayoutTests;
        if(!TestTrue(TEXT("Native Slate application is initialized"),FSlateApplication::IsInitialized()))return false;
        UBYMSettings* Settings=GetMutableDefault<UBYMSettings>();const int32 Bots=Settings->RivalBotCount,Resources=Settings->StartingResources,Floor=Settings->ResourceStorageFloor;
        Settings->RivalBotCount=0;Settings->StartingResources=5000;Settings->ResourceStorageFloor=100031;
        ON_SCOPE_EXIT{Settings->RivalBotCount=Bots;Settings->StartingResources=Resources;Settings->ResourceStorageFloor=Floor;};
        FString Error;const FString Account(TEXT("native-store-expansion"));FBYMSimulation Seed;
        if(!TestTrue(TEXT("Initialize actual native shop world"),Seed.Initialize(nullptr,Error))||!TestTrue(TEXT("Create actual owner"),Seed.AddPlayer(Account,Account,Error)))return false;
        const auto Save=Seed.Serialize(),Yard=Save->GetArrayField(TEXT("yards"))[0]->AsObject();
        Child(Yard,TEXT("economy"))->SetNumberField(TEXT("shiny"),100000);
        // Save fixture supplies a completed General Store; no synthetic product catalog.
        TArray<TSharedPtr<FJsonValue>> Buildings=Yard->GetArrayField(TEXT("buildings"));FObject Store;
        for(const auto& Value:Buildings)if(Num(Value->AsObject(),TEXT("type"))==13)Store=Decode(Encode(Value->AsObject()));
        if(!TestTrue(TEXT("Real starting Hatchery exists"),Store.IsValid()))return false;
        Store->SetStringField(TEXT("id"),TEXT("native-general-store"));Store->SetNumberField(TEXT("type"),12);Store->SetNumberField(TEXT("hp"),4000);
        Store->SetNumberField(TEXT("x"),1);Store->SetNumberField(TEXT("y"),1);Buildings.Add(MakeShared<FJsonValueObject>(Store));Yard->SetArrayField(TEXT("buildings"),Buildings);
        FBYMSimulation Simulation;if(!TestTrue(TEXT("Load shop prerequisites"),Simulation.Initialize(Save,Error)))return false;
        const FName Name=MakeUniqueObjectName(GetTransientPackage(),UWorld::StaticClass(),TEXT("BYMNativeStoreWorld"));
        UWorld* World=UWorld::CreateWorld(EWorldType::Editor,false,Name,GetTransientPackage(),true);if(!TestNotNull(TEXT("Create enrichment controller world"),World))return false;
        ON_SCOPE_EXIT{World->DestroyWorld(false);if(World->IsRooted())World->RemoveFromRoot();};
        FActorSpawnParameters Spawn;Spawn.ObjectFlags=RF_Transient;
        ABYMPlayerController* Controller=World->SpawnActor<ABYMPlayerController>(ABYMPlayerController::StaticClass(),FTransform::Identity,Spawn);
        if(!TestNotNull(TEXT("Actual controller supplies local source metadata"),Controller))return false;
        const FString Enriched=Controller->EnrichSnapshotForAutomation(Simulation.Snapshot(Account,FString()));const auto Snapshot=Decode(Enriched);
        const auto ResourcesFixture=BYMUIAutomation::BuildStoreExpansionFixture(Enriched);
        if(!Ready(*this,ResourcesFixture))return false;
        TestEqual(TEXT("Resources contains twelve bundles and the original storage upgrade"),Num(Decode(ResourcesFixture.ReadState()),TEXT("productCount")),13.);
        TestEqual(TEXT("Original Resources order starts with the ten-percent Twigs bundle"),Str(Decode(ResourcesFixture.ReadState()),TEXT("firstProduct")),FString(TEXT("BR11")));
        TestEqual(TEXT("Original Resources order ends with Improved Packing Skills"),Str(Decode(ResourcesFixture.ReadState()),TEXT("lastProduct")),FString(TEXT("BIP")));
        for(int32 Resource=1;Resource<=4;++Resource)for(int32 Size=1;Size<=3;++Size)
        {
            const FString Code=FString::Printf(TEXT("BR%d%d"),Resource,Size);
            TestTrue(TEXT("Every source resource card is discoverable: ")+Code,ResourcesFixture.Probes.Contains(FName(*(TEXT("StoreRow_")+Code))));
            TestFalse(TEXT("Original product art is present: ")+Code,Str(Product(Snapshot,Code),TEXT("texture")).IsEmpty());
        }
        const auto BoostFixture=BYMUIAutomation::BuildStoreExpansionFixture(Enriched,TEXT("Overdrive"),TEXT("HOD"));
        TestEqual(TEXT("Source Speed Ups page exposes production, repair and three Hatchery tiers"),Num(Decode(BoostFixture.ReadState()),TEXT("productCount")),5.);
        for(const TCHAR* Code:{TEXT("HOD"),TEXT("HOD2"),TEXT("HOD3")})
        {
            const auto Title=StaticCastSharedPtr<STextBlock>(BoostFixture.Probes.FindChecked(FName(*(TEXT("StoreTitle_")+FString(Code)))));
            const auto Description=StaticCastSharedPtr<STextBlock>(BoostFixture.Probes.FindChecked(FName(*(TEXT("StoreDescription_")+FString(Code)))));
            TestEqual(TEXT("Every tier retains its actual source title"),Title->GetText().ToString(),Str(Product(Snapshot,Code),TEXT("name")));
            TestFalse(TEXT("Every tier has a visible original description"),Description->GetText().IsEmpty());
        }
        const auto Construction=BYMUIAutomation::BuildStoreExpansionFixture(Enriched,TEXT("Construction"),TEXT("BST"));
        TestEqual(TEXT("Source Construction contains worker, Sharper Tools and expansion"),Num(Decode(Construction.ReadState()),TEXT("productCount")),3.);
        const auto Combat=BYMUIAutomation::BuildStoreExpansionFixture(Enriched,TEXT("Protection"),TEXT("PRO1"));
        TestEqual(TEXT("Source Combat contains three protections and four boosts"),Num(Decode(Combat.ReadState()),TEXT("productCount")),7.);
        TestEqual(TEXT("Source Combat starts with one-day protection"),Str(Decode(Combat.ReadState()),TEXT("firstProduct")),FString(TEXT("PRO1")));
        TestEqual(TEXT("Source Combat ends with tower damage"),Str(Decode(Combat.ReadState()),TEXT("lastProduct")),FString(TEXT("TOD")));
        for(const TCHAR* Code:{TEXT("BR13"),TEXT("HOD2"),TEXT("PRO1"),TEXT("PRO2"),TEXT("PRO3"),TEXT("MOD"),TEXT("MDOD"),TEXT("MSOD"),TEXT("TOD"),TEXT("BST")})
        {
            const auto Fixture=BYMUIAutomation::BuildStoreExpansionFixture(Enriched,TEXT("Confirm"),Code);
            if(!Ready(*this,Fixture))return false;
            if(FString(Code)==TEXT("HOD2"))
            {
                const auto Offer=StaticCastSharedPtr<STextBlock>(Fixture.Probes.FindChecked(FName(TEXT("StoreOffer"))));
                TestFalse(TEXT("Controller enriches the source HOD title"),Str(Product(Snapshot,Code),TEXT("name")).IsEmpty());
                TestTrue(TEXT("Empty optional templates retain the actual visible HOD title"),Offer->GetText().ToString().Contains(Str(Product(Snapshot,Code),TEXT("name"))));
            }
            for(float DPI:{1.f,1.5f,2.f})for(const FVector2D Viewport:{FVector2D(1920,1080),FVector2D(800,600),FVector2D(640,360),FVector2D(720,1280)})
            {
                double Time=0;const auto Geometry=Layout(Fixture,Viewport,DPI,Time);const auto Frame=ProbeGeometry(*this,Fixture,Geometry,TEXT("Frame"));
                if(!Frame)return false;
                for(const TCHAR* Probe:{TEXT("StoreOffer"),TEXT("StoreArt"),TEXT("StoreConfirm"),TEXT("StoreCancel"),TEXT("Actions"),TEXT("Status")})
                {const auto G=ProbeGeometry(*this,Fixture,Geometry,Probe);if(!G)return false;TestTrue(FString(Probe)+TEXT(" stays inside the native confirmation"),Inside(*G,*Frame,2.));}
                const auto Art=ProbeGeometry(*this,Fixture,Geometry,TEXT("StoreArt"));
                if(Art)TestTrue(TEXT("Original source icon keeps fixed72by73aspect"),FMath::IsNearlyEqual(static_cast<double>(Art->GetLocalSize().X/Art->GetLocalSize().Y),72./73.,.001));
            }
            TestTrue(TEXT("Initial real host quote enables confirmation"),Fixture.Probes.FindChecked(FName(TEXT("StoreConfirm")))->IsEnabled());
            auto Changed=Decode(Enriched);Product(Changed,Code)->SetNumberField(TEXT("revision"),Num(Product(Changed,Code),TEXT("revision"))+1);
            Fixture.UpdateSnapshot(Encode(Changed));TestFalse(TEXT("New host revision disables a frozen quote"),Fixture.Probes.FindChecked(FName(TEXT("StoreConfirm")))->IsEnabled());
            Fixture.InvokePrimaryAction();TestTrue(TEXT("Stale native action sends no command"),Fixture.ObservedAction->IsEmpty());
            const FString Kind=Str(Product(Snapshot,Code),TEXT("kind"));
            if(Kind==TEXT("protection")||Kind==TEXT("combat")||Kind==TEXT("tools"))
            {
                Changed=Decode(Enriched);Product(Changed,Code)->SetNumberField(TEXT("expiresAt"),Num(Product(Changed,Code),TEXT("expiresAt"))+1);
                Fixture.UpdateSnapshot(Encode(Changed));TestFalse(TEXT("Changed active expiry disables the frozen Store consent"),Fixture.Probes.FindChecked(FName(TEXT("StoreConfirm")))->IsEnabled());
                Fixture.InvokePrimaryAction();TestTrue(TEXT("Stale expiry sends no purchase"),Fixture.ObservedAction->IsEmpty());
            }
            if(Kind==TEXT("protection"))
            {
                Changed=Decode(Enriched);Product(Changed,Code)->SetNumberField(TEXT("expectedShieldUntil"),Num(Product(Changed,Code),TEXT("expectedShieldUntil"))+1);
                Fixture.UpdateSnapshot(Encode(Changed));TestFalse(TEXT("Changed protection stack requires a new review"),Fixture.Probes.FindChecked(FName(TEXT("StoreConfirm")))->IsEnabled());
                Fixture.InvokePrimaryAction();TestTrue(TEXT("Stale shield sends no purchase"),Fixture.ObservedAction->IsEmpty());
            }
            Fixture.UpdateSnapshot(Enriched);Fixture.InvokePrimaryAction();
            TestTrue(TEXT("Native confirmation emits existing authoritative shopBuy"),Fixture.ObservedAction->StartsWith(TEXT("shopBuy:")));
            TestFalse(TEXT("Pending purchase immediately disables repeat confirm"),Fixture.Probes.FindChecked(FName(TEXT("StoreConfirm")))->IsEnabled());
            const FString Actual=Fixture.ObservedAction->Mid(8);const auto Request=Decode(Actual);
            TestEqual(TEXT("Native payload captures exact selected source code"),Str(Request,TEXT("code")),FString(Code));
            TestEqual(TEXT("Native payload carries frozen maximum Shiny"),Num(Request,TEXT("maxPrice")),Num(Product(Snapshot,Code),TEXT("price")));
            FBYMSimulation Fresh;if(!Fresh.Initialize(Save,Error)){AddError(Error);return false;}
            TestTrue(TEXT("Actual server accepts the native confirmation payload"),Flag(Decode(Fresh.Execute(Account,TEXT("shopBuy"),Actual)),TEXT("ok")));
            if(FString(Code)==TEXT("HOD2"))
            {
                const FString Active=Controller->EnrichSnapshotForAutomation(Fresh.Snapshot(Account,FString()));
                const auto Hatchery=BYMUIAutomation::BuildStoreExpansionFixture(Active,TEXT("Hatchery"),TEXT("HOD2"));
                TestTrue(TEXT("Hatchery shows the host's active sixfold rate"),Str(Decode(Hatchery.ReadState()),TEXT("clock")).Contains(TEXT("6x")));
                TestTrue(TEXT("Hatchery offers the original overdrive shop shortcut"),Hatchery.Probes.Contains(FName(TEXT("OverdriveShortcut"))));
            }
        }
        const auto Cancel=BYMUIAutomation::BuildStoreExpansionFixture(Enriched,TEXT("Confirm"),TEXT("BR11"));Cancel.InvokeCancelAction();
        TestEqual(TEXT("Cancel returns to General Store"),Str(Decode(Cancel.ReadState()),TEXT("popup")),FString(TEXT("Store")));
        TestFalse(TEXT("Cancel clears the frozen quote"),Flag(Decode(Cancel.ReadState()),TEXT("quoteCurrent")));
        TestTrue(TEXT("Cancel spends no Shiny and sends no command"),Cancel.ObservedAction->IsEmpty());
        return true;
    }

    IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMMonsterWorkNativeTest,"BackyardMMO.UI.LockerAcademyOriginalSpeedupRoutes",
        EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
    bool FBYMMonsterWorkNativeTest::RunTest(const FString& Parameters)
    {
        using namespace BYMUILayoutTests;
        if(!TestTrue(TEXT("Native Slate initialized"),FSlateApplication::IsInitialized()))return false;
        auto* Settings=GetMutableDefault<UBYMSettings>();const int32 Bots=Settings->RivalBotCount,Starting=Settings->StartingResources,Floor=Settings->ResourceStorageFloor,Cells=Settings->YardCells;
        Settings->RivalBotCount=0;Settings->StartingResources=100000;Settings->ResourceStorageFloor=100000;Settings->YardCells=100;
        ON_SCOPE_EXIT{Settings->RivalBotCount=Bots;Settings->StartingResources=Starting;Settings->ResourceStorageFloor=Floor;Settings->YardCells=Cells;};
        const FString Account(TEXT("native-work-speedup"));FString Error;FBYMSimulation Seed;
        if(!TestTrue(TEXT("Initialize native monster work"),Seed.Initialize(nullptr,Error))||!TestTrue(TEXT("Create owner"),Seed.AddPlayer(Account,Account,Error)))return false;
        auto Save=Seed.Serialize();auto Yard=Save->GetArrayField(TEXT("yards"))[0]->AsObject();Child(Yard,TEXT("economy"))->SetNumberField(TEXT("shiny"),100000);
        auto Buildings=Yard->GetArrayField(TEXT("buildings"));FObject Locker;
        for(const auto& Value:Buildings)
        {
            auto B=Value->AsObject();const int32 Type=static_cast<int32>(Num(B,TEXT("type")));
            if(Type==14){B->SetNumberField(TEXT("level"),5);B->SetNumberField(TEXT("targetLevel"),5);B->SetNumberField(TEXT("hp"),94000);}
            if(Type==8){Locker=B;B->SetNumberField(TEXT("level"),2);B->SetNumberField(TEXT("targetLevel"),2);B->SetNumberField(TEXT("hp"),16000);}
        }
        if(!TestTrue(TEXT("Original starting Locker exists"),Locker.IsValid()))return false;
        auto Academy=Decode(Encode(Locker));Academy->SetStringField(TEXT("id"),TEXT("native-speedup-academy"));Academy->SetNumberField(TEXT("type"),26);
        Academy->SetNumberField(TEXT("level"),1);Academy->SetNumberField(TEXT("targetLevel"),1);Academy->SetNumberField(TEXT("hp"),6000);
        Academy->SetNumberField(TEXT("x"),1);Academy->SetNumberField(TEXT("y"),1);Buildings.Add(MakeShared<FJsonValueObject>(Academy));Yard->SetArrayField(TEXT("buildings"),Buildings);
        FBYMSimulation Simulation;if(!TestTrue(TEXT("Load prerequisites without a General Store"),Simulation.Initialize(Save,Error)))return false;
        if(!TestTrue(TEXT("Start actual Locker unlock"),Flag(Decode(Simulation.Execute(Account,TEXT("unlock"),TEXT("{\"type\":\"C3\"}"))),TEXT("ok")))
            ||!TestTrue(TEXT("Start actual Academy research"),Flag(Decode(Simulation.Execute(Account,TEXT("research"),TEXT("{\"type\":\"C1\"}"))),TEXT("ok"))))return false;
        Save=Simulation.Serialize();
        const FName Name=MakeUniqueObjectName(GetTransientPackage(),UWorld::StaticClass(),TEXT("BYMWorkSpeedupUIWorld"));
        UWorld* World=UWorld::CreateWorld(EWorldType::Editor,false,Name,GetTransientPackage(),true);if(!TestNotNull(TEXT("Native fixture world"),World))return false;
        ON_SCOPE_EXIT{World->DestroyWorld(false);if(World->IsRooted())World->RemoveFromRoot();};
        FActorSpawnParameters Spawn;Spawn.ObjectFlags=RF_Transient;
        auto* Controller=World->SpawnActor<ABYMPlayerController>(ABYMPlayerController::StaticClass(),FTransform::Identity,Spawn);if(!TestNotNull(TEXT("Enrichment controller"),Controller))return false;
        const FString Enriched=Controller->EnrichSnapshotForAutomation(Simulation.Snapshot(Account,FString()));const auto Snapshot=Decode(Enriched),Shop=Child(Child(Snapshot,TEXT("home")),TEXT("shop"));
        TestFalse(TEXT("No General Store prerequisite is fabricated"),Flag(Shop,TEXT("storeAvailable")));
        int32 CheckedJobs=0;
        for(const auto& Value:Shop->GetArrayField(TEXT("speedups")))
        {
            const auto Job=Value->AsObject();const FString Kind=Str(Job,TEXT("kind"));if(Kind!=TEXT("unlock")&&Kind!=TEXT("research"))continue;
            ++CheckedJobs;const FString Building=Str(Job,TEXT("building")),Monster=Str(Job,TEXT("monster"));
            const auto Shortcut=BYMUIAutomation::BuildStoreExpansionFixture(Enriched,Kind==TEXT("unlock")?TEXT("Locker"):TEXT("Academy"),Monster);
            if(!Ready(*this,Shortcut))return false;
            TestTrue(TEXT("Selected monster's work shortcut is visible and enabled"),Shortcut.Probes.FindChecked(FName(TEXT("MonsterWorkSpeedup")))->IsEnabled());Shortcut.InvokePrimaryAction();
            TestEqual(TEXT("Work route opens supported speedups without a Store"),Str(Decode(Shortcut.ReadState()),TEXT("popup")),FString(TEXT("Store")));
            const auto Fixture=BYMUIAutomation::BuildStoreExpansionFixture(Enriched,TEXT("Speedup"),Building);if(!Ready(*this,Fixture))return false;
            for(float DPI:{1.f,1.5f,2.f})for(const FVector2D Viewport:{FVector2D(1920,1080),FVector2D(800,600),FVector2D(640,360),FVector2D(720,1280)})
            {
                double Time=0;const auto Geometry=Layout(Fixture,Viewport,DPI,Time);const auto Frame=ProbeGeometry(*this,Fixture,Geometry,TEXT("Frame"));if(!Frame)return false;
                for(const TCHAR* Probe:{TEXT("UseSpeedup"),TEXT("Actions"),TEXT("Status")}){const auto G=ProbeGeometry(*this,Fixture,Geometry,Probe);if(!G)return false;TestTrue(TEXT("Work purchase controls remain inside source frame"),Inside(*G,*Frame,2.));}
            }
            auto Changed=Decode(Enriched);for(const auto& Row:Child(Child(Changed,TEXT("home")),TEXT("shop"))->GetArrayField(TEXT("speedups")))
                if(Str(Row->AsObject(),TEXT("building"))==Building)Row->AsObject()->SetNumberField(TEXT("revision"),Num(Job,TEXT("revision"))+1);
            Fixture.UpdateSnapshot(Encode(Changed));Fixture.InvokePrimaryAction();TestTrue(TEXT("Stale job revision sends no speedup"),Fixture.ObservedAction->IsEmpty());
            Fixture.UpdateSnapshot(Enriched);Fixture.InvokePrimaryAction();TestTrue(TEXT("Native job emits existing host speedup operation"),Fixture.ObservedAction->StartsWith(TEXT("shopSpeedup:")));
            const FString Payload=Fixture.ObservedAction->Mid(12);TestEqual(TEXT("Native request preserves job kind"),Str(Decode(Payload),TEXT("kind")),Kind);
            FBYMSimulation Fresh;if(!Fresh.Initialize(Save,Error)){AddError(Error);return false;}TestTrue(TEXT("Actual host accepts selected native job payload"),Flag(Decode(Fresh.Execute(Account,TEXT("shopSpeedup"),Payload)),TEXT("ok")));
        }
        TestEqual(TEXT("Both genuine Locker and Academy job routes were exercised"),CheckedJobs,2);
        return true;
    }

    IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMProtectionNativeTest,"BackyardMMO.UI.StoreProtectionHostileConsent",
        EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
    bool FBYMProtectionNativeTest::RunTest(const FString& Parameters)
    {
        using namespace BYMUILayoutTests;
        if(!TestTrue(TEXT("Native Slate initialized"),FSlateApplication::IsInitialized()))return false;
        const FName Name=MakeUniqueObjectName(GetTransientPackage(),UWorld::StaticClass(),TEXT("BYMProtectionUIWorld"));
        UWorld* World=UWorld::CreateWorld(EWorldType::Editor,false,Name,GetTransientPackage(),true);
        if(!TestNotNull(TEXT("Create native protection world"),World))return false;
        ON_SCOPE_EXIT{World->DestroyWorld(false);if(World->IsRooted())World->RemoveFromRoot();};
        FActorSpawnParameters Spawn;Spawn.ObjectFlags=RF_Transient;
        auto* Controller=World->SpawnActor<ABYMPlayerController>(ABYMPlayerController::StaticClass(),FTransform::Identity,Spawn);
        if(!TestNotNull(TEXT("Actual protection controller"),Controller))return false;
        Controller->bAuthenticated=true;
        FString Sent,Payload;Controller->CommandDispatchForAutomation=[&](const FString& Op,const FString& Body){Sent=Op;Payload=Body;};
        const FString Protected=TEXT("{\"now\":100,\"selfId\":\"owner\",\"home\":{\"id\":\"owner\",\"shieldUntil\":3700},\"yard\":{\"id\":\"rival\"}}");
        for(const TCHAR* Operation:{TEXT("invade"),TEXT("mapInvade"),TEXT("deploy"),TEXT("championDeploy"),TEXT("catapultFire")})
        {
            Controller->PendingOperation.Empty();Controller->CancelProtectionAction();Controller->PermitNextCommandForAutomation();
            Controller->ApplySnapshotForAutomation(Protected);Sent.Empty();Payload.Empty();
            TestTrue(TEXT("Hostile command queues a local review"),Controller->SendCommand(Operation,TEXT("{\"target\":\"rival\",\"x\":3,\"y\":4}")));
            TestTrue(TEXT("No command reaches transport before consent"),Sent.IsEmpty());
            const auto Fixture=BYMUIAutomation::BuildProtectionFixture(Controller);if(!Ready(*this,Fixture))return false;
            for(float DPI:{1.f,1.5f,2.f})for(const FVector2D Viewport:{FVector2D(1920,1080),FVector2D(800,600),FVector2D(640,360),FVector2D(720,1280)})
            {
                double Time=0;const auto Geometry=Layout(Fixture,Viewport,DPI,Time);const auto Frame=ProbeGeometry(*this,Fixture,Geometry,TEXT("Frame"));if(!Frame)return false;
                for(const TCHAR* Probe:{TEXT("ProtectionWarning"),TEXT("ProtectionConfirm"),TEXT("ProtectionCancel"),TEXT("Status"),TEXT("Actions")})
                {const auto G=ProbeGeometry(*this,Fixture,Geometry,Probe);if(!G)return false;TestTrue(FString(Probe)+TEXT(" remains inside original framed warning"),Inside(*G,*Frame,2.));}
            }
            auto Changed=Decode(Protected);Child(Changed,TEXT("home"))->SetNumberField(TEXT("shieldUntil"),7300);
            Fixture.UpdateSnapshot(Encode(Changed));TestFalse(TEXT("Changed protection disables frozen consent"),Fixture.Probes.FindChecked(FName(TEXT("ProtectionConfirm")))->IsEnabled());
            Fixture.InvokePrimaryAction();TestTrue(TEXT("Changed protection sends no attack"),Sent.IsEmpty());
            Fixture.UpdateSnapshot(Protected);Fixture.InvokePrimaryAction();
            TestEqual(TEXT("Exact original action reaches transport once"),Sent,FString(Operation));
            TestEqual(TEXT("Payload carries displayed shield expiry"),Num(Decode(Payload),TEXT("acceptedShieldUntil")),3700.);
            TestEqual(TEXT("Terrain deployment coordinate is retained"),Num(Decode(Payload),TEXT("x")),3.);
            TestTrue(TEXT("Confirmed local queue is consumed"),Controller->PendingProtectionOperation.IsEmpty());
        }
        Controller->PendingOperation.Empty();Controller->PermitNextCommandForAutomation();Controller->ApplySnapshotForAutomation(Protected);Sent.Empty();
        Controller->SendCommand(TEXT("invade"),TEXT("{\"target\":\"rival\"}"));
        const auto Cancel=BYMUIAutomation::BuildProtectionFixture(Controller);Cancel.InvokeCancelAction();
        TestTrue(TEXT("Closing the warning clears pending action without transport"),Sent.IsEmpty()&&Controller->PendingProtectionOperation.IsEmpty());
        TestEqual(TEXT("Local cancellation leaves authoritative shield intact"),Num(Child(Decode(Controller->SnapshotJsonForAutomation()),TEXT("home")),TEXT("shieldUntil")),3700.);
        return true;
    }

    IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMProductionRepairNativeTest,"BackyardMMO.UI.ProductionOverdriveAndYardRepair",
        EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
    bool FBYMProductionRepairNativeTest::RunTest(const FString& Parameters)
    {
        using namespace BYMUILayoutTests;
        if(!TestTrue(TEXT("Native Slate application is initialized"),FSlateApplication::IsInitialized()))return false;
        UBYMSettings* Settings=GetMutableDefault<UBYMSettings>();const int32 Bots=Settings->RivalBotCount;
        const auto Construction=Settings->ConstructionTimeMultiplier;Settings->RivalBotCount=0;Settings->ConstructionTimeMultiplier=100.f;
        ON_SCOPE_EXIT{Settings->RivalBotCount=Bots;Settings->ConstructionTimeMultiplier=Construction;};
        FString Error;const FString Account(TEXT("native-production-repair"));FBYMSimulation Seed;
        if(!TestTrue(TEXT("Initialize the native production/repair world"),Seed.Initialize(nullptr,Error))
            ||!TestTrue(TEXT("Create the native production/repair owner"),Seed.AddPlayer(Account,Account,Error)))return false;
        const auto Save=Seed.Serialize(),Yard=Save->GetArrayField(TEXT("yards"))[0]->AsObject();
        Child(Yard,TEXT("economy"))->SetNumberField(TEXT("shiny"),100000);
        TArray<TSharedPtr<FJsonValue>> Buildings=Yard->GetArrayField(TEXT("buildings"));FObject Store;int32 Damaged=0;
        for(const auto& Value:Buildings)
        {
            const auto Building=Value->AsObject();const int32 Type=static_cast<int32>(Num(Building,TEXT("type")));
            if(Type==13)Store=Decode(Encode(Building));
            if(Type>=1&&Type<=4)
            {
                Building->SetNumberField(TEXT("hp"),Num(Building,TEXT("hp"))*.5);
                Building->SetBoolField(TEXT("repairing"),Damaged==0);++Damaged;
            }
        }
        if(!TestTrue(TEXT("Fixture retains real collector buildings and a starting Hatchery"),Damaged>1&&Store.IsValid()))return false;
        Store->SetStringField(TEXT("id"),TEXT("production-repair-store"));Store->SetNumberField(TEXT("type"),12);Store->SetNumberField(TEXT("hp"),4000);
        Store->SetNumberField(TEXT("x"),1);Store->SetNumberField(TEXT("y"),1);Buildings.Add(MakeShared<FJsonValueObject>(Store));Yard->SetArrayField(TEXT("buildings"),Buildings);
        FBYMSimulation Simulation;if(!TestTrue(TEXT("Load genuine damaged-yard purchase prerequisites"),Simulation.Initialize(Save,Error)))return false;
        const FName Name=MakeUniqueObjectName(GetTransientPackage(),UWorld::StaticClass(),TEXT("BYMProductionRepairUIWorld"));
        UWorld* World=UWorld::CreateWorld(EWorldType::Editor,false,Name,GetTransientPackage(),true);
        if(!TestNotNull(TEXT("Create native enrichment world"),World))return false;
        ON_SCOPE_EXIT{World->DestroyWorld(false);if(World->IsRooted())World->RemoveFromRoot();};
        FActorSpawnParameters Spawn;Spawn.ObjectFlags=RF_Transient;
        ABYMPlayerController* Controller=World->SpawnActor<ABYMPlayerController>(ABYMPlayerController::StaticClass(),FTransform::Identity,Spawn);
        if(!TestNotNull(TEXT("Actual controller enriches the two source products"),Controller))return false;
        const FString Enriched=Controller->EnrichSnapshotForAutomation(Simulation.Snapshot(Account,FString()));const auto Snapshot=Decode(Enriched);
        const auto Offers=BYMUIAutomation::BuildStoreExpansionFixture(Enriched,TEXT("Overdrive"),TEXT("POD"));
        if(!Ready(*this,Offers))return false;
        TestEqual(TEXT("Original boost ordering starts with Production Overdrive"),Str(Decode(Offers.ReadState()),TEXT("firstProduct")),FString(TEXT("POD")));
        TestEqual(TEXT("Original boost ordering ends with Hatchery Stage3"),Str(Decode(Offers.ReadState()),TEXT("lastProduct")),FString(TEXT("HOD3")));
        for(const TCHAR* Code:{TEXT("POD"),TEXT("FIX")})
        {
            const auto Item=Product(Snapshot,Code);TestFalse(TEXT("Original title is available"),Str(Item,TEXT("name")).IsEmpty());
            TestEqual(TEXT("Exact original hammer icon is retained"),Str(Item,TEXT("texture")),FString(TEXT("source_client/shapes/366.png")));
            const auto Title=StaticCastSharedPtr<STextBlock>(Offers.Probes.FindChecked(FName(*(TEXT("StoreTitle_")+FString(Code)))));
            TestEqual(TEXT("Native row shows actual local source title"),Title->GetText().ToString(),Str(Item,TEXT("name")));
            const auto Fixture=BYMUIAutomation::BuildStoreExpansionFixture(Enriched,TEXT("Confirm"),Code);
            if(!Ready(*this,Fixture))return false;
            TestTrue(TEXT("Current real offer enables native confirmation"),Fixture.Probes.FindChecked(FName(TEXT("StoreConfirm")))->IsEnabled());
            for(float DPI:{1.f,1.5f,2.f})for(const FVector2D Viewport:{FVector2D(1920,1080),FVector2D(800,600),FVector2D(640,360),FVector2D(720,1280)})
            {
                double Time=0;const auto Geometry=Layout(Fixture,Viewport,DPI,Time);const auto Frame=ProbeGeometry(*this,Fixture,Geometry,TEXT("Frame"));if(!Frame)return false;
                for(const TCHAR* Probe:{TEXT("StoreOffer"),TEXT("StoreArt"),TEXT("StoreConfirm"),TEXT("StoreCancel"),TEXT("Actions"),TEXT("Status")})
                {const auto G=ProbeGeometry(*this,Fixture,Geometry,Probe);if(!G)return false;TestTrue(FString(Probe)+TEXT(" remains within the native purchase frame"),Inside(*G,*Frame,2.));}
                const auto Art=ProbeGeometry(*this,Fixture,Geometry,TEXT("StoreArt"));
                if(Art)TestTrue(TEXT("Original icon retains72by73aspect"),FMath::IsNearlyEqual(static_cast<double>(Art->GetLocalSize().X/Art->GetLocalSize().Y),72./73.,.001));
            }
            if(FString(Code)==TEXT("FIX"))
            {
                TestTrue(TEXT("Repair fixture includes damaged buildings beyond the priced active repair"),Num(Item,TEXT("damagedCount"))>Num(Item,TEXT("repairCount")));
                const auto Description=StaticCastSharedPtr<STextBlock>(Offers.Probes.FindChecked(FName(TEXT("StoreDescription_FIX"))));
                TestFalse(TEXT("Source count placeholder is resolved in native repair text"),Description->GetText().ToString().Contains(TEXT("{count}")));
                auto Changed=Decode(Enriched);Product(Changed,Code)->SetNumberField(TEXT("missingHealth"),Num(Item,TEXT("missingHealth"))+1);
                Fixture.UpdateSnapshot(Encode(Changed));TestFalse(TEXT("New damage invalidates native repair consent"),Fixture.Probes.FindChecked(FName(TEXT("StoreConfirm")))->IsEnabled());
                Fixture.InvokePrimaryAction();TestTrue(TEXT("Changed repair effect emits no purchase"),Fixture.ObservedAction->IsEmpty());
                Changed=Decode(Enriched);Product(Changed,Code)->SetStringField(TEXT("repairKey"),TEXT("changed-job"));
                Fixture.UpdateSnapshot(Encode(Changed));TestFalse(TEXT("Changed repair job identity invalidates consent"),Fixture.Probes.FindChecked(FName(TEXT("StoreConfirm")))->IsEnabled());
                Changed=Decode(Enriched);Product(Changed,Code)->SetNumberField(TEXT("price"),FMath::Max(0.,Num(Item,TEXT("price"))-1));
                Product(Changed,Code)->SetNumberField(TEXT("missingHealth"),Num(Item,TEXT("missingHealth"))*.9);
                Fixture.UpdateSnapshot(Encode(Changed));TestTrue(TEXT("Smaller cheaper repair within frozen consent remains available"),Fixture.Probes.FindChecked(FName(TEXT("StoreConfirm")))->IsEnabled());
            }
            Fixture.UpdateSnapshot(Enriched);Fixture.InvokePrimaryAction();
            TestTrue(TEXT("Native purchase action uses authoritative shopBuy"),Fixture.ObservedAction->StartsWith(TEXT("shopBuy:")));
            const FString Actual=Fixture.ObservedAction->Mid(8);const auto Request=Decode(Actual);
            TestEqual(TEXT("Source product code is captured"),Str(Request,TEXT("code")),FString(Code));
            TestEqual(TEXT("Shiny ceiling is frozen"),Num(Request,TEXT("maxPrice")),Num(Item,TEXT("price")));
            if(FString(Code)==TEXT("FIX"))
            {
                TestEqual(TEXT("Repair identity is frozen"),Str(Request,TEXT("repairKey")),Str(Item,TEXT("repairKey")));
                TestEqual(TEXT("All affected damage is disclosed and bounded"),Num(Request,TEXT("maxDamage")),Num(Item,TEXT("missingHealth")));
                TestEqual(TEXT("All affected structures are bounded"),Num(Request,TEXT("maxCount")),Num(Item,TEXT("damagedCount")));
            }
            FBYMSimulation Fresh;if(!Fresh.Initialize(Save,Error)){AddError(Error);return false;}
            TestTrue(TEXT("Actual host accepts the native purchase payload"),Flag(Decode(Fresh.Execute(Account,TEXT("shopBuy"),Actual)),TEXT("ok")));
            TestFalse(TEXT("Pending confirmation cannot be submitted twice"),Fixture.Probes.FindChecked(FName(TEXT("StoreConfirm")))->IsEnabled());
            if(FString(Code)==TEXT("POD"))
            {
                const FString Active=Controller->EnrichSnapshotForAutomation(Fresh.Snapshot(Account,FString()));
                const auto Collector=BYMUIAutomation::BuildStoreExpansionFixture(Active,TEXT("Collector"),TEXT("POD"));
                TestTrue(TEXT("Collector shows the active twofold harvest bonus"),Str(Decode(Collector.ReadState()),TEXT("productionClock")).Contains(TEXT("2x harvests")));
                TestTrue(TEXT("Collector exposes the Production Overdrive shortcut"),Collector.Probes.Contains(FName(TEXT("ProductionShortcut"))));
                Collector.InvokePrimaryAction();TestEqual(TEXT("Collector shortcut selects Production Overdrive"),Str(Decode(Collector.ReadState()),TEXT("selected")),FString(TEXT("POD")));
                TestEqual(TEXT("Collector shortcut opens General Store"),Str(Decode(Collector.ReadState()),TEXT("popup")),FString(TEXT("Store")));
            }
        }
        const auto Start=BYMUIAutomation::BuildStoreExpansionFixture(Enriched,TEXT("StartRepairs"),TEXT("FIX"));
        TestTrue(TEXT("Native repair page exposes the free repair-start action"),Start.Probes.Contains(FName(TEXT("StartAllRepairs"))));
        for(float DPI:{1.f,1.5f,2.f})for(const FVector2D Viewport:{FVector2D(1920,1080),FVector2D(800,600),FVector2D(640,360),FVector2D(720,1280)})
        {
            double Time=0;const auto Geometry=Layout(Start,Viewport,DPI,Time);const auto Frame=ProbeGeometry(*this,Start,Geometry,TEXT("Frame"));if(!Frame)return false;
            for(const TCHAR* Probe:{TEXT("StartAllRepairs"),TEXT("StoreBuy"),TEXT("Actions"),TEXT("Status"),TEXT("StoreBoostClocks")})
            {const auto G=ProbeGeometry(*this,Start,Geometry,Probe);if(!G)return false;TestTrue(FString(Probe)+TEXT(" remains visible within the native repair store frame"),Inside(*G,*Frame,2.));}
        }
        Start.InvokePrimaryAction();TestTrue(TEXT("Free action emits the distinct repairAll command"),Start.ObservedAction->StartsWith(TEXT("repairAll:")));
        const double ShinyBefore=Num(Child(Child(Snapshot,TEXT("home")),TEXT("shop")),TEXT("shiny"));
        TestTrue(TEXT("Host accepts actual free-repair action payload"),Flag(Decode(Simulation.Execute(Account,TEXT("repairAll"),Start.ObservedAction->Mid(10))),TEXT("ok")));
        const auto After=Decode(Simulation.Snapshot(Account,FString()));
        TestEqual(TEXT("Starting repairs does not spend Shiny"),Num(Child(Child(After,TEXT("home")),TEXT("shop")),TEXT("shiny")),ShinyBefore);
        TestEqual(TEXT("Free action starts all four damaged collector repairs"),Num(Product(After,TEXT("FIX")),TEXT("repairCount")),static_cast<double>(Damaged));
        const auto Cancel=BYMUIAutomation::BuildStoreExpansionFixture(Enriched,TEXT("Confirm"),TEXT("FIX"));Cancel.InvokeCancelAction();
        TestTrue(TEXT("Cancel sends neither free nor paid repair"),Cancel.ObservedAction->IsEmpty());
        TestFalse(TEXT("Cancel clears repair consent"),Flag(Decode(Cancel.ReadState()),TEXT("quoteCurrent")));
        return true;
    }
}
#endif
