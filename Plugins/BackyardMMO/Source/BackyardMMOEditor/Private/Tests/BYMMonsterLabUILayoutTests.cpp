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

namespace BYMUILayoutTests
{
    using FGeometryMap=TMap<const SWidget*,FGeometry>;
    bool Ready(FAutomationTestBase&,const BYMUIAutomation::FFixture&);
    FGeometryMap Layout(const BYMUIAutomation::FFixture&,const FVector2D&,float,double&);
    const FGeometry* ProbeGeometry(FAutomationTestBase&,const BYMUIAutomation::FFixture&,const FGeometryMap&,const TCHAR*);
    bool Inside(const FGeometry&,const FGeometry&,double);
}

namespace BYMLabUI
{
    using FObject=TSharedPtr<FJsonObject>;
    FObject Decode(const FString& Text){FObject O;FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text),O);return O;}
    FString Encode(const FObject& O){FString Text;FJsonSerializer::Serialize(O.ToSharedRef(),TJsonWriterFactory<>::Create(&Text));return Text;}
    FObject Child(const FObject& O,const TCHAR* K){const FObject* P=nullptr;return O&&O->TryGetObjectField(K,P)&&P?*P:FObject();}
    double Num(const FObject& O,const TCHAR* K){double V=0;if(O)O->TryGetNumberField(K,V);return V;}
    FString Str(const FObject& O,const TCHAR* K){FString V;if(O)O->TryGetStringField(K,V);return V;}
    bool Flag(const FObject& O,const TCHAR* K){bool V=false;return O&&O->TryGetBoolField(K,V)&&V;}
    FObject Lab(const FObject& Snapshot){return Child(Child(Snapshot,TEXT("home")),TEXT("lab"));}
    FObject Power(const FObject& Snapshot,const FString& Type)
    {
        const FObject State=Lab(Snapshot);const TArray<TSharedPtr<FJsonValue>>* Rows=nullptr;
        if(State&&State->TryGetArrayField(TEXT("powers"),Rows))for(const auto& Row:*Rows)if(Str(Row->AsObject(),TEXT("type"))==Type)return Row->AsObject();
        return nullptr;
    }
    bool CheckGeometry(FAutomationTestBase& Test,const BYMUIAutomation::FFixture& Fixture,bool Confirmation)
    {
        using namespace BYMUILayoutTests;
        for(float DPI:{1.f,1.5f,2.f})for(const FVector2D Viewport:{FVector2D(1920,1080),FVector2D(800,600),FVector2D(640,360),FVector2D(720,1280)})
        {
            double Time=0.;const auto Geometry=Layout(Fixture,Viewport,DPI,Time);const auto Frame=ProbeGeometry(Test,Fixture,Geometry,TEXT("Frame"));
            const auto Body=ProbeGeometry(Test,Fixture,Geometry,TEXT("Body"));if(!Frame||!Body)return false;
            const TArray<FString> Names=Confirmation?TArray<FString>{TEXT("LabConfirm"),TEXT("LabBack"),TEXT("LabTerms"),TEXT("LabStatus"),TEXT("Actions")}
                :TArray<FString>{TEXT("LabList"),TEXT("LabDetails"),TEXT("LabClock"),TEXT("LabStatus"),TEXT("LabPrimary"),TEXT("LabSecondary"),TEXT("LabBuilding"),TEXT("Actions")};
            for(const FString& Name:Names)
            {
                const auto G=ProbeGeometry(Test,Fixture,Geometry,*Name);if(!G)return false;
                Test.TestTrue(Name+TEXT(" fits the actual clipping body at this viewport and DPI"),Inside(*G,*Body,2.));
                Test.TestTrue(Name+TEXT(" fits the original popup frame"),Inside(*G,*Frame,2.));
            }
            const auto Portrait=ProbeGeometry(Test,Fixture,Geometry,TEXT("LabPortrait"));if(!Portrait)return false;
            Test.TestTrue(TEXT("Original Lab portrait retains its square aspect"),FMath::IsNearlyEqual(static_cast<double>(Portrait->GetLocalSize().X/Portrait->GetLocalSize().Y),1.,.001));
        }
        return true;
    }

    IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMMonsterLabNativeTest,"BackyardMMO.UI.MonsterLabOriginalResearchAndConsent",
        EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
    bool FBYMMonsterLabNativeTest::RunTest(const FString& Parameters)
    {
        using namespace BYMUILayoutTests;
        if(!TestTrue(TEXT("Native Slate application is initialized"),FSlateApplication::IsInitialized()))return false;
        UBYMSettings* Settings=GetMutableDefault<UBYMSettings>();const int32 Bots=Settings->RivalBotCount,Cells=Settings->YardCells;
        const auto Resources=Settings->StartingResources,Floor=Settings->ResourceStorageFloor;
        Settings->RivalBotCount=0;Settings->YardCells=80;Settings->StartingResources=100000000;Settings->ResourceStorageFloor=100000000;
        ON_SCOPE_EXIT{Settings->RivalBotCount=Bots;Settings->YardCells=Cells;Settings->StartingResources=Resources;Settings->ResourceStorageFloor=Floor;};
        FString Error;const FString Account(TEXT("native-monster-lab"));FBYMSimulation Seed;
        if(!TestTrue(TEXT("Initialize actual Lab world"),Seed.Initialize(nullptr,Error))||!TestTrue(TEXT("Create actual Lab owner"),Seed.AddPlayer(Account,Account,Error)))return false;
        const auto Save=Seed.Serialize(),Yard=Save->GetArrayField(TEXT("yards"))[0]->AsObject();
        const double Epoch=Num(Decode(Seed.Snapshot(Account,FString())),TEXT("now"))+600.;
        Yard->SetNumberField(TEXT("lastEconomy"),Epoch);
        Child(Yard,TEXT("economy"))->SetArrayField(TEXT("mushrooms"),TArray<TSharedPtr<FJsonValue>>());
        Child(Yard,TEXT("economy"))->SetNumberField(TEXT("shiny"),500000);
        for(const TCHAR* Type:{TEXT("C3"),TEXT("C4"),TEXT("C7"),TEXT("C8"),TEXT("C5"),TEXT("C9"),TEXT("C11"),TEXT("C13"),TEXT("C14"),TEXT("C12")})
            Child(Yard,TEXT("monsterLevels"))->SetNumberField(Type,4);
        TArray<TSharedPtr<FJsonValue>> Buildings=Yard->GetArrayField(TEXT("buildings"));FObject Laboratory;
        for(const auto& Value:Buildings)if(Num(Value->AsObject(),TEXT("type"))==13)Laboratory=Decode(Encode(Value->AsObject()));
        if(!TestTrue(TEXT("Starting Hatchery supplies a valid ordinary building fixture"),Laboratory.IsValid()))return false;
        Laboratory->SetStringField(TEXT("id"),TEXT("native-lab"));Laboratory->SetNumberField(TEXT("type"),116);Laboratory->SetNumberField(TEXT("level"),3);Laboratory->SetNumberField(TEXT("targetLevel"),3);
        Laboratory->SetNumberField(TEXT("hp"),24000);Laboratory->SetNumberField(TEXT("x"),1);Laboratory->SetNumberField(TEXT("y"),1);
        Buildings.Add(MakeShared<FJsonValueObject>(Laboratory));
        // A real completed Juicer exercises all five shared navigation tabs.
        const auto Juicer=Decode(Encode(Laboratory));Juicer->SetStringField(TEXT("id"),TEXT("native-lab-ui-juicer"));
        Juicer->SetNumberField(TEXT("type"),9);Juicer->SetNumberField(TEXT("level"),1);Juicer->SetNumberField(TEXT("targetLevel"),1);
        Juicer->SetNumberField(TEXT("hp"),16000);Juicer->SetNumberField(TEXT("x"),10);Buildings.Add(MakeShared<FJsonValueObject>(Juicer));
        Yard->SetArrayField(TEXT("buildings"),Buildings);
        FBYMSimulation Simulation;if(!TestTrue(TEXT("Load actual Lab prerequisites"),Simulation.Initialize(Save,Error))){AddError(Error);return false;}
        Simulation.Tick(Epoch,0);
        const FName Name=MakeUniqueObjectName(GetTransientPackage(),UWorld::StaticClass(),TEXT("BYMMonsterLabUIWorld"));
        UWorld* World=UWorld::CreateWorld(EWorldType::Editor,false,Name,GetTransientPackage(),true);if(!TestNotNull(TEXT("Create actual enrichment world"),World))return false;
        ON_SCOPE_EXIT{World->DestroyWorld(false);if(World->IsRooted())World->RemoveFromRoot();};
        FActorSpawnParameters Spawn;Spawn.ObjectFlags=RF_Transient;
        ABYMPlayerController* Controller=World->SpawnActor<ABYMPlayerController>(ABYMPlayerController::StaticClass(),FTransform::Identity,Spawn);
        if(!TestNotNull(TEXT("Actual controller enriches original Lab metadata"),Controller))return false;
        const FString Enriched=Controller->EnrichSnapshotForAutomation(Simulation.Snapshot(Account,FString()));const auto Snapshot=Decode(Enriched);
        const auto Dialog=BYMUIAutomation::BuildMonsterLabFixture(Enriched);if(!Ready(*this,Dialog)||!CheckGeometry(*this,Dialog,false))return false;
        const auto State=Decode(Dialog.ReadState());TestEqual(TEXT("All ten source powers are reachable"),Num(State,TEXT("powerCount")),10.);
        TestEqual(TEXT("Source order begins with Bolt"),Str(State,TEXT("firstPower")),FString(TEXT("C3")));
        TestEqual(TEXT("Source order ends with DAVE"),Str(State,TEXT("lastPower")),FString(TEXT("C12")));
        for(const TCHAR* Type:{TEXT("C3"),TEXT("C4"),TEXT("C7"),TEXT("C8"),TEXT("C5"),TEXT("C9"),TEXT("C11"),TEXT("C13"),TEXT("C14"),TEXT("C12")})
        {
            TestTrue(TEXT("Source ability has a real native row: ")+FString(Type),Dialog.Probes.Contains(FName(*(TEXT("LabRow_")+FString(Type)))));
            const auto Label=StaticCastSharedPtr<STextBlock>(Dialog.Probes.FindChecked(FName(*(TEXT("LabName_")+FString(Type)))));
            TestEqual(TEXT("Native row uses the original source power name"),Label->GetText().ToString(),Str(Power(Snapshot,Type),TEXT("name")));
            TestEqual(TEXT("Power uses its exact original portrait path"),Str(Power(Snapshot,Type),TEXT("portrait")),TEXT("popups/")+FString(Type)+TEXT("-LAB-150.png"));
        }
        const auto Navigation=BYMUIAutomation::BuildMonsterLabFixture(Enriched,TEXT("Navigation"));if(!Ready(*this,Navigation))return false;
        TestTrue(TEXT("The existing Monsters menu exposes the Lab shortcut"),Navigation.Probes.Contains(FName(TEXT("LabShortcut"))));
        for(float DPI:{1.f,1.5f,2.f})for(const FVector2D Viewport:{FVector2D(1920,1080),FVector2D(800,600),FVector2D(640,360),FVector2D(720,1280)})
        {
            double Time=0.;const auto Geometry=Layout(Navigation,Viewport,DPI,Time);
            for(int32 Index=0;Index<5;++Index)
            {
                const FString TabName=TEXT("MonsterTab_")+FString::FromInt(Index),LabelName=TEXT("MonsterTabLabel_")+FString::FromInt(Index);
                const auto Tab=ProbeGeometry(*this,Navigation,Geometry,*TabName),Label=ProbeGeometry(*this,Navigation,Geometry,*LabelName);
                if(!Tab||!Label)return false;
                TestTrue(TEXT("Every long monster navigation title fits its own button"),Inside(*Label,*Tab,2.));
            }
        }
        Navigation.InvokePrimaryAction();TestEqual(TEXT("The actual shortcut opens the Lab screen"),Str(Decode(Navigation.ReadState()),TEXT("popup")),FString(TEXT("MonsterLab")));
        const auto Details=BYMUIAutomation::BuildMonsterLabFixture(Enriched,TEXT("Details"));Details.InvokePrimaryAction();
        TestEqual(TEXT("Lab building upgrades remain reachable from the power screen"),Str(Decode(Details.ReadState()),TEXT("popup")),FString(TEXT("Building")));
        for(const TCHAR* Variant:{TEXT("Start"),TEXT("Instant")})
        {
            const auto Fixture=BYMUIAutomation::BuildMonsterLabFixture(Enriched,Variant,TEXT("C3"));if(!Ready(*this,Fixture)||!CheckGeometry(*this,Fixture,true))return false;
            TestTrue(TEXT("Current host quote enables research consent"),Flag(Decode(Fixture.ReadState()),TEXT("quoteCurrent")));
            auto Changed=Decode(Enriched);Lab(Changed)->SetNumberField(TEXT("revision"),Num(Lab(Changed),TEXT("revision"))+1);
            Fixture.UpdateSnapshot(Encode(Changed));TestFalse(TEXT("Changed revision disables a frozen research quote"),Fixture.Probes.FindChecked(FName(TEXT("LabConfirm")))->IsEnabled());
            Fixture.InvokePrimaryAction();TestTrue(TEXT("Stale native research consent sends nothing"),Fixture.ObservedAction->IsEmpty());
            Changed=Decode(Enriched);Lab(Changed)->SetStringField(TEXT("building"),TEXT("replacement-lab"));Fixture.UpdateSnapshot(Encode(Changed));
            TestFalse(TEXT("Replacement building invalidates original consent"),Flag(Decode(Fixture.ReadState()),TEXT("quoteCurrent")));
            Fixture.UpdateSnapshot(Enriched);Fixture.InvokePrimaryAction();
            const FString Op=FString(Variant)==TEXT("Start")?TEXT("labStart"):TEXT("labInstant");
            TestTrue(TEXT("Actual native button emits the selected host command"),Fixture.ObservedAction->StartsWith(Op+TEXT(":")));
            const FString Payload=Fixture.ObservedAction->Mid(Op.Len()+1);
            TestFalse(TEXT("Pending research immediately disables duplicate confirmation"),Fixture.Probes.FindChecked(FName(TEXT("LabConfirm")))->IsEnabled());
            FBYMSimulation Fresh;if(!Fresh.Initialize(Save,Error)){AddError(Error);return false;}Fresh.Tick(Epoch,0);
            TestTrue(TEXT("Host accepts the actual native research payload"),Flag(Decode(Fresh.Execute(Account,Op,Payload)),TEXT("ok")));
            const auto After=Decode(Fresh.Snapshot(Account,FString()));
            if(Op==TEXT("labStart"))TestFalse(TEXT("Paid start creates the actual research job"),Str(Child(Lab(After),TEXT("job")),TEXT("id")).IsEmpty());
            else TestEqual(TEXT("Instant purchase grants the researched power level"),Num(Power(After,TEXT("C3")),TEXT("level")),1.);
        }
        const auto Back=BYMUIAutomation::BuildMonsterLabFixture(Enriched,TEXT("Instant"));Back.InvokeCancelAction();
        TestEqual(TEXT("Declining consent returns to the Lab"),Str(Decode(Back.ReadState()),TEXT("popup")),FString(TEXT("MonsterLab")));
        TestFalse(TEXT("Declining consent clears the frozen offer"),Flag(Decode(Back.ReadState()),TEXT("quoteCurrent")));
        TestTrue(TEXT("Declining consent does not spend resources"),Back.ObservedAction->IsEmpty());
        const auto Start=BYMUIAutomation::BuildMonsterLabFixture(Enriched,TEXT("Start"));Start.InvokePrimaryAction();
        if(!TestTrue(TEXT("Start a real job for active research UI"),Flag(Decode(Simulation.Execute(Account,TEXT("labStart"),Start.ObservedAction->Mid(9))),TEXT("ok"))))return false;
        const auto WorkingSave=Simulation.Serialize();const FString Working=Controller->EnrichSnapshotForAutomation(Simulation.Snapshot(Account,FString()));
        const auto Running=BYMUIAutomation::BuildMonsterLabFixture(Working);
        TestTrue(TEXT("Active research clock names its source power"),Str(Decode(Running.ReadState()),TEXT("clock")).Contains(Str(Power(Snapshot,TEXT("C3")),TEXT("name"))));
        auto LimitedRefund=Decode(Working);const auto LimitedJob=Child(Lab(LimitedRefund),TEXT("job"));
        LimitedJob->SetNumberField(TEXT("refundPutty"),10);LimitedJob->SetNumberField(TEXT("lostPutty"),Num(LimitedJob,TEXT("puttyPaid"))-10);
        const auto LossFixture=BYMUIAutomation::BuildMonsterLabFixture(Encode(LimitedRefund),TEXT("Cancel"));
        const auto LossText=StaticCastSharedPtr<STextBlock>(LossFixture.Probes.FindChecked(FName(TEXT("LabTermsText"))));
        TestTrue(TEXT("Cancellation discloses storage overflow loss before consent"),LossText->GetText().ToString().Contains(TEXT("cannot fit in storage and will be lost")));
        TestTrue(TEXT("Cancellation shows the host quote's lost Putty amount"),LossText->GetText().ToString().Contains(FText::AsNumber(static_cast<int64>(Num(LimitedJob,TEXT("lostPutty")))).ToString()));
        for(const TCHAR* Variant:{TEXT("Cancel"),TEXT("Finish")})
        {
            const auto Fixture=BYMUIAutomation::BuildMonsterLabFixture(Working,Variant);if(!Ready(*this,Fixture)||!CheckGeometry(*this,Fixture,true))return false;
            auto Changed=Decode(Working);Child(Lab(Changed),TEXT("job"))->SetStringField(TEXT("id"),TEXT("new-job"));Fixture.UpdateSnapshot(Encode(Changed));
            TestFalse(TEXT("Changed active job invalidates cancellation and finish consent"),Flag(Decode(Fixture.ReadState()),TEXT("quoteCurrent")));
            Fixture.UpdateSnapshot(Working);Fixture.InvokePrimaryAction();const FString Op=FString(Variant)==TEXT("Cancel")?TEXT("labCancel"):TEXT("labFinish");
            TestTrue(TEXT("Actual native active-job action emits its host command"),Fixture.ObservedAction->StartsWith(Op+TEXT(":")));
            FBYMSimulation Fresh;if(!Fresh.Initialize(WorkingSave,Error)){AddError(Error);return false;}Fresh.Tick(Epoch,0);
            TestTrue(TEXT("Host accepts native active-job consent"),Flag(Decode(Fresh.Execute(Account,Op,Fixture.ObservedAction->Mid(Op.Len()+1))),TEXT("ok")));
            const auto After=Decode(Fresh.Snapshot(Account,FString()));TestTrue(TEXT("The active research job is cleared"),Str(Child(Lab(After),TEXT("job")),TEXT("id")).IsEmpty());
            TestEqual(TEXT("Only Finish Now grants the next power"),Num(Power(After,TEXT("C3")),TEXT("level")),Op==TEXT("labFinish")?1.:0.);
        }
        auto Locked=Decode(Enriched);Lab(Locked)->SetBoolField(TEXT("canOpen"),false);Lab(Locked)->SetStringField(TEXT("reason"),FString::ChrN(500,TEXT('W')));
        const auto LockedFixture=BYMUIAutomation::BuildMonsterLabFixture(Encode(Locked));if(!Ready(*this,LockedFixture)||!CheckGeometry(*this,LockedFixture,false))return false;
        TestFalse(TEXT("Locked Lab disables resource research"),LockedFixture.Probes.FindChecked(FName(TEXT("LabPrimary")))->IsEnabled());
        TestFalse(TEXT("Locked Lab disables instant research"),LockedFixture.Probes.FindChecked(FName(TEXT("LabSecondary")))->IsEnabled());
        const auto Pending=BYMUIAutomation::BuildMonsterLabFixture(Enriched,TEXT("Pending"));
        TestFalse(TEXT("Pending commands disable Lab action controls"),Pending.Probes.FindChecked(FName(TEXT("LabPrimary")))->IsEnabled());
        return true;
    }
}
#endif
