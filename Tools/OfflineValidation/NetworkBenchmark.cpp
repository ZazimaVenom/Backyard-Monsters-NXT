// Optional offline transport benchmark. Compiles actual game snapshot generation,
// codec and stream test bodies against explicit non-Unreal adapters.
#include "BYMNetworkSnapshotTests.cpp"
#include "BYMSimulation.h"
#include "BYMSettings.h"
#include "BYMInfernoMapTestFixture.h"
#include "BYMChaosTestFixture.h"
#include "../../Plugins/BackyardMMO/Source/BackyardMMO/Private/BYMEventCalendar.h"
#include "Misc/DateTime.h"
#include <fstream>
#include <set>
#include <memory>
#include <map>

namespace BYMNetworkBenchmark
{
    using namespace BYMNetworkSnapshotTests;
    FObject Child(const FObject& Object, const TCHAR* Key)
    { const FObject* Result = nullptr; return Object && Object->TryGetObjectField(Key, Result) && Result ? *Result : FObject(); }
    const FArray& Array(const FObject& Object, const TCHAR* Key)
    { static const FArray Empty; const FArray* Result = nullptr; return Object && Object->TryGetArrayField(Key, Result) && Result ? *Result : Empty; }
    FString String(const FObject& Object, const TCHAR* Key)
    { FString Result; if (Object) Object->TryGetStringField(Key, Result); return Result; }
    double Number(const FObject& Object, const TCHAR* Key)
    { double Result = 0; if (Object) Object->TryGetNumberField(Key, Result); return Result; }
    bool Accepted(const FString& Response)
    { bool Result = false; const FObject Object = Parse(Response); return Object && Object->TryGetBoolField(TEXT("ok"), Result) && Result; }
    FObject SavedYard(const FObject& Saved, const FString& Id)
    { for (const auto& Entry : Array(Saved, TEXT("yards"))) if (String(Entry->AsObject(), TEXT("id")) == Id) return Entry->AsObject(); return nullptr; }
    void Require(bool Condition, const char* Message)
    { if (!Condition) throw std::runtime_error(Message); }
    void Initialize(FBYMSimulation& Simulation)
    {
        FString Error;
        Require(Simulation.Initialize(nullptr, Error), "Real simulation failed to load its bundled catalog");
        Require(Simulation.AddPlayer(TEXT("benchmark-player"), TEXT("Benchmark Player"), Error), "Fixture player creation failed");
        Require(Simulation.AddPlayer(TEXT("benchmark-rival"), TEXT("Benchmark Rival"), Error), "Fixture rival creation failed");
    }
    void Record(std::ofstream& Out, const char* Case, int32 Sample, const FString& Current, FString& Baseline)
    {
        using namespace BYMNetworkSnapshot;
        FEncoded Encoded, CompressedFull; FString Error, Decoded = Baseline;
        Require(Encode(Current, Baseline, true, true, Encoded, Error), "Actual bandwidth codec could not encode a real snapshot");
        Require(Encode(Current, FString(), false, true, CompressedFull, Error), "Compressed full-snapshot control failed");
        if (Encoded.bHasUpdate) Require(Decode(Encoded, Baseline, Decoded, Error), "Actual bandwidth codec could not decode a real snapshot");
        FObject Row = MakeShared<FJsonObject>(); Row->SetStringField(TEXT("case"), Case); Row->SetNumberField(TEXT("sample"), Sample);
        Row->SetStringField(TEXT("before"), Current); Row->SetStringField(TEXT("after"), Decoded);
        Row->SetNumberField(TEXT("old_json_utf8_bytes"), FTCHARToUTF8(*Current, Current.Len()).Length());
        Row->SetNumberField(TEXT("compressed_full_bytes"), CompressedFull.Bytes.Num());
        Row->SetNumberField(TEXT("encoded_bytes"), Encoded.Bytes.Num()); Row->SetBoolField(TEXT("delta"), Encoded.bDelta);
        Row->SetBoolField(TEXT("compressed"), Encoded.bCompressed); Row->SetBoolField(TEXT("has_update"), Encoded.bHasUpdate);
        Out << *Write(Row) << '\n';
        Baseline = Current;
    }
    void ScenarioYard(std::ofstream& Out, bool Production)
    {
        UBYMSettings* Settings = GetMutableDefault<UBYMSettings>(); Settings->ResourceProductionMultiplier = Production ? 1.f : 0.f;
        FBYMSimulation Simulation; Initialize(Simulation);
        if (Production) Require(Accepted(Simulation.Execute(TEXT("benchmark-player"), TEXT("train"), TEXT("{\"type\":\"C1\",\"count\":10}"))), "Real hatchery queue fixture failed");
        const double Start = Number(Parse(Simulation.Snapshot(TEXT("benchmark-player"), FString())), TEXT("now"));
        FString Baseline;
        for (int32 Sample = 0; Sample <= 30; ++Sample)
        {
            if (Sample > 0) Simulation.Tick(Start + Sample * 2., 2.f);
            Record(Out, Production ? "production_and_hatching_60s" : "idle_yard_60s", Sample,
                Simulation.Snapshot(TEXT("benchmark-player"), FString()), Baseline);
        }
    }
    void ScenarioBattle(std::ofstream& Out)
    {
        UBYMSettings* Settings = GetMutableDefault<UBYMSettings>(); Settings->ResourceProductionMultiplier = 1.f;
        FBYMSimulation Simulation; Initialize(Simulation);
        Require(Accepted(Simulation.Execute(TEXT("benchmark-player"), TEXT("train"), TEXT("{\"type\":\"C1\",\"count\":20}"))), "Battle training fixture failed");
        const double Start = Number(Parse(Simulation.Snapshot(TEXT("benchmark-player"), FString())), TEXT("now")) + 301.;
        Simulation.Tick(Start, 0.f);
        Require(Accepted(Simulation.Execute(TEXT("benchmark-player"), TEXT("invade"), TEXT("{\"target\":\"benchmark-rival\"}"))), "Real invasion could not start");
        Require(Accepted(Simulation.Execute(TEXT("benchmark-player"), TEXT("deploy"), TEXT("{\"type\":\"C1\",\"count\":10,\"x\":39,\"y\":39}"))), "Real deployment fixture failed");
        FString Baseline;
        for (int32 Sample = 0; Sample <= 300; ++Sample)
        {
            if (Sample > 0) Simulation.Tick(Start + Sample * .2, .2f);
            Record(Out, "invasion_60s_at_5hz", Sample, Simulation.Snapshot(TEXT("benchmark-player"), FString()), Baseline);
        }
    }
    void ScenarioLabBattle(std::ofstream& Out)
    {
        FBYMSimulation Seed; Initialize(Seed); const FObject Saved = Seed.Serialize();
        const TCHAR* Types[] = {TEXT("C3"), TEXT("C4"), TEXT("C7"), TEXT("C8"), TEXT("C5"),
            TEXT("C9"), TEXT("C11"), TEXT("C13"), TEXT("C14"), TEXT("C12")};
        for (const TCHAR* Id : {TEXT("benchmark-player"), TEXT("benchmark-rival")})
        {
            const FObject Yard = SavedYard(Saved, Id), Levels = Child(Yard, TEXT("monsterLevels"));
            const FObject Powers = MakeShared<FJsonObject>(), Lab = MakeShared<FJsonObject>();
            for (const TCHAR* Type : Types) { Levels->SetNumberField(Type, 4); Powers->SetNumberField(Type, 3); }
            Lab->SetNumberField(TEXT("version"), 1); Lab->SetNumberField(TEXT("revision"), 30);
            Lab->SetObjectField(TEXT("powers"), Powers); Lab->SetObjectField(TEXT("job"), MakeShared<FJsonObject>());
            Yard->SetObjectField(TEXT("lab"), Lab);
            Child(Yard, TEXT("economy"))->SetArrayField(TEXT("mushrooms"), FArray());
            FArray Buildings = Array(Yard, TEXT("buildings")); FObject Template;
            for (const auto& Value : Buildings)
            {
                const FObject Building = Value->AsObject(); const int32 Type = static_cast<int32>(Number(Building, TEXT("type")));
                if (Type == 8) Template = Building;
                if (Type == 5) { Building->SetNumberField(TEXT("level"), 5); Building->SetNumberField(TEXT("targetLevel"), 5); Building->SetNumberField(TEXT("hp"), 56000); }
                if (Type == 14) { Building->SetNumberField(TEXT("level"), 6); Building->SetNumberField(TEXT("targetLevel"), 6); Building->SetNumberField(TEXT("hp"), 200000); }
            }
            Require(Template.IsValid(), "Lab benchmark building template missing");
            FObject LabBuilding = Parse(Write(Template)); LabBuilding->SetStringField(TEXT("id"), FString(Id) + TEXT("-lab"));
            LabBuilding->SetNumberField(TEXT("type"), 116); LabBuilding->SetNumberField(TEXT("level"), 3); LabBuilding->SetNumberField(TEXT("targetLevel"), 3);
            LabBuilding->SetNumberField(TEXT("hp"), 24000); LabBuilding->SetNumberField(TEXT("x"), 1); LabBuilding->SetNumberField(TEXT("y"), 1);
            Buildings.Add(MakeShared<FJsonValueObject>(LabBuilding));
            if (FString(Id) == TEXT("benchmark-player"))
            {
                for (const TCHAR* Type : Types) Child(Yard, TEXT("army"))->SetNumberField(Type, 2);
            }
            else
            {
                FObject Bunker = Parse(Write(Template)), Garrison = MakeShared<FJsonObject>();
                Bunker->SetStringField(TEXT("id"), TEXT("benchmark-lab-bunker")); Bunker->SetNumberField(TEXT("type"), 22);
                Bunker->SetNumberField(TEXT("level"), 5); Bunker->SetNumberField(TEXT("targetLevel"), 5); Bunker->SetNumberField(TEXT("hp"), 105000);
                // Source120px placement uses6 cells. Keep its bottom atY10,
                // touching rather than overlapping the starter Hatchery at35,10.
                Bunker->SetNumberField(TEXT("x"), 30); Bunker->SetNumberField(TEXT("y"), 4);
                Garrison->SetNumberField(TEXT("C4"), 2); Garrison->SetNumberField(TEXT("C8"), 2);
                Garrison->SetNumberField(TEXT("C9"), 2); Garrison->SetNumberField(TEXT("C11"), 1);
                Bunker->SetObjectField(TEXT("garrison"), Garrison); Buildings.Add(MakeShared<FJsonValueObject>(Bunker));
            }
            Yard->SetArrayField(TEXT("buildings"), Buildings);
        }
        FBYMSimulation Simulation; FString Error;
        if (!Simulation.Initialize(Saved, Error)) throw std::runtime_error(std::string("Lab battle benchmark reload: ") + *Error);
        const double Start = Number(Parse(Simulation.Snapshot(TEXT("benchmark-player"), FString())), TEXT("now"));
        Require(Accepted(Simulation.Execute(TEXT("benchmark-player"), TEXT("invade"), TEXT("{\"target\":\"benchmark-rival\"}"))), "Powered invasion could not start");
        for (const TCHAR* Type : Types)
            Require(Accepted(Simulation.Execute(TEXT("benchmark-player"), TEXT("deploy"),
                FString::Printf(TEXT("{\"type\":\"%s\",\"count\":1,\"x\":49,\"y\":10}"), Type))), "Powered army deployment failed");
        FString Baseline; bool SawProjectile = false; int32 PoweredAtDeploy = 0;
        for (int32 Sample = 0; Sample <= 300; ++Sample)
        {
            if (Sample > 0) Simulation.Tick(Start + Sample * .2, .2f);
            const FString Raw = Simulation.Snapshot(TEXT("benchmark-player"), FString()); const FObject Current = Parse(Raw);
            Require(!Child(Child(Current, TEXT("yard")), TEXT("lab")).IsValid(), "Rival private Lab research leaked into public yard");
            const FObject Battle = Child(Current, TEXT("battle"));
            for (const auto& Value : Array(Battle, TEXT("troops")))
                if (Sample == 0 && Number(Child(Value->AsObject(), TEXT("lab")), TEXT("level")) == 3) ++PoweredAtDeploy;
            const FArray& Projectiles = Array(Battle, TEXT("labProjectiles"));
            SawProjectile = SawProjectile || !Projectiles.IsEmpty();
            Require(Projectiles.Num() <= 1024, "Powered benchmark projectile payload exceeds its checked budget");
            for (const auto& Value : Array(Battle, TEXT("events")))
                SawProjectile = SawProjectile || String(Value->AsObject(), TEXT("kind")) == TEXT("labProjectile");
            Record(Out, "lab_powered_invasion_60s_at_5hz", Sample, Raw, Baseline);
        }
        Require(PoweredAtDeploy == 10, "Benchmark did not deploy all ten actual researched Lab powers");
        Require(SawProjectile, "Benchmark did not exercise actual Lab projectile state or events");
    }
    void ScenarioCatapultBattle(std::ofstream& Out)
    {
        UBYMSettings* Settings=GetMutableDefault<UBYMSettings>();
        const int32 OldCells=Settings->YardCells,OldFloor=Settings->ResourceStorageFloor;
        Settings->YardCells=100;Settings->ResourceStorageFloor=500000000;
        FBYMSimulation Seed;Initialize(Seed);const FObject Saved=Seed.Serialize();
        FVector2D Target;
        for(const TCHAR* Id:{TEXT("benchmark-player"),TEXT("benchmark-rival")})
        {
            const FObject Yard=SavedYard(Saved,Id);FArray Buildings=Array(Yard,TEXT("buildings"));FObject Template;
            Child(Yard,TEXT("economy"))->SetArrayField(TEXT("mushrooms"),FArray());
            for(const TCHAR* Resource:{TEXT("twigs"),TEXT("pebbles"),TEXT("putty"),TEXT("goo")})
                Child(Yard,TEXT("resources"))->SetNumberField(Resource,100000000);
            for(const auto& Value:Buildings)
            {
                const FObject Building=Value->AsObject();const int32 Type=static_cast<int32>(Number(Building,TEXT("type")));
                if(Type==8)Template=Building;
                if(Type==14)
                {
                    Building->SetNumberField(TEXT("level"),6);Building->SetNumberField(TEXT("targetLevel"),6);Building->SetNumberField(TEXT("hp"),200000);
                    if(FString(Id)==TEXT("benchmark-rival"))Target=FVector2D(Number(Building,TEXT("x"))+4.,Number(Building,TEXT("y"))+4.);
                }
            }
            Require(Template.IsValid(),"Catapult benchmark source building template absent");
            if(FString(Id)==TEXT("benchmark-player"))
            {
                FObject Catapult=Parse(Write(Template));Catapult->SetStringField(TEXT("id"),TEXT("benchmark-catapult"));
                Catapult->SetNumberField(TEXT("type"),51);Catapult->SetNumberField(TEXT("level"),4);Catapult->SetNumberField(TEXT("targetLevel"),4);
                Catapult->SetNumberField(TEXT("hp"),32000);Catapult->SetNumberField(TEXT("x"),70);Catapult->SetNumberField(TEXT("y"),70);
                Buildings.Add(MakeShared<FJsonValueObject>(Catapult));Child(Yard,TEXT("army"))->SetNumberField(TEXT("C1"),20);
            }
            Yard->SetArrayField(TEXT("buildings"),Buildings);
        }
        FBYMSimulation Simulation;FString Error;
        if(!Simulation.Initialize(Saved,Error))throw std::runtime_error(std::string("Catapult benchmark reload: ")+*Error);
        Require(Accepted(Simulation.Execute(TEXT("benchmark-player"),TEXT("invade"),TEXT("{\"target\":\"benchmark-rival\"}"))),"Catapult benchmark invasion rejected");
        Require(Accepted(Simulation.Execute(TEXT("benchmark-player"),TEXT("deploy"),TEXT("{\"type\":\"C1\",\"count\":10,\"x\":124,\"y\":23}"))),"Catapult benchmark army deployment rejected");
        const double Start=Number(Parse(Simulation.Snapshot(TEXT("benchmark-player"),FString())),TEXT("now"));
        FString Baseline;int32 Armed=0,Fired=0,MaximumSalvos=0;bool SawPutty=false;
        const TCHAR* Items[]={TEXT("tw2"),TEXT("pb3"),TEXT("pu3")};const double Prices[]={5000000,10000000,10000000};
        for(int32 Sample=0;Sample<=300;++Sample)
        {
            if(Sample>0)Simulation.Tick(Start+Sample*.2,.2f);
            FObject Current=Parse(Simulation.Snapshot(TEXT("benchmark-player"),FString()));FObject Battle=Child(Current,TEXT("battle"));
            if(Armed<3&&Sample==Armed*8)
            {
                FObject Request=MakeShared<FJsonObject>();Request->SetStringField(TEXT("battle"),String(Battle,TEXT("id")));
                Request->SetStringField(TEXT("item"),Items[Armed]);Request->SetNumberField(TEXT("price"),Prices[Armed]);
                Require(Accepted(Simulation.Execute(TEXT("benchmark-player"),TEXT("catapultArm"),Write(Request))),"Catapult benchmark arming rejected");++Armed;
            }
            if(Fired<Armed&&Sample==Fired*8+6)
            {
                Battle=Child(Parse(Simulation.Snapshot(TEXT("benchmark-player"),FString())),TEXT("battle"));
                const FObject Arm=Child(Child(Battle,TEXT("catapult")),TEXT("arm"));
                FVector2D Aim=Target;
                if(Fired==2)
                {
                    Require(!Array(Battle,TEXT("troops")).IsEmpty(),"Putty benchmark has no live attacker to target");
                    const FObject Troop=Array(Battle,TEXT("troops"))[0]->AsObject();Aim=FVector2D(Number(Troop,TEXT("x")),Number(Troop,TEXT("y")));
                }
                FObject Request=MakeShared<FJsonObject>();Request->SetStringField(TEXT("battle"),String(Battle,TEXT("id")));
                Request->SetStringField(TEXT("item"),Items[Fired]);Request->SetNumberField(TEXT("price"),Prices[Fired]);
                Request->SetStringField(TEXT("armId"),String(Arm,TEXT("id")));Request->SetNumberField(TEXT("x"),Aim.X);Request->SetNumberField(TEXT("y"),Aim.Y);
                const FString Reply=Simulation.Execute(TEXT("benchmark-player"),TEXT("catapultFire"),Write(Request));
                if(!Accepted(Reply))throw std::runtime_error(std::string("Catapult benchmark fire: ")+*Reply);++Fired;
            }
            const FString Raw=Simulation.Snapshot(TEXT("benchmark-player"),FString());Current=Parse(Raw);Battle=Child(Current,TEXT("battle"));
            const FArray& Salvos=Array(Battle,TEXT("bombardments"));MaximumSalvos=FMath::Max(MaximumSalvos,Salvos.Num());
            Require(Salvos.Num()<=3,"Catapult snapshot exceeds three bounded public salvos");
            for(const auto& Value:Salvos)
            {
                const FObject Salvo=Value->AsObject();
                Require(!Salvo->HasField(TEXT("particles"))&&!Salvo->HasField(TEXT("targets"))&&!Salvo->HasField(TEXT("processed")),"Private/per-particle Catapult state leaked into public payload");
            }
            for(const auto& Value:Array(Battle,TEXT("troops")))SawPutty=SawPutty||Number(Value->AsObject(),TEXT("puttyUntil"))>0;
            for(const auto& Value:Array(Child(Battle,TEXT("catapult")),TEXT("offers")))
                Require(!Value->AsObject()->HasField(TEXT("portrait"))&&!Value->AsObject()->HasField(TEXT("description")),"Static Catapult artwork/text retransmitted by host");
            Record(Out,"catapult_three_families_60s_at_5hz",Sample,Raw,Baseline);
        }
        Require(Fired==3&&MaximumSalvos==3&&SawPutty,"Benchmark failed to exercise three overlapping salvos and actual Putty status");
        Settings->YardCells=OldCells;Settings->ResourceStorageFloor=OldFloor;
    }
    void ScenarioMap(std::ofstream& Out)
    {
        FBYMSimulation Seed; Initialize(Seed); FObject Saved = Seed.Serialize();
        FObject Yard = SavedYard(Saved, TEXT("benchmark-player")); Require(Yard.IsValid(), "Map fixture yard missing");
        FObject Locker;
        for (const auto& Value : Array(Yard, TEXT("buildings")))
        {
            FObject Building = Value->AsObject(); const int32 Type = static_cast<int32>(Number(Building, TEXT("type")));
            if (Type == 14) { Building->SetNumberField(TEXT("level"), 6); Building->SetNumberField(TEXT("targetLevel"), 6); Building->SetNumberField(TEXT("hp"), 200000.); }
            if (Type == 8) Locker = Building;
        }
        Require(Locker.IsValid(), "Map fixture Locker missing");
        FObject Room = Parse(Write(Locker)); Room->SetStringField(TEXT("id"), TEXT("benchmark-map-room"));
        Room->SetNumberField(TEXT("type"), 11); Room->SetNumberField(TEXT("level"), 2); Room->SetNumberField(TEXT("targetLevel"), 2);
        Room->SetNumberField(TEXT("hp"), 10000.); Room->SetNumberField(TEXT("x"), 40); Room->SetNumberField(TEXT("y"), 1);
        FArray Buildings = Array(Yard, TEXT("buildings")); Buildings.Add(MakeShared<FJsonValueObject>(Room)); Yard->SetArrayField(TEXT("buildings"), Buildings);
        FObject Economy = Child(Yard, TEXT("economy")); if (Economy) Economy->SetArrayField(TEXT("mushrooms"), FArray());
        FBYMSimulation Simulation; FString Error; Require(Simulation.Initialize(Saved, Error), "Real MR3 fixture failed to reload");
        const double Start = Number(Parse(Simulation.Snapshot(TEXT("benchmark-player"), FString())), TEXT("now"));
        FString Baseline;
        for (int32 Sample = 0; Sample <= 30; ++Sample)
        {
            if (Sample > 0) Simulation.Tick(Start + Sample * 2., 2.f);
            const FString Map = Simulation.Execute(TEXT("benchmark-player"), TEXT("mapView"), TEXT("{\"x\":-1,\"y\":-1,\"radius\":15,\"selected\":\"\",\"ownedPage\":0}"));
            Require(Accepted(Map) && Child(Parse(Map), TEXT("map")).IsValid(), "Real map response failed");
            Record(Out, "stationary_map_60s_at_2s", Sample, Map, Baseline);
        }
    }
    void ScenarioTrapBattle(std::ofstream& Out)
    {
        // Only this scenario seeds completed construction: both source-priced
        // traps are deducted from the fixture owner's resources. Invasion,
        // deployment, movement, trigger, damage and snapshots use actual host code.
        struct FTrapSettingsGuard
        {
            UBYMSettings* S=GetMutableDefault<UBYMSettings>();
            const int32 Cells=S->YardCells,Floor=S->ResourceStorageFloor,Resources=S->StartingResources;
            const float Production=S->ResourceProductionMultiplier,Movement=S->MonsterMovementMultiplier;
            const float Damage=S->CombatDamageMultiplier,Step=S->CombatSimulationStepSeconds,Duration=S->MaximumBattleSeconds;
            FTrapSettingsGuard()
            {S->YardCells=100;S->ResourceStorageFloor=2000000;S->StartingResources=2000000;S->ResourceProductionMultiplier=0;S->MonsterMovementMultiplier=1;S->CombatDamageMultiplier=1;S->CombatSimulationStepSeconds=.1f;S->MaximumBattleSeconds=300;}
            ~FTrapSettingsGuard()
            {S->YardCells=Cells;S->ResourceStorageFloor=Floor;S->StartingResources=Resources;S->ResourceProductionMultiplier=Production;S->MonsterMovementMultiplier=Movement;S->CombatDamageMultiplier=Damage;S->CombatSimulationStepSeconds=Step;S->MaximumBattleSeconds=Duration;}
        } Guard;
        const FString TriggeredId(TEXT("private-edge-booby-trap")),HiddenId(TEXT("private-untriggered-heavy-trap"));
        FBYMSimulation Seed;Initialize(Seed);const FObject Saved=Seed.Serialize();
        const FObject Attacker=SavedYard(Saved,TEXT("benchmark-player")),Defender=SavedYard(Saved,TEXT("benchmark-rival"));
        FObject Template;
        for(const auto& Value:Array(Attacker,TEXT("buildings")))
        {
            const FObject B=Value->AsObject();
            if(Number(B,TEXT("type"))==8)Template=B;
            if(Number(B,TEXT("type"))==5){B->SetNumberField(TEXT("level"),5);B->SetNumberField(TEXT("targetLevel"),5);B->SetNumberField(TEXT("hp"),56000);}
        }
        Require(Template.IsValid(),"Trap benchmark source building template missing");
        Child(Attacker,TEXT("army"))->SetNumberField(TEXT("C10"),10);
        Child(Attacker,TEXT("monsterLevels"))->SetNumberField(TEXT("C10"),4);
        for(const FObject& Yard:{Attacker,Defender})Child(Yard,TEXT("economy"))->SetArrayField(TEXT("mushrooms"),FArray());
        for(const TCHAR* Resource:{TEXT("twigs"),TEXT("pebbles"),TEXT("putty")})
            Child(Defender,TEXT("resources"))->SetNumberField(Resource,Number(Child(Defender,TEXT("resources")),Resource)-51000.);
        FArray Defenses;
        auto Add=[&](const FString& Id,int32 Type,int32 X,int32 Y,double HP,int32 Level=1)
        {
            FObject B=Parse(Write(Template));B->SetStringField(TEXT("id"),Id);B->SetNumberField(TEXT("type"),Type);
            B->SetNumberField(TEXT("level"),Level);B->SetNumberField(TEXT("targetLevel"),Level);B->SetNumberField(TEXT("hp"),HP);
            B->SetNumberField(TEXT("x"),X);B->SetNumberField(TEXT("y"),Y);Defenses.Add(MakeShared<FJsonValueObject>(B));
        };
        Add(TriggeredId,24,123,23,10);Add(HiddenId,117,4,4,10);
        Add(TEXT("trap-fixture-town"),14,80,80,4000,4);
        Add(TEXT("trap-fixture-primary"),17,60,60,1000);
        Add(TEXT("trap-fixture-remote-a"),1,4,80,500);Add(TEXT("trap-fixture-remote-b"),2,15,80,500);
        Defender->SetArrayField(TEXT("buildings"),Defenses);Defender->SetArrayField(TEXT("hatcheries"),FArray());
        FBYMSimulation Simulation;FString Error;
        if(!Simulation.Initialize(Saved,Error))throw std::runtime_error(std::string("Trap benchmark reload: ")+*Error);
        auto Concealed=[&](const FString& Raw,bool BeforeBlast)
        {
            Require(!Raw.Contains(HiddenId),"An intact remote Heavy Trap identity leaked into hostile JSON");
            Require(!Raw.Contains(TEXT("trapState"))&&!Raw.Contains(TEXT("scanTicks"))&&!Raw.Contains(TEXT("triggered\"")),"Private trap clock leaked into hostile JSON");
            const FObject Current=Parse(Raw),Battle=Child(Current,TEXT("battle"));
            std::function<void(const FObject&)> CheckCoordinates;
            CheckCoordinates=[&](const FObject& Object)
            {
                if(!Object)return;
                for(const auto& Keys:{std::make_pair(TEXT("x"),TEXT("y")),std::make_pair(TEXT("sourceX"),TEXT("sourceY")),std::make_pair(TEXT("targetX"),TEXT("targetY"))})
                    if(Object->HasField(Keys.first)&&Object->HasField(Keys.second))
                    {
                        const double X=Number(Object,Keys.first),Y=Number(Object,Keys.second);
                        Require(X!=4||Y!=4,"Hidden Heavy Trap anchor leaked through nested hostile state");
                        if(BeforeBlast)Require(X!=123||Y!=23,"Untriggered Booby Trap anchor leaked through nested hostile state");
                    }
                for(const auto& Pair:Object->Values)
                {
                    if(Pair.Value->Type==EJson::Object)CheckCoordinates(Pair.Value->AsObject());
                    if(Pair.Value->Type==EJson::Array)for(const auto& Value:Pair.Value->AsArray())
                        if(Value->Type==EJson::Object)CheckCoordinates(Value->AsObject());
                }
            };
            CheckCoordinates(Current);
            for(const auto& Value:Array(Child(Current,TEXT("yard")),TEXT("buildings")))
            {
                const FObject B=Value->AsObject();
                Require(Number(B,TEXT("type"))!=24&&Number(B,TEXT("type"))!=117,"An intact trap record/coordinate leaked in rival yard");
            }
            for(const auto& Value:Array(Battle,TEXT("trapBlasts")))
            {
                const FObject Blast=Value->AsObject();
                Require(Number(Blast,TEXT("buildingType"))==24&&Number(Blast,TEXT("sourceX"))==123&&Number(Blast,TEXT("sourceY"))==23,"Blast history exposed an untriggered trap coordinate");
                Require(!Blast->HasField(TEXT("particles"))&&!Blast->HasField(TEXT("targets"))&&!Blast->HasField(TEXT("clock")),"Trap history contains per-particle or private targeting state");
            }
            if(BeforeBlast)
            {
                Require(!Raw.Contains(TriggeredId),"Preblast snapshot leaked the trigger trap identity");
                Require(Array(Battle,TEXT("trapBlasts")).IsEmpty(),"A trap blast appeared before actual detonation");
            }
        };
        Concealed(Simulation.Snapshot(TEXT("benchmark-player"),TEXT("benchmark-rival")),true);
        Require(Accepted(Simulation.Execute(TEXT("benchmark-player"),TEXT("invade"),TEXT("{\"target\":\"benchmark-rival\"}"))),"Trap benchmark invasion rejected");
        Require(Accepted(Simulation.Execute(TEXT("benchmark-player"),TEXT("deploy"),TEXT("{\"type\":\"C10\",\"count\":1,\"x\":123,\"y\":23}"))),"Trap benchmark deployment rejected");
        const FObject Initial=Parse(Simulation.Snapshot(TEXT("benchmark-player"),FString()));
        const double Start=Number(Initial,TEXT("now")),InitialHP=Number(Array(Child(Initial,TEXT("battle")),TEXT("troops"))[0]->AsObject(),TEXT("hp"));
        FString Baseline;std::set<std::string> BlastEvents;double Damage=0;int32 HistoryMaximum=0,BlastSample=-1;
        for(int32 Sample=0;Sample<=300;++Sample)
        {
            if(Sample>0)Simulation.Tick(Start+Sample*.2,.2f);
            const FString Raw=Simulation.Snapshot(TEXT("benchmark-player"),FString());const FObject Current=Parse(Raw),Battle=Child(Current,TEXT("battle"));
            Require(Battle.IsValid(),"Trap benchmark must keep the real invasion active throughout sixty seconds");
            Concealed(Raw,Sample==0);const FArray& History=Array(Battle,TEXT("trapBlasts"));
            Require(History.Num()<=1,"Consumed trap added repeated blast history");HistoryMaximum=FMath::Max(HistoryMaximum,History.Num());
            for(const auto& Value:Array(Battle,TEXT("events")))
            {
                const FObject Event=Value->AsObject();if(String(Event,TEXT("kind"))!=TEXT("trapBlast"))continue;
                Require(String(Event,TEXT("actor"))==TriggeredId,"Unexpected trap supplied a public explosion event");
                const FString Id=String(Event,TEXT("id"));
                if(BlastEvents.insert(std::string(*Id)).second)
                {Damage+=Number(Event,TEXT("damage"));if(BlastSample<0)BlastSample=Sample;}
            }
            if(!History.IsEmpty())
            {
                Require(BlastSample>0&&BlastEvents.size()==1,"Persistent blast history preceded a unique authoritative event");
                Require(Number(Array(Battle,TEXT("troops"))[0]->AsObject(),TEXT("hp"))<=InitialHP-Damage+.0001,"Public trap event did not correspond to real host damage");
            }
            Record(Out,"two_traps_private_and_triggered_60s_at_5hz",Sample,Raw,Baseline);
        }
        Require(BlastEvents.size()==1&&HistoryMaximum==1&&Damage>0&&Damage<=1000,"Real trap blast was not exercised exactly once at source strength");
        const FObject FinishedDefender=SavedYard(Simulation.Serialize(),TEXT("benchmark-rival"));bool StillHidden=false,SpentExists=false;
        for(const auto& Value:Array(FinishedDefender,TEXT("buildings")))
        {StillHidden=StillHidden||String(Value->AsObject(),TEXT("id"))==HiddenId;SpentExists=SpentExists||String(Value->AsObject(),TEXT("id"))==TriggeredId;}
        Require(StillHidden&&!SpentExists,"The host must retain the hidden Heavy Trap and consume only the detonated Booby Trap");
        std::cout<<"TRAP_NETWORK_SCENARIO 301 "<<BlastSample<<' '<<BlastEvents.size()<<' '<<Damage<<' '<<HistoryMaximum<<std::endl;
    }
    void ScenarioRailgunBattle(std::ofstream& Out)
    {
        // Seed one completed original-cost Railgun. Its purchase is deducted
        // from saved resources; this measures real combat/transport, not build UI.
        struct FRailgunSettingsGuard
        {
            UBYMSettings* S=GetMutableDefault<UBYMSettings>();
            const int32 Cells=S->YardCells,Floor=S->ResourceStorageFloor,Resources=S->StartingResources;
            const float Production=S->ResourceProductionMultiplier,Movement=S->MonsterMovementMultiplier;
            const float Damage=S->CombatDamageMultiplier,Step=S->CombatSimulationStepSeconds,Duration=S->MaximumBattleSeconds;
            FRailgunSettingsGuard()
            {S->YardCells=100;S->ResourceStorageFloor=20000000;S->StartingResources=20000000;S->ResourceProductionMultiplier=0;S->MonsterMovementMultiplier=1;S->CombatDamageMultiplier=1;S->CombatSimulationStepSeconds=.1f;S->MaximumBattleSeconds=300;}
            ~FRailgunSettingsGuard()
            {S->YardCells=Cells;S->ResourceStorageFloor=Floor;S->StartingResources=Resources;S->ResourceProductionMultiplier=Production;S->MonsterMovementMultiplier=Movement;S->CombatDamageMultiplier=Damage;S->CombatSimulationStepSeconds=Step;S->MaximumBattleSeconds=Duration;}
        } Guard;
        const FString RailgunId(TEXT("benchmark-original-railgun"));
        FBYMSimulation Seed;Initialize(Seed);const FObject Saved=Seed.Serialize();
        const FObject Attacker=SavedYard(Saved,TEXT("benchmark-player")),Defender=SavedYard(Saved,TEXT("benchmark-rival"));
        FObject Template;
        for(const auto& Value:Array(Attacker,TEXT("buildings")))
        {
            const FObject B=Value->AsObject();
            if(Number(B,TEXT("type"))==8)Template=B;
            if(Number(B,TEXT("type"))==5){B->SetNumberField(TEXT("level"),5);B->SetNumberField(TEXT("targetLevel"),5);B->SetNumberField(TEXT("hp"),56000);}
        }
        Require(Template.IsValid(),"Railgun benchmark source building template missing");
        Child(Attacker,TEXT("army"))->SetNumberField(TEXT("C10"),10);
        Child(Attacker,TEXT("monsterLevels"))->SetNumberField(TEXT("C10"),1);
        for(const FObject& Yard:{Attacker,Defender})Child(Yard,TEXT("economy"))->SetArrayField(TEXT("mushrooms"),FArray());
        const TCHAR* Resources[]={TEXT("twigs"),TEXT("pebbles"),TEXT("putty"),TEXT("goo")};
        const double Cost[]={2000000.,2400000.,1600000.,0.};
        for(int32 I=0;I<4;++I)Child(Defender,TEXT("resources"))->SetNumberField(Resources[I],Number(Child(Defender,TEXT("resources")),Resources[I])-Cost[I]);
        FArray Defenses;
        auto Add=[&](const FString& Id,int32 Type,int32 X,int32 Y,double HP,int32 Level=1)
        {
            FObject B=Parse(Write(Template));B->SetStringField(TEXT("id"),Id);B->SetNumberField(TEXT("type"),Type);
            B->SetNumberField(TEXT("level"),Level);B->SetNumberField(TEXT("targetLevel"),Level);B->SetNumberField(TEXT("hp"),HP);
            B->SetNumberField(TEXT("x"),X);B->SetNumberField(TEXT("y"),Y);Defenses.Add(MakeShared<FJsonValueObject>(B));
        };
        Add(RailgunId,118,110,23,17640);
        Add(TEXT("railgun-fixture-town"),14,80,80,94000,5);
        Add(TEXT("railgun-fixture-remote-a"),1,4,80,500);Add(TEXT("railgun-fixture-remote-b"),2,15,80,500);
        Defender->SetArrayField(TEXT("buildings"),Defenses);Defender->SetArrayField(TEXT("hatcheries"),FArray());
        std::unique_ptr<FBYMSimulation> Simulation=std::make_unique<FBYMSimulation>();FString Error;
        if(!Simulation->Initialize(Saved,Error))throw std::runtime_error(std::string("Railgun benchmark reload: ")+*Error);
        Require(Accepted(Simulation->Execute(TEXT("benchmark-player"),TEXT("invade"),TEXT("{\"target\":\"benchmark-rival\"}"))),"Railgun benchmark invasion rejected");
        Require(Accepted(Simulation->Execute(TEXT("benchmark-player"),TEXT("deploy"),TEXT("{\"type\":\"C10\",\"count\":2,\"x\":124,\"y\":23}"))),"Railgun benchmark deployment rejected");
        auto Health=[&](const FObject& Battle)
        {double Sum=0;for(const auto& Value:Array(Battle,TEXT("troops")))Sum+=Number(Value->AsObject(),TEXT("hp"));return Sum;};
        const FObject Initial=Parse(Simulation->Snapshot(TEXT("benchmark-player"),FString()));
        double Clock=Number(Initial,TEXT("now"));const double InitialHealth=Health(Child(Initial,TEXT("battle")));
        FString Baseline;std::set<std::string> Fires;int32 FirstShot=-1,ReloadSample=-1,AfterReloadShots=0,MaximumBeams=0,MaximumEvents=0;
        bool SawAim=false,Reloaded=false;double ActualDamage=0,ReloadHealth=0;
        auto CheckPublic=[&](const FObject& Current)
        {
            std::function<void(const FObject&)> Check;
            Check=[&](const FObject& O)
            {
                if(!O)return;
                Require(!O->HasField(TEXT("railgunState"))&&!O->HasField(TEXT("fireTicks")),"Private Railgun phase/target state leaked in public JSON");
                for(const auto& Pair:O->Values)
                {
                    if(Pair.Value->Type==EJson::Object)Check(Pair.Value->AsObject());
                    if(Pair.Value->Type==EJson::Array)for(const auto& Value:Pair.Value->AsArray())if(Value->Type==EJson::Object)Check(Value->AsObject());
                }
            };
            Check(Current);const FObject Battle=Child(Current,TEXT("battle"));
            Require(Battle.IsValid(),"Railgun benchmark must retain the real invasion for sixty seconds");
            int32 BeamCount=0;const FArray& Events=Array(Battle,TEXT("events"));
            MaximumEvents=FMath::Max(MaximumEvents,Events.Num());Require(Events.Num()<=128,"Railgun benchmark exceeds existing bounded event tail");
            for(const auto& Value:Events)
            {
                const FObject Event=Value->AsObject();const FString Kind=String(Event,TEXT("kind"));
                Require(!(Kind==TEXT("defenseAttack")&&String(Event,TEXT("actor"))==RailgunId),"Railgun also emitted a generic duplicate tower shot");
                if(Kind!=TEXT("railgunFire"))continue;
                ++BeamCount;Require(String(Event,TEXT("actor"))==RailgunId&&Number(Event,TEXT("buildingType"))==118,"Railgun event belongs to the wrong tower");
                for(const TCHAR* Key:{TEXT("particles"),TEXT("segments"),TEXT("trails"),TEXT("gunballs"),TEXT("targets")})
                    Require(!Event->HasField(Key),"Railgun packet contains individual effects or private target collections");
                Require(Event->HasField(TEXT("muzzleX"))&&Event->HasField(TEXT("muzzleY"))&&Event->HasField(TEXT("beamEndX"))&&Event->HasField(TEXT("beamEndY")),"Compact Railgun event lacks exact finite beam geometry");
                const double GridX=Number(Event,TEXT("beamEndX"))-Number(Event,TEXT("muzzleX")),GridY=Number(Event,TEXT("beamEndY"))-Number(Event,TEXT("muzzleY"));
                const double ISOX=(GridX-GridY)*20.,ISOY=(GridX+GridY)*10.;
                Require(FMath::Abs(ISOX*ISOX+ISOY*ISOY-1600.*1600.)<.01,"Compact Railgun geometry no longer represents the original1600pixel beam");
                Require(Number(Event,TEXT("muzzleX"))==110.75&&Number(Event,TEXT("muzzleY"))==23.75,"Railgun muzzle offset differs from original art anchor plus15ISO pixels");
            }
            MaximumBeams=FMath::Max(MaximumBeams,BeamCount);
            for(const auto& Value:Array(Battle,TEXT("defenses")))
            {
                const FObject Defense=Value->AsObject();if(String(Defense,TEXT("id"))!=RailgunId)continue;
                if(Defense->HasField(TEXT("railgunAimFrame")))
                {const double Frame=Number(Defense,TEXT("railgunAimFrame"));Require(Frame>=0&&Frame<=30&&std::floor(Frame)==Frame,"Railgun aim frame must preserve original integer directions");SawAim=true;}
            }
        };
        for(int32 Sample=0;Sample<=300;++Sample)
        {
            if(Sample>0){Clock+=.2;Simulation->Tick(Clock,.2f);}
            const FString Raw=Simulation->Snapshot(TEXT("benchmark-player"),FString());const FObject Current=Parse(Raw),Battle=Child(Current,TEXT("battle"));CheckPublic(Current);
            for(const auto& Value:Array(Battle,TEXT("events")))
            {
                const FObject Event=Value->AsObject();if(String(Event,TEXT("kind"))!=TEXT("railgunFire"))continue;
                if(Fires.insert(std::string(*String(Event,TEXT("id")))).second)
                {if(FirstShot<0)FirstShot=Sample;if(Reloaded)++AfterReloadShots;}
            }
            ActualDamage=InitialHealth-Health(Battle);
            Require(ActualDamage>=0,"Railgun scenario gained unsolicited troop health");
            if(Sample==ReloadSample+1&&Reloaded)
            {
                Require(AfterReloadShots==0&&Health(Battle)==ReloadHealth,"Restart replayed a freshly fired Railgun before its cooldown elapsed");
            }
            Record(Out,"railgun_piercing_and_midcooldown_reload_60s_at_5hz",Sample,Raw,Baseline);
            if(FirstShot==Sample&&!Reloaded)
            {
                Require(ActualDamage>0,"Real Railgun event produced no actual host damage");
                const FObject BattleSave=Simulation->Serialize();
                std::unique_ptr<FBYMSimulation> Restored=std::make_unique<FBYMSimulation>();
                if(!Restored->Initialize(BattleSave,Error))throw std::runtime_error(std::string("Railgun midcooldown reload: ")+*Error);
                const FObject Resume=Parse(Restored->Snapshot(TEXT("benchmark-player"),FString())),ResumeBattle=Child(Resume,TEXT("battle"));CheckPublic(Resume);
                Require(Health(ResumeBattle)==Health(Battle),"Railgun reload changed actual attacker health");
                for(const auto& Value:Array(ResumeBattle,TEXT("events")))Require(String(Value->AsObject(),TEXT("kind"))!=TEXT("railgunFire"),"Saved one-shot Railgun event was replayed on reload");
                Reloaded=true;ReloadSample=Sample;ReloadHealth=Health(ResumeBattle);Clock=Number(Resume,TEXT("now"));Simulation=std::move(Restored);
            }
        }
        Require(FirstShot>0&&Fires.size()>=2&&AfterReloadShots>0&&Reloaded&&SawAim&&ActualDamage>0,"Railgun benchmark did not exercise repeated actual shots, saved cooldown, aiming and damage");
        std::cout<<"RAILGUN_NETWORK_SCENARIO 301 "<<FirstShot<<' '<<Fires.size()<<' '<<ActualDamage<<' '<<ReloadSample<<' '<<AfterReloadShots<<' '<<MaximumBeams<<' '<<MaximumEvents<<std::endl;
    }
    void ScenarioChampionBattle(std::ofstream& Out)
    {
        struct FChampionSettingsGuard
        {
            UBYMSettings* S=GetMutableDefault<UBYMSettings>();
            const int32 Cells=S->YardCells,Floor=S->ResourceStorageFloor,Resources=S->StartingResources;
            const float Production=S->ResourceProductionMultiplier,Movement=S->MonsterMovementMultiplier;
            const float Damage=S->CombatDamageMultiplier,Step=S->CombatSimulationStepSeconds,Duration=S->MaximumBattleSeconds;
            FChampionSettingsGuard()
            {S->YardCells=100;S->ResourceStorageFloor=20000000;S->StartingResources=20000000;S->ResourceProductionMultiplier=0;S->MonsterMovementMultiplier=1;S->CombatDamageMultiplier=1;S->CombatSimulationStepSeconds=.1f;S->MaximumBattleSeconds=300;}
            ~FChampionSettingsGuard()
            {S->YardCells=Cells;S->ResourceStorageFloor=Floor;S->StartingResources=Resources;S->ResourceProductionMultiplier=Production;S->MonsterMovementMultiplier=Movement;S->CombatDamageMultiplier=Damage;S->CombatSimulationStepSeconds=Step;S->MaximumBattleSeconds=Duration;}
        } Guard;
        const FString Player(TEXT("benchmark-player")),Rival(TEXT("benchmark-rival"));
        FBYMSimulation Seed;Initialize(Seed);const FObject Saved=Seed.Serialize();
        FObject Template;
        for(const auto& Value:Array(SavedYard(Saved,Player),TEXT("buildings")))if(Number(Value->AsObject(),TEXT("type"))==8)Template=Value->AsObject();
        Require(Template.IsValid(),"Champion benchmark source building template missing");
        auto Building=[&](const FString& Id,int32 Type,int32 X,int32 Y,int32 Level,double HP)
        {
            FObject B=Parse(Write(Template));B->SetStringField(TEXT("id"),Id);B->SetNumberField(TEXT("type"),Type);
            B->SetNumberField(TEXT("x"),X);B->SetNumberField(TEXT("y"),Y);B->SetNumberField(TEXT("level"),Level);
            B->SetNumberField(TEXT("targetLevel"),Level);B->SetNumberField(TEXT("hp"),HP);return MakeShared<FJsonValueObject>(B);
        };
        for(const FString& Id:{Player,Rival})
        {
            const FObject Yard=SavedYard(Saved,Id);FArray Buildings=Array(Yard,TEXT("buildings"));
            Child(Yard,TEXT("economy"))->SetArrayField(TEXT("mushrooms"),FArray());Child(Yard,TEXT("economy"))->SetNumberField(TEXT("shiny"),100000);
            for(const auto& Value:Buildings)
            {
                const FObject B=Value->AsObject();
                if(Number(B,TEXT("type"))==14){B->SetNumberField(TEXT("level"),4);B->SetNumberField(TEXT("targetLevel"),4);B->SetNumberField(TEXT("hp"),42000);}
                if(Number(B,TEXT("type"))==5){B->SetNumberField(TEXT("level"),5);B->SetNumberField(TEXT("targetLevel"),5);B->SetNumberField(TEXT("hp"),56000);}
            }
            if(Id==Rival)
            {
                Buildings.Reset();Buildings.Add(Building(TEXT("champion-target-tower"),21,110,23,10,98200));
                Buildings.Add(Building(TEXT("champion-target-town"),14,80,80,10,600000));
                Buildings.Add(Building(TEXT("champion-remote-a"),1,4,80,1,500));Buildings.Add(Building(TEXT("champion-remote-b"),2,15,80,1,500));
                Yard->SetArrayField(TEXT("hatcheries"),FArray());
            }
            Buildings.Add(Building(Id+TEXT("-champion-cage"),114,2,2,1,10000));
            Buildings.Add(Building(Id+TEXT("-champion-chamber"),119,16,2,1,16000));Yard->SetArrayField(TEXT("buildings"),Buildings);
            // Completed source Cage + Chamber are fixture setup, not free game
            // unlocks: deduct both original resource prices. Raising, evolution,
            // freezing and deployment below use actual host commands.
            for(const TCHAR* Resource:{TEXT("twigs"),TEXT("pebbles"),TEXT("putty")})
                Child(Yard,TEXT("resources"))->SetNumberField(Resource,Number(Child(Yard,TEXT("resources")),Resource)-(FString(Resource)==TEXT("putty")?500000.:1000000.));
        }
        Child(SavedYard(Saved,Player),TEXT("army"))->SetNumberField(TEXT("C10"),10);
        Child(SavedYard(Saved,Player),TEXT("monsterLevels"))->SetNumberField(TEXT("C10"),1);
        std::unique_ptr<FBYMSimulation> Simulation=std::make_unique<FBYMSimulation>();FString Error;
        if(!Simulation->Initialize(Saved,Error))throw std::runtime_error(std::string("Champion benchmark setup: ")+*Error);
        auto ChampionState=[&](const FString& Id){return Child(Parse(Simulation->Snapshot(Id,Id)),TEXT("champions"));};
        auto Invoke=[&](const FString& Id,const FObject& Action,const FObject& Payload=FObject())
        {
            Require(Action.IsValid()&&Child(Action,TEXT("payload")).IsValid(),"Champion benchmark host quote missing");
            const FString Reply=Simulation->Execute(Id,String(Action,TEXT("operation")),Write(Payload?Payload:Child(Action,TEXT("payload"))));
            if(!Accepted(Reply))throw std::runtime_error(std::string("Champion benchmark action: ")+*Reply);
        };
        auto Raise=[&](const FString& Id,const FString& Type)
        {
            const FObject State=ChampionState(Id);
            for(const auto& Value:Array(State,TEXT("choices")))if(String(Value->AsObject(),TEXT("type"))==Type)
            {Invoke(Id,Child(Value->AsObject(),TEXT("raise")));return;}
            Require(false,"Champion benchmark species absent from source choices");
        };
        Raise(Player,TEXT("G3"));
        for(int32 Level=1;Level<3;++Level)Invoke(Player,Child(Child(Child(ChampionState(Player),TEXT("active")),TEXT("actions")),TEXT("evolve")));
        Raise(Rival,TEXT("G1"));const FString HiddenId=String(Child(ChampionState(Rival),TEXT("active")),TEXT("id"));
        const FObject Rename=Child(Child(Child(ChampionState(Rival),TEXT("active")),TEXT("actions")),TEXT("rename"));
        FObject NamePayload=Parse(Write(Child(Rename,TEXT("payload"))));NamePayload->SetStringField(TEXT("name"),TEXT("Hidden Gorgo"));Invoke(Rival,Rename,NamePayload);
        Invoke(Rival,Child(Child(Child(ChampionState(Rival),TEXT("active")),TEXT("actions")),TEXT("freeze")));
        Require(Accepted(Simulation->Execute(Player,TEXT("invade"),TEXT("{\"target\":\"benchmark-rival\"}"))),"Champion benchmark real invasion rejected");
        Require(Accepted(Simulation->Execute(Player,TEXT("deploy"),TEXT("{\"type\":\"C10\",\"count\":2,\"x\":124,\"y\":30}"))),"Champion benchmark ordinary ally deployment rejected");
        const FObject Active=Child(ChampionState(Player),TEXT("active"));const FString ChampionId=String(Active,TEXT("id"));
        const FObject Deploy=Child(Child(Active,TEXT("actions")),TEXT("deploy"));FObject DeployPayload=Parse(Write(Child(Deploy,TEXT("payload"))));
        DeployPayload->SetNumberField(TEXT("x"),124);DeployPayload->SetNumberField(TEXT("y"),23);Invoke(Player,Deploy,DeployPayload);
        auto Unit=[&](const FObject& Battle)
        {for(const auto& Value:Array(Battle,TEXT("troops")))if(String(Value->AsObject(),TEXT("championId"))==ChampionId)return Value->AsObject();return FObject();};
        const FObject Initial=Parse(Simulation->Snapshot(Player,FString()));double Clock=Number(Initial,TEXT("now"));
        const double InitialHealth=Number(Unit(Child(Initial,TEXT("battle"))),TEXT("hp"));Require(InitialHealth==20000.,"Champion benchmark must deploy the actual paid level-three Fomor");
        FString Baseline;std::set<std::string> Shots;int32 AuraSamples=0,ReloadSample=-1,ShotsAfterReload=0,MaximumProjectiles=0,MaximumEvents=0,PrivacyChecks=0;bool Reloaded=false;double ActualDamage=0;
        auto Public=[&](const FString& Raw,const FObject& Current)
        {
            const FObject Champions=Child(Current,TEXT("champions")),Yard=Child(Current,TEXT("yard")),Battle=Child(Current,TEXT("battle"));
            Require(Battle.IsValid(),"Champion benchmark must retain its real invasion for sixty seconds");
            Require(!Raw.Contains(HiddenId)&&!Raw.Contains(TEXT("Hidden Gorgo")),"Rival frozen champion identity or name leaked into public snapshots");
            Require(!Child(Yard,TEXT("champions")).IsValid(),"Rival private champion lifecycle leaked into yard snapshots");++PrivacyChecks;
            Require(!Champions->HasField(TEXT("presentation"))&&!Champions->HasField(TEXT("definitions")),"Local champion art/rule tables were replicated by the host");
            for(const auto& Value:Array(Champions,TEXT("choices")))
                for(const TCHAR* Key:{TEXT("description"),TEXT("portrait"),TEXT("texture"),TEXT("levels"),TEXT("bonusLevels")})
                    Require(!Value->AsObject()->HasField(Key),"Static champion catalog artwork or descriptions were replicated by the host");
            const FArray& Projectiles=Array(Battle,TEXT("championProjectiles"));MaximumProjectiles=FMath::Max(MaximumProjectiles,Projectiles.Num());
            Require(Projectiles.Num()<=64,"Champion benchmark projectile payload exceeds its bounded active-flight budget");
            for(const auto& Value:Projectiles)
                for(const TCHAR* Key:{TEXT("particles"),TEXT("damage"),TEXT("frame"),TEXT("age"),TEXT("texture"),TEXT("frames")})
                    Require(!Value->AsObject()->HasField(Key),"Private champion damage clocks or per-particle art leaked into the transport");
            MaximumEvents=FMath::Max(MaximumEvents,Array(Battle,TEXT("events")).Num());Require(MaximumEvents<=128,"Champion benchmark exceeds the existing bounded event tail");
            Require(!Battle->HasField(TEXT("championAccumulator")),"Private champion simulation accumulator leaked into public transport");
            const FObject ChampionUnit=Unit(Battle);Require(ChampionUnit.IsValid(),"Deployed champion individual disappeared from the battle");
            Require(String(ChampionUnit,TEXT("type"))==TEXT("G3")&&String(ChampionUnit,TEXT("championOwner"))==Player,"Champion battle identity changed");
            Require(!ChampionUnit->HasField(TEXT("championTicks"))&&!ChampionUnit->HasField(TEXT("championCooldownTicks")),"Private source champion cadence leaked into public transport");
            Require(Number(Child(Champions,TEXT("active")),TEXT("hp"))==Number(ChampionUnit,TEXT("hp")),"Host lifecycle health diverged from its actual deployed individual");
        };
        for(int32 Sample=0;Sample<=300;++Sample)
        {
            if(Sample>0){Clock+=.2;Simulation->Tick(Clock,.2f);}
            const FString Raw=Simulation->Snapshot(Player,FString());const FObject Current=Parse(Raw),Battle=Child(Current,TEXT("battle"));Public(Raw,Current);
            bool Aura=false;for(const auto& Value:Array(Battle,TEXT("troops")))if(String(Value->AsObject(),TEXT("type"))==TEXT("C10"))Aura=Aura||Number(Value->AsObject(),TEXT("championAuraArmor"))>0.;
            if(Aura)++AuraSamples;
            for(const auto& Value:Array(Battle,TEXT("events")))
            {
                const FObject E=Value->AsObject();if(String(E,TEXT("kind"))!=TEXT("championProjectile"))continue;
                if(Shots.insert(std::string(*String(E,TEXT("id")))).second&&Reloaded)++ShotsAfterReload;
            }
            ActualDamage=FMath::Max(ActualDamage,InitialHealth-Number(Unit(Battle),TEXT("hp")));
            Record(Out,"champion_fomor_aura_and_midbattle_reload_60s_at_5hz",Sample,Raw,Baseline);
            if(!Reloaded&&Shots.size()>0&&AuraSamples>0&&ActualDamage>0&&!Array(Battle,TEXT("championProjectiles")).IsEmpty())
            {
                const FObject SavedBattle=Simulation->Serialize();std::unique_ptr<FBYMSimulation> Restored=std::make_unique<FBYMSimulation>();
                if(!Restored->Initialize(SavedBattle,Error))throw std::runtime_error(std::string("Champion midbattle reload: ")+*Error);
                const FString ResumeRaw=Restored->Snapshot(Player,FString());const FObject Resume=Parse(ResumeRaw),ResumeBattle=Child(Resume,TEXT("battle"));Public(ResumeRaw,Resume);
                Require(Number(Unit(ResumeBattle),TEXT("hp"))==Number(Unit(Battle),TEXT("hp")),"Restart granted an unsolicited full heal to the champion");
                Require(Array(ResumeBattle,TEXT("championProjectiles")).Num()==Array(Battle,TEXT("championProjectiles")).Num(),"Restart duplicated or lost in-flight Fomor fireballs");
                for(const auto& Value:Array(ResumeBattle,TEXT("events")))Require(String(Value->AsObject(),TEXT("kind"))!=TEXT("championProjectile"),"Restart replayed a one-shot Fomor launch event");
                Reloaded=true;ReloadSample=Sample;Clock=Number(Resume,TEXT("now"));Simulation=std::move(Restored);
            }
        }
        Require(Reloaded&&Shots.size()>1&&ShotsAfterReload>0&&AuraSamples>0&&ActualDamage>0&&MaximumProjectiles>0,"Champion scenario did not exercise actual aura, projectiles, health loss and safe restart");
        std::cout<<"CHAMPION_NETWORK_SCENARIO 301 "<<Shots.size()<<' '<<AuraSamples<<' '<<ActualDamage<<' '<<ReloadSample<<' '<<ShotsAfterReload<<' '<<MaximumProjectiles<<' '<<MaximumEvents<<' '<<PrivacyChecks<<std::endl;
    }
    #include "NetworkChampionLifecycle.inl"
    #include "NetworkStoreWarfare.inl"
    #include "NetworkInfernoMap.inl"
    #include "NetworkChaosMissions.inl"
    #include "NetworkCalendarEvents.inl"

    void ScenarioMonsterManagement(std::ofstream& Out)
    {
        UBYMSettings* Settings = GetMutableDefault<UBYMSettings>();
        const int32 PreviousCells = Settings->YardCells; Settings->YardCells = 100;
        FBYMSimulation Seed; Initialize(Seed); FObject Saved = Seed.Serialize();
        FObject Yard = SavedYard(Saved, TEXT("benchmark-player"));
        FArray Buildings = Array(Yard, TEXT("buildings")); FObject Template;
        for (const auto& Value : Buildings)
        {
            FObject Building = Value->AsObject(); const int32 Type = static_cast<int32>(Number(Building, TEXT("type")));
            if (Type == 8) Template = Building;
            if (Type == 15) { Building->SetNumberField(TEXT("x"), 100); Building->SetNumberField(TEXT("y"), 25); }
        }
        Require(Template.IsValid(), "Management fixture Locker missing");
        auto AddBuilding = [&](int32 Type, const TCHAR* Id, double X, double Y, double HP)
        {
            FObject Building = Parse(Write(Template)); Building->SetStringField(TEXT("id"), Id);
            Building->SetNumberField(TEXT("type"), Type); Building->SetNumberField(TEXT("level"), 1);
            Building->SetNumberField(TEXT("targetLevel"), 1); Building->SetNumberField(TEXT("hp"), HP);
            Building->SetNumberField(TEXT("x"), X); Building->SetNumberField(TEXT("y"), Y);
            Buildings.Add(MakeShared<FJsonValueObject>(Building));
        };
        AddBuilding(9, TEXT("benchmark-juicer"), 110, 10, 16000);
        AddBuilding(16, TEXT("benchmark-hcc"), 100, 40, 64000);
        Yard->SetArrayField(TEXT("buildings"), Buildings);
        Child(Yard, TEXT("army"))->SetNumberField(TEXT("C1"), 200);
        if (const FObject Economy = Child(Yard, TEXT("economy"))) Economy->SetArrayField(TEXT("mushrooms"), FArray());
        FBYMSimulation Simulation; FString Error;
        Require(Simulation.Initialize(Saved, Error), "Management fixture reload failed");
        Require(Accepted(Simulation.Execute(TEXT("benchmark-player"), TEXT("juice"),
            TEXT("{\"building\":\"benchmark-juicer\",\"expectedLevel\":1,\"selection\":{\"C1\":200},\"expected\":{\"C1\":200}}"))),
            "Real 200-creature Juicer command failed");
        Require(Accepted(Simulation.Execute(TEXT("benchmark-player"), TEXT("train"),
            TEXT("{\"building\":\"benchmark-hcc\",\"type\":\"C1\",\"count\":10}"))), "Real HCC training command failed");
        const double Start = Number(Parse(Simulation.Snapshot(TEXT("benchmark-player"), FString())), TEXT("now"));
        FString Baseline;
        for (int32 Sample = 0; Sample <= 30; ++Sample)
        {
            if (Sample > 0) Simulation.Tick(Start + Sample * 2., 2.f);
            const FString Snapshot = Simulation.Snapshot(TEXT("benchmark-player"), FString());
            const FObject Current = Parse(Snapshot);
            Require(Array(Child(Current, TEXT("home")), TEXT("juicerJourneys")).IsEmpty(), "Journey actors duplicated in private summary");
            Require(Array(Child(Current, TEXT("yard")), TEXT("juicerJourneys")).Num() <= 50, "Public Juicer journey count exceeds its bound");
            Record(Out, "hcc_and_200_juicer_arrivals_60s", Sample, Snapshot, Baseline);
        }
        Require(Number(Child(Child(Parse(Simulation.Snapshot(TEXT("benchmark-player"), FString())), TEXT("home")), TEXT("juicer")), TEXT("pendingCount")) == 0,
            "Benchmark must include completed arrival payouts, not only travelling actors");
        Settings->YardCells = PreviousCells;
    }
    // Real host mission/recycling transitions in both realms, plus controls
    // made by removing only the new private metadata from those same snapshots.
    // Unlock/building setup is fixture state, never measured as host gameplay.
    void ScenarioInfernoQuestsAndRecycling(std::ofstream& Out)
    {
        namespace Fixture=BYMInfernoMapTests;
        Fixture::FSettingsGuard SettingsGuard;FAutomationTestBase FixtureTest;
        FObject Saved=Fixture::TwoOwners(FixtureTest);Require(Saved.IsValid(),"Quest/recycle fixture failed");
        for(const TCHAR* Resource:Fixture::CanonicalResources)
            Child(Fixture::SavedInferno(Saved),TEXT("resources"))->SetNumberField(Resource,1000);
        auto Simulation=std::make_unique<FBYMSimulation>();
        Require(Fixture::Load(FixtureTest,*Simulation,Saved),"Quest/recycle fixture reload failed");
        const FString Owner=Fixture::Owner,Rival=Fixture::Other,InfernoId=Fixture::Realm();
        Require(Accepted(Simulation->Execute(Rival,TEXT("infernoMap"),TEXT("{}"))),"Quest/recycle rival map discovery failed");
        const double Start=Number(Parse(Simulation->Snapshot(Owner,Owner)),TEXT("now"));
        FString Baselines[2],Controls[2],Requests[4];
        int32 Frames=0,Claims=0,Recycles=0,Replays=0,PrivacyChecks=0,ReloadChecks=0,DomainRejections=0,Duplicates=0;
        auto Owned=[&](bool Inferno){return Parse(Simulation->Snapshot(Owner,Inferno?InfernoId:Owner));};
        auto Mission=[&](const FObject& Snapshot,const FString& Id)
        {
            for(const auto& V:Array(Child(Child(Snapshot,TEXT("home")),TEXT("missions")),TEXT("entries")))
                if(String(V->AsObject(),TEXT("id"))==Id)return V->AsObject();
            return FObject();
        };
        auto Flinger=[&](const FObject& Snapshot)
        {
            for(const auto& V:Array(Child(Snapshot,TEXT("yard")),TEXT("buildings")))
                if(Number(V->AsObject(),TEXT("type"))==5)return V->AsObject();
            return FObject();
        };
        auto Wallet=[&](bool Inferno){return Child(Child(Owned(Inferno),TEXT("home")),TEXT("resources"));};
        auto Experience=[&](bool Inferno){return Number(Child(Child(Owned(Inferno),TEXT("home")),TEXT("experience")),TEXT("earned"));};
        auto RejectWithoutEffects=[&](const FString& Caller,const TCHAR* Operation,const FObject& Request)
        {
            const FString Before=Write(Simulation->Serialize());
            Require(!Accepted(Simulation->Execute(Caller,Operation,Write(Request))),"Cross-domain/owner quest or recycle request was accepted");
            // Execute can record normal neighbour activity, but cannot spend or
            // grant any wallet, XP, mission, structure or army in either realm.
            const FObject BeforeSave=Parse(Before),AfterSave=Simulation->Serialize();
            for(bool Inferno:{false,true})
            {
                const FObject Old=Inferno?Fixture::SavedInferno(BeforeSave):Fixture::SavedYard(BeforeSave);
                const FObject New=Inferno?Fixture::SavedInferno(AfterSave):Fixture::SavedYard(AfterSave);
                for(const TCHAR* Field:{TEXT("resources"),TEXT("missions"),TEXT("army"),TEXT("buildings")})
                {
                    const auto* A=Old->Values.Find(Field);const auto* B=New->Values.Find(Field);
                    Require(A&&B,"Authority comparison field absent");
                    FObject AO=MakeShared<FJsonObject>(),BO=MakeShared<FJsonObject>();AO->SetField(TEXT("value"),*A);BO->SetField(TEXT("value"),*B);
                    Require(Write(AO)==Write(BO),"Rejected cross-domain request changed owned gameplay state");
                }
                Require(Number(Old,TEXT("earnedExperience"))==Number(New,TEXT("earnedExperience")),"Rejected domain command granted XP");
            }
            ++DomainRejections;
        };
        for(int32 Sample=0;Sample<=30;++Sample)
        {
            if(Sample>0)Simulation->Tick(Start+Sample*2.,2.f);
            if(Sample==1||Sample==5)
            {
                const bool Inferno=Sample==5;const FString Id=Inferno?TEXT("ICR3"):TEXT("C18");
                const FObject Before=Owned(Inferno),Quote=Mission(Before,Id);
                Require(Quote.IsValid()&&Fixture::Flag(Quote,TEXT("canClaim")),"Ready original quest missing from its own realm");
                Require(String(Quote,TEXT("yardId"))==(Inferno?InfernoId:Owner),"Mission quote lost its realm identity");
                FObject P=MakeShared<FJsonObject>();P->SetStringField(TEXT("id"),Id);P->SetStringField(TEXT("yard"),String(Quote,TEXT("yardId")));
                P->SetStringField(TEXT("token"),String(Quote,TEXT("token")));P->SetBoolField(TEXT("acceptPartial"),false);
                if(Inferno)
                {
                    FObject Wrong=Parse(Write(P));Wrong->SetStringField(TEXT("yard"),Owner);RejectWithoutEffects(Owner,TEXT("missionClaim"),Wrong);
                    Wrong->RemoveField(TEXT("yard"));RejectWithoutEffects(Owner,TEXT("missionClaim"),Wrong);
                    RejectWithoutEffects(Rival,TEXT("missionClaim"),P);
                }
                const FObject OtherWallet=Parse(Write(Wallet(!Inferno)));const double OtherXP=Experience(!Inferno),OwnXP=Experience(Inferno);
                Requests[Inferno?1:0]=Write(P);
                Require(Accepted(Simulation->Execute(Owner,TEXT("missionClaim"),Write(P))),"Actual realm mission claim failed");++Claims;
                Require(Write(OtherWallet)==Write(Wallet(!Inferno))&&OtherXP==Experience(!Inferno),"Quest reward escaped its realm wallet/XP");
                Require(Experience(Inferno)==OwnXP+Number(Quote,TEXT("xp")),"Quest claim did not apply exact host quoted XP");
                Require(!Accepted(Simulation->Execute(Owner,TEXT("missionClaim"),Write(P))),"Actual quest claim replay succeeded");++Replays;
                if(Inferno)
                {
                    const FObject OldWallet=Child(Child(Before,TEXT("home")),TEXT("resources"));
                    for(const TCHAR* Resource:Fixture::CanonicalResources)
                        Require(Number(Wallet(true),Resource)==Number(OldWallet,Resource)+2000.,"Compound quest did not grant its exact original Inferno resource reward");
                    Require(Number(Quote,TEXT("xp"))==160.,"Original Compound quest XP changed");
                }
            }
            if(Sample==2||Sample==6)
            {
                const bool Inferno=Sample==6;const FObject B=Flinger(Owned(Inferno)),Recycle=Child(B,TEXT("recycle")),Quote=Child(Recycle,TEXT("quote"));
                Require(B.IsValid()&&Quote.IsValid()&&Fixture::Flag(Recycle,TEXT("canRecycle")),"Completed Flinger recycling unavailable");
                FObject P=MakeShared<FJsonObject>();P->SetStringField(TEXT("building"),String(B,TEXT("id")));
                P->SetStringField(TEXT("yard"),Inferno?InfernoId:Owner);P->SetObjectField(TEXT("expectedQuote"),Parse(Write(Quote)));
                if(Inferno)
                {
                    FObject Wrong=Parse(Write(P));Wrong->SetStringField(TEXT("yard"),Owner);RejectWithoutEffects(Owner,TEXT("recycleBuilding"),Wrong);
                    Wrong->RemoveField(TEXT("yard"));RejectWithoutEffects(Owner,TEXT("recycleBuilding"),Wrong);
                    RejectWithoutEffects(Rival,TEXT("recycleBuilding"),P);
                }
                const FObject BeforeWallet=Parse(Write(Wallet(Inferno))),OtherWallet=Parse(Write(Wallet(!Inferno)));
                const double BeforeXP=Experience(Inferno),OtherXP=Experience(!Inferno);
                Requests[Inferno?3:2]=Write(P);
                Require(Accepted(Simulation->Execute(Owner,TEXT("recycleBuilding"),Write(P))),"Actual Flinger recycling failed");++Recycles;
                Require(!Flinger(Owned(Inferno)).IsValid(),"Recycled Flinger still present in the authoritative yard");
                double Awarded=0;
                for(const TCHAR* Resource:Fixture::CanonicalResources)
                {
                    const double Refund=Number(Child(Quote,TEXT("refund")),Resource)+Number(Child(Quote,TEXT("unlockRefund")),Resource);Awarded+=Refund;
                    Require(Number(Wallet(Inferno),Resource)==Number(BeforeWallet,Resource)+Refund,"Recycling failed to grant exact confirmed refund");
                }
                Require(Awarded>0.,"Refund scenario accidentally measured a zero-capacity no-op");
                Require(Write(OtherWallet)==Write(Wallet(!Inferno))&&BeforeXP==Experience(Inferno)&&OtherXP==Experience(!Inferno),"Recycling changed the other realm or minted XP");
                Require(!Accepted(Simulation->Execute(Owner,TEXT("recycleBuilding"),Write(P))),"Recycled building refunded twice");++Replays;
            }
            if(Sample==10)
            {
                const FObject Before=Simulation->Serialize();auto Reload=std::make_unique<FBYMSimulation>();
                Require(Fixture::Load(FixtureTest,*Reload,Before),"Quest/recycling result failed host save reload");Simulation=std::move(Reload);
                for(int32 I=0;I<4;++I)Require(!Accepted(Simulation->Execute(Owner,I<2?TEXT("missionClaim"):TEXT("recycleBuilding"),Requests[I])),"Saved result replay minted a second reward");
                for(bool Inferno:{false,true})
                {
                    const FObject Old=Inferno?Fixture::SavedInferno(Before):Fixture::SavedYard(Before);
                    const FObject New=Inferno?Fixture::SavedInferno(Simulation->Serialize()):Fixture::SavedYard(Simulation->Serialize());
                    Require(Write(Child(Old,TEXT("resources")))==Write(Child(New,TEXT("resources")))&&Number(Old,TEXT("earnedExperience"))==Number(New,TEXT("earnedExperience")),"Reload/replay changed realm reward balances");
                    Require(!Flinger(Owned(Inferno)).IsValid(),"Reload restored a recycled building");++ReloadChecks;
                }
            }
            for(int32 Realm=0;Realm<2;++Realm)
            {
                const bool Inferno=Realm==1;const FString View=Inferno?InfernoId:Owner;
                const FString Raw=Simulation->Snapshot(Owner,View);const FObject Current=Parse(Raw),PrivateMissions=Child(Child(Current,TEXT("home")),TEXT("missions"));
                Require(String(Current,TEXT("ownYardId"))==View&&String(PrivateMissions,TEXT("yardId"))==View,"Owner snapshot used another realm's quest list");
                Require(!Current->HasField(TEXT("infernoMap"))&&!Raw.Contains(TEXT("infernowild:")),"Closed map payload became a recurring quest/recycle dependency");++PrivacyChecks;
                Require(!Child(Child(Current,TEXT("yard")),TEXT("missions")).IsValid(),"Private mission state duplicated in public yard");++PrivacyChecks;
                for(const auto& V:Array(PrivateMissions,TEXT("entries")))
                {
                    const FObject E=V->AsObject();Require(String(E,TEXT("id")).StartsWith(TEXT("I"))==Inferno,"Realm mission list includes a cross-domain quest");
                    for(const TCHAR* Field:{TEXT("name"),TEXT("description"),TEXT("iconTexture"),TEXT("imageTexture")})Require(!E->HasField(Field),"Static quest presentation entered recurring network payload");++PrivacyChecks;
                }
                const FObject RivalView=Parse(Simulation->Snapshot(Rival,View));
                Require(String(Child(RivalView,TEXT("yard")),TEXT("id"))==View,"Privacy scenario did not actually scout the requested rival realm");
                Require(!Child(Child(RivalView,TEXT("yard")),TEXT("missions")).IsValid(),"Rival received owner quest progress");++PrivacyChecks;
                for(const auto& V:Array(Child(RivalView,TEXT("yard")),TEXT("buildings")))
                {Require(!V->AsObject()->HasField(TEXT("recycle")),"Rival received private completed-building refund/loss quote");++PrivacyChecks;}
                Record(Out,Inferno?"inferno_quests_recycling_host_actions_60s":"surface_quests_recycling_host_actions_60s",Sample,Raw,Baselines[Realm]);++Frames;
                BYMNetworkSnapshot::FEncoded Duplicate;FString Error;
                Require(BYMNetworkSnapshot::Encode(Raw,Raw,true,true,Duplicate,Error)&&!Duplicate.bHasUpdate&&Duplicate.Bytes.IsEmpty(),"Unchanged private metadata stopped duplicate suppression");++Duplicates;
                const FObject Control=Parse(Raw);if(Inferno)Child(Control,TEXT("home"))->RemoveField(TEXT("missions"));
                for(const auto& V:Array(Child(Control,TEXT("yard")),TEXT("buildings")))V->AsObject()->RemoveField(TEXT("recycle"));
                Record(Out,Inferno?"inferno_same_snapshots_without_quest_recycle_metadata_60s":"surface_same_snapshots_without_recycle_metadata_60s",Sample,Write(Control),Controls[Realm]);
            }
        }
        std::cout<<"QUEST_RECYCLE_NETWORK_SCENARIO "<<Frames<<' '<<Claims<<' '<<Recycles<<' '<<Replays<<' '<<PrivacyChecks<<' '<<ReloadChecks<<' '<<DomainRejections<<' '<<Duplicates<<std::endl;
    }
    void ScenarioMissions(std::ofstream& Out)
    {
        FBYMSimulation Simulation; Initialize(Simulation);
        const FObject Initial = Parse(Simulation.Snapshot(TEXT("benchmark-player"), FString()));
        const double Start = Number(Initial, TEXT("now"));
        FString Baseline, ClaimPayload;
        for (int32 Sample = 0; Sample <= 30; ++Sample)
        {
            if (Sample > 0) Simulation.Tick(Start + Sample * 2., 2.f);
            if (Sample == 1)
            {
                const FObject Quote = Parse(Simulation.Snapshot(TEXT("benchmark-player"), FString()));
                const FObject Missions = Child(Child(Quote, TEXT("home")), TEXT("missions"));
                FObject FlingerMission;
                for (const auto& Value : Array(Missions, TEXT("entries")))
                    if (String(Value->AsObject(), TEXT("id")) == TEXT("C18")) FlingerMission = Value->AsObject();
                Require(FlingerMission.IsValid(), "Starter Flinger mission is absent from the real owner snapshot");
                FObject Claim = MakeShared<FJsonObject>(); Claim->SetStringField(TEXT("id"), TEXT("C18"));
                Claim->SetStringField(TEXT("token"), String(FlingerMission, TEXT("token")));
                Claim->SetBoolField(TEXT("acceptPartial"), false); ClaimPayload = Write(Claim);
                Require(Accepted(Simulation.Execute(TEXT("benchmark-player"), TEXT("missionClaim"), ClaimPayload)),
                    "Actual starter mission claim was rejected");
            }
            if (Sample == 2)
                Require(!Accepted(Simulation.Execute(TEXT("benchmark-player"), TEXT("missionClaim"), ClaimPayload)),
                    "A replayed mission claim was accepted");
            const FString Snapshot = Simulation.Snapshot(TEXT("benchmark-player"), FString());
            const FObject Current = Parse(Snapshot);
            Require(!Child(Child(Current, TEXT("yard")), TEXT("missions")).IsValid(), "Private missions duplicated in public yard");
            const FObject Missions = Child(Child(Current, TEXT("home")), TEXT("missions"));
            Require(Missions.IsValid() && !Array(Missions, TEXT("entries")).IsEmpty(), "Owner mission state missing");
            for (const auto& Value : Array(Missions, TEXT("entries")))
            {
                const FObject Entry = Value->AsObject();
                Require(!Entry->HasField(TEXT("name")) && !Entry->HasField(TEXT("description"))
                    && !Entry->HasField(TEXT("iconTexture")), "Static mission presentation is being retransmitted");
            }
            Record(Out, "missions_claim_and_replay_60s", Sample, Snapshot, Baseline);
        }
    }
}

int main(int argc, char** argv)
{
    if (argc != 2) return 2;
    for (const auto& Test : OfflineTests())
    {
        const int Before = Failures; Test.Run();
        std::cout << (Before == Failures ? "PASS " : "FAIL ") << Test.Name << std::endl;
    }
    if (Failures) return 1;
    std::cout << "NETWORK_TESTS " << OfflineTests().size() << ' ' << Assertions << ' ' << Failures << std::endl;
    UBYMSettings* Settings = GetMutableDefault<UBYMSettings>(); Settings->RivalBotCount = 0;
    Settings->StartingResources = 5000; Settings->YardCells = 40;
    std::ofstream Out(argv[1]); if (!Out) return 3;
    try
    {
        BYMNetworkBenchmark::ScenarioYard(Out, false);
        BYMNetworkBenchmark::ScenarioYard(Out, true);
        BYMNetworkBenchmark::ScenarioBattle(Out);
        BYMNetworkBenchmark::ScenarioMap(Out);
        BYMNetworkBenchmark::ScenarioMonsterManagement(Out);
        BYMNetworkBenchmark::ScenarioMissions(Out);
        BYMNetworkBenchmark::ScenarioLabBattle(Out);
        BYMNetworkBenchmark::ScenarioCatapultBattle(Out);
        BYMNetworkBenchmark::ScenarioTrapBattle(Out);
        BYMNetworkBenchmark::ScenarioRailgunBattle(Out);
        BYMNetworkBenchmark::ScenarioChampionBattle(Out);
        BYMNetworkBenchmark::ScenarioChampionLifecycle(Out);
        BYMNetworkBenchmark::ScenarioStoreWarfare(Out);
        BYMNetworkBenchmark::ScenarioInfernoMap(Out);
        BYMNetworkBenchmark::ScenarioInfernoQuestsAndRecycling(Out);
        BYMNetworkBenchmark::ScenarioChaosMissions(Out);
        BYMNetworkBenchmark::ScenarioCalendarEvents(Out);
    }
    catch (const std::exception& Error) { std::cerr << Error.what() << std::endl; return 4; }
    return 0;
}
