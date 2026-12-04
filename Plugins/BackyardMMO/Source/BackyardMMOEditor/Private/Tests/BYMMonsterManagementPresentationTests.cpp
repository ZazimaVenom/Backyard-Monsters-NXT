#if WITH_DEV_AUTOMATION_TESTS
#include "BYMBoard.h"
#include "BYMSettings.h"
#include "Components/StaticMeshComponent.h"
#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "Interfaces/IPluginManager.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/ScopeExit.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"
#include "TextureCompiler.h"
#include "UObject/Package.h"
#include "UObject/UObjectGlobals.h"

namespace BYMMonsterManagementPresentationTests
{
    using FObject=TSharedPtr<FJsonObject>;
    using FArray=TArray<TSharedPtr<FJsonValue>>;
    struct FSettingsGuard
    {
        UBYMSettings* Settings=GetMutableDefault<UBYMSettings>();
        bool Music=Settings->bMusicEnabled,Sounds=Settings->bCombatSoundsEnabled;
        FSettingsGuard(){Settings->bMusicEnabled=false;Settings->bCombatSoundsEnabled=false;}
        ~FSettingsGuard(){Settings->bMusicEnabled=Music;Settings->bCombatSoundsEnabled=Sounds;}
    };
    FString Encode(const FObject& Root)
    {FString Text;FJsonSerializer::Serialize(Root.ToSharedRef(),TJsonWriterFactory<>::Create(&Text));return Text;}
    FObject Snapshot(const FString& YardId,int32 JourneyCount=1)
    {
        FObject Root=MakeShared<FJsonObject>(),Yard=MakeShared<FJsonObject>(),Rules=MakeShared<FJsonObject>();
        Root->SetStringField(TEXT("selfId"),TEXT("own-yard"));Root->SetNumberField(TEXT("now"),100.);
        Rules->SetNumberField(TEXT("baseYardCells"),40);Rules->SetNumberField(TEXT("cellSize"),100);
        Root->SetObjectField(TEXT("rules"),Rules);Yard->SetStringField(TEXT("id"),YardId);
        FObject Building=MakeShared<FJsonObject>();
        Building->SetStringField(TEXT("id"),TEXT("juicer"));Building->SetNumberField(TEXT("type"),9);
        Building->SetNumberField(TEXT("level"),1);Building->SetNumberField(TEXT("x"),20);Building->SetNumberField(TEXT("y"),20);
        Building->SetNumberField(TEXT("hp"),16000);Building->SetNumberField(TEXT("maxHp"),16000);Building->SetNumberField(TEXT("size"),6);
        Yard->SetArrayField(TEXT("buildings"),FArray{MakeShared<FJsonValueObject>(Building)});
        Yard->SetArrayField(TEXT("residentRoster"),FArray());
        FArray Journeys;
        for(int32 I=0;I<JourneyCount;++I)
        {
            FObject Journey=MakeShared<FJsonObject>();
            Journey->SetStringField(TEXT("id"),FString::Printf(TEXT("journey-%d"),I));
            Journey->SetStringField(TEXT("building"),TEXT("juicer"));Journey->SetStringField(TEXT("type"),TEXT("C1"));
            Journey->SetNumberField(TEXT("startedAt"),100.);Journey->SetNumberField(TEXT("arrivalAt"),105.);
            Journey->SetNumberField(TEXT("blendAmount"),1);FArray Route;
            for(int32 Step=0;Step<2;++Step)
            {
                FObject Point=MakeShared<FJsonObject>();Point->SetNumberField(TEXT("x"),10.+Step*10.);
                Point->SetNumberField(TEXT("y"),10.+Step*10.);Point->SetNumberField(TEXT("seconds"),Step*5.);
                Route.Add(MakeShared<FJsonValueObject>(Point));
            }
            Journey->SetArrayField(TEXT("route"),Route);Journeys.Add(MakeShared<FJsonValueObject>(Journey));
        }
        Yard->SetArrayField(TEXT("juicerJourneys"),Journeys);
        FObject Clock=MakeShared<FJsonObject>();Clock->SetStringField(TEXT("building"),TEXT("juicer"));
        Clock->SetNumberField(TEXT("clockAt"),100.);Clock->SetNumberField(TEXT("displayTick"),2000.);
        Clock->SetNumberField(TEXT("nextFrame"),2);Clock->SetNumberField(TEXT("displayedFrame"),0);
        Clock->SetNumberField(TEXT("pendingBlend"),1);Clock->SetNumberField(TEXT("lastArrivalAt"),100.);
        Clock->SetNumberField(TEXT("soundSequence"),0);Clock->SetNumberField(TEXT("gibSequence"),0);
        Clock->SetNumberField(TEXT("lastGibCount"),0);
        Yard->SetArrayField(TEXT("juicerActivity"),FArray{MakeShared<FJsonValueObject>(Clock)});
        Root->SetObjectField(TEXT("yard"),Yard);return Root;
    }
    TArray<UStaticMeshComponent*> Planes(ABYMBoard& Board,UTexture2D* Texture)
    {
        TArray<UStaticMeshComponent*> Result;TInlineComponentArray<UStaticMeshComponent*> Components(&Board);
        for(UStaticMeshComponent* Mesh:Components)
        {
            auto* Material=Cast<UMaterialInstanceDynamic>(Mesh->GetMaterial(0));
            if(Mesh->IsVisible()&&Material&&Material->K2_GetTextureParameterValue(TEXT("SpriteTexture"))==Texture)Result.Add(Mesh);
        }
        return Result;
    }
    int32 Cell(UStaticMeshComponent& Mesh,const FObject& Atlas)
    {
        auto* Material=Cast<UMaterialInstanceDynamic>(Mesh.GetMaterial(0));if(!Material)return -1;
        const FLinearColor Offset=Material->K2_GetVectorParameterValue(TEXT("UVOffset"));
        return FMath::RoundToInt((Offset.R*Atlas->GetNumberField(TEXT("textureWidth"))-.5)/Atlas->GetNumberField(TEXT("frameWidth")))
            +static_cast<int32>(Atlas->GetNumberField(TEXT("columns")))
                *FMath::RoundToInt((Offset.G*Atlas->GetNumberField(TEXT("textureHeight"))-.5)/Atlas->GetNumberField(TEXT("frameHeight")));
    }

    IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBYMMonsterManagementMaterialsTest,"BackyardMMO.Presentation.MonsterManagementMaterialsAndIsolation",
        EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
    bool FBYMMonsterManagementMaterialsTest::RunTest(const FString& Parameters)
    {
        FSettingsGuard Settings;const auto Plugin=IPluginManager::Get().FindPlugin(TEXT("BackyardMMO"));
        FString CatalogText;FObject Catalog;
        if(!Plugin||!FFileHelper::LoadFileToString(CatalogText,*(Plugin->GetContentDir()/TEXT("Data/catalog.json")))
            ||!FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(CatalogText),Catalog))return false;
        FObject Atlas;
        for(const auto& Value:Catalog->GetArrayField(TEXT("buildings")))
            if(Value->AsObject()->GetNumberField(TEXT("id"))==9.)
                Atlas=Value->AsObject()->GetArrayField(TEXT("levels"))[0]->AsObject()->GetObjectField(TEXT("animation"));
        if(!Atlas)return false;
        UTexture2D* Juicer=LoadObject<UTexture2D>(nullptr,*ABYMBoard::AssetObjectPath(Atlas->GetStringField(TEXT("texture"))));
        UTexture2D* Pokey=LoadObject<UTexture2D>(nullptr,*ABYMBoard::AssetObjectPath(TEXT("monsters/sprite.1.v1.png")));
        UTexture2D* Zafreeti=LoadObject<UTexture2D>(nullptr,*ABYMBoard::AssetObjectPath(TEXT("monsters/zafreeti.v2.png")));
        UTexture2D* Shadow=LoadObject<UTexture2D>(nullptr,*ABYMBoard::AssetObjectPath(TEXT("monsters/zafreeti-shadow.png")));
        if(!Juicer||!Pokey||!Zafreeti||!Shadow)
        {AddError(TEXT("Finish the normal editor import before running monster-management presentation tests."));return false;}
        TArray<UTexture*> Textures{Juicer,Pokey,Zafreeti,Shadow};FTextureCompilingManager::Get().FinishCompilation(Textures);
        const FName WorldName=MakeUniqueObjectName(GetTransientPackage(),UWorld::StaticClass(),TEXT("BYMMonsterManagementWorld"));
        UWorld* World=UWorld::CreateWorld(EWorldType::Editor,false,WorldName,GetTransientPackage(),true);
        if(!TestNotNull(TEXT("Create isolated presentation world"),World))return false;
        ON_SCOPE_EXIT{World->DestroyWorld(false);if(World->IsRooted())World->RemoveFromRoot();};
        FActorSpawnParameters Spawn;Spawn.ObjectFlags=RF_Transient;
        ABYMBoard* Board=World->SpawnActor<ABYMBoard>(ABYMBoard::StaticClass(),FTransform::Identity,Spawn);
        if(!TestNotNull(TEXT("Spawn actual Board"),Board))return false;
        const FObject Own=Snapshot(TEXT("own-yard"));Board->ApplySnapshot(Encode(Own));
        auto Machines=Planes(*Board,Juicer);auto Walkers=Planes(*Board,Pokey);
        if(!TestEqual(TEXT("Juicer binds the complete original composite atlas"),Machines.Num(),1)
            ||!TestEqual(TEXT("One reserved journey has one independent monster sprite"),Walkers.Num(),1))return false;
        TestEqual(TEXT("Juicer initially draws original frame0"),Cell(*Machines[0],Atlas),0);
        const FVector Started=Walkers[0]->GetRelativeLocation();Board->Tick(.5f);
        TestEqual(TEXT("Machine advances ten source display steps"),Cell(*Machines[0],Atlas),11);
        TestTrue(TEXT("Reserved monster follows host route between snapshots"),!Walkers[0]->GetRelativeLocation().Equals(Started,.001));
        const FVector Moved=Walkers[0]->GetRelativeLocation();Board->ApplySnapshot(Encode(Own));
        TestEqual(TEXT("Repeated identical snapshot does not rewind machine animation"),Cell(*Machines[0],Atlas),11);
        TestTrue(TEXT("Repeated identical snapshot does not rewind journey"),Planes(*Board,Pokey)[0]->GetRelativeLocation().Equals(Moved,.001));
        Board->ApplySnapshot(Encode(Snapshot(TEXT("rival-yard"),0)));
        TestEqual(TEXT("Scouting never retains the player's pending monsters"),Planes(*Board,Pokey).Num(),0);
        Board->ApplySnapshot(Encode(Snapshot(TEXT("own-yard"),60)));
        TestEqual(TEXT("Public journey presentation remains bounded"),Planes(*Board,Pokey).Num(),50);
        Board->Tick(6.f);
        TestEqual(TEXT("Arrived units disappear without waiting for another snapshot"),Planes(*Board,Pokey).Num(),0);

        FObject BattleView=Snapshot(TEXT("battle-yard"),1),Battle=MakeShared<FJsonObject>(),Healer=MakeShared<FJsonObject>();
        Battle->SetStringField(TEXT("id"),TEXT("healer-battle"));Battle->SetNumberField(TEXT("serverTime"),100.);
        Healer->SetStringField(TEXT("id"),TEXT("healer"));Healer->SetStringField(TEXT("type"),TEXT("C15"));
        Healer->SetNumberField(TEXT("hp"),100);Healer->SetNumberField(TEXT("x"),12);Healer->SetNumberField(TEXT("y"),12);
        Healer->SetStringField(TEXT("state"),TEXT("healing"));Healer->SetNumberField(TEXT("facingX"),1);Healer->SetNumberField(TEXT("facingY"),1);
        Battle->SetArrayField(TEXT("troops"),FArray{MakeShared<FJsonValueObject>(Healer)});BattleView->SetObjectField(TEXT("battle"),Battle);
        Board->ApplySnapshot(Encode(BattleView));Board->Tick(.1f);
        auto Healers=Planes(*Board,Zafreeti);auto Shadows=Planes(*Board,Shadow);
        if(!TestEqual(TEXT("Healing monster uses its original source sprite"),Healers.Num(),1)
            ||!TestEqual(TEXT("Healer keeps a separate ground shadow"),Shadows.Num(),1))return false;
        TestTrue(TEXT("Flight raises the body while shadow stays on the ground"),
            Healers[0]->GetRelativeLocation().Y<Shadows[0]->GetRelativeLocation().Y-500.);
        TestTrue(TEXT("All presentation primitives retain Custom Depth"),Healers[0]->bRenderCustomDepth&&Shadows[0]->bRenderCustomDepth);
        TestEqual(TEXT("Combat hides civilian Juicer journeys"),Planes(*Board,Pokey).Num(),0);
        Healer->SetStringField(TEXT("state"),TEXT("retreated"));Board->ApplySnapshot(Encode(BattleView));
        TestEqual(TEXT("A retreated healer is removed without a death pose"),Planes(*Board,Zafreeti).Num(),0);
        TestEqual(TEXT("Retreat also removes the attached ground shadow"),Planes(*Board,Shadow).Num(),0);
        TestTrue(TEXT("New presentation reports no invalid sprite layouts"),Board->GetPresentationError().IsEmpty());
        return true;
    }
}
#endif
