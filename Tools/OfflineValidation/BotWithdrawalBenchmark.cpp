// Controlled defense with a paid Pokey still in reserve. The authority receives
// the same opening commands for each attacker. Only the AI can act afterwards.
#include "BYMSimulation.h"
#include "BYMSettings.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"
#include <iostream>
#include <stdexcept>

namespace
{
using FObject = TSharedPtr<FJsonObject>;
using FArray = TArray<TSharedPtr<FJsonValue>>;

void Check(bool OK, const char* Error)
{
    if (!OK) throw std::runtime_error(Error);
}

FObject Child(const FObject& Object, const TCHAR* Key)
{
    const FObject* V = nullptr;
    Check(Object && Object->TryGetObjectField(Key, V) && V && *V, Key);
    return *V;
}

double Number(const FObject& Object, const TCHAR* Key)
{
    double N = 0.;
    Check(Object && Object->TryGetNumberField(Key, N), Key);
    return N;
}

bool LivingWave(const FObject& Battle)
{
    const FArray* Troops = nullptr;
    Check(Battle && Battle->TryGetArrayField(TEXT("troops"), Troops) && Troops && !Troops->IsEmpty(), "Missing wave");
    for (const auto& V : *Troops)
        if (Number(V->AsObject(), TEXT("hp")) > 0.) return true;
    return false;
}

FObject Run(bool Bot)
{
    auto* Settings = GetMutableDefault<UBYMSettings>();
    Settings->RivalBotCount = Bot ? 1 : 0;
    Settings->BeginnerRivalPercent = 0;
    const FString Attacker = Bot ? TEXT("bot-000001") : TEXT("human-attacker");
    const FString Defender = TEXT("human-defender");
    constexpr double Epoch = 1770000000.;
    FBYMSimulation Sim;
    FString Error;
    Check(Sim.SetHostClockForAutomation(Epoch), "Automation clock");
    if (!Sim.Initialize(nullptr, Error) || !Sim.AddPlayer(Defender, TEXT("Defender"), Error) ||
        (!Bot && !Sim.AddPlayer(Attacker, TEXT("Attacker"), Error))) throw std::runtime_error(*Error);
    Sim.SetPlayerOnline(Defender, true);
    auto Command = [&](const FString& Id, const TCHAR* Op, const TCHAR* Args)
    {
        const FString Reply = Sim.Execute(Id, Op, Args);
        FObject Object;
        bool OK = false;
        Check(FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Reply), Object) &&
              Object && Object->TryGetBoolField(TEXT("ok"), OK) && OK, *Reply);
    };
    Command(Defender, TEXT("build"), TEXT("{\"type\":21,\"x\":4,\"y\":4}"));
    Command(Attacker, TEXT("train"), TEXT("{\"type\":\"C1\",\"count\":2}"));
    // Fixture setup only. Let construction and training finish before the first AI turn.
    Sim.Tick(Epoch + 60., 0.f, true);
    Command(Attacker, TEXT("invade"), TEXT("{\"target\":\"human-defender\"}"));
    Command(Attacker, TEXT("deploy"), TEXT("{\"type\":\"C1\",\"count\":1,\"x\":5,\"y\":1}"));
    auto View = [&]() { return Sim.SnapshotObject(Defender, FString()); };
    const auto Opening = Child(Sim.SnapshotObject(Attacker, FString()), TEXT("battle"));
    bool CanDeploy = false;
    Check(LivingWave(Opening) && Opening->TryGetBoolField(TEXT("canDeploy"), CanDeploy)
          && CanDeploy, "Expected live wave with a deployable reserve");
    int FirstEmpty = -1, Tenth = 0;
    const int Deadline = static_cast<int>(10. * (Number(Opening, TEXT("endsAt")) - Number(Opening, TEXT("startedAt"))));
    for (; Tenth < Deadline && Sim.HasActiveBattles(); ++Tenth)
    {
        Sim.Tick(Epoch + 60. + (Tenth + 1) / 10., .1f, true);
        for (int Frame = 0; Frame < 6; ++Frame) Sim.PumpRivals();
        // Once our one troop dies we only need the settlement time. Check
        // the cumulative deployment count below to rule out a later wave.
        if (FirstEmpty < 0 && Sim.HasActiveBattles() && !LivingWave(Child(View(), TEXT("battle"))))
            FirstEmpty = Tenth + 1;
    }
    Check(!Sim.HasActiveBattles(), "Unsettled defense");
    const auto Final = View();
    const auto Log = Child(Final, TEXT("lastBattle"));
    FString Reason;
    bool Won = false, Contested = false;
    Check(Log->TryGetBoolField(TEXT("won"), Won) && Won && Log->TryGetBoolField(TEXT("contested"), Contested)
          && Contested && Log->TryGetStringField(TEXT("reason"), Reason), "Expected a contested defense win");
    const auto Completed = Child(Final, TEXT("completedBattle"));
    Check(!LivingWave(Completed) && Number(Completed, TEXT("deployed")) == 1.,
          "Expected one defeated wave and no reinforcements");
    const auto Stock = Child(Child(Sim.SnapshotObject(Attacker, FString()), TEXT("home")), TEXT("army"));
    const auto Report = MakeShared<FJsonObject>();
    if (FirstEmpty < 0) FirstEmpty = Tenth;
    Report->SetNumberField(TEXT("first_empty_s"), FirstEmpty / 10.);
    Report->SetNumberField(TEXT("empty_active_s"), (Tenth - FirstEmpty) / 10.);
    Report->SetNumberField(TEXT("settled_s"), Tenth / 10.);
    Report->SetNumberField(TEXT("deadline_s"), Deadline / 10.);
    Report->SetNumberField(TEXT("unused_reserve"), Number(Stock, TEXT("C1")));
    Report->SetStringField(TEXT("reason"), Reason);
    return Report;
}
}

int main()
{
    try
    {
        const auto Result = MakeShared<FJsonObject>();
        Result->SetObjectField(TEXT("rival_attack"), Run(true));
        Result->SetObjectField(TEXT("human_attack"), Run(false));
        FString Json;
        FJsonSerializer::Serialize(Result, TJsonWriterFactory<>::Create(&Json));
        std::cout << *Json << std::endl;
    }
    catch (const std::exception& Error)
    {
        std::cerr << Error.what() << std::endl;
        return 1;
    }
    return 0;
}
