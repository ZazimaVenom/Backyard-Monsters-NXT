#include "BYMSimulation.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "BYMMapRoomRules.h"
#include "BYMSettings.h"
#include "Containers/StringConv.h"
#include "Dom/JsonValue.h"
#include "Misc/AutomationTest.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"

namespace BYMAccountAdmissionTests
{
using FObject = TSharedPtr<FJsonObject>;
using FArray = TArray<TSharedPtr<FJsonValue>>;

struct FSettingsGuard
{
    UBYMSettings* Settings = GetMutableDefault<UBYMSettings>();
    const int32 Bots = Settings->RivalBotCount;
    const int32 Beginners = Settings->BeginnerRivalPercent;
    const int32 Cells = Settings->YardCells;
    explicit FSettingsGuard(int32 Count = 1000)
    {
        Settings->RivalBotCount = Count;
        Settings->BeginnerRivalPercent = 15;
        Settings->YardCells = 40;
    }
    ~FSettingsGuard()
    {
        Settings->RivalBotCount = Bots;
        Settings->BeginnerRivalPercent = Beginners;
        Settings->YardCells = Cells;
    }
};

FObject Child(const FObject& Object, const TCHAR* Key)
{
    const FObject* Value = nullptr;
    return Object && Object->TryGetObjectField(Key, Value) && Value ? *Value : FObject();
}
const FArray& Array(const FObject& Object, const TCHAR* Key)
{
    static const FArray Empty;
    const FArray* Value = nullptr;
    return Object && Object->TryGetArrayField(Key, Value) && Value ? *Value : Empty;
}
FString String(const FObject& Object, const TCHAR* Key)
{
    FString Value;
    if (Object) Object->TryGetStringField(Key, Value);
    return Value;
}
double Number(const FObject& Object, const TCHAR* Key)
{
    double Value = -1;
    if (Object) Object->TryGetNumberField(Key, Value);
    return Value;
}
TMap<FString, FString> Homes(const FObject& Save)
{
    TMap<FString, FString> Result;
    for (const auto& Value : Array(Child(Save, TEXT("worldMap")), TEXT("players")))
    {
        const FObject Player = Value->AsObject();
        Result.Add(String(Player, TEXT("id")), String(Player, TEXT("home")));
    }
    return Result;
}
FString Encode(const FObject& Object)
{
    FString Text;
    FJsonSerializer::Serialize(Object.ToSharedRef(), TJsonWriterFactory<TCHAR, TCondensedJsonPrintPolicy<TCHAR>>::Create(&Text));
    return Text;
}
FObject SavedYard(const FObject& Save, const FString& Id)
{
    for (const auto& Value : Array(Save, TEXT("yards")))
        if (String(Value->AsObject(), TEXT("id")) == Id) return Value->AsObject();
    return nullptr;
}
int32 WorldSaveBytes(const FObject& Simulation)
{
    // Match SaveInternal's current envelope and condensed UTF-8 encoding. This
    // size check is distinct from native filesystem/account SaveGame testing.
    const FObject Envelope = MakeShared<FJsonObject>();
    Envelope->SetNumberField(TEXT("schema"), 2);
    Envelope->SetNumberField(TEXT("savedAt"), 1800000000.);
    Envelope->SetArrayField(TEXT("pendingRegistrations"), FArray());
    Envelope->SetObjectField(TEXT("simulation"), Simulation);
    const FString Encoded = Encode(Envelope);
    return FTCHARToUTF8(*Encoded).Length();
}
bool CheckInitialize(FAutomationTestBase& Test, FBYMSimulation& Simulation, const FObject& Save = nullptr)
{
    FString Error;
    if (Simulation.Initialize(Save, Error)) return true;
    Test.AddError(TEXT("Account admission host initialization failed: ") + Error);
    return false;
}
bool CheckAdd(FAutomationTestBase& Test, FBYMSimulation& Simulation, const FString& Id)
{
    FString Error;
    if (Simulation.AddPlayer(Id, TEXT("Admission player"), Error)) return true;
    Test.AddError(TEXT("Account admission failed for ") + Id + TEXT(": ") + Error);
    return false;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMDefaultPopulationAccountAdmissionTest,
    "BackyardMMO.AccountAdmission.Default1000RivalsAnd100Players",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FBYMDefaultPopulationAccountAdmissionTest::RunTest(const FString& Parameters)
{
    using namespace BYMAccountAdmissionTests;
    FSettingsGuard Guard;
    FBYMSimulation Simulation;
    if (!CheckInitialize(*this, Simulation)) return false;
    TestEqual(TEXT("All configured rivals remain active"), Simulation.GetActiveRivalCount(), 1000);
    const TMap<FString, FString> OriginalHomes = Homes(Simulation.Serialize());
    TestEqual(TEXT("Each rival has its original main-yard assignment"), OriginalHomes.Num(), 1000);

    TArray<FString> Accounts;
    for (int32 Index = 0; Index < 100; ++Index)
    {
        // Account identifiers use the same 32-digit form as production GUIDs.
        // These fixed examples make failures reproducible without replacing the
        // real FString hash used by native editor or packaged automation.
        const FString Id = FString::Printf(TEXT("7e9ab84f3b984402aa17e72f%08d"), Index);
        if (!CheckAdd(*this, Simulation, Id)) return false;
        Accounts.Add(Id);
        TestTrue(TEXT("The accepted account has an actual playable yard"), Simulation.HasYard(Id));
    }
    const FString RolledBack(TEXT("7e9ab84f3b984402aa17e72f00000100"));
    if (!CheckAdd(*this, Simulation, RolledBack)) return false;
    Simulation.RemovePlayer(RolledBack);
    TestFalse(TEXT("An uncommitted registration removes its yard"), Simulation.HasYard(RolledBack));

    const FObject Saved = Simulation.Serialize();
    const TMap<FString, FString> AllHomes = Homes(Saved);
    TestEqual(TEXT("One thousand rivals and one hundred human yards persist"), AllHomes.Num(), 1100);
    TestEqual(TEXT("Only real yard records are saved"), Array(Saved, TEXT("yards")).Num(), 1100);
    TestFalse(TEXT("Rolled-back registration leaves no map owner"), AllHomes.Contains(RolledBack));
    TSet<FString> UniqueHomes;
    for (const auto& Pair : AllHomes)
    {
        TestFalse(TEXT("No two owners occupy the same main-yard cell"), UniqueHomes.Contains(Pair.Value));
        UniqueHomes.Add(Pair.Value);
    }
    for (const auto& Pair : OriginalHomes)
        TestEqual(TEXT("Human registration never relocates an existing rival"), AllHomes.FindRef(Pair.Key), Pair.Value);

    TArray<FIntPoint> Positions;
    bool bSeparated = true;
    for (const auto& Value : Array(Child(Saved, TEXT("worldMap")), TEXT("cells")))
    {
        const FObject Cell = Value->AsObject();
        if (Number(Cell, TEXT("kind")) != 101) continue;
        const FIntPoint Point(static_cast<int32>(Number(Cell, TEXT("x"))), static_cast<int32>(Number(Cell, TEXT("y"))));
        TestTrue(TEXT("Every home remains inside the original world"), BYMMapRoomRules::IsValidCell(Point));
        for (const FIntPoint& Prior : Positions)
            if (BYMMapRoomRules::HexDistance(Point, Prior) < 7)
            { bSeparated = false; break; }
        Positions.Add(Point);
    }
    TestEqual(TEXT("Every admitted owner has one main-yard cell"), Positions.Num(), 1100);
    TestTrue(TEXT("Every pair retained original seven-hex main-yard separation"), bSeparated);

    FBYMSimulation Reloaded;
    if (!CheckInitialize(*this, Reloaded, Saved)) return false;
    TestEqual(TEXT("Restart retains all configured active rivals"), Reloaded.GetActiveRivalCount(), 1000);
    const TMap<FString, FString> ReloadedHomes = Homes(Reloaded.Serialize());
    TestEqual(TEXT("Restart preserves the complete account population"), ReloadedHomes.Num(), 1100);
    for (const auto& Pair : AllHomes)
        TestEqual(TEXT("Restart preserves each exact yard address"), ReloadedHomes.FindRef(Pair.Key), Pair.Value);
    for (const FString& Account : Accounts)
        TestTrue(TEXT("Previously registered accounts retain their yards after restart"), Reloaded.HasYard(Account));
    if (!CheckAdd(*this, Reloaded, RolledBack)) return false;
    TestTrue(TEXT("A new account can still register after host restart"), Reloaded.HasYard(RolledBack));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMConfigured5000AccountAdmissionTest,
    "BackyardMMO.AccountAdmission.Configured5000RivalsAnd100Players",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FBYMConfigured5000AccountAdmissionTest::RunTest(const FString& Parameters)
{
    using namespace BYMAccountAdmissionTests;
    FSettingsGuard Guard(5000);
    FObject Saved;
    {
        FBYMSimulation Simulation;
        if (!CheckInitialize(*this, Simulation)) return false;
        TestEqual(TEXT("All five thousand requested rivals are active"), Simulation.GetActiveRivalCount(), 5000);
        for (int32 Index = 0; Index < 100; ++Index)
        {
            const FString Id = FString::Printf(TEXT("53c09033917449f39d8ab76c%08d"), Index);
            if (!CheckAdd(*this, Simulation, Id)) return false;
            TestTrue(TEXT("Account registration creates its actual yard"), Simulation.HasYard(Id));
        }
        Saved = Simulation.Serialize();
    }
    const TMap<FString, FString> OriginalHomes = Homes(Saved);
    TestEqual(TEXT("All configured rivals and new accounts have durable homes"), OriginalHomes.Num(), 5100);
    const int32 EncodedBytes = WorldSaveBytes(Saved);
    TestTrue(TEXT("The five-thousand-rival world fits the existing 128 MiB host save limit"), EncodedBytes < 128 * 1024 * 1024);
    AddInfo(FString::Printf(TEXT("5000 rivals + 100 accounts: %d condensed UTF-8 world-save bytes."), EncodedBytes));
    FBYMSimulation Reloaded;
    if (!CheckInitialize(*this, Reloaded, Saved)) return false;
    TestEqual(TEXT("Five thousand rivals survive restart"), Reloaded.GetActiveRivalCount(), 5000);
    const TMap<FString, FString> ReloadedHomes = Homes(Reloaded.Serialize());
    TestEqual(TEXT("Restart retains all map owners"), ReloadedHomes.Num(), 5100);
    for (const auto& Pair : OriginalHomes)
        TestEqual(TEXT("Restart does not relocate any admitted owner"), ReloadedHomes.FindRef(Pair.Key), Pair.Value);
    if (!CheckAdd(*this, Reloaded, TEXT("53c09033917449f39d8ab76c00000100"))) return false;
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMExistingWorldPopulationGrowthTest,
    "BackyardMMO.AccountAdmission.LegacyWorldGrowsTo5000Then10000Rivals",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FBYMExistingWorldPopulationGrowthTest::RunTest(const FString& Parameters)
{
    using namespace BYMAccountAdmissionTests;
    FSettingsGuard Guard;
    const FString Owner(TEXT("35dc5ca4f135490f8845d86d403ccfa8"));
    FObject Saved;
    FString OriginalHuman;
    TMap<FString, FString> PriorHomes;
    {
        FBYMSimulation Simulation;
        if (!CheckInitialize(*this, Simulation) || !CheckAdd(*this, Simulation, Owner)) return false;
        FString Result, Error;
        if (!TestTrue(TEXT("Existing human progression is created through a real host grant"),
            Simulation.GrantAdmin(Owner, TEXT("giveshiny"), FString(), 1234,
                [](FString&) { return true; }, Result, Error))) { AddError(Error); return false; }
        Saved = Simulation.Serialize();
        OriginalHuman = Encode(SavedYard(Saved, Owner));
        PriorHomes = Homes(Saved);
        // The 0.3.9 world had an implicit 500x500 map and no dimensions.
        const FObject Map = Child(Saved, TEXT("worldMap"));
        Map->SetNumberField(TEXT("version"), 1);
        Map->RemoveField(TEXT("width")); Map->RemoveField(TEXT("height"));
    }
    for (const int32 Population : {5000, 10000})
    {
        Guard.Settings->RivalBotCount = Population;
        FBYMSimulation Simulation;
        if (!CheckInitialize(*this, Simulation, Saved)) return false;
        Saved.Reset();
        TestEqual(TEXT("Changing settings retains the complete requested rival population"), Simulation.GetActiveRivalCount(), Population);
        const FString Added = FString::Printf(TEXT("51a8307e7d39482aa7bf32de%08d"), Population);
        if (!CheckAdd(*this, Simulation, Added)) return false;
        Saved = Simulation.Serialize();
        const TMap<FString, FString> CurrentHomes = Homes(Saved);
        TestEqual(TEXT("Growth preserves the existing human's entire saved progression"), Encode(SavedYard(Saved, Owner)), OriginalHuman);
        for (const auto& Pair : PriorHomes)
            TestEqual(TEXT("Growing the world does not relocate an existing player or bot home"), CurrentHomes.FindRef(Pair.Key), Pair.Value);
        const FObject Map = Child(Saved, TEXT("worldMap"));
        TestEqual(TEXT("Expanded maps persist the new explicit dimensions schema"), Number(Map, TEXT("version")), 2.);
        const int32 Width = static_cast<int32>(Number(Map, TEXT("width")));
        TestTrue(TEXT("Additional regions append whole original 500-cell columns"), Width > 500 && Width <= 50000 && Width % 500 == 0);
        TestEqual(TEXT("The original map height remains unchanged"), Number(Map, TEXT("height")), 500.);
        const int32 EncodedBytes = WorldSaveBytes(Saved);
        TestTrue(TEXT("Expanded configured population fits the existing host save limit"), EncodedBytes < 128 * 1024 * 1024);
        AddInfo(FString::Printf(TEXT("Migrated %d rivals: %d condensed UTF-8 world-save bytes; width %d."), Population, EncodedBytes, Width));
        PriorHomes = CurrentHomes;
    }
    Guard.Settings->RivalBotCount = 1000;
    FBYMSimulation Lowered;
    if (!CheckInitialize(*this, Lowered, Saved)) return false;
    const FObject LoweredSave = Lowered.Serialize();
    TestEqual(TEXT("Lowering active rivals preserves the expanded world width"),
        Number(Child(LoweredSave, TEXT("worldMap")), TEXT("width")), Number(Child(Saved, TEXT("worldMap")), TEXT("width")));
    const TMap<FString, FString> LoweredHomes = Homes(LoweredSave);
    TestEqual(TEXT("Dormant rivals retain every saved map home"), LoweredHomes.Num(), PriorHomes.Num());
    for (const auto& Pair : PriorHomes)
        TestEqual(TEXT("Lowering active population never moves a retained home"), LoweredHomes.FindRef(Pair.Key), Pair.Value);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMWorldDimensionsValidationTest,
    "BackyardMMO.AccountAdmission.RejectInvalidSavedDimensions",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FBYMWorldDimensionsValidationTest::RunTest(const FString& Parameters)
{
    using namespace BYMAccountAdmissionTests;
    FSettingsGuard Guard(0);
    FObject Saved;
    {
        FBYMSimulation Simulation;
        if (!CheckInitialize(*this, Simulation) || !CheckAdd(*this, Simulation, TEXT("dimensions-owner"))) return false;
        Saved = Simulation.Serialize();
    }
    const FObject Map = Child(Saved, TEXT("worldMap"));
    TestEqual(TEXT("New maps record explicit dimension schema"), Number(Map, TEXT("version")), 2.);
    const double OriginalWidth = Number(Map, TEXT("width")), OriginalHeight = Number(Map, TEXT("height"));
    for (const double InvalidWidth : {-500., 0., 499., 501., 50001., 1.e20})
    {
        Map->SetNumberField(TEXT("width"), InvalidWidth);
        FBYMSimulation Rejected; FString Error;
        TestFalse(TEXT("Malformed map widths are rejected without clamping or resetting the save"), Rejected.Initialize(Saved, Error));
        TestFalse(TEXT("Malformed map width reports a useful startup error"), Error.IsEmpty());
    }
    Map->SetNumberField(TEXT("width"), OriginalWidth);
    for (const double InvalidHeight : {0., 499., 501., 1000.})
    {
        Map->SetNumberField(TEXT("height"), InvalidHeight);
        FBYMSimulation Rejected; FString Error;
        TestFalse(TEXT("Malformed map height is rejected"), Rejected.Initialize(Saved, Error));
    }
    Map->SetNumberField(TEXT("height"), OriginalHeight);
    Map->RemoveField(TEXT("width"));
    {
        FBYMSimulation Rejected; FString Error;
        TestFalse(TEXT("Schema two cannot silently default a missing width"), Rejected.Initialize(Saved, Error));
    }
    Map->SetNumberField(TEXT("width"), OriginalWidth);
    Map->RemoveField(TEXT("height"));
    {
        FBYMSimulation Rejected; FString Error;
        TestFalse(TEXT("Schema two cannot silently default a missing height"), Rejected.Initialize(Saved, Error));
    }
    Map->SetNumberField(TEXT("height"), OriginalHeight);
    FBYMSimulation Valid;
    TestTrue(TEXT("The original unmodified dimensions still reload successfully"), CheckInitialize(*this, Valid, Saved));
    return true;
}
#endif
