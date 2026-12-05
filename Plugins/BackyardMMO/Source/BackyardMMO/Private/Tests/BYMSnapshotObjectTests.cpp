#include "BYMSimulation.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "BYMSettings.h"
#include "Dom/JsonValue.h"
#include "Misc/AutomationTest.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"

namespace BYMSnapshotObjectTests
{
    using FObject = TSharedPtr<FJsonObject>;
    using FArray = TArray<TSharedPtr<FJsonValue>>;
    struct FSettingsGuard
    {
        UBYMSettings* Settings = GetMutableDefault<UBYMSettings>();
        int32 RivalCount = Settings->RivalBotCount;
        FSettingsGuard() { Settings->RivalBotCount = 0; }
        ~FSettingsGuard() { Settings->RivalBotCount = RivalCount; }
    };

    FObject Child(const FObject& Parent, const TCHAR* Key)
    {
        const FObject* Value = nullptr;
        return Parent && Parent->TryGetObjectField(Key, Value) && Value ? *Value : FObject();
    }
    const FArray& Rows(const FObject& Parent, const TCHAR* Key)
    {
        static const FArray Empty;
        const FArray* Value = nullptr;
        return Parent && Parent->TryGetArrayField(Key, Value) && Value ? *Value : Empty;
    }
    FObject First(const FObject& Parent, const TCHAR* Key)
    {
        const auto& Values = Rows(Parent, Key);
        return !Values.IsEmpty() && Values[0] && Values[0]->Type == EJson::Object ? Values[0]->AsObject() : nullptr;
    }
    FString Encode(const FObject& Object)
    {
        FString Text;
        if (Object) FJsonSerializer::Serialize(Object.ToSharedRef(), TJsonWriterFactory<TCHAR, TCondensedJsonPrintPolicy<TCHAR>>::Create(&Text));
        return Text;
    }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMSnapshotObjectTest, "BackyardMMO.Snapshot.DetachedHostViewAndPrivacy",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FBYMSnapshotObjectTest::RunTest(const FString& Parameters)
{
    namespace ViewTest = BYMSnapshotObjectTests;
    ViewTest::FSettingsGuard Guard;
    FString Error;
    const FString Me(TEXT("snapshot-owner")), Other(TEXT("snapshot-guest"));
    ViewTest::FObject Saved;
    {
        FBYMSimulation Seed;
        if (!Seed.Initialize(nullptr, Error) || !Seed.AddPlayer(Me, Me, Error) || !Seed.AddPlayer(Other, Other, Error))
        { AddError(Error); return false; }
        Saved = Seed.Serialize();
    }
    // Include retained records with nested arrays and objects. The local UI
    // may decorate a record but must never mutate a save or a sibling view.
    for (const auto& Entry : ViewTest::Rows(Saved, TEXT("yards")))
    {
        const ViewTest::FObject Record = MakeShared<FJsonObject>(), Item = MakeShared<FJsonObject>();
        Item->SetNumberField(TEXT("count"), 123.);
        ViewTest::FArray Items;
        Items.Add(MakeShared<FJsonValueObject>(Item));
        Record->SetArrayField(TEXT("items"), Items);
        ViewTest::FArray Log;
        Log.Add(MakeShared<FJsonValueObject>(Record));
        Entry->AsObject()->SetArrayField(TEXT("log"), Log);
    }
    FBYMSimulation Sim;
    if (!Sim.Initialize(Saved, Error)) { AddError(Error); return false; }
    const ViewTest::FObject Root = Sim.SnapshotObject(Me, Me);
    const ViewTest::FObject Home = ViewTest::Child(Root, TEXT("home")), Yard = ViewTest::Child(Root, TEXT("yard"));
    if (!TestTrue(TEXT("Home and visible yard available"), Home && Yard)) return false;
    const FString Before = Sim.Snapshot(Me, Me);
    TestTrue(TEXT("Object and wire views agree"), ViewTest::Encode(Root) == Before);
    TestFalse(TEXT("Private summary excludes buildings"), Home->HasField(TEXT("buildings")));
    TestFalse(TEXT("Private summary excludes public journeys"), Home->HasField(TEXT("juicerJourneys")));
    TestTrue(TEXT("Private controls stay in the home summary"), Home->HasField(TEXT("hcc")) && Home->HasField(TEXT("juicer"))
        && !Yard->HasField(TEXT("hcc")) && !Yard->HasField(TEXT("juicer")));
    TestTrue(TEXT("Visible yard keeps actor data and building actions"), Yard->HasField(TEXT("juicerJourneys"))
        && ViewTest::Child(ViewTest::First(Yard, TEXT("buildings")), TEXT("recycle")).IsValid());
    const ViewTest::FObject HomeItem = ViewTest::First(ViewTest::First(Home, TEXT("log")), TEXT("items"));
    const ViewTest::FObject YardItem = ViewTest::First(ViewTest::First(Yard, TEXT("log")), TEXT("items"));
    const ViewTest::FObject LastItem = ViewTest::First(ViewTest::Child(Root, TEXT("lastBattle")), TEXT("items"));
    if (!TestTrue(TEXT("Nested records retained"), HomeItem && YardItem && LastItem)) return false;
    HomeItem->SetBoolField(TEXT("local"), true);
    TestFalse(TEXT("Private decorators cannot alter a sibling record"), YardItem->HasField(TEXT("local")) || LastItem->HasField(TEXT("local")));
    LastItem->RemoveField(TEXT("count"));
    YardItem->SetNumberField(TEXT("count"), -7.);
    TestTrue(TEXT("Retained authoritative records are isolated"), Sim.Snapshot(Me, Me) == Before);
    TestTrue(TEXT("Changes never reach a later direct view"), ViewTest::Encode(Sim.SnapshotObject(Me, Me)) == Before);
    const ViewTest::FObject Away = Sim.SnapshotObject(Me, Other);
    const ViewTest::FObject Remote = ViewTest::Child(Away, TEXT("yard"));
    if (!TestTrue(TEXT("Rival view is available"), Remote.IsValid())) return false;
    TestFalse(TEXT("Rival log and shop remain private"), Remote->HasField(TEXT("log")) || Remote->HasField(TEXT("shop")));
    TestTrue(TEXT("Rival and wire views agree"), ViewTest::Encode(Away) == Sim.Snapshot(Me, Other));
    const ViewTest::FObject Unknown = Sim.SnapshotObject(TEXT("absent"), Me);
    TestTrue(TEXT("Unknown user has no view"), Unknown && Unknown->HasField(TEXT("error")) && !Unknown->HasField(TEXT("yard")));
    return true;
}
#endif
