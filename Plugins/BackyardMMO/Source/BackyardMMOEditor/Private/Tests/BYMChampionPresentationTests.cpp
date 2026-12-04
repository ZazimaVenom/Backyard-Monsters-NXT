#if WITH_DEV_AUTOMATION_TESTS

#include "BYMBoard.h"
#include "BYMSettings.h"
#include "Components/StaticMeshComponent.h"
#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonWriter.h"
#include "TextureCompiler.h"
#include "UObject/Package.h"

namespace BYMChampionPresentationTests
{
    FString Snapshot(bool bChampion, bool bBattle, int32 Level = 1)
    {
        auto Root=MakeShared<FJsonObject>();Root->SetStringField(TEXT("selfId"),TEXT("champion-yard"));
        auto Yard=MakeShared<FJsonObject>();Yard->SetStringField(TEXT("id"),TEXT("champion-yard"));
        auto Rules=MakeShared<FJsonObject>();Rules->SetNumberField(TEXT("baseYardCells"),40);
        Rules->SetNumberField(TEXT("cellSize"),100);Root->SetObjectField(TEXT("rules"),Rules);
        auto Cage=MakeShared<FJsonObject>();Cage->SetStringField(TEXT("id"),TEXT("cage"));
        Cage->SetNumberField(TEXT("type"),114);Cage->SetNumberField(TEXT("level"),1);
        Cage->SetNumberField(TEXT("x"),10);Cage->SetNumberField(TEXT("y"),10);Cage->SetNumberField(TEXT("size"),8);
        Cage->SetNumberField(TEXT("hp"),10000);Cage->SetNumberField(TEXT("maxHp"),10000);
        TArray<TSharedPtr<FJsonValue>> Buildings;Buildings.Add(MakeShared<FJsonValueObject>(Cage));
        Yard->SetArrayField(TEXT("buildings"),Buildings);
        TArray<TSharedPtr<FJsonValue>> Roster;
        for(int32 Index=0;Index<50;++Index)
        {
            auto Resident=MakeShared<FJsonObject>();Resident->SetStringField(TEXT("id"),FString::Printf(TEXT("C1:%d"),Index));
            Resident->SetStringField(TEXT("type"),TEXT("C1"));Roster.Add(MakeShared<FJsonValueObject>(Resident));
        }
        Yard->SetArrayField(TEXT("residentRoster"),Roster);
        auto Champion=MakeShared<FJsonObject>();Champion->SetStringField(TEXT("id"),TEXT("one-champion"));
        Champion->SetStringField(TEXT("championId"),TEXT("one-champion"));Champion->SetStringField(TEXT("type"),TEXT("G1"));
        Champion->SetNumberField(TEXT("level"),Level);Champion->SetNumberField(TEXT("hp"),100);
        Champion->SetNumberField(TEXT("maxHp"),100);Champion->SetNumberField(TEXT("x"),12);Champion->SetNumberField(TEXT("y"),12);
        Champion->SetNumberField(TEXT("facingX"),1);Champion->SetNumberField(TEXT("facingY"),0);
        Champion->SetStringField(TEXT("state"),bBattle?TEXT("attacking"):TEXT("idle"));
        if(bChampion)Yard->SetObjectField(TEXT("champion"),Champion);
        Root->SetObjectField(TEXT("yard"),Yard);
        if(bBattle)
        {
            auto Battle=MakeShared<FJsonObject>();Battle->SetStringField(TEXT("id"),TEXT("champion-battle"));
            Battle->SetStringField(TEXT("phase"),TEXT("active"));Battle->SetNumberField(TEXT("serverTime"),100);
            TArray<TSharedPtr<FJsonValue>> Troops;Troops.Add(MakeShared<FJsonValueObject>(Champion));
            Battle->SetArrayField(TEXT("troops"),Troops);Root->SetObjectField(TEXT("battle"),Battle);
        }
        FString Text;FJsonSerializer::Serialize(Root,TJsonWriterFactory<>::Create(&Text));return Text;
    }

    TArray<UStaticMeshComponent*> Planes(ABYMBoard& Board,UTexture2D* Texture)
    {
        TArray<UStaticMeshComponent*> Result;TInlineComponentArray<UStaticMeshComponent*> Components(&Board);
        for(UStaticMeshComponent* Mesh:Components)
            if(auto* MID=Cast<UMaterialInstanceDynamic>(Mesh->GetMaterial(0)))
                if(MID->K2_GetTextureParameterValue(TEXT("SpriteTexture"))==Texture)Result.Add(Mesh);
        return Result;
    }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMChampionPresentationTest,"BackyardMMO.Presentation.ChampionOriginalAtlasesAndLifecycle",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)

bool FBYMChampionPresentationTest::RunTest(const FString& Parameters)
{
    using namespace BYMChampionPresentationTests;
    UBYMSettings* Settings=GetMutableDefault<UBYMSettings>();
    const bool Music=Settings->bMusicEnabled;const int32 ResidentLimit=Settings->MaxVisibleYardMonsters;
    Settings->bMusicEnabled=false;Settings->MaxVisibleYardMonsters=50;
    ON_SCOPE_EXIT {Settings->bMusicEnabled=Music;Settings->MaxVisibleYardMonsters=ResidentLimit;};
    UTexture2D* First=LoadObject<UTexture2D>(nullptr,*ABYMBoard::AssetObjectPath(TEXT("monsters/ape_1.png")));
    UTexture2D* Sixth=LoadObject<UTexture2D>(nullptr,*ABYMBoard::AssetObjectPath(TEXT("monsters/ape_6.png")));
    UTexture2D* Pokey=LoadObject<UTexture2D>(nullptr,*ABYMBoard::AssetObjectPath(TEXT("monsters/sprite.1.v1.png")));
    if(!First||!Sixth||!Pokey)
    {AddError(TEXT("Champion presentation requires original imported champion/Pokey artwork and the normal generated sprite materials."));return false;}
    UTexture* Textures[]={First,Sixth,Pokey};FTextureCompilingManager::Get().FinishCompilation(Textures);
    const auto Compression=First->CompressionSettings;const bool SRGB=First->SRGB;
    UWorld* World=UWorld::CreateWorld(EWorldType::Editor,false,
        MakeUniqueObjectName(GetTransientPackage(),UWorld::StaticClass(),TEXT("ChampionPresentationWorld")),GetTransientPackage(),true);
    if(!TestNotNull(TEXT("Create isolated presentation world"),World))return false;
    ON_SCOPE_EXIT {World->DestroyWorld(false);if(World->IsRooted())World->RemoveFromRoot();};
    FActorSpawnParameters Spawn;Spawn.ObjectFlags=RF_Transient;
    ABYMBoard* Board=World->SpawnActor<ABYMBoard>(ABYMBoard::StaticClass(),FTransform::Identity,Spawn);
    if(!TestNotNull(TEXT("Spawn actual champion board"),Board))return false;
    Board->ApplySnapshot(Snapshot(true,false));Board->Tick(0.f);
    if(!TestTrue(TEXT("Imported original champion content resolves"),Board->GetPresentationError().IsEmpty()))return false;
    auto ChampionPlanes=Planes(*Board,First);
    if(!TestEqual(TEXT("One unique cage champion is separate from ordinary army"),ChampionPlanes.Num(),1))return false;
    TestEqual(TEXT("All fifty ordinary residents remain"),Planes(*Board,Pokey).Num(),50);
    UStaticMeshComponent* ChampionMesh=ChampionPlanes[0];
    UMaterialInstanceDynamic* ChampionMaterial=Cast<UMaterialInstanceDynamic>(ChampionMesh->GetMaterial(0));
    if(!TestNotNull(TEXT("Champion has dynamic source-atlas material"),ChampionMaterial))return false;
    TestTrue(TEXT("Original champion mesh retains custom depth"),ChampionMesh->bRenderCustomDepth);
    TestTrue(TEXT("Frame dimensions use source scale"),ChampionMesh->GetRelativeScale3D().Equals(FVector(4.8,3.45,1),.001));
    const FVector Before=ChampionMesh->GetRelativeLocation();
    for(int32 Frame=0;Frame<300;++Frame)
    {
        Board->Tick(1.f/30.f);if(Frame%30==0)Board->ApplySnapshot(Snapshot(true,false));
        const FLinearColor Scale=ChampionMaterial->K2_GetVectorParameterValue(TEXT("UVScale"));
        const FLinearColor Offset=ChampionMaterial->K2_GetVectorParameterValue(TEXT("UVOffset"));
        if(!TestTrue(TEXT("Cage walking always samples exactly one original frame"),Scale.R>0&&Scale.R<.063f
            &&Scale.G>0&&Scale.G<.067f&&Offset.R>=0&&Offset.G>=0&&Offset.R+Scale.R<=1.00001f&&Offset.G+Scale.G<=1.00001f))return false;
    }
    TestFalse(TEXT("Source cage resident can move while idle"),ChampionMesh->GetRelativeLocation().Equals(Before,.001));
    TestTrue(TEXT("Repeated snapshots reuse resident mesh and MID"),Planes(*Board,First).Num()==1
        &&Planes(*Board,First)[0]==ChampionMesh&&ChampionMesh->GetMaterial(0)==ChampionMaterial);
    Board->ApplySnapshot(Snapshot(true,false,6));Board->Tick(0.f);
    TestEqual(TEXT("Evolution removes previous level atlas binding"),Planes(*Board,First).Num(),0);
    TestEqual(TEXT("Evolution selects exact sixth-level original atlas"),Planes(*Board,Sixth).Num(),1);
    Board->ApplySnapshot(Snapshot(true,true,6));Board->Tick(0.f);
    TestEqual(TEXT("Invading champion appears once without cage duplicate"),Planes(*Board,Sixth).Num(),1);
    TestEqual(TEXT("Own yard residents are absent during invasion"),Planes(*Board,Pokey).Num(),0);
    Board->ApplySnapshot(Snapshot(false,false));Board->Tick(0.f);
    TestEqual(TEXT("Frozen/absent champion leaves no phantom sprite"),Planes(*Board,Sixth).Num(),0);
    TestEqual(TEXT("Ordinary residents return unchanged after battle"),Planes(*Board,Pokey).Num(),50);
    TestTrue(TEXT("Presentation preserves original colour import defaults"),First->CompressionSettings==Compression&&First->SRGB==SRGB);
    return !HasAnyErrors();
}


namespace BYMChampionPresentationTests
{
    // These snapshots use the host's compact, private lifecycle event contract.
    // Economic state has already committed: consumed food is absent from the
    // ready roster and a frozen champion is absent from the public Cage state.
    FString LifecycleSnapshot(const FString& Kind,const FString& EventId,double At,double Now,
        bool bActive,int32 ResidentCount,const FString& DisplayYard=TEXT("champion-yard"))
    {
        TSharedPtr<FJsonObject> LifecycleRoot;
        FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Snapshot(bActive,false)),LifecycleRoot);
        LifecycleRoot->SetNumberField(TEXT("now"),Now);
        const auto Yard=LifecycleRoot->GetObjectField(TEXT("yard"));
        Yard->SetStringField(TEXT("id"),DisplayYard);Yard->SetStringField(TEXT("residentYardId"),DisplayYard);
        TArray<TSharedPtr<FJsonValue>> Buildings;
        auto Building=[&](const FString& Id,int32 Type,int32 X,int32 Y)
        {
            auto B=MakeShared<FJsonObject>();B->SetStringField(TEXT("id"),Id);B->SetStringField(TEXT("building"),Id);
            B->SetNumberField(TEXT("type"),Type);B->SetNumberField(TEXT("level"),1);
            B->SetNumberField(TEXT("x"),X);B->SetNumberField(TEXT("y"),Y);B->SetNumberField(TEXT("size"),8);
            B->SetNumberField(TEXT("hp"),10000);B->SetNumberField(TEXT("maxHp"),10000);
            Buildings.Add(MakeShared<FJsonValueObject>(B));return B;
        };
        const auto Cage=Building(TEXT("cage"),114,10,10);
        const auto Chamber=Building(TEXT("chamber"),119,23,10);
        const auto Juicer=Building(TEXT("juicer"),9,23,23);
        const auto Housing=Building(TEXT("housing"),15,10,23);
        Yard->SetArrayField(TEXT("buildings"),Buildings);
        TArray<TSharedPtr<FJsonValue>> Roster;
        for(int32 Index=0;Index<ResidentCount;++Index)
        {
            auto Resident=MakeShared<FJsonObject>();Resident->SetStringField(TEXT("id"),FString::Printf(TEXT("C1:%d"),Index));
            Resident->SetStringField(TEXT("type"),TEXT("C1"));Roster.Add(MakeShared<FJsonValueObject>(Resident));
        }
        Yard->SetArrayField(TEXT("residentRoster"),Roster);
        auto Champions=MakeShared<FJsonObject>();TArray<TSharedPtr<FJsonValue>> Events;
        if(!Kind.IsEmpty())
        {
            auto Event=MakeShared<FJsonObject>();Event->SetStringField(TEXT("id"),EventId);
            Event->SetStringField(TEXT("kind"),Kind);Event->SetNumberField(TEXT("at"),At);
            Event->SetStringField(TEXT("champion"),TEXT("one-champion"));Event->SetStringField(TEXT("type"),TEXT("G1"));
            Event->SetNumberField(TEXT("level"),1);Event->SetNumberField(TEXT("bonus"),0);
            Event->SetBoolField(TEXT("flying"),false);Event->SetNumberField(TEXT("sourceSpeedPixelsPerSecond"),40.5);
            Event->SetObjectField(TEXT("source"),Kind==TEXT("thaw")?Chamber:Cage);
            Event->SetObjectField(TEXT("target"),Kind==TEXT("freeze")?Chamber:(Kind==TEXT("release")?Juicer:Cage));
            TArray<TSharedPtr<FJsonValue>> Houses;Houses.Add(MakeShared<FJsonValueObject>(Housing));
            Event->SetArrayField(TEXT("housing"),Houses);
            TArray<TSharedPtr<FJsonValue>> Food;
            if(Kind==TEXT("feed"))
            {
                auto Entry=MakeShared<FJsonObject>();Entry->SetStringField(TEXT("type"),TEXT("C1"));
                Entry->SetNumberField(TEXT("count"),2);Entry->SetNumberField(TEXT("level"),1);
                Entry->SetNumberField(TEXT("speed"),36);Entry->SetNumberField(TEXT("goo"),100);
                Entry->SetBoolField(TEXT("flying"),false);Food.Add(MakeShared<FJsonValueObject>(Entry));
            }
            Event->SetArrayField(TEXT("food"),Food);Events.Add(MakeShared<FJsonValueObject>(Event));
        }
        Champions->SetArrayField(TEXT("presentationEvents"),Events);LifecycleRoot->SetObjectField(TEXT("champions"),Champions);
        FString Text;FJsonSerializer::Serialize(LifecycleRoot.ToSharedRef(),TJsonWriterFactory<>::Create(&Text));return Text;
    }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMChampionLifecyclePresentationTest,
    "BackyardMMO.Presentation.ChampionFoodAndChamberJourneys",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)

bool FBYMChampionLifecyclePresentationTest::RunTest(const FString& Parameters)
{
    using namespace BYMChampionPresentationTests;
    UBYMSettings* Settings=GetMutableDefault<UBYMSettings>();
    const bool Music=Settings->bMusicEnabled,Sounds=Settings->bCombatSoundsEnabled;
    const int32 ResidentLimit=Settings->MaxVisibleYardMonsters;
    Settings->bMusicEnabled=false;Settings->bCombatSoundsEnabled=false;Settings->MaxVisibleYardMonsters=50;
    ON_SCOPE_EXIT {Settings->bMusicEnabled=Music;Settings->bCombatSoundsEnabled=Sounds;Settings->MaxVisibleYardMonsters=ResidentLimit;};
    UTexture2D* Gorgo=LoadObject<UTexture2D>(nullptr,*ABYMBoard::AssetObjectPath(TEXT("monsters/ape_1.png")));
    UTexture2D* Pokey=LoadObject<UTexture2D>(nullptr,*ABYMBoard::AssetObjectPath(TEXT("monsters/sprite.1.v1.png")));
    if(!Gorgo||!Pokey)
    {AddError(TEXT("Lifecycle presentation requires the original imported champion and Pokey artwork."));return false;}
    UTexture* Textures[]={Gorgo,Pokey};FTextureCompilingManager::Get().FinishCompilation(Textures);
    UWorld* World=UWorld::CreateWorld(EWorldType::Editor,false,
        MakeUniqueObjectName(GetTransientPackage(),UWorld::StaticClass(),TEXT("ChampionLifecycleWorld")),GetTransientPackage(),true);
    if(!TestNotNull(TEXT("Create isolated lifecycle world"),World))return false;
    ON_SCOPE_EXIT {World->DestroyWorld(false);if(World->IsRooted())World->RemoveFromRoot();};
    FActorSpawnParameters Spawn;Spawn.ObjectFlags=RF_Transient;
    ABYMBoard* Board=World->SpawnActor<ABYMBoard>(ABYMBoard::StaticClass(),FTransform::Identity,Spawn);
    if(!TestNotNull(TEXT("Spawn actual lifecycle board"),Board))return false;
    auto Step=[&](int32 Frames){for(int32 Frame=0;Frame<Frames;++Frame)Board->Tick(1.f/30.f);};
    Board->ApplySnapshot(LifecycleSnapshot(TEXT(""),TEXT(""),0,100,true,3));Board->Tick(0.f);
    if(!TestTrue(TEXT("Original lifecycle content resolves"),Board->GetPresentationError().IsEmpty()))return false;
    TestEqual(TEXT("Initial ordinary roster"),Planes(*Board,Pokey).Num(),3);
    TestEqual(TEXT("Initial champion"),Planes(*Board,Gorgo).Num(),1);
    Board->ApplySnapshot(LifecycleSnapshot(TEXT("feed"),TEXT("native-feed"),101,101,true,1));Board->Tick(0.f);
    TestEqual(TEXT("Two consumed food walkers plus one remaining resident"),Planes(*Board,Pokey).Num(),3);
    Board->ApplySnapshot(LifecycleSnapshot(TEXT("feed"),TEXT("native-feed"),101,101,true,1));Board->Tick(0.f);
    TestEqual(TEXT("Repeated host event creates no duplicate food"),Planes(*Board,Pokey).Num(),3);
    for(UStaticMeshComponent* Mesh:Planes(*Board,Pokey))
        TestTrue(TEXT("Food and resident planes retain custom depth"),Mesh->bRenderCustomDepth);
    Step(1800);
    TestEqual(TEXT("Arrived food disappears without returning to army"),Planes(*Board,Pokey).Num(),1);
    TestEqual(TEXT("Feeding leaves exactly one Cage champion"),Planes(*Board,Gorgo).Num(),1);
    Board->ApplySnapshot(LifecycleSnapshot(TEXT("freeze"),TEXT("native-freeze"),162,162,false,1));Board->Tick(0.f);
    TestEqual(TEXT("Frozen champion remains visible while walking to Chamber"),Planes(*Board,Gorgo).Num(),1);
    Step(900);
    TestEqual(TEXT("Champion disappears on reaching Chamber"),Planes(*Board,Gorgo).Num(),0);
    Board->ApplySnapshot(LifecycleSnapshot(TEXT("freeze"),TEXT("native-freeze"),162,193,false,1));Board->Tick(0.f);
    TestEqual(TEXT("Repeated completed freeze never replays"),Planes(*Board,Gorgo).Num(),0);
    Board->ApplySnapshot(LifecycleSnapshot(TEXT("thaw"),TEXT("native-thaw"),194,194,true,1));Board->Tick(0.f);
    TestEqual(TEXT("Thaw journey has no duplicate Cage resident"),Planes(*Board,Gorgo).Num(),1);
    Step(900);
    TestEqual(TEXT("Thawed champion returns to one Cage resident"),Planes(*Board,Gorgo).Num(),1);
    Board->ApplySnapshot(LifecycleSnapshot(TEXT("release"),TEXT("native-release"),225,225,false,1));Board->Tick(0.f);
    TestEqual(TEXT("Released champion visibly travels to the Juicer"),Planes(*Board,Gorgo).Num(),1);
    Step(1800);
    TestEqual(TEXT("Completed release leaves no champion"),Planes(*Board,Gorgo).Num(),0);
    Board->ApplySnapshot(LifecycleSnapshot(TEXT("release"),TEXT("native-release"),225,286,false,1,TEXT("rival-yard")));
    Board->Tick(0.f);
    TestEqual(TEXT("Foreign-yard snapshot cannot replay private champion journey"),Planes(*Board,Gorgo).Num(),0);
    Board->ApplySnapshot(LifecycleSnapshot(TEXT("thaw"),TEXT("old-on-return"),280,287,true,1));Board->Tick(0.f);
    TestEqual(TEXT("Returning home baselines old events without duplicate champion"),Planes(*Board,Gorgo).Num(),1);
    Board->ApplySnapshot(Snapshot(true,true));Board->Tick(0.f);
    TestEqual(TEXT("Battle transition leaves only actual battle champion"),Planes(*Board,Gorgo).Num(),1);
    TestEqual(TEXT("Battle clears food and ordinary residents"),Planes(*Board,Pokey).Num(),0);
    return !HasAnyErrors();
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMStoreGlowPresentationTest,"BackyardMMO.Presentation.StoreBoostOriginalColorsAndSharedBudget",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FBYMStoreGlowPresentationTest::RunTest(const FString& Parameters)
{
    using namespace BYMChampionPresentationTests;
    auto* Settings=GetMutableDefault<UBYMSettings>();const bool Music=Settings->bMusicEnabled,Sounds=Settings->bCombatSoundsEnabled;
    Settings->bMusicEnabled=false;Settings->bCombatSoundsEnabled=false;
    ON_SCOPE_EXIT{Settings->bMusicEnabled=Music;Settings->bCombatSoundsEnabled=Sounds;};
    auto* Pokey=LoadObject<UTexture2D>(nullptr,*ABYMBoard::AssetObjectPath(TEXT("monsters/sprite.1.v1.png")));
    if(!TestNotNull(TEXT("Original imported Pokey atlas is present"),Pokey))return false;
    TArray<UTexture*> Textures{Pokey};FTextureCompilingManager::Get().FinishCompilation(Textures);
    UWorld* World=UWorld::CreateWorld(EWorldType::Editor,false,MakeUniqueObjectName(GetTransientPackage(),UWorld::StaticClass(),TEXT("StoreGlowWorld")),GetTransientPackage(),true);
    if(!TestNotNull(TEXT("Create isolated native Store glow world"),World))return false;
    ON_SCOPE_EXIT{World->DestroyWorld(false);if(World->IsRooted())World->RemoveFromRoot();};
    FActorSpawnParameters Spawn;Spawn.ObjectFlags=RF_Transient;
    auto* Board=World->SpawnActor<ABYMBoard>(ABYMBoard::StaticClass(),FTransform::Identity,Spawn);if(!TestNotNull(TEXT("Actual sprite Board"),Board))return false;
    TSharedPtr<FJsonObject> GlowSnapshot;FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Snapshot(false,true)),GlowSnapshot);
    const auto Fight=GlowSnapshot->GetObjectField(TEXT("battle"));TArray<TSharedPtr<FJsonValue>> Troops;
    for(int32 Index=0;Index<200;++Index)
    {
        const auto Unit=MakeShared<FJsonObject>();Unit->SetStringField(TEXT("id"),FString::Printf(TEXT("store-unit-%03d"),Index));
        Unit->SetStringField(TEXT("type"),TEXT("C1"));Unit->SetStringField(TEXT("state"),TEXT("idle"));Unit->SetNumberField(TEXT("hp"),100);
        Unit->SetNumberField(TEXT("maxHp"),100);Unit->SetNumberField(TEXT("x"),3+Index%20);Unit->SetNumberField(TEXT("y"),3+Index/20);
        Unit->SetNumberField(TEXT("facingX"),1);Unit->SetNumberField(TEXT("facingY"),0);Troops.Add(MakeShared<FJsonValueObject>(Unit));
    }
    // Simultaneous Fomor status must share, not duplicate, the effect budget.
    Troops.Last()->AsObject()->SetStringField(TEXT("championAuraSource"),TEXT("fomor"));Troops.Last()->AsObject()->SetNumberField(TEXT("championAuraSpeed"),1.1);
    Fight->SetArrayField(TEXT("troops"),Troops);
    for(int32 Mask:{1,2,4,7})
    {
        Fight->SetNumberField(TEXT("attackerStoreCombatMask"),Mask);FString Json;FJsonSerializer::Serialize(GlowSnapshot.ToSharedRef(),TJsonWriterFactory<>::Create(&Json));
        Board->ApplySnapshot(Json);Board->Tick(0.f);const auto Meshes=Planes(*Board,Pokey);
        TestEqual(TEXT("Two hundred troops share at most64 Store and Fomor edge samples"),Meshes.Num(),264);
        uint32 Color=0;if(Mask&1)Color|=0xcccc00;if(Mask&2)Color|=0x0000ff;if(Mask&4)Color|=0xff0000;
        const FLinearColor Expected(((Color>>16)&255)/255.f,((Color>>8)&255)/255.f,(Color&255)/255.f,.15f);
        int32 Glows=0,Originals=0;
        for(auto* Mesh:Meshes)
        {
            auto* Material=Cast<UMaterialInstanceDynamic>(Mesh->GetMaterial(0));const auto Tint=Material->K2_GetVectorParameterValue(TEXT("SpriteTint"));
            if(Tint.A<.5f){++Glows;TestTrue(TEXT("Native glow follows source bitwise-OR color"),Tint.Equals(Expected,.00001f));}
            else{++Originals;TestTrue(TEXT("Original sprite colors remain unchanged"),Tint.Equals(FLinearColor::White,.00001f));}
            TestTrue(TEXT("Original and glow planes retain custom depth"),Mesh->bRenderCustomDepth);
        }
        TestEqual(TEXT("Exactly64 bounded edge samples"),Glows,64);TestEqual(TEXT("All200 original troop planes remain"),Originals,200);
    }
    Fight->SetNumberField(TEXT("attackerStoreCombatMask"),0);Troops.Last()->AsObject()->RemoveField(TEXT("championAuraSource"));
    FString Json;FJsonSerializer::Serialize(GlowSnapshot.ToSharedRef(),TJsonWriterFactory<>::Create(&Json));Board->ApplySnapshot(Json);Board->Tick(0.f);
    TestEqual(TEXT("Expired Store and Fomor effects release all edge samples"),Planes(*Board,Pokey).Num(),200);
    return true;
}

#endif
