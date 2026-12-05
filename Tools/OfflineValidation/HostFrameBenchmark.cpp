// Offline benchmark of the real simulation, without an Unreal process.
// Compile via benchmark_host_frames.py. This file never enters a game module.
#include "BYMSimulation.h"
#include "BYMSettings.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include <chrono>
#include <ctime>
#include <iostream>
#include <iomanip>
#include <fstream>
#include <stdexcept>

namespace
{
using Object = TSharedPtr<FJsonObject>;
using Clock = std::chrono::steady_clock;
const FString Self = TEXT("benchmark-player");
const FString Rival = TEXT("benchmark-rival");

void Require(bool Condition, const char* Why)
{
    if (!Condition) throw std::runtime_error(Why);
}
Object Parse(const FString& Json)
{
    Object Value;
    Require(FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Json), Value) && Value.IsValid(), "Invalid JSON");
    return Value;
}
void Command(FBYMSimulation& Sim, const FString& Name, const FString& Payload)
{
    const FString Response = Sim.Execute(Self, Name, Payload);
    bool bOk = false;
    if (!Parse(Response)->TryGetBoolField(TEXT("ok"), bOk) || !bOk)
        throw std::runtime_error(std::string("Fixture command rejected: ") + *Response);
}
template <class Callable>
void Measure(const char* Mode, int Step, const char* Phase, Callable&& Fn)
{
    const auto Begin = Clock::now();
    const auto Cpu = std::clock();
    Fn();
    const auto EndCpu = std::clock();
    const auto End = Clock::now();
    const double WallMs = std::chrono::duration<double, std::milli>(End-Begin).count();
    const double CpuMs = (EndCpu-Cpu)*1000./CLOCKS_PER_SEC;
    std::cout << Mode << " " << Step << " " << Phase << " " << CpuMs << " " << WallMs << std::endl;
}
void Scenario(FBYMSimulation& Sim, double Start, bool Battle, int Seconds, std::ofstream& Archive, bool Direct)
{
    const char* Mode=Battle ? "invasion" : "yard";
    const int Hz=Battle ? 10 : 1;
    const float Delta=1.f/Hz;
    for (int I=1;I<=Seconds*Hz;++I)
    {
        Measure(Mode, I, "tick", [&](){ Sim.Tick(Start + double(I)/Hz, Delta); });
        if ((I%2)!=0) continue;
        FString Raw;
        Object Parsed;
        if (Direct)
        {
#if BYM_BENCH_OBJECT
            Measure(Mode, I, "object", [&](){Parsed=Sim.SnapshotObject(Self,FString());});
            // Validate the exact simulated result outside the timed interval.
            Require(Parsed.IsValid() && FJsonSerializer::Serialize(Parsed.ToSharedRef(), TJsonWriterFactory<>::Create(&Raw)),
                "Could not check the direct snapshot");
#else
            throw std::runtime_error("Direct snapshot mode is unavailable");
#endif
        }
        else
        {
            Measure(Mode, I, "snapshot", [&](){Raw = Sim.Snapshot(Self,FString());});
            Measure(Mode, I, "parse", [&](){Parsed=Parse(Raw);});
        }
        Archive << *Raw << '\n';
        const Object* Part=nullptr;
        Require(Parsed->TryGetObjectField(TEXT("yard"),Part) && Part && Part->IsValid(),"Invalid yard");
        if (Battle)
        {
            Require(Parsed->TryGetObjectField(TEXT("battle"),Part) && Part && Part->IsValid(),"Battle ended early");
            if (I==2)
            {
                const TArray<TSharedPtr<FJsonValue>>* Troops=nullptr;
                Require((*Part)->TryGetArrayField(TEXT("troops"),Troops) && Troops && Troops->Num()==10,"Deployment missing");
            }
        }
    }
}
}
int main(int argc,char** argv)
{
    try
    {
        const int Seconds=argc>1 ? std::stoi(argv[1]) : 40;
        const int Rivals=argc>2 ? std::stoi(argv[2]) : 5000;
        Require(argc==5,"Expected duration, population, output file and delivery mode");
        std::ofstream Archive(argv[3], std::ios::binary);
        Archive.exceptions(std::ios::badbit | std::ios::failbit);
        const bool Direct = std::string(argv[4])=="direct";
        Require(Seconds>=2 && Seconds<=40 && Seconds%2==0 && Rivals>=0 && Rivals<=10000,"Invalid duration or rival count");
        std::cout<<std::fixed<<std::setprecision(6);
        GetMutableDefault<UBYMSettings>()->RivalBotCount=Rivals;
        FBYMSimulation Sim;
        FString Error;
        Require(Sim.Initialize(nullptr,Error),"Initialization failed");
        Require(Sim.GetActiveRivalCount()==Rivals,"Wrong rival count");
        Require(Sim.AddPlayer(Self,TEXT("Benchmark Player"),Error) && Sim.AddPlayer(Rival,TEXT("Benchmark Rival"),Error),"Account creation failed");
        Sim.SetPlayerOnline(Self,true);
        double Start=0.;
        Require(Parse(Sim.Snapshot(Self,FString()))->TryGetNumberField(TEXT("now"),Start),"Invalid starting timestamp");
        Scenario(Sim,Start,false,Seconds,Archive,Direct);
        Command(Sim,TEXT("train"),TEXT("{\"type\":\"C1\",\"count\":20}"));
        Start+=Seconds+301.;
        Sim.Tick(Start,0.f);
        Command(Sim,TEXT("invade"),TEXT("{\"target\":\"benchmark-rival\"}"));
        Command(Sim,TEXT("deploy"),TEXT("{\"type\":\"C1\",\"count\":10,\"x\":39,\"y\":39}"));
        Scenario(Sim,Start,true,Seconds,Archive,Direct);
        Archive.close();
        return 0;
    }
    catch (const std::exception& E)
    {
        std::cerr<<E.what()<<std::endl;
        return 1;
    }
}
