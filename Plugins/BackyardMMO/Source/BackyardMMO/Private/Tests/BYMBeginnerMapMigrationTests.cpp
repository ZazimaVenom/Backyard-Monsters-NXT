#include "BYMSimulation.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "BYMSettings.h"
#include "Dom/JsonValue.h"
#include "Misc/AutomationTest.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"

namespace BYMBeginnerMapMigrationTests
{
    using FObject = TSharedPtr<FJsonObject>;
    using FArray = TArray<TSharedPtr<FJsonValue>>;
    const FString Beginner(TEXT("bot-000001")), Ordinary(TEXT("bot-000002")), Human(TEXT("beginner-map-human"));
    const FString Contested(TEXT("cell-47-21")), Released(TEXT("cell-63-21"));
    const FString OrdinarySite(TEXT("cell-37-21")), HumanSite(TEXT("cell-54-21"));

    struct FSettingsGuard
    {
        UBYMSettings* S = GetMutableDefault<UBYMSettings>();
        int32 Bots = S->RivalBotCount, Percent = S->BeginnerRivalPercent, Cells = S->YardCells;
        int32 Starting = S->StartingResources, Win = S->RPWin, Loss = S->RPLoss;
        float Production = S->ResourceProductionMultiplier, Decision = S->BotDecisionSeconds;
        float Duration = S->MaximumBattleSeconds, Loot = S->InvasionLootFraction;
        FSettingsGuard()
        {
            S->RivalBotCount = 2; S->BeginnerRivalPercent = 0; S->YardCells = 100;
            S->StartingResources = 5000; S->ResourceProductionMultiplier = 0;
            S->BotDecisionSeconds = 86400; S->MaximumBattleSeconds = 300;
            S->RPWin = 25; S->RPLoss = 15; S->InvasionLootFraction = .1f;
        }
        ~FSettingsGuard()
        {
            S->RivalBotCount = Bots; S->BeginnerRivalPercent = Percent; S->YardCells = Cells;
            S->StartingResources = Starting; S->ResourceProductionMultiplier = Production;
            S->BotDecisionSeconds = Decision; S->MaximumBattleSeconds = Duration;
            S->RPWin = Win; S->RPLoss = Loss; S->InvasionLootFraction = Loot;
        }
    };
    FObject Obj() { return MakeShared<FJsonObject>(); }
    FObject Decode(const FString& Text)
    { FObject O; FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), O); return O; }
    FString Encode(const FObject& O)
    { FString Text; FJsonSerializer::Serialize(O.ToSharedRef(), TJsonWriterFactory<>::Create(&Text)); return Text; }
    FObject Clone(const FObject& O) { return Decode(Encode(O)); }
    FObject Child(const FObject& O, const TCHAR* Key)
    { const FObject* V = nullptr; return O && O->TryGetObjectField(Key, V) && V ? *V : FObject(); }
    FArray Array(const FObject& O, const TCHAR* Key)
    { const FArray* V = nullptr; return O && O->TryGetArrayField(Key, V) && V ? *V : FArray(); }
    double Number(const FObject& O, const TCHAR* Key)
    { double V = 0; if (O) O->TryGetNumberField(Key, V); return V; }
    FString String(const FObject& O, const TCHAR* Key)
    { FString V; if (O) O->TryGetStringField(Key, V); return V; }
    bool Flag(const FObject& O, const TCHAR* Key)
    { bool V = false; return O && O->TryGetBoolField(Key, V) && V; }
    FObject Find(const FArray& Items, const FString& Id, const TCHAR* Key = TEXT("id"))
    { for (const auto& V : Items) if (V && V->Type == EJson::Object && String(V->AsObject(), Key) == Id) return V->AsObject(); return nullptr; }
    FObject Yard(const FObject& Save, const FString& Id) { return Find(Array(Save, TEXT("yards")), Id); }
    FObject Cell(const FObject& Save, const FString& Id) { return Find(Array(Child(Save, TEXT("worldMap")), TEXT("cells")), Id); }
    FObject Site(const FObject& Save, const FString& Id) { return Find(Array(Child(Save, TEXT("worldMap")), TEXT("sites")), Id, TEXT("cell")); }
    FObject MapPlayer(const FObject& Save, const FString& Id) { return Find(Array(Child(Save, TEXT("worldMap")), TEXT("players")), Id); }
    FObject Building(const FObject& Y, int32 Type)
    { for (const auto& V : Array(Y, TEXT("buildings"))) if (Number(V->AsObject(), TEXT("type")) == Type) return V->AsObject(); return nullptr; }
    FString EncodedArray(const FObject& O, const TCHAR* Key)
    { FObject Wrapper = Obj(); Wrapper->SetArrayField(TEXT("items"), Array(O, Key)); return Encode(Wrapper); }
    FObject Execute(FBYMSimulation& S, const FString& Id, const TCHAR* Op, const FObject& P)
    { return Decode(S.Execute(Id, Op, Encode(P))); }
    FObject Request(const FString& Id) { FObject P = Obj(); P->SetStringField(TEXT("cell"), Id); return P; }
    FObject Select(FBYMSimulation& S, const FString& Id, const FString& CellId)
    {
        FObject P = Obj(); P->SetNumberField(TEXT("x"), -1); P->SetNumberField(TEXT("y"), -1);
        P->SetNumberField(TEXT("radius"), 1); P->SetStringField(TEXT("selected"), CellId);
        return Child(Child(Execute(S, Id, TEXT("mapView"), P), TEXT("map")), TEXT("selected"));
    }
    bool Load(FAutomationTestBase& Test, FBYMSimulation& S, const FObject& Save)
    {
        FString Error; if (S.Initialize(Save, Error)) return true;
        Test.AddError(TEXT("Beginner territory migration fixture: ") + Error); return false;
    }
    void Claim(const FObject& Save, const FObject& PublicCell, const FString& Owner)
    {
        const FString Id = String(PublicCell, TEXT("id")); FObject Saved = Cell(Save, Id);
        FObject World = Child(Save, TEXT("worldMap"));
        if (!Saved)
        {
            Saved = Obj(); Saved->SetStringField(TEXT("id"), Id);
            Saved->SetStringField(TEXT("yard"), String(PublicCell, TEXT("yardId")));
            Saved->SetStringField(TEXT("parent"), String(PublicCell, TEXT("parentId")));
            for (const TCHAR* Key : {TEXT("x"), TEXT("y"), TEXT("kind"), TEXT("level")}) Saved->SetNumberField(Key, Number(PublicCell, Key));
            Saved->SetBoolField(TEXT("homeDefense"), false); Saved->SetNumberField(TEXT("shieldUntil"), 0); Saved->SetNumberField(TEXT("destroyedUntil"), 0);
            FArray Cells = Array(World, TEXT("cells")); Cells.Add(MakeShared<FJsonValueObject>(Saved)); World->SetArrayField(TEXT("cells"), Cells);
        }
        Saved->SetStringField(TEXT("owner"), Owner); Saved->SetNumberField(TEXT("revision"), 1);
        // Captured territory must have a durable real source-template site row.
        FObject SavedSite = Obj(); SavedSite->SetStringField(TEXT("cell"), Id);
        SavedSite->SetStringField(TEXT("buildingEncoding"), TEXT("source-delta-v1")); SavedSite->SetArrayField(TEXT("buildings"), FArray());
        SavedSite->SetNumberField(TEXT("lastEconomy"), Number(Yard(Save, Owner), TEXT("lastEconomy")));
        FObject Resources = Obj(); for (const TCHAR* Key : {TEXT("twigs"), TEXT("pebbles"), TEXT("putty"), TEXT("goo")}) Resources->SetNumberField(Key, 0);
        SavedSite->SetObjectField(TEXT("resources"), Resources); SavedSite->SetObjectField(TEXT("army"), Obj());
        FArray Sites = Array(World, TEXT("sites")); Sites.Add(MakeShared<FJsonValueObject>(SavedSite)); World->SetArrayField(TEXT("sites"), Sites);
    }
    bool Deploy(FAutomationTestBase& Test, FBYMSimulation& S)
    {
        const FObject Viewed = Child(Decode(S.Snapshot(Human, FString())), TEXT("yard"));
        const int32 MinX = static_cast<int32>(Number(Viewed, TEXT("minX"))), MinY = static_cast<int32>(Number(Viewed, TEXT("minY")));
        const int32 MaxX = static_cast<int32>(Number(Viewed, TEXT("maxX"))), MaxY = static_cast<int32>(Number(Viewed, TEXT("maxY")));
        FObject P = Obj(); P->SetStringField(TEXT("type"), TEXT("C1")); P->SetNumberField(TEXT("count"), 1);
        for (int32 X = MinX; X < MaxX; ++X) for (const int32 Y : {MinY, MaxY - 1})
        { P->SetNumberField(TEXT("x"), X); P->SetNumberField(TEXT("y"), Y); if (Flag(Execute(S, Human, TEXT("deploy"), P), TEXT("ok"))) return true; }
        Test.AddError(TEXT("The real host rejected every edge deployment in the original resource outpost.")); return false;
    }

    IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMBeginnerTerritoryMigrationTest, "BackyardMMO.BeginnerRivals.OwnedTerritoryBattleSettlesBeforeMigration",
        EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
    bool FBYMBeginnerTerritoryMigrationTest::RunTest(const FString& Parameters)
    {
        FSettingsGuard Guard; FBYMSimulation Seed; if (!Load(*this, Seed, nullptr)) return false;
        FString Error; if (!Seed.AddPlayer(Human, TEXT("Territory challenger"), Error)) { AddError(Error); return false; }
        FObject Base = Seed.Serialize();
        for (const FString& Id : {Beginner, Ordinary, Human})
        {
            FObject Y = Yard(Base, Id), Town = Building(Y, 14), Room = Clone(Building(Y, 8));
            Y->RemoveField(TEXT("beginnerVersion")); Y->SetNumberField(TEXT("earnedExperience"), 100000);
            Y->SetNumberField(TEXT("rp"), Id == Human ? 0 : 1000);
            Y->SetNumberField(TEXT("nextDecision"), Number(Y, TEXT("lastEconomy")) + 86400);
            Town->SetNumberField(TEXT("level"), 6); Town->SetNumberField(TEXT("targetLevel"), 6); Town->SetNumberField(TEXT("hp"), 200000);
            // A roomy, valid fixture layout leaves the extra Map Room clear of
            // every original starter footprint. The production loader checks it.
            FArray Buildings = Array(Y, TEXT("buildings")); int32 Index = 0;
            for (const auto& V : Buildings)
            { V->AsObject()->SetNumberField(TEXT("x"), 5 + 20 * (Index % 4)); V->AsObject()->SetNumberField(TEXT("y"), 5 + 20 * (Index / 4)); ++Index; }
            Room->SetStringField(TEXT("id"), Id + TEXT("-map-room")); Room->SetNumberField(TEXT("type"), 11);
            Room->SetNumberField(TEXT("level"), 2); Room->SetNumberField(TEXT("targetLevel"), 2); Room->SetNumberField(TEXT("hp"), 10000);
            Room->SetNumberField(TEXT("x"), 100); Room->SetNumberField(TEXT("y"), 80);
            Buildings.Add(MakeShared<FJsonValueObject>(Room)); Y->SetArrayField(TEXT("buildings"), Buildings);
            Child(Y, TEXT("economy"))->SetArrayField(TEXT("mushrooms"), FArray());
            for (const TCHAR* Key : {TEXT("twigs"), TEXT("pebbles"), TEXT("putty"), TEXT("goo")})
                Child(Y, TEXT("resources"))->SetNumberField(Key, Id == Human ? 200000000 : 5000);
            FObject Army = Obj(); Army->SetNumberField(TEXT("C1"), 20); Y->SetObjectField(TEXT("army"), Army);
            // A future valid production anchor isolates real battle loot from
            // unrelated wall-clock outpost income during this short fixture.
            MapPlayer(Base, Id)->SetNumberField(TEXT("productionAt"), Number(Y, TEXT("lastEconomy")) + 3600);
        }
        FBYMSimulation Source; if (!Load(*this, Source, Base)) return false;
        const FObject TargetCell = Select(Source, Human, Contested), ReserveCell = Select(Source, Human, Released);
        const FObject OtherCell = Select(Source, Human, OrdinarySite), HumanCell = Select(Source, Human, HumanSite);
        if (!TestEqual(TEXT("Contested site is the original resource outpost"), Number(TargetCell, TEXT("kind")), 102.)
            || !TestEqual(TEXT("Reserve site is the original stronghold"), Number(ReserveCell, TEXT("kind")), 103.)
            || !TestEqual(TEXT("Other rival owns an original wild outpost"), Number(OtherCell, TEXT("kind")), 104.)
            || !TestEqual(TEXT("Human fixture owns a distinct original resource outpost"), Number(HumanCell, TEXT("kind")), 102.)) return false;
        FObject Owned = Source.Serialize();
        Claim(Owned, TargetCell, Beginner); Claim(Owned, ReserveCell, Beginner);
        Claim(Owned, OtherCell, Ordinary); Claim(Owned, HumanCell, Human);
        FBYMSimulation Active; if (!Load(*this, Active, Owned)) return false;
        for (const FString& Id : {Beginner, Ordinary, Human})
        {
            Select(Active, Id, Contested); // Enter the actual Map Room for each owner.
            for (const FString& Key : {Contested, Released})
            {
                FObject Bookmark = Request(Key); Bookmark->SetBoolField(TEXT("enabled"), true);
                if (!TestTrue(TEXT("Existing owners create real persisted bookmarks"), Flag(Execute(Active, Id, TEXT("mapBookmark"), Bookmark), TEXT("ok")))) return false;
            }
        }
        FObject Quote = Select(Active, Human, Contested), Attack = Request(Contested);
        Attack->SetStringField(TEXT("expectedOwner"), String(Quote, TEXT("ownerId")));
        Attack->SetNumberField(TEXT("expectedRevision"), Number(Quote, TEXT("attackRevision")));
        Attack->SetObjectField(TEXT("maxCost"), Clone(Child(Quote, TEXT("attackCost"))));
        if (!TestTrue(TEXT("The real quoted territory attack is admitted"), Flag(Execute(Active, Human, TEXT("mapInvade"), Attack), TEXT("ok"))) || !Deploy(*this, Active)) return false;
        FObject Engaged = Active.Serialize(), DamagedSite = Site(Engaged, Contested);
        const FObject PublicSite = Child(Decode(Active.Snapshot(Human, FString())), TEXT("yard"));
        FArray DamagedBuildings;
        for (const auto& V : Array(PublicSite, TEXT("buildings")))
        {
            const FObject B = V->AsObject(); FObject Damage = Obj(); Damage->SetStringField(TEXT("id"), String(B, TEXT("id")));
            for (const TCHAR* Key : {TEXT("x"), TEXT("y")}) Damage->SetNumberField(Key, Number(B, Key));
            Damage->SetNumberField(TEXT("hp"), Number(B, TEXT("hp")) * .10); Damage->SetBoolField(TEXT("repairing"), false);
            DamagedBuildings.Add(MakeShared<FJsonValueObject>(Damage));
        }
        DamagedSite->RemoveField(TEXT("buildingEncoding")); DamagedSite->SetArrayField(TEXT("buildings"), DamagedBuildings);
        for (const TCHAR* Key : {TEXT("twigs"), TEXT("pebbles"), TEXT("putty"), TEXT("goo")}) Child(Yard(Engaged, Human), TEXT("resources"))->SetNumberField(Key, 0);
        Guard.S->BeginnerRivalPercent = 15;
        FBYMSimulation Pending; if (!Load(*this, Pending, Engaged)) return false;
        const FObject PendingSave = Pending.Serialize();
        const FString HomeId = String(MapPlayer(PendingSave, Beginner), TEXT("home"));
        TestTrue(TEXT("A battle against owned territory defers the main owner's migration"), Pending.HasActiveBattles());
        TestEqual(TEXT("The advanced owner is still pending, not advertised as weak"), Number(Decode(Pending.Ladder(0, true)), TEXT("pendingBeginnerCount")), 1.);
        TestEqual(TEXT("The live target remains owned by the original rival"), String(Cell(PendingSave, Contested), TEXT("owner")), Beginner);
        TestEqual(TEXT("Uncontested reserve territory also stays owned until settlement"), String(Cell(PendingSave, Released), TEXT("owner")), Beginner);
        TestEqual(TEXT("The main owner's advanced Town Hall survives the live territory battle"), Number(Building(Yard(PendingSave, Beginner), 14), TEXT("level")), 6.);
        TestTrue(TEXT("The pending owner's existing world-map participation is retained"), Flag(MapPlayer(PendingSave, Beginner), TEXT("entered")));
        TestEqual(TEXT("The genuine source damage reaches the capture threshold"), Number(Select(Pending, Human, Contested), TEXT("destructionPercent")), 90.);
        const FObject BeforeWallet = Clone(Child(Yard(PendingSave, Beginner), TEXT("resources")));
        if (!TestTrue(TEXT("The actual contested battle settles through the host command"), Flag(Execute(Pending, Human, TEXT("retreat"), Obj()), TEXT("ok")))) return false;
        const FObject Settled = Pending.Serialize(), SettledOwner = Yard(Settled, Beginner), SettledHuman = Yard(Settled, Human);
        TestFalse(TEXT("Capture settlement removes live battle authority"), Pending.HasActiveBattles());
        TestEqual(TEXT("The ninety-percent battle transfers its site to the attacker"), String(Cell(Settled, Contested), TEXT("owner")), Human);
        TestEqual(TEXT("The original owner loses ordinary RP before migration"), Number(SettledOwner, TEXT("rp")), Number(Yard(PendingSave, Beginner), TEXT("rp")) - 15.);
        TestEqual(TEXT("The actual human winner gains ordinary RP"), Number(SettledHuman, TEXT("rp")), Number(Yard(PendingSave, Human), TEXT("rp")) + 25.);
        TestEqual(TEXT("The real previous owner receives the loss counter"), Number(SettledOwner, TEXT("losses")), Number(Yard(PendingSave, Beginner), TEXT("losses")) + 1.);
        const FArray Logs = Array(SettledOwner, TEXT("log"));
        if (!TestTrue(TEXT("Territory combat credits history to its real previous owner"), !Logs.IsEmpty())) return false;
        for (const TCHAR* Key : {TEXT("twigs"), TEXT("pebbles"), TEXT("putty"), TEXT("goo")})
        {
            const double Looted = Number(Child(Logs[0]->AsObject(), TEXT("loot")), Key);
            TestTrue(TEXT("The actual territory victory transfers positive loot before migration"), Looted > 0);
            TestEqual(FString(TEXT("Owner pays settled ")) + Key, Number(Child(SettledOwner, TEXT("resources")), Key), Number(BeforeWallet, Key) - Looted);
            TestEqual(FString(TEXT("Attacker receives settled ")) + Key, Number(Child(SettledHuman, TEXT("resources")), Key), Looted);
        }
        const double Now = Number(Decode(Pending.Snapshot(Human, FString())), TEXT("now"));
        Pending.Tick(Now + 1.1, .1f);
        const FObject Migrated = Pending.Serialize(), BeginnerYard = Yard(Migrated, Beginner);
        TestEqual(TEXT("The former territory owner now has the beginner marker"), Number(BeginnerYard, TEXT("beginnerVersion")), 1.);
        TestEqual(TEXT("The former advanced owner becomes a genuine starter Town Hall"), Number(Building(BeginnerYard, 14), TEXT("level")), 1.);
        TestEqual(TEXT("Deferred territory migration clears pending status"), Number(Decode(Pending.Ladder(0, true)), TEXT("pendingBeginnerCount")), 0.);
        TestFalse(TEXT("Only the selected owner leaves world-map participation"), Flag(MapPlayer(Migrated, Beginner), TEXT("entered")));
        TestEqual(TEXT("Remaining selected-owned territory is released"), String(Cell(Migrated, Released), TEXT("owner")), FString());
        TestEqual(TEXT("Releasing that territory increments its ownership epoch once"), Number(Cell(Migrated, Released), TEXT("revision")), Number(Cell(Settled, Released), TEXT("revision")) + 1.);
        TestEqual(TEXT("Migration preserves the captured human territory"), Encode(Cell(Migrated, Contested)), Encode(Cell(Settled, Contested)));
        TestEqual(TEXT("Migration preserves the selected bot's original home cell"), Encode(Cell(Migrated, HomeId)), Encode(Cell(Settled, HomeId)));
        TestEqual(TEXT("Migration preserves the other bot's territory"), Encode(Cell(Migrated, OrdinarySite)), Encode(Cell(Settled, OrdinarySite)));
        TestEqual(TEXT("Migration preserves the human's pre-existing territory"), Encode(Cell(Migrated, HumanSite)), Encode(Cell(Settled, HumanSite)));
        TestEqual(TEXT("Migration retains settled RP"), Number(BeginnerYard, TEXT("rp")), Number(SettledOwner, TEXT("rp")));
        TestEqual(TEXT("Migration retains settled losses"), Number(BeginnerYard, TEXT("losses")), Number(SettledOwner, TEXT("losses")));
        TestEqual(TEXT("Migration retains settled loot history"), EncodedArray(BeginnerYard, TEXT("log")), EncodedArray(SettledOwner, TEXT("log")));
        TestEqual(TEXT("Migration retains the post-loot owner wallet"), Encode(Child(BeginnerYard, TEXT("resources"))), Encode(Child(SettledOwner, TEXT("resources"))));
        for (const FString& Id : {Beginner, Ordinary, Human})
            TestEqual(TEXT("All owners retain their existing map bookmarks"), EncodedArray(MapPlayer(Migrated, Id), TEXT("bookmarks")), EncodedArray(MapPlayer(Settled, Id), TEXT("bookmarks")));
        for (const FString& Id : {Ordinary, Human})
        {
            TestTrue(TEXT("Other owners retain world-map participation"), Flag(MapPlayer(Migrated, Id), TEXT("entered")));
            TestEqual(TEXT("Other owners retain their advanced buildings"), EncodedArray(Yard(Migrated, Id), TEXT("buildings")), EncodedArray(Yard(Settled, Id), TEXT("buildings")));
        }
        FBYMSimulation Reloaded; if (!Load(*this, Reloaded, Migrated)) return false;
        const FObject ReloadedSave = Reloaded.Serialize();
        TestEqual(TEXT("Released reserve remains released after reload"), String(Cell(ReloadedSave, Released), TEXT("owner")), FString());
        TestEqual(TEXT("The settled capture remains with the human after reload"), String(Cell(ReloadedSave, Contested), TEXT("owner")), Human);
        TestEqual(TEXT("The selected bot retains its original home after reload"), String(Cell(ReloadedSave, HomeId), TEXT("owner")), Beginner);
        return true;
    }
}
#endif
