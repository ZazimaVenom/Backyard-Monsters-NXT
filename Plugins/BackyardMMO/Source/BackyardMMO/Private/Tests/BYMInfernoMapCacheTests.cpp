#include "BYMSimulation.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "BYMInfernoMapTestFixture.h"
namespace BYMInfernoMapCacheTests
{
using namespace BYMInfernoMapTests;
struct FGuard : FSettingsGuard
{
    const int32 Players = S->MaxPlayers;
    FGuard() { S->MaxPlayers = 16; }
    ~FGuard() { S->MaxPlayers = Players; }
};
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMInfernoWildBotCache, "BackyardMMO.Inferno.Map.CacheBotRaidsUnloadAfterPresentation", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FBYMInfernoWildBotCache::RunTest(const FString& Parameters)
{
    (void)Parameters; FGuard Guard; FObject Save = TwoOwners(*this); if (!Save) return false;
    SavedYard(Save)->SetBoolField(TEXT("bot"), true); SavedInferno(Save)->SetBoolField(TEXT("bot"), true);
    SavedYard(Save)->SetNumberField(TEXT("nextDecision"), Num(SavedYard(Save), TEXT("lastEconomy")) + 100000.);
    Guard.S->RivalBotCount = 1; FBYMSimulation Sim; if (!Load(*this, Sim, Save)) return false;
    const FObject Wild = Entry(Map(Sim), TEXT("wild")); if (!Wild) return false;
    for (int32 I = 0; I < 20; ++I)
    {
        if (!TestTrue(TEXT("Bot starts host-validated personal raid"), Do(Sim, TEXT("infernoMapInvade"), Request(Wild)))) return false;
        TestEqual(TEXT("Active raid pins exactly its authored camp"), Sim.GetCachedInfernoWildCountForAutomation(), 1);
        if (!TestTrue(TEXT("Bot ends the raid through ordinary authority"), Flag(Retreat(Sim), TEXT("ok")))) return false;
        TestEqual(TEXT("Finished bot raid unloads its full structure array"), Sim.GetCachedInfernoWildCountForAutomation(), 0);
    }
    TestEqual(TEXT("Only sparse state remains in the host save"), Array(Child(Sim.Serialize(), TEXT("infernoMap")), TEXT("camps")).Num(), 1);
    FBYMSimulation Reload; if (!Load(*this, Reload, Sim.Serialize())) return false;
    TestEqual(TEXT("Restart leaves idle camps unmaterialized"), Reload.GetCachedInfernoWildCountForAutomation(), 0);
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMInfernoWildHumanCache, "BackyardMMO.Inferno.Map.CacheHumanLRURetainsSparseDamage", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FBYMInfernoWildHumanCache::RunTest(const FString& Parameters)
{
    (void)Parameters; FGuard Guard; FObject Save = TwoOwners(*this); if (!Save) return false;
    FArray Primaries = Array(Save, TEXT("yards")), Realms = Array(Child(Save, TEXT("inferno")), TEXT("yards")); TArray<FString> Owners;
    for (int32 I = 0; I < 17; ++I)
    {
        const FString Id = FString::Printf(TEXT("cache-owner-%02d"), I); Owners.Add(Id);
        FObject P = Clone(SavedYard(Save, Other)), Y = Clone(SavedInferno(Save, Other));
        P->SetStringField(TEXT("id"), Id); P->SetStringField(TEXT("name"), Id);
        Y->SetStringField(TEXT("id"), Realm(Id)); Y->SetStringField(TEXT("ownerId"), Id); Y->SetStringField(TEXT("name"), Id);
        Primaries.Add(MakeShared<FJsonValueObject>(P)); Realms.Add(MakeShared<FJsonValueObject>(Y));
    }
    Save->SetArrayField(TEXT("yards"), Primaries); Child(Save, TEXT("inferno"))->SetArrayField(TEXT("yards"), Realms);
    Save->RemoveField(TEXT("worldMap")); // Normal migration allocates a valid surface home for every added account.
    FBYMSimulation Seed; if (!Load(*this, Seed, Save)) return false;
    const FObject Wild = Entry(Map(Seed), TEXT("wild")); if (!Wild || !Do(Seed, TEXT("infernoMapScout"), Request(Wild))) return false;
    const FString Id = Str(Wild, TEXT("id")); const FObject Hall = Building(Child(Snapshot(Seed, Owner, Id), TEXT("yard")), 14);
    Save = Seed.Serialize(); FObject Change = Obj(); Change->SetStringField(TEXT("id"), Str(Hall, TEXT("id"))); Change->SetNumberField(TEXT("hp"), Num(Hall, TEXT("hp")) - 37); Change->SetNumberField(TEXT("stored"), 0);
    Child(WildSave(Save), TEXT("state"))->SetArrayField(TEXT("buildings"), FArray{MakeShared<FJsonValueObject>(Change)});
    FBYMSimulation Sim; if (!Load(*this, Sim, Save) || !Do(Sim, TEXT("infernoMapScout"), Request(Wild))) return false;
    const FObject Before = Clone(Child(WildSave(Sim.Serialize()), TEXT("state")));
    for (const FString& Account : Owners)
    {
        const FObject EntryObject = Entry(Map(Sim, Account), TEXT("wild")); if (!EntryObject) return false;
        if (!TestTrue(TEXT("Another human can scout its own personal camp"), Accepted(Sim.Execute(Account, TEXT("infernoMapScout"), Encode(Request(EntryObject)))))) return false;
        TestTrue(TEXT("Idle previews remain bounded by configured player cap"), Sim.GetCachedInfernoWildCountForAutomation() <= 16);
    }
    TestFalse(TEXT("Least-recently viewed damaged camp is evicted"), Sim.HasCachedInfernoWildForAutomation(Id));
    TestTrue(TEXT("Evicted camp can be scouted again"), Do(Sim, TEXT("infernoMapScout"), Request(Wild)));
    FObject After; for (const auto& V : Array(Child(Sim.Serialize(), TEXT("infernoMap")), TEXT("camps"))) if (Str(V->AsObject(), TEXT("id")) == Id) After = Child(V->AsObject(), TEXT("state"));
    if (!TestTrue(TEXT("Evicted owner state remains present"), After.IsValid())) return false;
    TestEqual(TEXT("Eviction preserves every sparse damage and stock field"), Encode(After), Encode(Before));
    TestEqual(TEXT("Reconstructed scene has identical damaged Under Hall"), Num(Building(Child(Snapshot(Sim, Owner, Id), TEXT("yard")), 14), TEXT("hp")), Num(Hall, TEXT("hp")) - 37);
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMInfernoWildPinnedCache, "BackyardMMO.Inferno.Map.CacheActiveBotBattlesDoNotEvictHumanPreviews", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FBYMInfernoWildPinnedCache::RunTest(const FString& Parameters)
{
    (void)Parameters; FGuard Guard; FObject Save = TwoOwners(*this); if (!Save) return false;
    const int32 BattleLimit = Guard.S->MaximumConcurrentBattles; Guard.S->MaximumConcurrentBattles = 32;
    struct FRestore { UBYMSettings* S; int32 Limit; ~FRestore() { S->MaximumConcurrentBattles = Limit; } } Restore{Guard.S, BattleLimit};
    FArray Primaries = Array(Save, TEXT("yards")), Realms = Array(Child(Save, TEXT("inferno")), TEXT("yards")); TArray<FString> Bots;
    for (int32 I = 0; I < 17; ++I)
    {
        const FString Id = FString::Printf(TEXT("pinned-bot-%02d"), I); Bots.Add(Id);
        FObject P = Clone(SavedYard(Save)), Y = Clone(SavedInferno(Save));
        P->SetStringField(TEXT("id"), Id); P->SetStringField(TEXT("name"), Id); P->SetBoolField(TEXT("bot"), true); P->SetNumberField(TEXT("nextDecision"), Num(P, TEXT("lastEconomy")) + 100000.);
        Y->SetStringField(TEXT("id"), Realm(Id)); Y->SetStringField(TEXT("ownerId"), Id); Y->SetStringField(TEXT("name"), Id); Y->SetBoolField(TEXT("bot"), true);
        Primaries.Add(MakeShared<FJsonValueObject>(P)); Realms.Add(MakeShared<FJsonValueObject>(Y));
    }
    Save->SetArrayField(TEXT("yards"), Primaries); Child(Save, TEXT("inferno"))->SetArrayField(TEXT("yards"), Realms); Save->RemoveField(TEXT("worldMap"));
    Guard.S->RivalBotCount = 17; FBYMSimulation Sim; if (!Load(*this, Sim, Save)) return false;
    for (const FString& Bot : Bots)
    {
        const FObject Wild = Entry(Map(Sim, Bot), TEXT("wild")); if (!Wild || !TestTrue(TEXT("Bot pins its real active wild raid"), Accepted(Sim.Execute(Bot, TEXT("infernoMapInvade"), Encode(Request(Wild)))))) return false;
    }
    TestEqual(TEXT("Active bot camps exceed the idle-human cache floor"), Sim.GetCachedInfernoWildCountForAutomation(), 17);
    const FObject A = Entry(Map(Sim), TEXT("wild")), B = Entry(Map(Sim, Other), TEXT("wild"));
    if (!A || !B || !Do(Sim, TEXT("infernoMapScout"), Request(A)) || !Accepted(Sim.Execute(Other, TEXT("infernoMapScout"), Encode(Request(B))))) return false;
    for (int32 I = 0; I < 6; ++I)
    {
        Snapshot(Sim, Owner, Str(A, TEXT("id"))); Snapshot(Sim, Other, Str(B, TEXT("id")));
        TestTrue(TEXT("First human preview stays resident beside active raids"), Sim.HasCachedInfernoWildForAutomation(Str(A, TEXT("id"))));
        TestTrue(TEXT("Second human preview stays resident beside active raids"), Sim.HasCachedInfernoWildForAutomation(Str(B, TEXT("id"))));
    }
    TestEqual(TEXT("Pinned raids are additional to the idle-preview budget"), Sim.GetCachedInfernoWildCountForAutomation(), 19);
    return true;
}

}
#endif
