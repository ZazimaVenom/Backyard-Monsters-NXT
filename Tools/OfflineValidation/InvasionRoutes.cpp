// Offline stress fixture. Reuses real combat test helpers for initial equipment.
#include "BYMCombatParityTests.cpp"
#include "Misc/DateTime.h"
#include "Serialization/JsonWriter.h"
#include <chrono>
#include <ctime>
#include <fstream>
#include <iomanip>
#include <iostream>

int main(int argc, char** argv)
{
    using namespace BYMCombatParityTests;
    if (argc != 3) return 1;
    FSettingsGuard Guard;
    auto* Settings = GetMutableDefault<UBYMSettings>();
    Settings->YardCells = FCString::Atoi(argv[1]);
    if (Settings->YardCells != 40 && Settings->YardCells != 100) return 1;
    FString Error;
    FObject Save;
    {
        FBYMSimulation Seed;
        if (!Seed.Initialize(nullptr, Error) || !Seed.AddPlayer(Attacker, Attacker, Error)
            || !Seed.AddPlayer(Defender, Defender, Error)) { std::cerr << *Error; return 2; }
        Save = Seed.Serialize();
    }
    const FObject Player = Yard(Save, Attacker);
    for (const auto& Entry : Array(Player, TEXT("buildings")))
    {
        const FObject B = Entry->AsObject();
        const int Type = static_cast<int>(Number(B, TEXT("type")));
        if (Type != 5 && Type != 15) continue;
        const int Level = Type == 5 ? 5 : 7;
        B->SetNumberField(TEXT("level"), Level);
        B->SetNumberField(TEXT("targetLevel"), Level);
        B->SetNumberField(TEXT("hp"), Type == 5 ? 56000 : 145000);
    }
    FObject Army = MakeShared<FJsonObject>();
    Army->SetNumberField(TEXT("C1"), 100);
    Player->SetObjectField(TEXT("army"), Army);
    FBYMSimulation Simulation;
    if (!Simulation.Initialize(Save, Error)) { std::cerr << *Error; return 3; }
    if (!Accepted(Simulation.Execute(Attacker, TEXT("invade"), TEXT("{\"target\":\"parity-defender\"}")))) return 4;
    const FString Deployment = Simulation.Execute(Attacker, TEXT("deploy"),
        FString::Printf(TEXT("{\"type\":\"C1\",\"count\":100,\"x\":%d,\"y\":%d}"),
            Settings->YardCells * 5 / 4 - 1, Settings->YardCells - 1));
    if (!Accepted(Deployment)) { std::cerr << *Deployment; return 5; }

    const double Now = static_cast<double>(FDateTime::UtcNow().ToUnixTimestamp());
    std::ofstream States(argv[2], std::ios::binary);
    std::cout << std::setprecision(10);
    for (int Index = 0; Index < 300; ++Index)
    {
        if (!Simulation.HasActiveBattles()) return 6;
        const auto Start = std::chrono::steady_clock::now();
        const auto CPU = std::clock();
        Simulation.Tick(Now + (Index + 1) * .1, .1f);
        const auto CPUStop = std::clock();
        const auto End = std::chrono::steady_clock::now();
        if (CPUStop == std::clock_t(-1) || CPU == std::clock_t(-1)) return 7;
        std::cout << 1000. * (CPUStop - CPU) / CLOCKS_PER_SEC << ' '
                  << std::chrono::duration<double, std::milli>(End - Start).count() << '\n';
        // Compare every saved field, including effects of hits and destruction.
        // Keep save generation, JSON, and I/O outside the timed interval.
        FString State;
        FJsonSerializer::Serialize(Simulation.Serialize().ToSharedRef(),
            TJsonWriterFactory<TCHAR, TCondensedJsonPrintPolicy<TCHAR>>::Create(&State));
        if (State.IsEmpty()) return 8;
        States << *State << '\n';
        if (!States) return 9;
    }
    States.close();
    return States ? 0 : 10;
}
