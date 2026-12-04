#include "BYMSimulation.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "BYMSettings.h"
#include "Dom/JsonValue.h"
#include "Interfaces/IPluginManager.h"
#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"

namespace BYMTrapMapTests
{
    using FObject = TSharedPtr<FJsonObject>;
    using FArray = TArray<TSharedPtr<FJsonValue>>;
    const FString Owner(TEXT("trap-map-owner")), Other(TEXT("trap-map-other"));
    const FString CellId(TEXT("cell-47-21")), YardId(TEXT("map-cell-47-21"));
    const FString TrapId(TEXT("source-automation-trap"));
    struct FSettingsGuard
    {
        UBYMSettings* S = GetMutableDefault<UBYMSettings>();
        const int32 Bots = S->RivalBotCount, Percent = S->BeginnerRivalPercent, Starting = S->StartingResources, Cells = S->YardCells;
        const float Production = S->ResourceProductionMultiplier;
        FSettingsGuard() { S->RivalBotCount = 0; S->BeginnerRivalPercent = 0; S->StartingResources = 5000; S->YardCells = 40; S->ResourceProductionMultiplier = 0; }
        ~FSettingsGuard() { S->RivalBotCount = Bots; S->BeginnerRivalPercent = Percent; S->StartingResources = Starting; S->YardCells = Cells; S->ResourceProductionMultiplier = Production; }
    };
    FObject Obj() { return MakeShared<FJsonObject>(); }
    FObject Decode(const FString& Text) { FObject O; FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), O); return O; }
    FString Encode(const FObject& O) { FString Text; FJsonSerializer::Serialize(O.ToSharedRef(), TJsonWriterFactory<>::Create(&Text)); return Text; }
    FObject Clone(const FObject& O) { return Decode(Encode(O)); }
    FObject Child(const FObject& O, const TCHAR* Key) { const FObject* V = nullptr; return O && O->TryGetObjectField(Key, V) && V ? *V : FObject(); }
    FArray Array(const FObject& O, const TCHAR* Key) { const FArray* V = nullptr; return O && O->TryGetArrayField(Key, V) && V ? *V : FArray(); }
    double Number(const FObject& O, const TCHAR* Key) { double V = 0; if (O) O->TryGetNumberField(Key, V); return V; }
    FString String(const FObject& O, const TCHAR* Key) { FString V; if (O) O->TryGetStringField(Key, V); return V; }
    bool Flag(const FObject& O, const TCHAR* Key) { bool V = false; return O && O->TryGetBoolField(Key, V) && V; }
    FObject Find(const FArray& Values, const FString& Id, const TCHAR* Key = TEXT("id"))
    { for (const auto& V : Values) if (V && V->Type == EJson::Object && String(V->AsObject(), Key) == Id) return V->AsObject(); return nullptr; }
    FObject Yard(const FObject& Save, const FString& Id = Owner) { return Find(Array(Save, TEXT("yards")), Id); }
    FObject Site(const FObject& Save) { return Find(Array(Child(Save, TEXT("worldMap")), TEXT("sites")), CellId, TEXT("cell")); }
    FObject Building(const FObject& Y, int32 Type)
    { for (const auto& V : Array(Y, TEXT("buildings"))) if (Number(V->AsObject(), TEXT("type")) == Type) return V->AsObject(); return nullptr; }
    FObject Execute(FBYMSimulation& S, const TCHAR* Op, const FObject& P, const FString& Actor = Owner)
    { return Decode(S.Execute(Actor, Op, Encode(P))); }
    FObject Request() { FObject P = Obj(); P->SetStringField(TEXT("cell"), CellId); return P; }
    FObject Select(FBYMSimulation& S, const FString& Actor = Owner)
    {
        FObject P = Obj(); P->SetNumberField(TEXT("radius"), 1); P->SetStringField(TEXT("selected"), CellId);
        return Child(Child(Execute(S, TEXT("mapView"), P, Actor), TEXT("map")), TEXT("selected"));
    }
    FObject Visible(FBYMSimulation& S, const FString& Actor = Owner) { return Child(Decode(S.Snapshot(Actor, YardId)), TEXT("yard")); }
    bool Load(FAutomationTestBase& Test, FBYMSimulation& S, const FObject& Save, const FString& Rules = FString())
    {
        if (!Rules.IsEmpty() && !S.SetMapRulesForAutomation(Rules)) { Test.AddError(TEXT("Cannot install pre-initialization map fixture.")); return false; }
        FString Error; if (S.Initialize(Save, Error)) return true;
        Test.AddError(TEXT("Trap map fixture load: ") + Error); return false;
    }
    FObject BaseSave(FAutomationTestBase& Test)
    {
        FBYMSimulation Seed; if (!Load(Test, Seed, nullptr)) return nullptr;
        FString Error;
        if (!Seed.AddPlayer(Owner, Owner, Error) || !Seed.AddPlayer(Other, Other, Error)) { Test.AddError(Error); return nullptr; }
        FObject Save = Seed.Serialize();
        for (const FString& Id : {Owner, Other})
        {
            const FObject Y = Yard(Save, Id), Town = Building(Y, 14); FObject Room = Clone(Building(Y, 8));
            Town->SetNumberField(TEXT("level"), 6); Town->SetNumberField(TEXT("targetLevel"), 6); Town->SetNumberField(TEXT("hp"), 200000);
            Room->SetStringField(TEXT("id"), Id + TEXT("-map-room")); Room->SetNumberField(TEXT("type"), 11);
            Room->SetNumberField(TEXT("level"), 2); Room->SetNumberField(TEXT("targetLevel"), 2); Room->SetNumberField(TEXT("hp"), 10000);
            Room->SetNumberField(TEXT("x"), 40); Room->SetNumberField(TEXT("y"), 1);
            FArray Buildings = Array(Y, TEXT("buildings")); Buildings.Add(MakeShared<FJsonValueObject>(Room)); Y->SetArrayField(TEXT("buildings"), Buildings);
            Child(Y, TEXT("economy"))->SetArrayField(TEXT("mushrooms"), FArray());
            for (const TCHAR* Key : {TEXT("twigs"), TEXT("pebbles"), TEXT("putty"), TEXT("goo")}) Child(Y, TEXT("resources"))->SetNumberField(Key, 200000000);
            FObject Army = Obj(); Army->SetNumberField(TEXT("C1"), 20); Y->SetObjectField(TEXT("army"), Army);
        }
        return Save;
    }
    FString SyntheticRules(FAutomationTestBase& Test, int32& OriginalCount)
    {
        const TSharedPtr<IPlugin> Plugin = IPluginManager::Get().FindPlugin(TEXT("BackyardMMO")); FString Text;
        if (!Plugin || !FFileHelper::LoadFileToString(Text, *FPaths::Combine(Plugin->GetContentDir(), TEXT("Data/maproom-rules.json"))))
        { Test.AddError(TEXT("Bundled source map rules are required.")); return FString(); }
        const FObject Rules = Decode(Text); const FArray Templates = Array(Rules, TEXT("templates"));
        Test.TestEqual(TEXT("All twenty-six authored templates remain available"), Templates.Num(), 26);
        int32 BundledTraps = 0; FObject Template;
        for (const auto& V : Templates)
        {
            const FObject T = V->AsObject(); if (String(T, TEXT("key")) == TEXT("resources_30")) Template = T;
            for (const auto& B : Array(T, TEXT("buildings"))) if (Number(B->AsObject(), TEXT("type")) == 24 || Number(B->AsObject(), TEXT("type")) == 117) ++BundledTraps;
        }
        Test.TestEqual(TEXT("Released original templates contain no invented trap placements"), BundledTraps, 0);
        if (!Template) { Test.AddError(TEXT("Original resources_30 template is missing.")); return FString(); }
        FArray Buildings = Array(Template, TEXT("buildings")); OriginalCount = Buildings.Num();
        // Explicitly synthetic fixture: preserve every authored structure, add
        // one catalog trap through the real template parser in this instance.
        FObject Trap = Obj(); Trap->SetStringField(TEXT("id"), TEXT("automation-trap")); Trap->SetNumberField(TEXT("type"), 24);
        Trap->SetNumberField(TEXT("level"), 1); Trap->SetNumberField(TEXT("sourceX"), -500); Trap->SetNumberField(TEXT("sourceY"), -400);
        Trap->SetObjectField(TEXT("source"), Obj()); Buildings.Add(MakeShared<FJsonValueObject>(Trap)); Template->SetArrayField(TEXT("buildings"), Buildings);
        return Encode(Rules);
    }
    FObject OwnedSave(FAutomationTestBase& Test, const FString& Rules, const FObject& Base)
    {
        FBYMSimulation S; if (!Load(Test, S, Base, Rules)) return nullptr;
        const FObject Public = Select(S); if (!Public) { Test.AddError(TEXT("Original resource outpost cannot be selected.")); return nullptr; }
        FObject Save = S.Serialize(), World = Child(Save, TEXT("worldMap"));
        FObject Cell = Obj(); Cell->SetStringField(TEXT("id"), CellId); Cell->SetStringField(TEXT("yard"), YardId);
        Cell->SetStringField(TEXT("parent"), String(Public, TEXT("parentId"))); Cell->SetStringField(TEXT("owner"), Owner);
        for (const TCHAR* Key : {TEXT("x"), TEXT("y"), TEXT("kind"), TEXT("level")}) Cell->SetNumberField(Key, Number(Public, Key));
        Cell->SetNumberField(TEXT("revision"), 1); Cell->SetNumberField(TEXT("shieldUntil"), 0); Cell->SetNumberField(TEXT("destroyedUntil"), 0); Cell->SetBoolField(TEXT("homeDefense"), false);
        FArray Cells = Array(World, TEXT("cells")); Cells.Add(MakeShared<FJsonValueObject>(Cell)); World->SetArrayField(TEXT("cells"), Cells);
        FObject SavedSite = Obj(); SavedSite->SetStringField(TEXT("cell"), CellId); SavedSite->SetStringField(TEXT("buildingEncoding"), TEXT("source-delta-v1"));
        SavedSite->SetArrayField(TEXT("buildings"), FArray()); SavedSite->SetObjectField(TEXT("army"), Obj());
        SavedSite->SetNumberField(TEXT("lastEconomy"), Number(Yard(Save), TEXT("lastEconomy")));
        FObject Resources = Obj(); for (const TCHAR* Key : {TEXT("twigs"), TEXT("pebbles"), TEXT("putty"), TEXT("goo")}) Resources->SetNumberField(Key, 0);
        SavedSite->SetObjectField(TEXT("resources"), Resources); FArray Sites = Array(World, TEXT("sites")); Sites.Add(MakeShared<FJsonValueObject>(SavedSite)); World->SetArrayField(TEXT("sites"), Sites);
        return Save;
    }
    void RemoveTrap(const FObject& Save)
    { FArray Removed; Removed.Add(MakeShared<FJsonValueString>(TrapId)); Site(Save)->SetArrayField(TEXT("removedTraps"), Removed); }
    FObject Delta(const FObject& Source, double Fraction)
    {
        FObject Row = Obj(); Row->SetStringField(TEXT("id"), String(Source, TEXT("id")));
        for (const TCHAR* Key : {TEXT("x"), TEXT("y")}) Row->SetNumberField(Key, Number(Source, Key));
        Row->SetNumberField(TEXT("hp"), Number(Source, TEXT("hp")) * Fraction); Row->SetBoolField(TEXT("repairing"), false); return Row;
    }

    IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMTrapMapPersistenceTest, "BackyardMMO.TrapMap.StrictConsumedSourcePersistenceAndLegacyMigration",
        EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
    bool FBYMTrapMapPersistenceTest::RunTest(const FString& Parameters)
    {
        FSettingsGuard Guard; int32 OriginalCount = 0; const FString Rules = SyntheticRules(*this, OriginalCount);
        const FObject Base = BaseSave(*this); if (!Base || Rules.IsEmpty()) return false;
        const FObject Owned = OwnedSave(*this, Rules, Base); if (!Owned) return false;
        FBYMSimulation Armed; if (!Load(*this, Armed, Owned, Rules)) return false;
        const FObject Public = Visible(Armed); const FObject Trap = Find(Array(Public, TEXT("buildings")), TrapId);
        if (!TestTrue(TEXT("The territory owner receives its synthetic source trap"), Trap.IsValid())) return false;
        TestEqual(TEXT("Synthetic fixture retains all original structures"), Array(Public, TEXT("buildings")).Num(), OriginalCount + 1);
        TestFalse(TEXT("Rules cannot change after host initialization"), Armed.SetMapRulesForAutomation(Rules));
        TestFalse(TEXT("An unrelated player cannot see the armed territory trap"), Find(Array(Visible(Armed, Other), TEXT("buildings")), TrapId).IsValid());
        FBYMSimulation Unmodified; if (!Load(*this, Unmodified, Base)) return false;
        const FObject Ordinary = Visible(Unmodified);
        TestFalse(TEXT("Per-instance rules override never contaminates ordinary simulations"), Find(Array(Ordinary, TEXT("buildings")), TrapId).IsValid());
        for (const TCHAR* Key : {TEXT("minX"), TEXT("minY"), TEXT("maxX"), TEXT("maxY"), TEXT("width"), TEXT("height")})
            TestEqual(FString(TEXT("Hidden source traps cannot change public yard bounds: ")) + Key, Number(Public, Key), Number(Ordinary, Key));
        FObject OutsideRules = Decode(Rules);
        for (const auto& V : Array(OutsideRules, TEXT("templates"))) if (String(V->AsObject(), TEXT("key")) == TEXT("resources_30"))
            for (const auto& B : Array(V->AsObject(), TEXT("buildings"))) if (String(B->AsObject(), TEXT("id")) == TEXT("automation-trap"))
                B->AsObject()->SetNumberField(TEXT("sourceX"), -100000);
        FBYMSimulation Outside; Outside.SetMapRulesForAutomation(Encode(OutsideRules)); FString OutsideError;
        TestFalse(TEXT("An out-of-bounds source trap is rejected, never moved or disclosed through larger bounds"), Outside.Initialize(Base, OutsideError));
        TestFalse(TEXT("An invalid source trap produces a diagnostic"), OutsideError.IsEmpty());

        FObject Consumed = Clone(Owned); RemoveTrap(Consumed);
        FBYMSimulation Reloaded; if (!Load(*this, Reloaded, Consumed, Rules)) return false;
        TestFalse(TEXT("A consumed source trap stays absent when the authored template is reconstructed"), Find(Array(Visible(Reloaded), TEXT("buildings")), TrapId).IsValid());
        TestEqual(TEXT("Consumption preserves every other original structure"), Array(Visible(Reloaded), TEXT("buildings")).Num(), OriginalCount);
        const FObject RoundTrip = Reloaded.Serialize(); const FArray Removed = Array(Site(RoundTrip), TEXT("removedTraps"));
        TestEqual(TEXT("The host writes one explicit consumed-trap tombstone"), Removed.Num(), 1);
        if (!Removed.IsEmpty()) TestEqual(TEXT("Tombstone preserves its actual source identity"), Removed[0]->AsString(), TrapId);
        FBYMSimulation Second; if (!Load(*this, Second, RoundTrip, Rules)) return false;
        Execute(Second, TEXT("mapRepair"), Request());
        TestFalse(TEXT("Repair cannot recreate a consumed single-use trap"), Find(Array(Visible(Second), TEXT("buildings")), TrapId).IsValid());

        FObject Legacy = Clone(Owned); FArray FullRows;
        for (const auto& V : Array(Public, TEXT("buildings"))) FullRows.Add(MakeShared<FJsonValueObject>(Delta(V->AsObject(), String(V->AsObject(), TEXT("id")) == TrapId ? 0 : 1)));
        Site(Legacy)->RemoveField(TEXT("buildingEncoding")); Site(Legacy)->SetArrayField(TEXT("buildings"), FullRows);
        FBYMSimulation Old; if (!Load(*this, Old, Legacy, Rules)) return false;
        TestFalse(TEXT("Legacy HP-zero traps migrate as already fired"), Find(Array(Visible(Old), TEXT("buildings")), TrapId).IsValid());
        Execute(Old, TEXT("mapRepair"), Request());
        TestEqual(TEXT("Legacy fired state becomes an explicit durable tombstone"), Array(Site(Old.Serialize()), TEXT("removedTraps")).Num(), 1);
        TestFalse(TEXT("Legacy dead traps cannot obtain free repair"), Find(Array(Visible(Old), TEXT("buildings")), TrapId).IsValid());

        auto Reject = [&](const FObject& Bad, const TCHAR* Label)
        {
            FBYMSimulation Invalid; Invalid.SetMapRulesForAutomation(Rules); FString Error;
            TestFalse(Label, Invalid.Initialize(Bad, Error)); TestFalse(TEXT("Corrupt source-trap saves include a diagnostic"), Error.IsEmpty());
        };
        FObject Bad = Clone(Consumed); FArray Items; Items.Add(MakeShared<FJsonValueString>(TEXT("unknown-trap"))); Site(Bad)->SetArrayField(TEXT("removedTraps"), Items); Reject(Bad, TEXT("Unknown trap identity is rejected"));
        Bad = Clone(Consumed); Items.Empty(); Items.Add(MakeShared<FJsonValueString>(TEXT("source-0"))); Site(Bad)->SetArrayField(TEXT("removedTraps"), Items); Reject(Bad, TEXT("An ordinary source structure cannot be deleted through trap tombstones"));
        Bad = Clone(Consumed); Items = Array(Site(Bad), TEXT("removedTraps")); Items.Add(MakeShared<FJsonValueString>(TrapId)); Site(Bad)->SetArrayField(TEXT("removedTraps"), Items); Reject(Bad, TEXT("Duplicate consumed trap is rejected"));
        Bad = Clone(Consumed); Site(Bad)->SetStringField(TEXT("removedTraps"), TrapId); Reject(Bad, TEXT("A non-array tombstone field is rejected"));
        Bad = Clone(Consumed); Items.Empty(); Items.Add(MakeShared<FJsonValueNumber>(24)); Site(Bad)->SetArrayField(TEXT("removedTraps"), Items); Reject(Bad, TEXT("A non-string tombstone identity is rejected"));
        Bad = Clone(Consumed); Items.Empty(); Items.Add(MakeShared<FJsonValueObject>(Delta(Trap, 1))); Site(Bad)->SetArrayField(TEXT("buildings"), Items); Reject(Bad, TEXT("A trap cannot be both live delta and consumed tombstone"));
        Bad = Clone(Legacy); RemoveTrap(Bad); Reject(Bad, TEXT("Legacy full-row encoding cannot silently accept trap deletion tombstones"));
        Bad = Clone(Legacy); Items = Array(Site(Bad), TEXT("buildings")); Items.RemoveAt(0); Site(Bad)->SetArrayField(TEXT("buildings"), Items); Reject(Bad, TEXT("Legacy exact source-template count remains mandatory"));
        return true;
    }

    IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMTrapMapCombatTest, "BackyardMMO.TrapMap.LiveConsumptionCaptureAndStableObjective",
        EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
    bool FBYMTrapMapCombatTest::RunTest(const FString& Parameters)
    {
        FSettingsGuard Guard; int32 OriginalCount = 0; const FString Rules = SyntheticRules(*this, OriginalCount);
        const FObject Base = BaseSave(*this); if (!Base || Rules.IsEmpty()) return false;
        const FObject Owned = OwnedSave(*this, Rules, Base); if (!Owned) return false;
        FBYMSimulation Active; if (!Load(*this, Active, Owned, Rules)) return false;
        const FObject Before = Visible(Active); const FArray OriginalBuildings = Array(Before, TEXT("buildings"));
        if (!TestTrue(TEXT("The actual territory fixture starts with its armed trap"), Find(OriginalBuildings, TrapId).IsValid())) return false;
        const FObject Quote = Select(Active, Other); FObject Attack = Request();
        Attack->SetStringField(TEXT("expectedOwner"), String(Quote, TEXT("ownerId")));
        Attack->SetNumberField(TEXT("expectedRevision"), Number(Quote, TEXT("attackRevision")));
        Attack->SetObjectField(TEXT("maxCost"), Clone(Child(Quote, TEXT("attackCost"))));
        if (!TestTrue(TEXT("A genuine quoted territory attack begins"), Flag(Execute(Active, TEXT("mapInvade"), Attack, Other), TEXT("ok")))) return false;
        FObject Deploy = Obj(); Deploy->SetStringField(TEXT("type"), TEXT("C1")); Deploy->SetNumberField(TEXT("count"), 1);
        Deploy->SetNumberField(TEXT("x"), 0); Deploy->SetNumberField(TEXT("y"), 0);
        if (!TestTrue(TEXT("The host accepts a real near-corner ground deployment"), Flag(Execute(Active, TEXT("deploy"), Deploy, Other), TEXT("ok")))) return false;
        double Now = Number(Decode(Active.Snapshot(Other, YardId)), TEXT("now"));
        bool Consumed = false;
        for (int32 Step = 0; Step < 100 && !Consumed; ++Step)
        {
            Now += .05; Active.Tick(Now, .05f);
            Consumed = !Find(Array(Visible(Active), TEXT("buildings")), TrapId).IsValid();
        }
        if (!TestTrue(TEXT("A walking deployed monster triggers and consumes the actual source-site trap"), Consumed)) return false;
        const FObject ActiveSave = Active.Serialize();
        TestEqual(TEXT("Live detonation marks the site dirty and persists its consumed source ID"), Array(Site(ActiveSave), TEXT("removedTraps")).Num(), 1);
        TestEqual(TEXT("Live detonation preserves all authored non-trap buildings"), Array(Visible(Active), TEXT("buildings")).Num(), OriginalCount);
        const FObject LiveBattle = Child(Decode(Active.Snapshot(Other, YardId)), TEXT("battle"));
        TestFalse(TEXT("The public battle contains no private trap clocks"), LiveBattle && LiveBattle->HasField(TEXT("trapState")));
        TestEqual(TEXT("Only the completed detonation enters public blast history"), Array(LiveBattle, TEXT("trapBlasts")).Num(), 1);
        FBYMSimulation Resumed; if (!Load(*this, Resumed, ActiveSave, Rules)) return false;
        TestFalse(TEXT("An active battle reload does not restore its consumed template trap"), Find(Array(Visible(Resumed), TEXT("buildings")), TrapId).IsValid());

        FArray NinetyRows, EightyNineRows;
        for (const auto& V : OriginalBuildings) if (String(V->AsObject(), TEXT("id")) != TrapId)
        {
            NinetyRows.Add(MakeShared<FJsonValueObject>(Delta(V->AsObject(), .10)));
            EightyNineRows.Add(MakeShared<FJsonValueObject>(Delta(V->AsObject(), .11)));
        }
        FObject ArmedDamage = Clone(Owned); Site(ArmedDamage)->SetArrayField(TEXT("buildings"), NinetyRows);
        FBYMSimulation Armed; if (!Load(*this, Armed, ArmedDamage, Rules)) return false;
        TestEqual(TEXT("An armed hidden consumable does not dilute the ninety-percent objective"), Number(Select(Armed), TEXT("destructionPercent")), 90.);
        FObject GoneDamage = Clone(ArmedDamage); RemoveTrap(GoneDamage);
        FBYMSimulation Gone; if (!Load(*this, Gone, GoneDamage, Rules)) return false;
        TestEqual(TEXT("Consuming the trap does not shift the capture denominator"), Number(Select(Gone), TEXT("destructionPercent")), Number(Select(Armed), TEXT("destructionPercent")));
        FBYMSimulation Ordinary; if (!Load(*this, Ordinary, ArmedDamage)) return false;
        TestEqual(TEXT("The unmodified source site's old non-trap capture threshold is unchanged"), Number(Select(Ordinary), TEXT("destructionPercent")), 90.);
        FObject Below = Clone(ArmedDamage); Site(Below)->SetArrayField(TEXT("buildings"), EightyNineRows);
        FBYMSimulation BelowThreshold; if (!Load(*this, BelowThreshold, Below, Rules)) return false;
        TestTrue(TEXT("Non-trap damage below ninety percent still fails the capture requirement"), Number(Select(BelowThreshold), TEXT("destructionPercent")) < 90.);

        FObject CaptureSave = Clone(ActiveSave); Site(CaptureSave)->SetArrayField(TEXT("buildings"), NinetyRows);
        FBYMSimulation Capture; if (!Load(*this, Capture, CaptureSave, Rules)) return false;
        if (!TestTrue(TEXT("The host settles the genuine deployed territory battle"), Flag(Execute(Capture, TEXT("retreat"), Obj(), Other), TEXT("ok")))) return false;
        TestEqual(TEXT("The ninety-percent result transfers the original outpost to its attacker"), String(Select(Capture, Other), TEXT("ownerId")), Other);
        TestFalse(TEXT("Capturing territory does not rearm a consumed trap"), Find(Array(Visible(Capture, Other), TEXT("buildings")), TrapId).IsValid());
        Execute(Capture, TEXT("mapRepair"), Request(), Other);
        FBYMSimulation CapturedReload; if (!Load(*this, CapturedReload, Capture.Serialize(), Rules)) return false;
        TestEqual(TEXT("Territory ownership persists with the actual winning player"), String(Select(CapturedReload, Other), TEXT("ownerId")), Other);
        TestFalse(TEXT("Capture, repair and restart retain single-use consumption"), Find(Array(Visible(CapturedReload, Other), TEXT("buildings")), TrapId).IsValid());
        TestEqual(TEXT("Repaired captured source keeps one consumed-trap tombstone"), Array(Site(CapturedReload.Serialize()), TEXT("removedTraps")).Num(), 1);
        return true;
    }
}
#endif
