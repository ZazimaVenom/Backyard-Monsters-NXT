#include "BYMSimulation.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "BYMExperience.h"
#include "BYMMapRoomRules.h"
#include "BYMSettings.h"
#include "Dom/JsonValue.h"
#include "Misc/AutomationTest.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"
#include <cmath>

namespace BYMTribeQuestTests
{
    using FObject = TSharedPtr<FJsonObject>;
    using FArray = TArray<TSharedPtr<FJsonValue>>;
    const FString Owner(TEXT("tribe-owner")), Other(TEXT("tribe-other"));
    // These fixtures exercise ordinary rival map and legacy-layout behavior.
    struct FSettingsGuard
    {
        UBYMSettings* S = GetMutableDefault<UBYMSettings>();
        const int32 Bots = S->RivalBotCount, BeginnerPercent = S->BeginnerRivalPercent, Starting = S->StartingResources, Cells = S->YardCells;
        const float Production = S->ResourceProductionMultiplier;
        FSettingsGuard() { S->RivalBotCount = 0; S->BeginnerRivalPercent = 0; S->StartingResources = 5000; S->YardCells = 40; S->ResourceProductionMultiplier = 0; }
        ~FSettingsGuard() { S->RivalBotCount = Bots; S->BeginnerRivalPercent = BeginnerPercent; S->StartingResources = Starting; S->YardCells = Cells; S->ResourceProductionMultiplier = Production; }
    };
    FObject Obj() { return MakeShared<FJsonObject>(); }
    FObject Decode(const FString& Text) { FObject V; FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), V); return V; }
    FString Encode(const FObject& V) { FString Text; FJsonSerializer::Serialize(V.ToSharedRef(), TJsonWriterFactory<>::Create(&Text)); return Text; }
    FObject Clone(const FObject& V) { return Decode(Encode(V)); }
    FObject Child(const FObject& V, const TCHAR* Key) { const FObject* R = nullptr; return V && V->TryGetObjectField(Key, R) && R ? *R : FObject(); }
    FArray Array(const FObject& V, const TCHAR* Key) { const FArray* R = nullptr; return V && V->TryGetArrayField(Key, R) && R ? *R : FArray(); }
    double Number(const FObject& V, const TCHAR* Key, double Missing = 0) { double R = Missing; if (V) V->TryGetNumberField(Key, R); return R; }
    FString String(const FObject& V, const TCHAR* Key) { FString R; if (V) V->TryGetStringField(Key, R); return R; }
    bool Flag(const FObject& V, const TCHAR* Key) { bool R = false; if (V) V->TryGetBoolField(Key, R); return R; }
    FObject SavedYard(const FObject& Save, const FString& Id = Owner)
    { for (const auto& V : Array(Save, TEXT("yards"))) if (String(V->AsObject(), TEXT("id")) == Id) return V->AsObject(); return nullptr; }
    FObject Building(const FObject& Yard, int32 Type)
    { for (const auto& V : Array(Yard, TEXT("buildings"))) if (Number(V->AsObject(), TEXT("type")) == Type) return V->AsObject(); return nullptr; }
    FObject Snapshot(const FBYMSimulation& Sim, const FString& Id = Owner) { return Decode(Sim.Snapshot(Id, FString())); }
    FObject Execute(FBYMSimulation& Sim, const TCHAR* Op, const FObject& Payload, const FString& Id = Owner)
    { return Decode(Sim.Execute(Id, Op, Encode(Payload))); }
    FObject Map(FBYMSimulation& Sim, int32 X = -1, int32 Y = -1, int32 Radius = 12, const FString& Selected = FString(), const FString& Id = Owner)
    {
        FObject P = Obj(); P->SetNumberField(TEXT("x"), X); P->SetNumberField(TEXT("y"), Y); P->SetNumberField(TEXT("radius"), Radius);
        P->SetStringField(TEXT("selected"), Selected); return Child(Execute(Sim, TEXT("mapView"), P, Id), TEXT("map"));
    }
    FObject CellRequest(const FString& Cell) { FObject P = Obj(); P->SetStringField(TEXT("cell"), Cell); return P; }
    FObject Selected(FBYMSimulation& Sim, const FString& Cell, const FString& Id = Owner)
    { return Child(Map(Sim, -1, -1, 12, Cell, Id), TEXT("selected")); }
    FObject FirstCell(FBYMSimulation& Sim, int32 Kind)
    {
        const FObject View = Map(Sim, -1, -1, 15);
        for (const auto& Value : Array(View, TEXT("cells")))
            if (Number(Value->AsObject(), TEXT("kind")) == Kind) return Selected(Sim, String(Value->AsObject(), TEXT("id")));
        return nullptr;
    }
    FObject AttackRequest(const FObject& Cell)
    {
        FObject P = CellRequest(String(Cell, TEXT("id")));
        P->SetStringField(TEXT("expectedOwner"), String(Cell, TEXT("ownerId")));
        P->SetNumberField(TEXT("expectedRevision"), Number(Cell, TEXT("attackRevision")));
        P->SetObjectField(TEXT("maxCost"), Clone(Child(Cell, TEXT("attackCost")))); return P;
    }
    FObject SavedCell(const FObject& Save, const FString& Id)
    { for (const auto& Value : Array(Child(Save, TEXT("worldMap")), TEXT("cells"))) if (String(Value->AsObject(), TEXT("id")) == Id) return Value->AsObject(); return nullptr; }
    FObject SavedSite(const FObject& Save, const FString& Id)
    { for (const auto& Value : Array(Child(Save, TEXT("worldMap")), TEXT("sites"))) if (String(Value->AsObject(), TEXT("cell")) == Id) return Value->AsObject(); return nullptr; }
    FObject SavedBattle(const FObject& Save)
    { const FArray& Values = Array(Save, TEXT("battles")); return Values.IsEmpty() ? FObject() : Values[0]->AsObject(); }
    FObject Find(const FArray& Values, const FString& Id)
    { for (const auto& Value : Values) if (String(Value->AsObject(), TEXT("id")) == Id) return Value->AsObject(); return nullptr; }
    void ExpandSite(const FObject& Save, const FString& CellId, const FObject& PublicYard)
    {
        FObject Site = SavedSite(Save, CellId); if (!Site) return;
        FArray Buildings;
        for (const auto& Value : Array(PublicYard, TEXT("buildings")))
        {
            const FObject Source = Value->AsObject(); FObject B = Obj(); B->SetStringField(TEXT("id"), String(Source, TEXT("id")));
            for (const TCHAR* Key : {TEXT("x"), TEXT("y"), TEXT("hp")}) B->SetNumberField(Key, Number(Source, Key));
            B->SetBoolField(TEXT("repairing"), Flag(Source, TEXT("repairing"))); Buildings.Add(MakeShared<FJsonValueObject>(B));
        }
        Site->RemoveField(TEXT("buildingEncoding")); Site->SetArrayField(TEXT("buildings"), Buildings);
    }
    bool DeployEdge(FAutomationTestBase& Test, FBYMSimulation& Sim, const FString& Type = TEXT("C1"), int32 Count = 1, const FString& Id = Owner)
    {
        const FObject Yard = Child(Snapshot(Sim, Id), TEXT("yard"));
        FObject P = Obj(); P->SetStringField(TEXT("type"), Type); P->SetNumberField(TEXT("count"), Count);
        const int32 MinX = static_cast<int32>(Number(Yard, TEXT("minX"))), MinY = static_cast<int32>(Number(Yard, TEXT("minY")));
        const int32 MaxX = static_cast<int32>(Number(Yard, TEXT("maxX"))), MaxY = static_cast<int32>(Number(Yard, TEXT("maxY")));
        for (int32 X = MinX; X < MaxX; ++X) for (const int32 Y : {MinY, MaxY - 1})
        { P->SetNumberField(TEXT("x"), X); P->SetNumberField(TEXT("y"), Y); if (Flag(Execute(Sim, TEXT("deploy"), P, Id), TEXT("ok"))) return true; }
        Test.AddError(TEXT("No legal original-yard edge accepted a real deployment.")); return false;
    }
    void ClaimFixture(const FObject& Save, const FObject& PublicCell, const FString& NewOwner)
    {
        const FString Id = String(PublicCell, TEXT("id")); FObject Cell = SavedCell(Save, Id);
        if (!Cell)
        {
            Cell = Obj(); Cell->SetStringField(TEXT("id"), Id);
            Cell->SetStringField(TEXT("yard"), String(PublicCell, TEXT("yardId"))); Cell->SetStringField(TEXT("parent"), String(PublicCell, TEXT("parentId")));
            for (const TCHAR* Key : {TEXT("x"), TEXT("y"), TEXT("kind"), TEXT("level")}) Cell->SetNumberField(Key, Number(PublicCell, Key));
            Cell->SetBoolField(TEXT("homeDefense"), false); Cell->SetNumberField(TEXT("shieldUntil"), 0); Cell->SetNumberField(TEXT("destroyedUntil"), 0);
            FObject World = Child(Save, TEXT("worldMap")); FArray Cells = Array(World, TEXT("cells")); Cells.Add(MakeShared<FJsonValueObject>(Cell)); World->SetArrayField(TEXT("cells"), Cells);
        }
        Cell->SetStringField(TEXT("owner"), NewOwner); Cell->SetNumberField(TEXT("revision"), 1);
        // A captured site is durable even when it matches the original
        // template exactly. Use the actual loader's explicit source-delta
        // encoding; an absent site row is corruption, not a new capture.
        if (!NewOwner.IsEmpty() && !SavedSite(Save, Id))
        {
            FObject Site = Obj(); Site->SetStringField(TEXT("cell"), Id);
            Site->SetStringField(TEXT("buildingEncoding"), TEXT("source-delta-v1")); Site->SetArrayField(TEXT("buildings"), FArray());
            Site->SetNumberField(TEXT("lastEconomy"), Number(SavedYard(Save, NewOwner), TEXT("lastEconomy")));
            FObject Resources = Obj(); for (const TCHAR* Key : {TEXT("twigs"), TEXT("pebbles"), TEXT("putty"), TEXT("goo")}) Resources->SetNumberField(Key, 0.);
            Site->SetObjectField(TEXT("resources"), Resources); Site->SetObjectField(TEXT("army"), Obj());
            FObject World = Child(Save, TEXT("worldMap")); FArray Sites = Array(World, TEXT("sites")); Sites.Add(MakeShared<FJsonValueObject>(Site)); World->SetArrayField(TEXT("sites"), Sites);
        }
    }
    double Wallet(const FBYMSimulation& Sim, const TCHAR* Resource, const FString& Id = Owner)
    { return Number(Child(Child(Snapshot(Sim, Id), TEXT("home")), TEXT("resources")), Resource); }
    bool Start(FAutomationTestBase& Test, FBYMSimulation& Sim)
    {
        FString Error;
        if (!Sim.Initialize(nullptr, Error) || !Sim.AddPlayer(Owner, Owner, Error) || !Sim.AddPlayer(Other, Other, Error))
        { Test.AddError(Error); return false; } return true;
    }
    bool Load(FAutomationTestBase& Test, FBYMSimulation& Sim, const FObject& Save)
    { FString Error; if (!Sim.Initialize(Save, Error)) { Test.AddError(FString(TEXT("Map fixture load: ")) + Error); return false; } return true; }
    FObject EnabledSave(FAutomationTestBase& Test)
    {
        FBYMSimulation Seed; if (!Start(Test, Seed)) return nullptr;
        FObject Save = Seed.Serialize();
        for (const FString& Id : {Owner, Other})
        {
            FObject Yard = SavedYard(Save, Id), Town = Building(Yard, 14), Locker = Building(Yard, 8);
            if (!Yard || !Town || !Locker) { Test.AddError(TEXT("The ordinary starting yard must supply source fixture buildings.")); return nullptr; }
            Town->SetNumberField(TEXT("level"), 6); Town->SetNumberField(TEXT("targetLevel"), 6); Town->SetNumberField(TEXT("hp"), 200000.);
            FObject Room = Clone(Locker); Room->SetStringField(TEXT("id"), Id + TEXT("-map-room")); Room->SetNumberField(TEXT("type"), 11);
            Room->SetNumberField(TEXT("level"), 2); Room->SetNumberField(TEXT("targetLevel"), 2); Room->SetNumberField(TEXT("hp"), 10000.);
            Room->SetNumberField(TEXT("x"), 40); Room->SetNumberField(TEXT("y"), 1);
            FArray Buildings = Array(Yard, TEXT("buildings")); Buildings.Add(MakeShared<FJsonValueObject>(Room)); Yard->SetArrayField(TEXT("buildings"), Buildings);
            FObject Economy = Child(Yard, TEXT("economy")); if (Economy) Economy->SetArrayField(TEXT("mushrooms"), FArray());
            FObject Resources = Child(Yard, TEXT("resources"));
            for (const TCHAR* Key : {TEXT("twigs"), TEXT("pebbles"), TEXT("putty"), TEXT("goo")}) Resources->SetNumberField(Key, 200000000.);
            FObject Army = Obj(); Army->SetNumberField(TEXT("C1"), 20); Yard->SetObjectField(TEXT("army"), Army);
        }
        return Save;
    }


    FObject FindTribe(FBYMSimulation& Sim, int32 Tribe)
    { FObject P=Obj(); P->SetNumberField(TEXT("tribeIndex"),Tribe); return Execute(Sim,TEXT("mapFindTribe"),P); }
    FObject Quest(const FBYMSimulation& Sim, const FString& Id)
    { for(const auto& V:Array(Child(Child(Snapshot(Sim),TEXT("home")),TEXT("missions")),TEXT("entries")))if(String(V->AsObject(),TEXT("id"))==Id)return V->AsObject();return nullptr; }
    double TribeStat(const FBYMSimulation& Sim, int32 Tribe)
    { const FString Key=TEXT("destroy_tribe")+FString::FromInt(Tribe+1);return Number(Child(Child(SavedYard(Sim.Serialize()),TEXT("missions")),TEXT("stats")),*Key); }
    FObject ClaimRequest(const FBYMSimulation& Sim, const FString& Id)
    { FObject P=Obj();P->SetStringField(TEXT("id"),Id);P->SetStringField(TEXT("token"),String(Quest(Sim,Id),TEXT("token")));P->SetBoolField(TEXT("acceptPartial"),false);return P; }
    void SetHall(const FObject& Save, const FString& CellId, const FObject& PublicYard, double HP)
    {
        const FObject Hall=Building(PublicYard,14),Site=SavedSite(Save,CellId);FArray Rows=Array(Site,TEXT("buildings"));
        const FString Id=String(Hall,TEXT("id"));FObject Row=Find(Rows,Id);
        if(!Row){Row=Obj();Row->SetStringField(TEXT("id"),Id);Rows.Add(MakeShared<FJsonValueObject>(Row));}
        Row->SetNumberField(TEXT("x"),Number(Hall,TEXT("x")));Row->SetNumberField(TEXT("y"),Number(Hall,TEXT("y")));
        Row->SetNumberField(TEXT("hp"),HP);Row->SetBoolField(TEXT("repairing"),false);Site->SetArrayField(TEXT("buildings"),Rows);
    }
    bool StartTribe(FAutomationTestBase& Test, FBYMSimulation& Sim, int32 Tribe, FObject& Cell, bool Deploy=true)
    {
        const FObject Result=FindTribe(Sim,Tribe);Cell=Child(Child(Result,TEXT("map")),TEXT("selected"));
        if(!Test.TestTrue(TEXT("Find locates an actual source tribe camp"),Flag(Result,TEXT("ok"))&&Cell.IsValid()))return false;
        if(!Test.TestEqual(TEXT("Find preserves requested tribe identity"),Number(Cell,TEXT("tribeIndex")),static_cast<double>(Tribe)))return false;
        if(!Test.TestTrue(TEXT("Source tribe accepts host-quoted paid attack"),Flag(Execute(Sim,TEXT("mapInvade"),AttackRequest(Cell)),TEXT("ok"))))return false;
        return !Deploy||DeployEdge(Test,Sim);
    }

    IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMTribeQuestTownHallTest,"BackyardMMO.TribeQuests.FourOriginalTownHallObjectivesRewardsAndReplay",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
    bool FBYMTribeQuestTownHallTest::RunTest(const FString& Parameters)
    {
        FSettingsGuard Guard;const FObject Base=EnabledSave(*this);if(!Base)return false;
        const double Rewards[4][4]={{6500,6500,500,1500},{10000,10000,10000,10000},{20000,20000,20000,20000},{40000,40000,40000,40000}};
        const double XP[]={300,800,1600,3200};const TCHAR* Keys[]={TEXT("twigs"),TEXT("pebbles"),TEXT("putty"),TEXT("goo")};
        for(int32 Tribe=0;Tribe<4;++Tribe)
        {
            FBYMSimulation Sim;if(!Load(*this,Sim,Clone(Base)))return false;FObject Cell;if(!StartTribe(*this,Sim,Tribe,Cell))return false;
            const FString CellId=String(Cell,TEXT("id")),MissionId=TEXT("WM")+FString::FromInt(Tribe+1);
            FObject Save=Sim.Serialize();TestTrue(TEXT("Host persists living-at-start evidence"),Flag(SavedBattle(Save),TEXT("tribeHallAliveAtStart")));
            TestFalse(TEXT("Start evidence stays private to host save"),Child(Snapshot(Sim),TEXT("battle"))->HasField(TEXT("tribeHallAliveAtStart")));
            SetHall(Save,CellId,Child(Snapshot(Sim),TEXT("yard")),0);
            FBYMSimulation End;if(!Load(*this,End,Save))return false;
            TestTrue(TEXT("Town Hall destruction alone remains below MR3 territory threshold"),Number(Selected(End,CellId),TEXT("damagePercent"))<90);
            TestTrue(TEXT("Contested retreat settles original Town Hall objective"),Flag(Execute(End,TEXT("retreat"),Obj()),TEXT("ok")));
            for(int32 OtherTribe=0;OtherTribe<4;++OtherTribe)TestEqual(TEXT("Only defeated tribe earns one permanent completion"),TribeStat(End,OtherTribe),OtherTribe==Tribe?1.:0.);
            TestEqual(TEXT("Town Hall quest does not falsely destroy MR3 territory"),Number(Selected(End,CellId),TEXT("destroyedUntil")),0.);
            TestEqual(TEXT("Original quest becomes ready"),Number(Quest(End,MissionId),TEXT("state")),1.);
            const double Experience=Number(SavedYard(End.Serialize()),TEXT("earnedExperience"));double Wallets[4];for(int32 I=0;I<4;++I)Wallets[I]=Wallet(End,Keys[I]);
            const FObject Request=ClaimRequest(End,MissionId);
            TestTrue(TEXT("Original tribe reward can be collected"),Flag(Execute(End,TEXT("missionClaim"),Request),TEXT("ok")));
            for(int32 I=0;I<4;++I)TestEqual(TEXT("Exact original resource reward is granted"),Wallet(End,Keys[I]),Wallets[I]+Rewards[Tribe][I]);
            TestEqual(TEXT("Exact original nominal reward XP is granted"),Number(SavedYard(End.Serialize()),TEXT("earnedExperience")),Experience+XP[Tribe]);
            TestFalse(TEXT("Duplicate claim cannot repeat rewards"),Flag(Execute(End,TEXT("missionClaim"),Request),TEXT("ok")));
            FBYMSimulation Reload;if(!Load(*this,Reload,End.Serialize()))return false;
            TestEqual(TEXT("Tribe completion survives host save reload"),TribeStat(Reload,Tribe),1.);
            TestFalse(TEXT("Reload cannot replay collected quest"),Flag(Execute(Reload,TEXT("missionClaim"),Request),TEXT("ok")));
        }
        return true;
    }

    IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMTribeQuestEvidenceTest,"BackyardMMO.TribeQuests.MigrationRuinedCampsScoutingAndMalformedEvidence",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
    bool FBYMTribeQuestEvidenceTest::RunTest(const FString& Parameters)
    {
        FSettingsGuard Guard;const FObject Base=EnabledSave(*this);if(!Base)return false;FBYMSimulation Sim;if(!Load(*this,Sim,Clone(Base)))return false;
        for(int32 Tribe=0;Tribe<4;++Tribe)TestEqual(TEXT("Old worlds receive no invented historic tribe victories"),TribeStat(Sim,Tribe),0.);
        FObject Cell;if(!StartTribe(*this,Sim,0,Cell))return false;const FString CellId=String(Cell,TEXT("id"));
        FObject Dead=Sim.Serialize();SetHall(Dead,CellId,Child(Snapshot(Sim),TEXT("yard")),0);
        for(int32 Mode=0;Mode<2;++Mode)
        {
            FObject Save=Clone(Dead);if(Mode==0)SavedBattle(Save)->RemoveField(TEXT("tribeHallAliveAtStart"));else SavedBattle(Save)->SetBoolField(TEXT("tribeHallAliveAtStart"),false);
            FBYMSimulation Unknown;if(!Load(*this,Unknown,Save))return false;
            TestTrue(TEXT("Legacy or already-ruined attack can finish normally"),Flag(Execute(Unknown,TEXT("retreat"),Obj()),TEXT("ok")));
            TestEqual(TEXT("Missing or false start evidence never invents a Town Hall kill"),TribeStat(Unknown,0),0.);
            const FObject Next=Selected(Unknown,CellId);TestTrue(TEXT("A partially ruined camp remains raid-able"),Flag(Execute(Unknown,TEXT("mapInvade"),AttackRequest(Next)),TEXT("ok")));
            TestFalse(TEXT("Starting at an existing ruin records no living Town Hall"),Flag(SavedBattle(Unknown.Serialize()),TEXT("tribeHallAliveAtStart")));
            if(!DeployEdge(*this,Unknown))return false;TestTrue(TEXT("Revisiting ruined camp settles"),Flag(Execute(Unknown,TEXT("retreat"),Obj()),TEXT("ok")));
            TestEqual(TEXT("Inherited ruins never award new quest credit"),TribeStat(Unknown,0),0.);
        }
        FObject Bad=Clone(Dead);SavedBattle(Bad)->SetStringField(TEXT("tribeHallAliveAtStart"),TEXT("true"));FBYMSimulation Malformed;FString Error;
        TestFalse(TEXT("Malformed saved evidence is rejected"),Malformed.Initialize(Bad,Error));
        FBYMSimulation Scout;if(!Load(*this,Scout,Clone(Base)))return false;if(!StartTribe(*this,Scout,1,Cell,false))return false;
        FObject ScoutSave=Scout.Serialize();SetHall(ScoutSave,String(Cell,TEXT("id")),Child(Snapshot(Scout),TEXT("yard")),0);
        FBYMSimulation Cancel;if(!Load(*this,Cancel,ScoutSave))return false;TestTrue(TEXT("Scouting cancellation succeeds"),Flag(Execute(Cancel,TEXT("retreat"),Obj()),TEXT("ok")));
        TestEqual(TEXT("Undeployed scouting never grants objective even with ruined fixture"),TribeStat(Cancel,1),0.);
        return true;
    }

    IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMTribeQuestSearchTest,"BackyardMMO.TribeQuests.BoundedHostSearchAndCurrentAdmission",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
    bool FBYMTribeQuestSearchTest::RunTest(const FString& Parameters)
    {
        FSettingsGuard Guard;FBYMSimulation Locked;if(!Start(*this,Locked))return false;
        TestFalse(TEXT("Tribe search respects original Map Room progression"),Flag(FindTribe(Locked,0),TEXT("ok")));
        const FObject Base=EnabledSave(*this);if(!Base)return false;FBYMSimulation Sim;if(!Load(*this,Sim,Clone(Base)))return false;
        const int32 SiteCount=Array(Child(Sim.Serialize(),TEXT("worldMap")),TEXT("sites")).Num();const double Before=Wallet(Sim,TEXT("twigs"));
        for(int32 Tribe=0;Tribe<4;++Tribe)
        {
            const FObject Result=FindTribe(Sim,Tribe),View=Child(Result,TEXT("map")),Cell=Child(View,TEXT("selected"));
            if(!TestTrue(TEXT("Each original tribe has a nearby discoverable camp"),Flag(Result,TEXT("ok"))))return false;
            TestEqual(TEXT("Search returns requested tribe"),Number(Cell,TEXT("tribeIndex")),static_cast<double>(Tribe));
            TestEqual(TEXT("Only wild camps are offered as quest targets"),Number(Cell,TEXT("kind")),1.);
            TestTrue(TEXT("Found target passes current host attack admission"),Flag(Cell,TEXT("canAttack")));
            TestTrue(TEXT("Viewport remains bounded after target search"),Array(View,TEXT("cells")).Num()<=961);
            TestTrue(TEXT("Search never escapes bounded home region"),FMath::Abs(Number(Cell,TEXT("x"))-Number(View,TEXT("homeX")))<=32&&FMath::Abs(Number(Cell,TEXT("y"))-Number(View,TEXT("homeY")))<=32);
        }
        TestEqual(TEXT("Find does not instantiate or persist target yards"),Array(Child(Sim.Serialize(),TEXT("worldMap")),TEXT("sites")).Num(),SiteCount);
        TestEqual(TEXT("Find never spends attack resources"),Wallet(Sim,TEXT("twigs")),Before);
        for(double Bad:{-1.,4.,.5}){FObject P=Obj();P->SetNumberField(TEXT("tribeIndex"),Bad);TestFalse(TEXT("Invalid tribe identity cannot select a substituted camp"),Flag(Execute(Sim,TEXT("mapFindTribe"),P),TEXT("ok")));}
        FObject Empty=Clone(Base);SavedYard(Empty)->SetObjectField(TEXT("army"),Obj());FBYMSimulation Unarmed;if(!Load(*this,Unarmed,Empty))return false;
        TestFalse(TEXT("Search never presents an unreachable attack without an army"),Flag(FindTribe(Unarmed,0),TEXT("ok")));
        return true;
    }

    IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMTribeQuestTerritoryTest,"BackyardMMO.TribeQuests.NinetyPercentTerritoryDestructionIsSeparateFromTownHall",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
    bool FBYMTribeQuestTerritoryTest::RunTest(const FString& Parameters)
    {
        FSettingsGuard Guard;FObject Base=EnabledSave(*this);if(!Base)return false;FBYMSimulation Sim;if(!Load(*this,Sim,Base))return false;
        FObject Cell;if(!StartTribe(*this,Sim,2,Cell))return false;const FString Id=String(Cell,TEXT("id"));FObject Save=Sim.Serialize();
        ExpandSite(Save,Id,Child(Snapshot(Sim),TEXT("yard")));
        for(const auto& V:Array(SavedSite(Save,Id),TEXT("buildings"))){const FObject B=V->AsObject();B->SetNumberField(TEXT("hp"),Number(B,TEXT("hp"))*.05);B->SetBoolField(TEXT("repairing"),false);}
        FBYMSimulation Damaged;if(!Load(*this,Damaged,Save))return false;
        const double Now=Number(Snapshot(Damaged),TEXT("now"));TestTrue(TEXT("Ninety-five-percent damage resolves as an MR3 victory"),Flag(Execute(Damaged,TEXT("retreat"),Obj()),TEXT("ok")));
        TestEqual(TEXT("A surviving Town Hall cannot complete the quest at ninety-percent territory damage"),TribeStat(Damaged,2),0.);
        TestEqual(TEXT("Wild tribe camps retain original three-day regeneration"),Number(Selected(Damaged,Id),TEXT("destroyedUntil")),Now+3*86400.);
        TestFalse(TEXT("Destroyed wild camps do not transfer to player ownership"),String(Selected(Damaged,Id),TEXT("ownerId"))==Owner);
        TestFalse(TEXT("A regenerating camp cannot be attacked again"),Flag(Execute(Damaged,TEXT("mapInvade"),AttackRequest(Selected(Damaged,Id))),TEXT("ok")));
        return true;
    }
}
#endif
