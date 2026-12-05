// A passive player and a fresh population. No player commands, seeded bot
// armies, artificial raid requests or full-world saves after population.
#include "BYMSimulation.h"
#include "BYMSettings.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include <algorithm>
#include <chrono>
#include <ctime>
#include <iostream>
#include <stdexcept>
#include <vector>

namespace
{
using Object = TSharedPtr<FJsonObject>;
using Array = TArray<TSharedPtr<FJsonValue>>;
using Clock = std::chrono::steady_clock;
const FString Player = TEXT("raid-observer");

void Check(bool Ok, const char* Error)
{
    if (!Ok) throw std::runtime_error(Error);
}
Object Read(const FString& Json)
{
    Object O;
    Check(FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Json), O) && O.IsValid(), "Invalid ladder JSON");
    return O;
}
double Number(const Object& O, const TCHAR* Key)
{
    double N = 0;
    Check(O && O->TryGetNumberField(Key, N), Key);
    return N;
}
const Array& Rows(const Object& O, const TCHAR* Key)
{
    const Array* A = nullptr;
    Check(O && O->TryGetArrayField(Key, A) && A, Key);
    return *A;
}
Object Child(const Object& O, const TCHAR* Key)
{
    const Object* P = nullptr;
    Check(O && O->TryGetObjectField(Key, P) && P && P->IsValid(), Key);
    return *P;
}
Object Hall(const Object& Yard)
{
    for (const auto& V : Rows(Yard, TEXT("buildings")))
        if (Number(V->AsObject(), TEXT("type")) == 14) return V->AsObject();
    throw std::runtime_error("Town Hall missing");
}

Object PlayerSave(int TownHall)
{
    GetMutableDefault<UBYMSettings>()->RivalBotCount = 0;
    FBYMSimulation Seed;
    FString Error;
    if (!Seed.Initialize(nullptr, Error) || !Seed.AddPlayer(Player, TEXT("Zazima"), Error))
        throw std::runtime_error(*Error);
    Object Save = Seed.Serialize();
    const auto& Yards = Rows(Save, TEXT("yards"));
    Check(Yards.Num() == 1, "Expected a single player");
    const Object Yard = Yards[0]->AsObject(), Town = Hall(Yard);
    Yard->SetNumberField(TEXT("shieldUntil"), 0);
    Yard->SetNumberField(TEXT("rp"), 50);
    Town->SetNumberField(TEXT("level"), TownHall);
    Town->SetNumberField(TEXT("targetLevel"), TownHall);
    if (TownHall > 1) Town->SetNumberField(TEXT("hp"), TownHall == 3 ? 20000 : 8800);
    return Save;
}

void Run(int Seconds, int Rivals, int TownHall)
{
    Check(Seconds > 0 && Seconds <= 86400 && Rivals >= 1 && Rivals <= 10000 && TownHall >= 1 && TownHall <= 3,
          "Invalid duration, rival count or Town Hall level");
    Object Save = PlayerSave(TownHall);
    auto* Settings = GetMutableDefault<UBYMSettings>();
    Settings->RivalBotCount = Rivals;
    Check(Settings->SimulationStepSeconds == 1.f && Settings->CombatSimulationStepSeconds == .1f,
          "This benchmark expects the standard 1 s / 0.1 s host cadence");
    FBYMSimulation Sim;
    FString Error;
    if (!Sim.Initialize(Save, Error)) throw std::runtime_error(*Error);
    Check(Sim.GetActiveRivalCount() == Rivals, "Wrong active population");
    Sim.SetPlayerOnline(Player, true);
    const Object Initial = Sim.SnapshotObject(Player, FString());
    const Object Yard = Child(Initial, TEXT("yard"));
    const double Start = Number(Initial, TEXT("now"));
    Check(Number(Hall(Yard), TEXT("level")) == TownHall && Number(Yard, TEXT("shieldUntil")) <= Start &&
          Number(Yard, TEXT("rp")) == 50, "Player fixture failed");

    int LastTick = 0, Peak = 0, CombatTicks = 0, First = -1, FirstDefense = -1, Defenses = 0, FirstWave = 0;
    std::vector<double> Millis, TickMillis;
    struct Sample { int Frame; double Total, Tick, Pump; };
    Sample PeakCPU{};
    std::vector<Sample> SlowFrames;
    int OverBudgetCPU = 0;
    Millis.reserve(Seconds * 60);
    for (int Frame = 1; Frame <= Seconds * 60; ++Frame)
    {
        // Simulate the nominal 60 Hz foreground host and switch simulation
        // cadence (1 s / 100 ms) as soon as a battle becomes active.
        const bool Active = Sim.HasActiveBattles();
        const int ElapsedFrames = Frame - LastTick;
        const bool Due = ElapsedFrames >= (Active ? 6 : 60);
        const auto Begin = Clock::now();
        const auto CPUBegin = std::clock();
        if (Due)
        {
            LastTick = Frame;
            if (Active) ++CombatTicks;
#if BYM_HAS_RIVAL_PUMP
            Sim.Tick(Start + Frame / 60., ElapsedFrames / 60.f, true);
#else
            Sim.Tick(Start + Frame / 60., ElapsedFrames / 60.f);
#endif
        }
        const auto TickEnd = std::clock();
#if BYM_HAS_RIVAL_PUMP
        Sim.PumpRivals();
#endif
        const auto CPUEnd = std::clock();
        const double Cost = std::chrono::duration<double, std::milli>(Clock::now() - Begin).count();
        const Sample CPU{Frame, (CPUEnd - CPUBegin) * 1000. / CLOCKS_PER_SEC,
                         (TickEnd - CPUBegin) * 1000. / CLOCKS_PER_SEC, (CPUEnd - TickEnd) * 1000. / CLOCKS_PER_SEC};
        if (CPU.Total > PeakCPU.Total) PeakCPU = CPU;
        if (CPU.Total > 10.) SlowFrames.push_back(CPU);
        if (CPU.Total > 1000. / 60.) ++OverBudgetCPU;
        Millis.push_back(Cost);
        if (Due) TickMillis.push_back(Cost);
        const int Battles = Sim.GetActiveBattleCount();
        Peak = std::max(Peak, Battles);
        if (First < 0 && Battles > 0) First = Frame;
        // Observe every frame so a pump between simulation steps is counted
        // at its start. Draining observations has no effect on gameplay.
        TArray<FBYMServerActivity> Events;
        Sim.DrainServerActivity(Events);
        for (const auto& E : Events)
        {
            if (E.Category != TEXT("players") || E.Message != TEXT("Invasion started against Zazima.")) continue;
            const Object Battle = Child(Sim.SnapshotObject(Player, FString()), TEXT("battle"));
            FString Defender;
            Check(Battle->TryGetStringField(TEXT("defender"), Defender) && Defender == Player, "Missing defense");
            const int Wave = Rows(Battle, TEXT("troops")).Num();
            Check(Wave > 0, "Empty invasion");
            if (Defenses++ == 0) { FirstDefense = Frame; FirstWave = Wave; }
        }
    }

    // The ladder provides independent, authoritative settlement counts. A
    // fresh main-yard duel contributes one win and one loss across both sides.
    int Pages = 1, Bots = 0, Changed = 0, Positive = 0, Wins = 0, Losses = 0, HumanRP = 0, HumanResults = 0;
    for (int Page = 0; Page < Pages; ++Page)
    {
        const Object Board = Read(Sim.Ladder(Page));
        Pages = static_cast<int>(Number(Board, TEXT("totalPages")));
        Check(Number(Board, TEXT("total")) == Rivals + 1 && Number(Board, TEXT("page")) == Page, "Wrong ladder");
        for (const auto& V : Rows(Board, TEXT("entries")))
        {
            const Object Entry = V->AsObject();
            bool Bot = false;
            Check(Entry->TryGetBoolField(TEXT("bot"), Bot), "Unknown player kind");
            const int RP = static_cast<int>(Number(Entry, TEXT("rp")));
            const int W = static_cast<int>(Number(Entry, TEXT("wins"))), L = static_cast<int>(Number(Entry, TEXT("losses")));
            Wins += W; Losses += L;
            if (Bot) { ++Bots; Changed += RP != 0; Positive += RP > 0; }
            else { HumanRP = RP; HumanResults = W + L; }
        }
    }
    Check(Bots == Rivals && Wins == Losses && HumanResults <= Defenses, "Inconsistent ladder settlements");
    const int Active = Sim.GetActiveBattleCount();
    std::sort(Millis.begin(), Millis.end());
    std::sort(TickMillis.begin(), TickMillis.end());
    std::cout << "{\"seconds\":" << Seconds << ",\"rivals\":" << Rivals << ",\"town_hall\":" << TownHall
              << ",\"frames\":" << Millis.size() << ",\"ticks\":" << TickMillis.size() << ",\"combat_ticks\":" << CombatTicks
              << ",\"first_raid_s\":" << (First < 0 ? -1. : First / 60.)
              << ",\"first_player_defense_s\":" << (FirstDefense < 0 ? -1. : FirstDefense / 60.)
              << ",\"player_defenses\":" << Defenses << ",\"first_wave_troops\":" << FirstWave
              << ",\"player_results\":" << HumanResults << ",\"player_final_rp\":" << HumanRP
              << ",\"peak_active\":" << Peak << ",\"final_active\":" << Active
              << ",\"settled_raids\":" << Wins << ",\"settled_or_active_raids\":" << Wins + Active
              << ",\"bots_with_changed_rp\":" << Changed << ",\"bots_with_positive_rp\":" << Positive
              << ",\"simulation_frame_cpu_max_ms\":" << PeakCPU.Total
              << ",\"simulation_cpu_frames_over_16_67_ms\":" << OverBudgetCPU
              << ",\"simulation_frame_p95_ms\":" << Millis[(Millis.size() * 95 + 99) / 100 - 1]
              << ",\"simulation_frame_max_ms\":" << Millis.back()
              << ",\"simulation_frames_over_16_67_ms\":" << (Millis.end() - std::upper_bound(Millis.begin(), Millis.end(), 1000. / 60.))
              << ",\"tick_p95_ms\":" << TickMillis[(TickMillis.size() * 95 + 99) / 100 - 1]
              << ",\"tick_max_ms\":" << TickMillis.back() << ",\"peak_cpu_sample\":";
    auto WriteSample = [](const Sample& S)
    {
        std::cout << "{\"frame\":" << S.Frame << ",\"seconds\":" << S.Frame / 60. << ",\"total_ms\":" << S.Total
                  << ",\"tick_ms\":" << S.Tick << ",\"pump_ms\":" << S.Pump << "}";
    };
    WriteSample(PeakCPU);
    std::cout << ",\"cpu_samples_over_10_ms\":[";
    for (size_t I = 0; I < SlowFrames.size(); ++I)
    {
        if (I) std::cout << ",";
        WriteSample(SlowFrames[I]);
    }
    std::cout << "]}" << std::endl;
}
}
int main(int argc, char** argv)
{
    try
    {
        Check(argc == 4, "Expected seconds, rivals and Town Hall level");
        Run(std::stoi(argv[1]), std::stoi(argv[2]), std::stoi(argv[3]));
        return 0;
    }
    catch (const std::exception& E) { std::cerr << E.what() << std::endl; return 1; }
}
