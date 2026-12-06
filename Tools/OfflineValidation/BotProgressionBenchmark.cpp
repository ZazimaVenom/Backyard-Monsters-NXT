// Small passive world using real host timing. This probe issues no commands,
// grants no resources, changes no time multipliers and never seeds a save.
#include "BYMSimulation.h"
#include "BYMSettings.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"
#include <iostream>
#include <stdexcept>

namespace
{
using FObject = TSharedPtr<FJsonObject>;
using FArray = TArray<TSharedPtr<FJsonValue>>;

const FArray& Rows(const FObject& O, const char* Key)
{
    const FArray* A = nullptr;
    if (!O || !O->TryGetArrayField(Key, A) || !A) throw std::runtime_error(Key);
    return *A;
}

void Observe(FBYMSimulation& Sim, int Seconds, int Peak, int FirstRaidFrame)
{
    // Project just the home records. No map cells or reloaded clones.
    const auto Save = Sim.Serialize();
    const auto Result = MakeShared<FJsonObject>();
    Result->SetNumberField("seconds", Seconds);
    Result->SetNumberField("peak_battles", Peak);
    Result->SetNumberField("first_raid_s", FirstRaidFrame < 0 ? -1. : FirstRaidFrame / 60.);
    Result->SetArrayField("yards", Rows(Save, "yards"));
    FString Json;
    FJsonSerializer::Serialize(Result, TJsonWriterFactory<>::Create(&Json));
    std::cout << *Json << std::endl;
}
}

int main(int argc, char** argv)
{
    try
    {
        if (argc != 3) throw std::runtime_error("Expected rival count and hours");
        const int Population = std::stoi(argv[1]), Hours = std::stoi(argv[2]);
        if (Population < 2 || Population > 200 || Hours < 1 || Hours > 168)
            throw std::runtime_error("Use 2–200 rivals and 1–168 hours");
        auto* Config = GetMutableDefault<UBYMSettings>();
        Config->RivalBotCount = Population;
        if (Config->SimulationStepSeconds != 1.f || Config->CombatSimulationStepSeconds != .1f)
            throw std::runtime_error("Expected default host cadence");
        constexpr double Start = 1770000000.;
        FBYMSimulation Sim;
        FString Error;
        if (!Sim.SetHostClockForAutomation(Start) || !Sim.Initialize(nullptr, Error))
            throw std::runtime_error(*Error);
        int LastTick = 0, Peak = 0, FirstRaidFrame = -1;
        Observe(Sim, 0, Peak, FirstRaidFrame);
        TArray<FBYMServerActivity> Activity;
        for (int Frame = 1; Frame <= Hours * 3600 * 60; ++Frame)
        {
            const int SinceTick = Frame - LastTick;
            if (SinceTick >= (Sim.HasActiveBattles() ? 6 : 60))
            {
                Sim.Tick(Start + Frame / 60., SinceTick / 60.f, true);
                Sim.DrainServerActivity(Activity);
                LastTick = Frame;
            }
            Sim.PumpRivals();
            const int Battles = Sim.GetActiveBattleCount();
            if (Battles && FirstRaidFrame < 0) FirstRaidFrame = Frame;
            if (Battles > Peak) Peak = Battles;
            if (Frame % 60 != 0) continue;
            const int Seconds = Frame / 60;
            if (Seconds == 120 || Seconds == 600 || Seconds == 1800 || Seconds == 3600 ||
                Seconds == 7200 || Seconds % 21600 == 0 || Seconds == Hours * 3600)
                Observe(Sim, Seconds, Peak, FirstRaidFrame);
        }
    }
    catch (const std::exception& Error)
    {
        std::cerr << Error.what() << std::endl;
        return 1;
    }
    return 0;
}
